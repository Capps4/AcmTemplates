"""Shared compiler profiles, source fingerprints and bounded process execution."""
import hashlib
import functools
import platform
import json
import os
import re
import shutil
import subprocess
import signal
import sys
import tempfile
import threading

from pathlib import Path

import tools as config

from tools.Catalog import ROOT, manifest, module_path, catalog
from tools import CXX, SAN_CXX, FLAGS, SOURCE


def digest(path):
    path = Path(path)
    stat = path.stat()
    return file_digest(path, stat.st_mtime_ns, stat.st_ctime_ns, stat.st_size, stat.st_ino, stat.st_dev)


@functools.lru_cache(maxsize=8)
def digest_cache(folder):
    try:
        data = json.loads((folder / 'compiled/Inputs.json').read_text())
        return data if isinstance(data, dict) else {}
    except (OSError, ValueError):
        return {}


@functools.lru_cache(maxsize=8192)
def file_digest(path, *stamp):
    cache = digest_cache(config.CACHE)
    key = str(path.absolute())
    previous = cache.get(key)
    if (isinstance(previous, list) and len(previous) == 2 and previous[0] == list(stamp) and
            isinstance(previous[1], str) and re.fullmatch(r'[0-9a-f]{64}', previous[1])):
        return previous[1]
    value = hashlib.sha256(path.read_bytes()).hexdigest()
    cache[key] = [list(stamp), value]
    while len(cache) > 4096:
        del cache[next(iter(cache))]
    return value


def save_digest_cache():
    cache = digest_cache(config.CACHE)
    if cache:
        write_json(config.CACHE / 'compiled/Inputs.json', cache)


def include_digests(records):
    result = {}
    for path in {p for record in records for p in record.get('actualIncludes', {})}:
        try:
            result[path] = digest(ROOT / path)
        except OSError:
            result[path] = None
    return result


def includes_current(includes, digests=None):
    for path, expected in includes.items():
        value = digests[path] if digests is not None and path in digests else digest(ROOT / path)
        if value != expected:
            return False
    return True



def cached_program(label, signature, actual_digests=None):
    folder = config.CACHE / 'compiled' / hashlib.sha256(label.encode()).hexdigest()
    try:
        data = json.loads((folder / 'Build.json').read_text())
        target = folder / 'program'
        if (data['signature'] == signature and digest(target) == data['binarySha256'] and
                os.access(target, os.X_OK) and
                includes_current(data['actualIncludes'], actual_digests)):
            return target, data['actualIncludes']
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def cache_program(label, signature, target, actual_includes):
    # One current build per job; old versions never accumulate.
    folder = config.CACHE / 'compiled' / hashlib.sha256(label.encode()).hexdigest()
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='test-build-', dir=config.CACHE) as tmp:
        binary = Path(tmp) / 'program'
        shutil.copy2(target, binary)
        binary.replace(folder / 'program')
    write_json(folder / 'Build.json', {'signature': signature,
               'binarySha256': digest(folder / 'program'), 'actualIncludes': actual_includes})
    return folder / 'program'


def cached_object(label, signature, actual_digests=None):
    folder = config.CACHE / 'compiled' / hashlib.sha256(label.encode()).hexdigest()
    try:
        data = json.loads((folder / 'Build.json').read_text())
        target = folder / 'object.o'
        if (data['signature'] == signature and digest(target) == data['binarySha256'] and
                target.is_file() and
                includes_current(data['actualIncludes'], actual_digests)):
            return target, data['actualIncludes']
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def cache_object(label, signature, target, actual_includes):
    folder = config.CACHE / 'compiled' / hashlib.sha256(label.encode()).hexdigest()
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='test-build-', dir=config.CACHE) as tmp:
        obj = Path(tmp) / 'object.o'
        shutil.copy2(target, obj)
        obj.replace(folder / 'object.o')
    write_json(folder / 'Build.json', {'signature': signature,
               'binarySha256': digest(folder / 'object.o'), 'actualIncludes': actual_includes})
    return folder / 'object.o'


_PCH_LOCK = threading.Lock()


