"""Run bounded correctness suites; retain evidence, never executables or logs."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import sys
import tempfile
import time
import threading
from contextlib import nullcontext

import tools as config
from tools.Common import (ROOT, FLAGS, compiler, digest, execute, headers, manifest,
                          test_path, snapshot, ProcessError, cached_program, cache_program,
                          cached_object, cache_object, pch_flags, can_use_pch, can_localize,
                          localize_objects, include_digests, includes_current, build_signature)


def module_jobs(name, profile, modules=None):
    folder = test_path(name, modules)
    sources = [folder / 'Test.cpp', *sorted(folder.glob('TestExtra*.cpp'))]
    # Demos are included by their module suite; only configuration/containment
    # checks that need an isolated translation unit keep separate entry points.
    groups = [('main', sources)] + [(p.stem, [p]) for p in sorted(folder.glob('TestCase*.cpp'))]
    inventory = [p for p in folder.rglob('*') if p.is_file() and '__pycache__' not in p.parts]
    return [{'id': f'{name}/{profile}/{label}', 'module': name, 'profile': profile,
             'sources': src, 'inputs': inventory, 'headers': headers(name, modules)}
            for label, src in groups]


def signature(job, comp, seed):
    paths = [*job['sources'], *job['headers'], ROOT / 'tools/Run.py',
             ROOT / 'tools/Common.py', ROOT / 'tools/Catalog.py',
             ROOT / 'tools/__init__.py', ROOT / 'Manifest.json']
    case_catalog = ROOT / 'tests/Correctness/Cases.json'
    inventory = [*job['inputs'], *([case_catalog] if case_catalog.exists() else [])]
    return {'sha256': snapshot(paths, inventory), 'compiler': comp,
            'flags': FLAGS[job['profile']], 'seed': seed, 'profile': job['profile'],
            'case': config.TEST_CASE,
            'environment': {key: os.environ.get(key) for key in
                            ('CPATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'SDKROOT',
                             'MACOSX_DEPLOYMENT_TARGET')}}


def current(record, job=None, actual_digests=None):
    try:
        sig = record['signature']
        if record['module'] == 'Tools':
            return tools_signature() == sig
        job = job or next((j for j in module_jobs(record['module'], sig['profile'])
                           if j['id'] == record['id']), None)
        return (job is not None and not sig.get('case') and
                signature(job, compiler(sig['profile']), config.RIGHT_SEED) == sig and
                includes_current(record.get('actualIncludes', {}), actual_digests))
    except (KeyError, OSError, RuntimeError, ValueError):
        return False


def collect_includes(dep_path, skip=(), used_pch=False):
    text = Path(dep_path).read_text().replace('\\\n', ' ')
    skip_set = {Path(p).resolve() for p in skip}
    actual = set()
    for name in shlex.split(text.split(':', 1)[1]):
        path = Path(name).resolve()
        if path.is_file() and path not in skip_set and not path.is_relative_to(config.CACHE):
            actual.add(path)
    if used_pch:
        for rel in ('Headers/Headers.hpp', 'Headers/Std.hpp'):
            p = (ROOT / rel).resolve()
            if p.is_file():
                actual.add(p)
    return actual


def compile_job(job, comp, build, record, activity=None, compile_limit=None, actual_digests=None, pch=None):
    sig = build_signature(job['sources'], comp, FLAGS[job['profile']], ROOT / 'tools/Run.py')
    record['buildSignature'] = sig
    cached = cached_program(job['id'], sig, actual_digests)
    if cached:
        target, includes = cached
        record.update(compileMs=0, compileCached=True, actualIncludes=includes)
        if activity:
            activity(job['id'], '复用编译，重新运行')
        return target
    if activity:
        activity(job['id'], '等待编译')
    use_pch = pch if (pch and can_use_pch(job['sources'])) else None
    with compile_limit or nullcontext():
        folder = build / job['id']
        folder.mkdir(parents=True)
        objects, actual = [], set()
        start = time.monotonic()
        for i, source in enumerate(job['sources']):
            obj, dep = folder / f'{i}.o', folder / f'{i}.d'
            command = [comp['path'], *FLAGS[job['profile']], *(use_pch or ()), '-MD', '-MF', str(dep),
                       '-c', str(source), '-o', str(obj)]
            record.update(phase='compile', command=command)
            if activity:
                activity(job['id'], '编译 ' + source.name)
            execute(command, timeout=config.COMPILE_TIMEOUT)
            objects.append(str(obj))
            actual.update(collect_includes(dep, used_pch=bool(use_pch)))
        target = folder / 'program'
        command = [comp['path'], *FLAGS[job['profile']], *objects, '-o', str(target)]
        record.update(phase='link', command=command)
        if activity:
            activity(job['id'], '链接')
        execute(command, timeout=config.COMPILE_TIMEOUT)
        record['compileMs'] = (time.monotonic() - start) * 1000
        record['actualIncludes'] = {str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p): digest(p) for p in sorted(actual)}
        target = cache_program(job['id'], sig, target, record['actualIncludes'])
        record['compileCached'] = False
        return target


def entry_symbol(job_id):
    return 'ctl_entry_' + hashlib.sha256(job_id.encode()).hexdigest()[:16]


def compile_shard_object(job, comp, build, record, activity=None, compile_limit=None, actual_digests=None, pch=None):
    sym = entry_symbol(job['id'])
    sig = build_signature(job['sources'], comp, FLAGS[job['profile']], ROOT / 'tools/Run.py')
    sig['entry'] = sym
    record['buildSignature'] = sig
    cached = cached_object('obj/' + job['id'], sig, actual_digests)
    if cached:
        obj, includes = cached
        record.update(compileMs=0, compileCached=True, actualIncludes=includes)
        if activity:
            activity(job['id'], '复用对象，待分片运行')
        return obj, sym
    if activity:
        activity(job['id'], '等待编译')
    use_pch = pch if (pch and can_use_pch(job['sources'])) else None
    with compile_limit or nullcontext():
        folder = build / ('obj-' + sym)
        folder.mkdir(parents=True)
        objects, actual = [], set()
        start = time.monotonic()
        for i, source in enumerate(job['sources']):
            obj, dep = folder / f'{i}.o', folder / f'{i}.d'
            if i == 0:
                wrap = folder / 'entry.cpp'
                wrap.write_text('#define main ctl_entry_main\n#include ' + json.dumps(str(source)) +
                                '\n#undef main\nextern "C" int ' + sym + '() { return ctl_entry_main(); }\n',
                                encoding='utf-8')
                src_arg, skip = wrap, (wrap,)
            else:
                src_arg, skip = source, ()
            command = [comp['path'], *FLAGS[job['profile']], *(use_pch or ()), '-MD', '-MF', str(dep),
                       '-c', str(src_arg), '-o', str(obj)]
            record.update(phase='compile', command=command)
            if activity:
                activity(job['id'], '编译 ' + source.name)
            execute(command, timeout=config.COMPILE_TIMEOUT)
            objects.append(obj)
            actual.update(collect_includes(dep, skip=skip, used_pch=bool(use_pch)))
        localized = folder / 'localized.o'
        record.update(phase='link', command=['ld', '-r', sym])
        if activity:
            activity(job['id'], '局部化符号')
        localize_objects(objects, sym, localized)
        record['compileMs'] = (time.monotonic() - start) * 1000
        record['actualIncludes'] = {str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p): digest(p) for p in sorted(actual)}
        obj_path = cache_object('obj/' + job['id'], sig, localized, record['actualIncludes'])
        record['compileCached'] = False
        return obj_path, sym


def link_shard(label, profile, comp, entries, build, compile_limit=None):
    sig = {'shard': label, 'profile': profile, 'compiler': comp, 'flags': list(FLAGS[profile]),
           'objects': [[job['id'], sym, digest(obj)] for job, _, obj, sym in entries],
           'driver': digest(ROOT / 'tools/Run.py')}
    cached = cached_program('shard/' + label, sig)
    if cached:
        return cached[0], 0.0
    with compile_limit or nullcontext():
        folder = build / ('shard-' + hashlib.sha256(label.encode()).hexdigest()[:12])
        folder.mkdir(parents=True)
        decls = '\n'.join(f'extern "C" int {sym}();' for _, _, _, sym in entries)
        cases = '\n'.join(
            f'        if (id == {json.dumps(job["id"])}) rc = {sym}();'
            for job, _, _, sym in entries)
        drv = folder / 'driver.cpp'
        drv.write_text(f'''#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
{decls}
int main(int argc, char **argv) {{
    auto flags = std::cout.flags();
    auto prec = std::cout.precision();
    auto fill = std::cout.fill();
    for (int i = 1; i < argc; ++i) {{
        std::string id(argv[i]);
        std::cout.clear();
        std::cout.flags(flags);
        std::cout.precision(prec);
        std::cout.fill(fill);
        std::cerr.clear();
        std::fflush(stdout);
        std::fflush(stderr);
        std::cout << "\\nCTL_JOB_BEGIN " << id << std::endl;
        auto t0 = std::chrono::steady_clock::now();
        int rc = 2;
{cases}
        auto t1 = std::chrono::steady_clock::now();
        std::cout.flush();
        std::cerr.flush();
        std::fflush(stdout);
        std::fflush(stderr);
        std::cout.flags(flags);
        std::cout.precision(prec);
        std::cout.fill(fill);
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::cout << "\\nCTL_JOB_END " << id << " " << rc << " " << ms << std::endl;
        if (rc != 0) return rc;
    }}
    return 0;
}}
''', encoding='utf-8')
        drv_o = folder / 'driver.o'
        target = folder / 'shard'
        start = time.monotonic()
        execute([comp['path'], *FLAGS[profile], '-c', str(drv), '-o', str(drv_o)], timeout=config.COMPILE_TIMEOUT)
        execute([comp['path'], *FLAGS[profile], str(drv_o), *[str(obj) for _, _, obj, _ in entries], '-o', str(target)],
                timeout=config.COMPILE_TIMEOUT)
        link_ms = (time.monotonic() - start) * 1000
        return cache_program('shard/' + label, sig, target, {}), link_ms


def category_of(name, modules):
    parts = Path(modules[name]['path']).parts
    return '/'.join(parts[1:3]) if len(parts) >= 3 else parts[0]


def prepare_shard_job(job, comp, seed, build, activity=None, compile_limit=None, actual_digests=None, pch=None):
    record = {'id': job['id'], 'module': job['module'], 'profile': job['profile'],
              'status': 'failed', 'phase': 'dependencies', 'caseIds': []}
    try:
        if activity:
            activity(job['id'], '读取依赖')
        sig = signature(job, comp, seed)
        record['signature'] = sig
        obj, sym = compile_shard_object(job, comp, build, record, activity, compile_limit, actual_digests, pch)
        return job, record, obj, sym
    except Exception as exc:
        failure(record, exc)
        return job, record, None, None
    finally:
        if activity:
            activity(job['id'], None)


def execute_shard(label, profile, prepared, comp, seed, build, activity=None, compile_limit=None, actual_digests=None, pch=None):
    out_records = []
    if not prepared:
        return out_records
    prepared = sorted(prepared, key=lambda item: item[0]['id'])
    try:
        shard_bin, link_ms = link_shard(label, profile, comp, prepared, build, compile_limit)
        if link_ms > 0:
            share = link_ms / len(prepared)
            for _, rec, _, _ in prepared:
                rec['compileMs'] = rec.get('compileMs', 0) + share
    except Exception:
        # Automatic fallback to per-module standalone build/run if shard linking fails.
        for job, _, _, _ in prepared:
            out_records.append(verify_job(job, comp, seed, build, activity, compile_limit, actual_digests, pch))
        return out_records

    remaining = list(prepared)
    while remaining:
        ids = [job['id'] for job, _, _, _ in remaining]
        cmd = [str(shard_bin), *ids]
        if activity:
            activity(label, f'分片运行 ({len(ids)})')
        env = {'TEST_SEED': str(seed), 'TEST_CASE': config.TEST_CASE or ''}
        try:
            res = execute(cmd, timeout=max(config.TEST_TIMEOUT, 30 * len(ids)), env=env)
            stdout, err_exc = res.stdout, None
        except ProcessError as exc:
            stdout, err_exc = exc.stdout, exc
        finally:
            if activity:
                activity(label, None)
        chunks = re.split(r'^CTL_JOB_BEGIN (\S+)\n', stdout, flags=re.M)
        by_id = {}
        for i in range(1, len(chunks), 2):
            by_id[chunks[i]] = chunks[i + 1] if i + 1 < len(chunks) else ''
        next_remaining = []
        failed_here = False
        for job, rec, obj, sym in remaining:
            if failed_here:
                next_remaining.append((job, rec, obj, sym))
                continue
            body = by_id.get(job['id'])
            if body is None:
                if err_exc is not None:
                    next_remaining.append((job, rec, obj, sym))
                else:
                    failure(rec, RuntimeError('Shard output missing job: ' + job['id']))
                    out_records.append(rec)
                continue
            end_m = re.search(r'^CTL_JOB_END ' + re.escape(job['id']) + r' (-?\d+) ([\d.eE+-]+)\s*$', body, re.M)
            if not end_m or int(end_m.group(1)) != 0:
                failed_here = True
                rec.update(phase='run', command=[str(shard_bin), job['id']])
                if err_exc is not None:
                    scoped_err = ProcessError([str(shard_bin), job['id']], body, err_exc.stderr,
                                              err_exc.returncode, err_exc.timeout)
                    failure(rec, scoped_err)
                else:
                    rc = int(end_m.group(1)) if end_m else 1
                    failure(rec, ProcessError([str(shard_bin), job['id']], body, '', rc))
                out_records.append(rec)
                continue
            rec['processMs'] = float(end_m.group(2))
            rec['caseIds'] = re.findall(r'^CASE_PASS (.+)$', body, re.M)
            durations = re.findall(r'^CASE_TIME (\S+) ([\d.eE+-]+)$', body, re.M)
            rec['caseMs'] = {ident: float(ms) for ident, ms in durations}
            try:
                if rec['caseIds'] and (set(rec['caseIds']) != set(rec['caseMs']) or
                        any(not 0 <= ms < float('inf') for ms in rec['caseMs'].values())):
                    raise RuntimeError('Case timing evidence is incomplete or invalid')
                rec['runMs'] = sum(rec['caseMs'].values())
                if signature(job, comp, seed) != rec['signature']:
                    raise RuntimeError('Inputs changed during verification; rerun')
                rec.update(status='passed', phase='complete')
                rec.pop('command', None)
            except Exception as exc:
                failure(rec, exc)
            out_records.append(rec)
        if not next_remaining or len(next_remaining) == len(remaining):
            for job, rec, _, _ in next_remaining:
                failure(rec, err_exc or RuntimeError('Shard did not execute job: ' + job['id']))
                out_records.append(rec)
            break
        remaining = next_remaining
    return out_records


def failure(record, error):
    text = str(error)
    output = getattr(error, 'stdout', '')
    begun = re.findall(r'^CASE_BEGIN (.+)$', output, re.M)
    failed = re.findall(r'^CASE_FAIL ([^:]+):', output + '\n' + getattr(error, 'stderr', ''), re.M)
    if failed or begun:
        record['failedCase'] = (failed or begun)[-1]
    elif record.get('module') == 'Tools':
        match = re.search(r'^(?:FAIL|ERROR): (.+)$', text, re.M)
        if match:
            record['failedCase'] = match.group(1)
    record.update(status='failed', error=text[:32000])
    if isinstance(error, ProcessError):
        record.update(command=error.command, returncode=error.returncode,
                      timeout=error.timeout)
    return record


def verify_job(job, comp, seed, build, activity=None, compile_limit=None, actual_digests=None, pch=None):
    record = {'id': job['id'], 'module': job['module'], 'profile': job['profile'],
              'status': 'failed', 'phase': 'dependencies', 'caseIds': []}
    try:
        if activity:
            activity(job['id'], '读取依赖')
        sig = signature(job, comp, seed)
        record['signature'] = sig
        target = compile_job(job, comp, build, record, activity, compile_limit, actual_digests, pch)
        record.update(phase='run', command=[str(target)])
        if activity:
            activity(job['id'], '运行用例')
        start = time.monotonic()
        result = execute([str(target)], timeout=config.TEST_TIMEOUT,
                         env={'TEST_SEED': str(seed), 'TEST_CASE': config.TEST_CASE or ''})
        record['processMs'] = (time.monotonic() - start) * 1000
        record['caseIds'] = re.findall(r'^CASE_PASS (.+)$', result.stdout, re.M)
        durations = re.findall(r'^CASE_TIME (\S+) ([\d.eE+-]+)$', result.stdout, re.M)
        record['caseMs'] = {ident: float(ms) for ident, ms in durations}
        if record['caseIds'] and (set(record['caseIds']) != set(record['caseMs']) or
                any(not 0 <= ms < float('inf') for ms in record['caseMs'].values())):
            raise RuntimeError('Case timing evidence is incomplete or invalid')
        record['runMs'] = sum(record['caseMs'].values())
        if activity:
            activity(job['id'], '检查验证证据')
        if signature(job, comp, seed) != sig:
            raise RuntimeError('Inputs changed during verification; rerun')
        record.update(status='passed', phase='complete')
        record.pop('command', None)
    except Exception as exc:
        failure(record, exc)
    finally:
        if activity:
            activity(job['id'], None)
    return record


def tools_inputs():
    folder = ROOT / 'tests/Tools'
    if not list(folder.glob('*Test.py')):
        return []
    return [*folder.glob('*.py'), *(ROOT / 'tools').rglob('*.py'), ROOT / 'ctl',
            ROOT / 'Manifest.json', ROOT / 'Library.md', ROOT / 'ExtraLibrary.md',
            ROOT / 'tools/Library.json', ROOT / 'tools/ExtraLibrary.json',
            ROOT / 'tools/RuleExceptions.json', ROOT / 'tools/requirements.txt',
            *config.SOURCE.rglob('*.hpp'), *config.SOURCE.rglob('README.md'),
            *(ROOT / 'tests/Support').glob('*.hpp')]


def tools_signature():
    return {'kind': 'tools', 'sha256': snapshot([], tools_inputs()), 'python': sys.version,
            'compilerProfiles': {p: compiler(p) for p in ('strict', 'optimized', 'sanitized')}}


def verify_tools(activity=None):
    record = {'id': 'Tools/right', 'module': 'Tools', 'status': 'failed', 'phase': 'tools'}
    try:
        if activity:
            activity(record['id'], '读取工具依赖')
        record['signature'] = tools_signature()
        command = [sys.executable, '-B', '-m', 'unittest', 'discover',
                   '-s', str(ROOT / 'tests/Tools'), '-p', '*Test.py']
        record['command'] = command
        if activity:
            activity(record['id'], '运行工具回归')
        start = time.monotonic()
        execute(command, timeout=max(180, config.TEST_TIMEOUT))
        record['runMs'] = (time.monotonic() - start) * 1000
        if activity:
            activity(record['id'], '检查验证证据')
        if tools_signature() != record['signature']:
            raise RuntimeError('Tool inputs changed during verification')
        record.update(status='passed', phase='complete')
        record.pop('command', None)
    except Exception as exc:
        failure(record, exc)
    finally:
        if activity:
            activity(record['id'], None)
    return record


def run(names=None, progress=None, activity=None):
    if min(config.TEST_JOBS, config.TEST_RUN_JOBS) < 1 or min(config.TEST_TIMEOUT, config.COMPILE_TIMEOUT) <= 0 or config.RIGHT_SEED < 0:
        raise ValueError('测试并发、种子或超时配置无效')
    if (not config.RIGHT_PROFILES or len(set(config.RIGHT_PROFILES)) != len(config.RIGHT_PROFILES) or
            set(config.RIGHT_PROFILES) - {'strict', 'optimized', 'sanitized'}):
        raise ValueError('未知正确性编译模式')
    modules = manifest()
    names = sorted(modules) if names is None else list(dict.fromkeys(names))
    if not names or set(names) - set(modules):
        raise ValueError('测试模块为空或含未知模块')
    full_collection = (config.TEST_COLLECTION is not None and
                       set(names) == set(manifest(config.TEST_COLLECTION, dependencies=True)))
    with_tools = ((set(names) == set(modules) or full_collection) and not config.TEST_CASE and
                  set(config.RIGHT_PROFILES) == {'strict', 'optimized', 'sanitized'} and tools_inputs())
    jobs = [job for name in names for profile in config.RIGHT_PROFILES for job in module_jobs(name, profile, modules)]
    total = len(jobs) + int(bool(with_tools))
    if progress:
        progress(0, total, '正确性：准备编译器与测试记录', 'running')
    compilers = {p: compiler(p) for p in config.RIGHT_PROFILES}
    records = []
    pending_records = [{'id': j['id'], 'module': j['module'], 'profile': j['profile'],
                        'status': 'interrupted', 'phase': 'pending', 'error': '本轮未完成'} for j in jobs]
    if with_tools:
        pending_records.append({'id': 'Tools/right', 'module': 'Tools', 'status': 'interrupted',
                                'phase': 'pending', 'error': '本轮未完成'})
    from tools.Verification import save, read_evidence
    initial_digests = include_digests(read_evidence().get('right', []))
    # Invalidate older successes before any process starts, including interrupted runs.
    save(right=pending_records, runs={'right': None}, pending=True)
    config.CACHE.mkdir(parents=True, exist_ok=True)
    tools_pool = None
    try:
        tools_pool = concurrent.futures.ThreadPoolExecutor(max_workers=1) if with_tools else None
        tools_future = tools_pool.submit(verify_tools, activity) if tools_pool else None
        pchs = {}
        with concurrent.futures.ThreadPoolExecutor(max_workers=len(config.RIGHT_PROFILES)) as pch_pool:
            pch_futs = {p: pch_pool.submit(pch_flags, compilers[p], FLAGS[p]) for p in config.RIGHT_PROFILES}
            pchs = {p: fut.result() for p, fut in pch_futs.items()}
        if progress:
            progress(0, total, '正确性：编译与运行', 'running')
        shard_groups = {}
        standalone = []
        use_shards = can_localize() and not config.TEST_CASE
        for job in jobs:
            if (use_shards and job['id'].endswith('/main') and
                    not re.search(r'#\s*(?:define|undef)\s+main\b',
                                  job['sources'][0].read_text(encoding='utf-8'))):
                shard_groups.setdefault((category_of(job['module'], modules), job['profile']), []).append(job)
            else:
                standalone.append(job)
        shards = {}
        for (cat, prof), group in sorted(shard_groups.items()):
            if len(group) >= 2:
                shards[f'{cat}/{prof}'] = (prof, group)
            else:
                standalone.extend(group)
        with tempfile.TemporaryDirectory(prefix='test-', dir=config.CACHE) as tmp:
            compile_limit = threading.BoundedSemaphore(config.TEST_JOBS)
            shard_ready = {label: [] for label in shards}
            shard_left = {label: len(group) for label, (_, group) in shards.items()}
            with concurrent.futures.ThreadPoolExecutor(max_workers=config.TEST_RUN_JOBS) as pool:
                pending = {}
                for job in standalone:
                    fut = pool.submit(verify_job, job, compilers[job['profile']], config.RIGHT_SEED,
                                      Path(tmp), activity, compile_limit, initial_digests, pchs.get(job['profile']))
                    pending[fut] = ('done', None)
                for label, (prof, group) in shards.items():
                    for job in group:
                        fut = pool.submit(prepare_shard_job, job, compilers[prof], config.RIGHT_SEED,
                                          Path(tmp), activity, compile_limit, initial_digests, pchs.get(prof))
                        pending[fut] = ('compile', label)
                try:
                    while pending:
                        finished, _ = concurrent.futures.wait(pending, return_when=concurrent.futures.FIRST_COMPLETED)
                        for fut in finished:
                            kind, label = pending.pop(fut)
                            if kind == 'compile':
                                job, rec, obj, sym = fut.result()
                                if obj is None:
                                    records.append(rec)
                                    if progress:
                                        progress(len(records), total, '正确性：编译与运行', 'running',
                                                 '最近完成 ' + rec['id'] + '：失败')
                                else:
                                    shard_ready[label].append((job, rec, obj, sym))
                                shard_left[label] -= 1
                                if shard_left[label] == 0 and shard_ready[label]:
                                    prof, _ = shards[label]
                                    rfut = pool.submit(execute_shard, label, prof, shard_ready[label], compilers[prof],
                                                       config.RIGHT_SEED, Path(tmp), activity, compile_limit,
                                                       initial_digests, pchs.get(prof))
                                    pending[rfut] = ('done', label)
                            else:
                                res = fut.result()
                                batch = res if isinstance(res, list) else [res]
                                records.extend(batch)
                                if progress:
                                    last = batch[-1]
                                    detail = '最近完成 ' + last['id'] + '：' + ('通过' if last['status'] == 'passed' else '失败')
                                    progress(len(records), total, '正确性：编译与运行', 'running', detail)
                finally:
                    for fut in pending:
                        fut.cancel()
        if tools_future is not None:
            records.append(tools_future.result())
            if progress:
                progress(len(records), total, '正确性：工具回归完成', 'running')
            tools_pool.shutdown(wait=True)
    except BaseException:
        if tools_pool is not None:
            tools_pool.shutdown(wait=False)
        done = {r['id'] for r in records}
        save(right=[*records, *[r for r in pending_records if r['id'] not in done]])
        raise
    if progress:
        progress(len(records), total, '正确性：检查覆盖并保存报告', 'running')
    final_digests = include_digests(records)
    for record in records:
        if record['status'] == 'passed' and not includes_current(record.get('actualIncludes', {}), final_digests):
            failure(record, RuntimeError('Compiler inputs changed during verification; rerun'))
    if config.TEST_CASE and not any(r.get('caseIds') for r in records):
        records.append({'id': 'Selection/right', 'module': 'Selection', 'status': 'failed',
                        'phase': 'selection', 'error': '未找到 case：' + config.TEST_CASE})
    if not config.TEST_CASE:
        try:
            cases = json.loads((ROOT / 'tests/Correctness/Cases.json').read_text())['addedCases']
            for name in names:
                required = {c['id'] for c in cases if c['module'] == name}
                for profile in config.RIGHT_PROFILES:
                    group = [r for r in records if r['module'] == name and r.get('profile') == profile]
                    if any(r['status'] != 'passed' for r in group):
                        continue  # Preserve the original compile/run failure, without a duplicate coverage error.
                    seen = {ident for r in group for ident in r.get('caseIds', [])}
                    if not required or not required.issubset(seen):
                        records.append({'id': name + '/' + profile + '/coverage', 'module': name,
                                        'profile': profile, 'status': 'failed', 'phase': 'coverage',
                                        'error': '缺少具名 case 输出：' + ', '.join(sorted(required - seen))
                                                 if required else '模块缺少覆盖清单'})
        except (KeyError, OSError, TypeError, ValueError) as exc:
            records.append({'id': 'Selection/right', 'module': 'Selection', 'status': 'failed',
                            'phase': 'coverage', 'error': '覆盖清单无效：' + str(exc)})
    _, path = save(right=records)
    return {'records': records, 'path': str(path), 'passed': all(r['status'] == 'passed' for r in records)}
