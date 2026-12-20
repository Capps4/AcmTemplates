"""Standard-library snippet installation shared by CTL and the copied installer."""
import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import platform
import re
import secrets
import shutil
import subprocess
import sys

OWNER = 'AcmTemplates generated: '
EDITORS = (
    'Code', 'Code - Insiders', 'Cursor', 'Trae', 'Trae CN',
    'Windsurf', 'VSCodium', 'Antigravity', 'Kiro',
)
EXECUTABLES = ('code', 'code-insiders', 'cursor', 'trae', 'windsurf', 'codium', 'antigravity')
SERVERS = (
    '.vscode-server', '.vscode-server-insiders',
    '.cursor-server', '.trae-server', '.trae-cn-server',
    '.windsurf-server', '.vscodium-server', '.antigravity-server',
)
FLATPAKS = (
    ('com.visualstudio.code', 'Code'),
    ('com.visualstudio.code.insiders', 'Code - Insiders'),
    ('com.vscodium.codium', 'VSCodium'),
)


def _mnt_users(mnt):
    result = []
    try:
        if not mnt.is_dir():
            return result
        drives = sorted(p for p in mnt.iterdir()
                        if len(p.name) == 1 and p.name.isascii() and p.name.isalpha())
    except OSError:
        return result
    skip = {'all users', 'default', 'default user', 'public'}
    for drive in drives:
        users_dir = drive / 'Users'
        try:
            if not users_dir.is_dir():
                continue
            entries = sorted(users_dir.iterdir())
        except OSError:
            continue
        for entry in entries:
            if entry.name.lower() in skip:
                continue
            try:
                roaming = entry / 'AppData/Roaming'
                if roaming.is_dir():
                    result.extend(roaming / name / 'User' for name in EDITORS)
            except OSError:
                continue
    return result


def candidates(home=None, system=None, env=None, mnt=None):
    """Find user configurations even before their snippets folder is created."""
    home = Path.home() if home is None else Path(home)
    system = platform.system() if system is None else system
    env = os.environ if env is None else env
    users = []
    if env.get('VSCODE_PORTABLE'):
        users.append(Path(env['VSCODE_PORTABLE']) / 'user-data/User')
    for executable in EXECUTABLES:
        location = shutil.which(executable)
        if not location:
            continue
        try:
            binary = Path(location).resolve()
        except OSError:
            continue
        if system == 'Darwin':
            if executable in ('code', 'code-insiders'):
                app = next((p for p in binary.parents if p.suffix == '.app'), None)
                if app:
                    folder = 'code-insiders-portable-data' if executable.endswith('insiders') else 'code-portable-data'
                    users.append(app.parent / folder / 'user-data/User')
        else:
            root = binary.parent.parent if binary.parent.name == 'bin' else binary.parent
            users.append(root / 'data/user-data/User')
    if system == 'Darwin':
        base = home / 'Library/Application Support'
    elif system == 'Windows':
        base = Path(env.get('APPDATA', str(home / 'AppData/Roaming')))
    else:
        base = Path(env.get('XDG_CONFIG_HOME', str(home / '.config')))
    users.extend(base / name / 'User' for name in EDITORS)
    if system == 'Linux':
        users.extend(home / '.var/app' / app / 'config' / folder / 'User' for app, folder in FLATPAKS)
    users.extend(home / name / 'data/User' for name in SERVERS)
    if system == 'Linux':
        if (env.get('WSL_DISTRO_NAME') or env.get('WSL_INTEROP')) and shutil.which('cmd.exe') and shutil.which('wslpath'):
            try:
                win = subprocess.check_output(['cmd.exe', '/c', 'echo', '%APPDATA%'], text=True, timeout=5).strip()
                if re.match(r'^[A-Za-z]:\\', win):
                    mounted = subprocess.check_output(['wslpath', '-u', win], text=True, timeout=5).strip()
                    users.extend(Path(mounted) / name / 'User' for name in EDITORS)
            except (OSError, subprocess.SubprocessError):
                pass
        users.extend(_mnt_users(Path('/mnt') if mnt is None else Path(mnt)))
    result = []
    for user in users:
        try:
            if user.is_dir():
                result.append((user / 'snippets').resolve())
                profiles = user / 'profiles'
                if profiles.is_dir():
                    for p in sorted(profiles.iterdir()):
                        if p.is_dir():
                            result.append((p / 'snippets').resolve())
        except OSError:
            continue
    return list(dict.fromkeys(result))


