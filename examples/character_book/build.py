"""Build the CLI (default) or both front ends. Run `python build.py --help`."""
from pathlib import Path
import argparse
import os
import platform
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent


def run(*args, **kwargs):
    subprocess.run(list(map(str, args)), check=True, **kwargs)


def main():
    ap = argparse.ArgumentParser(description='人物簿 | CLI: python build.py · GUI: python build.py --desktop --package')
    ap.add_argument('--desktop', action='store_true', help='Add the Qt 6 desktop host')
    ap.add_argument('--package', action='store_true', help='Install and verify a new portable folder')
    ap.add_argument('--prefix', type=Path, action='append', default=[], help='SDK prefix; repeat for Aria, JSON and Qt')
    ap.add_argument('--build', type=Path, help='Override the out-of-source build path')
    ap.add_argument('--dest', type=Path, help='New, non-existing directory for --package')
    ap.add_argument('--check', action='store_true', help='Report prerequisites without changing anything')
    args = ap.parse_args()
    system = platform.system()
    mode = 'desktop' if args.desktop else 'cli'
    tree = (args.build or ROOT / 'build' / mode).resolve()
    dest = (args.dest or tree / 'package').resolve()
    prefixes = [p.resolve() for p in args.prefix]
    tools = ['cmake', 'ctest']
    deploy = {'Darwin': 'macdeployqt', 'Windows': 'windeployqt'}.get(system)
    if args.desktop and args.package:
        if not deploy:
            ap.error('Desktop deployment supports macOS or Windows. Build without --package on other hosts.')
        tools.append(deploy)
        if system == 'Darwin':
            tools.append('codesign')
    if args.desktop and system == 'Darwin' and shutil.which('brew'):
        qt = subprocess.run(['brew', '--prefix', 'qt'], text=True, capture_output=True)
        if qt.returncode == 0:
            prefixes.append(Path(qt.stdout.strip()))
    paths = os.pathsep.join([str(p / 'bin') for p in prefixes] + [os.environ.get('PATH', '')])
    env = dict(os.environ, PATH=paths)
    for tool in tools:
        if not shutil.which(tool, path=paths):
            ap.error('Missing tool: ' + tool + '. Check PATH or --prefix.')
    portable = (ROOT / 'third_party/aria-desktop.tar.gz').is_file()
    print('Host:', system, platform.machine(), '| mode:', mode, '| dependencies:', 'source archives' if portable else 'installed SDKs', flush=True)
    if args.check:
        print('Tools on PATH:', ', '.join(tools), '| C++23 and SDK compatibility are checked during configuration.')
        return
    if args.package and dest.exists():
        ap.error('Refusing to overwrite an existing package. Choose a new --dest.')
    flags = ['-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=ON', '-DPython3_EXECUTABLE=' + sys.executable,
             '-DBOOK_DESKTOP=' + ('ON' if args.desktop else 'OFF')]
    if prefixes:
        flags.append('-DCMAKE_PREFIX_PATH=' + ';'.join(map(str, prefixes)))
    run('cmake', '-S', ROOT, '-B', tree, *flags, env=env)
    run('cmake', '--build', tree, '--config', 'Release', '--parallel', '3', env=env)
    run('ctest', '--test-dir', tree, '-C', 'Release', '--output-on-failure', '--no-tests=error', env=env)
    if not args.package:
        return
    run('cmake', '--install', tree, '--config', 'Release', '--prefix', dest, env=env)
    if (ROOT / 'licenses').is_dir():
        shutil.copytree(ROOT / 'licenses', dest / 'licenses')
    exe = dest / ('book.exe' if system == 'Windows' else 'book')
    run(sys.executable, ROOT / 'tests/roundtrip.py', exe, cwd=dest)
    if args.desktop:
        deploy_path = shutil.which(deploy, path=paths)
        if system == 'Darwin':
            bundle = dest / 'CharacterBook.app'
            # The app uses Widgets/Fusion. Do not pull in unrelated QML, PDF,
            # multimedia or virtual-keyboard plug-ins from a full Qt installation.
            qmake = shutil.which('qmake6', path=paths) or shutil.which('qmake', path=paths)
            if not qmake:
                ap.error('Need qmake from the matching Qt SDK to locate the Cocoa plug-in.')
            plugins = Path(subprocess.check_output([qmake, '-query', 'QT_INSTALL_PLUGINS'],
                                                   env=env, text=True).strip())
            cocoa = bundle / 'Contents/PlugIns/platforms/libqcocoa.dylib'
            cocoa.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(plugins / 'platforms' / cocoa.name, cocoa)
            run(deploy_path, bundle, '-no-plugins', '-no-codesign', '-executable=' + str(cocoa), env=env)
            conf = bundle / 'Contents/Resources/qt.conf'
            conf.parent.mkdir(parents=True, exist_ok=True)
            conf.write_text('[Paths]\nPlugins = PlugIns\n', encoding='utf-8')
            # Some SDKs skip dependencies already visible on the build machine.
            # Fail closed instead of distributing an app which only works there.
            contents = (bundle / 'Contents').resolve()
            pending = [contents / 'MacOS/CharacterBook', cocoa]
            inspected = set()
            while pending:
                binary = pending.pop().resolve()
                if binary in inspected:
                    continue
                inspected.add(binary)
                linked = subprocess.check_output(['otool', '-L', binary], text=True)
                # otool -L lists LC_ID_DYLIB as well as dependencies. A library's
                # own install name is not a file dyld must load on this machine.
                own_ids = subprocess.check_output(['otool', '-D', binary], text=True).splitlines()[1:]
                for entry in linked.splitlines()[1:]:
                    dep = entry.strip().split(' (compatibility')[0]
                    if dep in own_ids or dep.startswith(('/System/', '/usr/lib/')):
                        continue
                    # dyld resolves @loader_path relative to the referring binary,
                    # not the app executable (the Cocoa plug-in is one level deeper).
                    prefix, _, tail = dep.partition('/')
                    base = {'@executable_path': contents / 'MacOS',
                            '@loader_path': binary.parent,
                            '@rpath': contents / 'Frameworks'}.get(prefix)
                    if base is None:
                        raise RuntimeError(f'Non-portable dependency of {binary.name}: {dep}')
                    local = (base / tail).resolve()
                    if not local.is_relative_to(contents) or not local.is_file():
                        raise RuntimeError(f'Missing packaged dependency of {binary.name}: {dep}')
                    pending.append(local)
            if (dest / 'licenses').is_dir():
                shutil.copytree(dest / 'licenses', bundle / 'Contents/Resources/licenses')
            run('codesign', '--force', '--deep', '--sign', '-', bundle)
            run('codesign', '--verify', '--deep', '--strict', bundle)
            program = bundle / 'Contents/MacOS/CharacterBook'
        else:
            program = dest / 'CharacterBook.exe'
            run(deploy_path, '--release', '--no-translations', program, env=env)
        # Run outside the build directory with private data, not a user's book.
        with tempfile.TemporaryDirectory() as temp:
            clean = {k: v for k,v in os.environ.items() if not k.startswith(('QT_', 'DYLD_', 'QML'))}
            if system == 'Darwin':
                clean['PATH'] = '/usr/bin:/bin'
            run(program, '--smoke', cwd=temp, timeout=25, env=clean)
    print('Package:', dest)


if __name__ == '__main__':
    main()