def can_use_pch(sources):
    for src in sources:
        try:
            text = Path(src).read_text(encoding='utf-8')
        except OSError:
            return False
        if 'COMPETITION_DEBUGER' in text or 'Headers/Std.hpp' in text:
            return False
        for line in text.splitlines():
            s = line.strip()
            if not s or s.startswith('//'):
                continue
            if s.startswith('#include'):
                break
            if s.startswith('#define') or s.startswith('#undef'):
                return False
    return True


def pch_flags(comp, flags):
    hdr = ROOT / 'Headers/Headers.hpp'
    std = ROOT / 'Headers/Std.hpp'
    if not hdr.is_file() or not std.is_file():
        return None
    is_clang = 'clang' in comp.get('version', '').lower()
    env = {key: os.environ.get(key) for key in
           ('CPATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'SDKROOT', 'MACOSX_DEPLOYMENT_TARGET')}
    key = {'headers': digest(hdr), 'std': digest(std), 'path': str(hdr.resolve()),
           'compiler': comp, 'flags': list(flags), 'environment': env,
           'kind': 'clang' if is_clang else 'gcc'}
    sig = hashlib.sha256(json.dumps(key, sort_keys=True).encode()).hexdigest()
    folder = config.CACHE / 'pch' / sig
    dst_hdr = folder / 'pch.hpp'
    pch_file = folder / ('pch.hpp.pch' if is_clang else 'pch.hpp.gch')
    meta = folder / 'Build.json'
    with _PCH_LOCK:
        try:
            if meta.is_file() and pch_file.is_file() and json.loads(meta.read_text()) == key:
                return ['-include-pch', str(pch_file)] if is_clang else ['-include', str(dst_hdr)]
        except (OSError, ValueError):
            pass
        folder.mkdir(parents=True, exist_ok=True)
        dst_hdr.write_text('#include ' + json.dumps(str(hdr.resolve())) + '\n', encoding='utf-8')
        tmp_pch = folder / (pch_file.name + '.tmp')
        try:
            execute([comp['path'], *flags, '-x', 'c++-header', str(dst_hdr), '-o', str(tmp_pch)],
                    timeout=config.COMPILE_TIMEOUT)
            tmp_pch.replace(pch_file)
            write_json(meta, key)
        except Exception:
            tmp_pch.unlink(missing_ok=True)
            return None
        return ['-include-pch', str(pch_file)] if is_clang else ['-include', str(dst_hdr)]


def can_localize():
    if sys.platform == 'darwin':
        return bool(shutil.which('ld'))
    if sys.platform.startswith('linux'):
        return bool(shutil.which('ld') and shutil.which('objcopy'))
    return False


def localize_objects(objects, symbol, output):
    if sys.platform == 'darwin':
        execute(['ld', '-r', '-exported_symbol', '_' + symbol, *map(str, objects), '-o', str(output)],
                timeout=config.COMPILE_TIMEOUT)
        return
    merged = Path(output).with_suffix('.merged.o')
    try:
        execute(['ld', '-r', *map(str, objects), '-o', str(merged)], timeout=config.COMPILE_TIMEOUT)
        execute(['objcopy', '--keep-global-symbol=' + symbol, str(merged), str(output)],
                timeout=config.COMPILE_TIMEOUT)
    finally:
        merged.unlink(missing_ok=True)



def write_json(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + '.tmp')
    tmp.write_text(json.dumps(data, ensure_ascii=False, indent=2) + '\n')
    tmp.replace(path)


def test_path(name, modules=None):
    return ROOT / 'tests/Correctness' / module_path(name, modules).relative_to(SOURCE)


def benchmark_path(name, modules=None):
    return ROOT / 'tests/Performance' / module_path(name, modules).relative_to(SOURCE)


@functools.lru_cache(maxsize=None)
def compiler(profile):
    name = SAN_CXX if profile == 'sanitized' else CXX
    path = shutil.which(name)
    if not path:
        raise RuntimeError('Compiler not found: ' + name)
    result = execute([path, '--version'])
    return {'path': str(Path(path).resolve()), 'version': result.stdout.splitlines()[0],
            'target': execute([path, '-dumpmachine']).stdout.strip()}


@functools.lru_cache(maxsize=1)
def hardware():
    data = {'platform': platform.platform(), 'machine': platform.machine(), 'cpu': platform.processor()}
    if sysctl := shutil.which('sysctl'):
        for field, key in [('cpu', 'machdep.cpu.brand_string'), ('model', 'hw.model'), ('memoryBytes', 'hw.memsize')]:
            try:
                data[field] = execute([sysctl, '-n', key]).stdout.strip()
            except RuntimeError:
                pass
    return data


def execute(args, input_text=None, timeout=180, env=None):
    cfg = dict(os.environ, UBSAN_OPTIONS='halt_on_error=1', ASAN_OPTIONS='halt_on_error=1')
    if env:
        cfg.update(env)
    try:
        result = subprocess.run(list(map(str, args)), input=input_text, text=True,
                                capture_output=True, env=cfg, timeout=timeout,
                                stdin=subprocess.DEVNULL if input_text is None else None)
    except subprocess.TimeoutExpired as exc:
        def decode(value):
            return value.decode(errors='replace') if isinstance(value, bytes) else value or ''
        raise ProcessError(args, decode(exc.stdout), decode(exc.stderr), timeout=timeout) from exc
    if result.returncode:
        raise ProcessError(args, result.stdout, result.stderr, result.returncode)
    return result


class ProcessError(RuntimeError):
    """Keep partial output and termination details for case-level diagnostics."""
    def __init__(self, command, stdout='', stderr='', returncode=None, timeout=None):
        self.command = list(map(str, command))
        self.stdout, self.stderr = stdout, stderr
        self.returncode, self.timeout = returncode, timeout
        if timeout is not None:
            reason = f'Timeout ({timeout}s)'
        elif returncode is not None and returncode < 0:
            try:
                reason = 'Signal ' + signal.Signals(-returncode).name
            except ValueError:
                reason = 'Signal ' + str(-returncode)
        else:
            reason = f'Exit {returncode}'
        super().__init__(reason + ': ' + ' '.join(self.command) + '\n' + stdout + stderr)


def content_fingerprint(paths):
    """Hash an inventory without interpreting unrelated translation units."""
    result = {}
    for value in sorted(set(paths)):
        path = Path(value).absolute()
        result[str(path.relative_to(ROOT))] = (
            {'sha256': digest(path), 'link': os.readlink(path)} if path.is_symlink() else digest(path))
    return result


def snapshot(paths, inventory=()):
    values = content_fingerprint(inventory)
    values.update(fingerprint(paths))
    return hashlib.sha256(json.dumps(values, sort_keys=True).encode()).hexdigest()


def build_signature(sources, comp, flags, driver):
    """Only compilation inputs belong in the executable cache key."""
    return {'sha256': snapshot(sources, [driver, ROOT / 'tools/Common.py']),
            'sources': [str(p.relative_to(ROOT)) for p in sources],
            'compiler': comp, 'flags': list(flags),
            'environment': {key: os.environ.get(key) for key in
                            ('CPATH', 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'SDKROOT',
                             'MACOSX_DEPLOYMENT_TARGET')}}


@functools.lru_cache(maxsize=8192)
def quoted_includes(path, *stamp):
    return tuple(path.parent / name for name in re.findall(
        r'^\s*#\s*include\s*"([^\"]+)"', path.read_text(), re.MULTILINE))


def dependencies(paths):
    """Track quoted includes, including inactive alternatives, without editing sources."""
    seen = set()
    def visit(path):
        path = Path(path)
        path = path.resolve()
        if path in seen:
            return
        if not path.is_file():
            raise RuntimeError('Missing input: ' + str(path))
        seen.add(path)
        if path.suffix.lower() not in ('.c', '.cc', '.cpp', '.cxx', '.h', '.hpp', '.hxx'):
            return
        stat = path.stat()
        for child in quoted_includes(path, stat.st_mtime_ns, stat.st_ctime_ns, stat.st_size, stat.st_ino):
            visit(child)
    for path in paths:
        visit(path)
    return sorted(seen)


def headers(name, modules=None):
    modules = modules or manifest()
    seen = set()
    def visit(key):
        if key in seen:
            return
        seen.add(key)
        for dep in modules[key]['dependencies']:
            visit(dep)
    visit(name)
    return [item['path'] for item in catalog({key: item for key, item in modules.items() if key in seen}).values()]


def fingerprint(paths):
    return {str(path.relative_to(ROOT)): digest(path) for path in dependencies(paths)}