def _prompt_paths(paths, allow_multi=False):
    if paths:
        print('检测到以下可安装路径，请选择安装位置：')
        for index, path in enumerate(paths, 1):
            print(str(index) + '. ' + str(path))
        if allow_multi and len(paths) > 1:
            print('a. 全部安装')
        print('0. 输入自定义 snippets 目录')
        prompt = ('输入编号（支持空格/逗号多选，直接回车默认选 1）：'
                  if allow_multi and len(paths) > 1 else '输入编号（直接回车默认选 1）：')
        while True:
            choice = input(prompt).strip()
            if not choice:
                return [paths[0]]
            if choice == '0':
                break
            if allow_multi and len(paths) > 1 and choice.lower() in ('a', 'all'):
                return list(paths)
            tokens = [t for t in re.split(r'[\s,，]+', choice) if t]
            if not allow_multi and len(tokens) > 1:
                print('请输入列表中的单个编号。')
                continue
            if tokens and all(t.isascii() and t.isdecimal() and 1 <= int(t) <= len(paths) for t in tokens):
                chosen = list(dict.fromkeys(paths[int(t) - 1] for t in tokens))
                return chosen
            print('请输入列表中的编号。')
    else:
        print('未找到编辑器用户配置，请先启动一次编辑器，或输入自定义 snippets 目录。')
    directory = input('snippets 目录（留空取消）：').strip()
    if not directory:
        raise ValueError('未指定安装目录，已取消')
    return [Path(directory).expanduser().resolve()]


def select(directory=None, user_data=None, paths=None, install_all=False):
    if sum(bool(x) for x in (directory, user_data, install_all)) > 1:
        raise ValueError('SNIPPETS_DIR、VSCODE_USER_DATA 与 --all 只能配置一个')
    if directory:
        return [Path(directory).expanduser().resolve()]
    if user_data:
        return [(Path(user_data).expanduser() / 'User/snippets').resolve()]
    paths = candidates() if paths is None else paths
    if install_all:
        if not paths:
            raise ValueError('未找到编辑器用户配置。请启动一次编辑器，或指定 SNIPPETS_DIR / --dir。')
        return list(paths)
    if not sys.stdin.isatty():
        if len(paths) == 1:
            return [paths[0]]
        if not paths:
            raise ValueError('未找到编辑器用户配置。请启动一次编辑器，或指定 SNIPPETS_DIR / --dir。')
        raise ValueError('找到多个编辑器配置，请指定 SNIPPETS_DIR / --dir：\n' + '\n'.join(map(str, paths)))
    return _prompt_paths(paths, allow_multi=True)


def locate(directory=None, user_data=None, paths=None):
    if directory and user_data:
        raise ValueError('SNIPPETS_DIR 和 VSCODE_USER_DATA 只能配置一个')
    if directory:
        return Path(directory).expanduser().resolve()
    if user_data:
        return (Path(user_data).expanduser() / 'User/snippets').resolve()
    paths = candidates() if paths is None else paths
    if not sys.stdin.isatty():
        if len(paths) == 1:
            return paths[0]
        if not paths:
            raise ValueError('未找到编辑器用户配置。请启动一次编辑器，或指定 SNIPPETS_DIR / --dir。')
        raise ValueError('找到多个编辑器配置，请指定 SNIPPETS_DIR / --dir：\n' + '\n'.join(map(str, paths)))
    return _prompt_paths(paths, allow_multi=False)[0]


def prefixes(entry):
    value = entry.get('prefix', [])
    return [value] if isinstance(value, str) else value if isinstance(value, list) else []


def load(path):
    # Existing snippets may be JSONC. Never delete a file we cannot safely parse.
    try:
        text = path.read_text(encoding='utf-8-sig')
        strings_comments = re.compile(r'"(?:\\.|[^"\\])*"|//[^\n]*|/\*.*?\*/', re.S)
        text = strings_comments.sub(lambda m: m[0] if m[0].startswith('"') else ' ', text)
        strings_commas = re.compile(r'"(?:\\.|[^"\\])*"|,(?=\s*[}\]])')
        text = strings_commas.sub(lambda m: m[0] if m[0].startswith('"') else '', text)
        value = json.loads(text)
    except (ValueError, UnicodeError):
        raise ValueError('无法安全解析 snippets 文件，请先整理或移走：' + str(path)) from None
    if not isinstance(value, dict) or any(not isinstance(v, dict) for v in value.values()):
        raise ValueError('无效 snippets 对象：' + str(path))
    return value


LEGACY_STARTERS = {'init_': '_T_', 'init_case': '_T_case'}


def legacy(path, data, names):
    if set(data) != {'Print to console'}:
        return False
    expected = LEGACY_STARTERS.get(path.stem)
    if expected is None:
        if path.stem not in names:
            return False
        expected = '_T_' + path.stem
    entry = data['Print to console']
    return (entry.get('prefix') == expected and entry.get('scope') == 'cpp'
            and entry.get('description') == 'Log output to console'
            and isinstance(entry.get('body'), list)
            and all(isinstance(line, str) for line in entry['body']))


def plan(directory, data, names, filename):
    directory = Path(directory)
    wanted = {p for entry in data.values() for p in prefixes(entry)}
    migrate, conflicts = [], []
    files = list(directory.glob('*.code-snippets'))
    if (directory / 'cpp.json').exists():
        files.append(directory / 'cpp.json')
    for path in sorted(files):
        if path.name == filename:
            existing = load(path)
            if not existing or any(not str(v.get('description', '')).startswith(OWNER) for v in existing.values()):
                raise ValueError('目标文件含有非本工具管理的内容，不会覆盖：' + str(path))
            continue
        existing = load(path)
        if wanted.intersection(p for v in existing.values() for p in prefixes(v)):
            (migrate if legacy(path, existing, names) else conflicts).append(path)
    if conflicts:
        raise ValueError('发现个人或来源不明的重复前缀，请手动处理：\n' + '\n'.join(map(str, conflicts)))
    return migrate


def install(directory, data, names, filename, migrate=False, backup_root=None):
    directory = Path(directory)
    old = plan(directory, data, names, filename)
    if old and not migrate:
        raise ValueError('发现旧模板文件；请开启 MIGRATE_LEGACY_SNIPPETS 以备份迁移。')
    text = json.dumps(data, ensure_ascii=False, indent=2) + '\n'
    target = directory / filename
    if target.exists() and target.read_text(encoding='utf-8') == text and not old:
        return {'installed': str(target), 'changed': False, 'templates': len(data)}
    directory.mkdir(parents=True, exist_ok=True)
    if backup_root is None:
        if platform.system() == 'Darwin':
            cache = Path.home() / 'Library/Caches'
        elif platform.system() == 'Windows':
            cache = Path(os.environ.get('LOCALAPPDATA', str(Path.home() / 'AppData/Local')))
        else:
            cache = Path(os.environ.get('XDG_CACHE_HOME', str(Path.home() / '.cache')))
        backup_root = cache / 'acm-templates/snippet-backups'
    backup = Path(backup_root) / (datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ') + '-' + secrets.token_hex(4))
    backup.mkdir(parents=True)
    files = old + ([target] if target.exists() else [])
    for path in files:
        shutil.copy2(path, backup / path.name)
    (backup / 'Migration.json').write_text(json.dumps(
        {'directory': str(directory), 'files': [p.name for p in files]}, ensure_ascii=False, indent=2) + '\n',
        encoding='utf-8')
    # Write atomically before removing old files. On failure restore their copies.
    temporary = directory / (filename + '.' + secrets.token_hex(4) + '.tmp')
    try:
        temporary.write_text(text, encoding='utf-8')
        temporary.replace(target)
        for path in old:
            path.unlink()
    except OSError:
        for path in files:
            shutil.copy2(backup / path.name, path)
        if target not in files:
            target.unlink(missing_ok=True)
        raise
    finally:
        temporary.unlink(missing_ok=True)
    return {'installed': str(target), 'changed': True, 'templates': len(data),
            'migrated': [p.name for p in old], 'backup': str(backup)}


def main(data, names, filename):
    """Entry for the self-contained document script; never reads repository state."""
    parser = argparse.ArgumentParser(description='安装内置的 ACM Templates snippets（Python 3.9+，无需联网）')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--dir', help='指定 snippets 目录')
    group.add_argument('--user-data-dir', help='指定编辑器用户数据目录')
    group.add_argument('--all', action='store_true', help='安装到检测到的全部编辑器目录')
    args = parser.parse_args()
    try:
        directories = select(args.dir, args.user_data_dir, install_all=args.all)
        for directory in directories:
            plan(directory, data, names, filename)
        for directory in directories:
            result = install(directory, data, names, filename, migrate=True)
            print('安装位置：' + result['installed'])
            if result.get('backup'):
                print('备份位置：' + result['backup'])
            if result.get('migrated'):
                print('已备份迁移：' + '、'.join(result['migrated']))
            print(str(result['templates']) + ' 个模板已安装' if result['changed'] else '模板内容相同，无需写入')
        print('在 C++ 文件中输入 _T_（默认模板）、_T_case（多测模板）或 _T_模块名，选择补全项插入模板。')
        return 0
    except (OSError, ValueError, EOFError) as exc:
        print('安装失败：' + str(exc), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print('\n已取消', file=sys.stderr)
        return 130
