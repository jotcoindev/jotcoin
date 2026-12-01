#!/usr/bin/env python3
"""Stage runtime libraries by reading dependency metadata. Never start Jotcoin."""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path


# Windows inbox DLLs used by the UCRT64 toolchain and Qt desktop builds.
# Keep redistributable runtimes subject to the normal dependency lookup.
WINDOWS_SYSTEM_DLLS = frozenset('''
    advapi32.dll bcrypt.dll bcryptprimitives.dll cfgmgr32.dll comctl32.dll
    comdlg32.dll crypt32.dll d2d1.dll d3d9.dll d3d11.dll d3dcompiler_47.dll
    dbghelp.dll dhcpcsvc.dll dnsapi.dll dcomp.dll dwmapi.dll dwrite.dll dxgi.dll
    gdi32.dll hid.dll imm32.dll iphlpapi.dll kernel32.dll kernelbase.dll
    mpr.dll msimg32.dll msvcrt.dll mswsock.dll ncrypt.dll netapi32.dll normaliz.dll
    ntdll.dll ole32.dll oleacc.dll oleaut32.dll opengl32.dll powrprof.dll
    propsys.dll psapi.dll rpcrt4.dll secur32.dll setupapi.dll shcore.dll
    shell32.dll shlwapi.dll ucrtbase.dll user32.dll userenv.dll usp10.dll
    uxtheme.dll version.dll windowscodecs.dll winhttp.dll wininet.dll winmm.dll
    winspool.drv wintrust.dll wldap32.dll ws2_32.dll wtsapi32.dll
'''.split())
WINDOWS_API_SET = re.compile(r'(?:api|ext)-ms-win-[a-z0-9-]+-l[0-9]+-[0-9]+-[0-9]+\.dll')


def output(*command):
    return subprocess.check_output(command, text=True, stderr=subprocess.STDOUT)


def copy_file(source, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)
    destination.chmod(destination.stat().st_mode | 0o200)


def qt5_plugin_root(windows_bin=None):
    names = ('qmake-qt5.exe', 'qmake.exe') if windows_bin else ('qmake-qt5', 'qmake')
    for name in names:
        qmake = shutil.which(name, path=str(windows_bin) if windows_bin else None)
        if qmake and output(qmake, '-query', 'QT_VERSION').strip().startswith('5.'):
            plugins = output(qmake, '-query', 'QT_INSTALL_PLUGINS').strip()
            if not plugins:
                raise SystemExit(f'{qmake} returned an empty Qt plugin path')
            if windows_bin:
                plugins = output('cygpath', '-u', plugins).strip()
            return Path(plugins)
    location = windows_bin or 'PATH'
    raise SystemExit(f'Qt 5 qmake not found in {location} (tried {", ".join(names)})')


def linux(stage, variant):
    executables = list(stage.glob('jotcoin*'))
    executables = [p for p in executables if p.suffix == '']
    inputs = list(executables)
    if variant == 'qt':
        plugins = qt5_plugin_root()
        for path in ('platforms/libqxcb.so', 'xcbglintegrations/libqxcb-glx-integration.so'):
            src = plugins / path
            if src.is_file():
                dst = stage / 'plugins' / path
                copy_file(src, dst)
                inputs.append(dst)
        if not (stage / 'plugins/platforms/libqxcb.so').is_file():
            raise SystemExit('Required Qt XCB platform plugin missing')
        (stage / 'qt.conf').write_text('[Paths]\nPlugins=plugins\n')

    system = re.compile(r'^(?:ld-linux[^ ]*|lib(?:c|m|dl|pthread|rt|util|resolv|anl|nss_[a-z]+)\.so\.[0-9]+)$')
    for path in inputs:
        dependencies = output('ldd', str(path))
        if 'not found' in dependencies:
            raise SystemExit(f'Unresolved Linux dependency for {path}:\n{dependencies}')
        for name, location in re.findall(r'^\s*(\S+)\s*=>\s*(/\S+)', dependencies, re.M):
            if not system.fullmatch(name):
                if variant == 'core' and name.startswith('libQt'):
                    raise SystemExit(f'Headless executable links Qt: {path}')
                dest = stage / 'lib' / name
                if not dest.exists():
                    copy_file(Path(location), dest)
                    alternate = location.removeprefix('/usr') if location.startswith('/usr/') else '/usr' + location
                    lookup = subprocess.run(['dpkg-query', '-S', location, alternate], capture_output=True, text=True)
                    if not lookup.stdout:
                        raise SystemExit(f'Cannot identify Ubuntu package for {location}')
                    metadata = lookup.stdout.splitlines()[0]
                    package = metadata.rsplit(': ', 1)[0].split(',')[0]
                    notice = Path('/usr/share/doc', package.split(':')[0], 'copyright')
                    if notice.is_file():
                        copy_file(notice, stage / 'licenses' / f'{package.replace(":", "-")}.txt')

    for path in list((stage / 'lib').glob('*')) + inputs:
        relative = os.path.relpath(stage / 'lib', path.parent)
        runpath = '$ORIGIN' if relative == '.' else '$ORIGIN/' + relative
        subprocess.check_call(['patchelf', '--set-rpath', runpath, str(path)])

    for path in inputs:
        if 'not found' in output('ldd', str(path)):
            raise SystemExit(f'Relocated Linux runtime has missing dependencies: {path}')


def windows(stage, variant):
    bin_dir = Path('/ucrt64/bin')
    pending = list(stage.glob('*.exe'))
    if variant == 'qt':
        if not (stage / 'jotcoin-qt.exe').is_file():
            raise SystemExit('Expected jotcoin-qt.exe in the Windows Qt package')
        source = qt5_plugin_root(bin_dir) / 'platforms/qwindows.dll'
        if not source.is_file():
            raise SystemExit(f'Required Qt Windows platform plugin missing: {source}')
        plugin = stage / 'plugins/platforms/qwindows.dll'
        copy_file(source, plugin)
        pending.append(plugin)
        (stage / 'qt.conf').write_text('[Paths]\nPlugins=plugins\n')

    available = {path.name.lower(): path for path in bin_dir.iterdir()
                 if path.suffix.lower() == '.dll' and path.is_file()}
    seen = set()
    while pending:
        path = pending.pop()
        imports = re.findall(r'DLL Name:\s*(\S+)', output('objdump', '-p', str(path)))
        for name in imports:
            key = name.lower()
            if key in seen:
                continue
            seen.add(key)
            if key in WINDOWS_SYSTEM_DLLS or WINDOWS_API_SET.fullmatch(key):
                continue
            source = available.get(key)
            if source is None:
                raise SystemExit(f'Unresolved Windows import {name} in {path}')
            if variant == 'core' and key.startswith('qt5'):
                raise SystemExit(f'Headless executable imports Qt: {path}')
            dest = stage / source.name
            copy_file(source, dest)
            pending.append(dest)
            record = output('pacman', '-Qoq', str(source)).strip()
            licenses = Path('/ucrt64/share/licenses', record.removeprefix('mingw-w64-ucrt-x86_64-'))
            if not licenses.is_dir():
                licenses = Path('/ucrt64/share/licenses', record)
            if licenses.is_dir():
                shutil.copytree(licenses, stage / 'licenses' / record, dirs_exist_ok=True)


def macos(stage, variant):
    if variant == 'qt':
        app = stage / 'Jotcoin-Qt.app'
        library = app / 'Contents/Frameworks'
        if not (app / 'Contents/PlugIns/platforms/libqcocoa.dylib').is_file():
            raise SystemExit('Required Qt Cocoa platform plugin missing')
        candidates = [path for path in app.rglob('*') if path.is_file() and not path.is_symlink()]
    else:
        library = stage / 'lib'
        candidates = [path for path in stage.glob('jotcoin*') if path.is_file()]
    pending = [path for path in candidates if 'Mach-O' in output('file', '-b', str(path))]
    copied = {}
    while pending:
        path = pending.pop()
        dependencies = output('otool', '-L', str(path)).splitlines()[1:]
        for entry in dependencies:
            name = entry.strip().split(' (compatibility version ', 1)[0]
            if not name or name.startswith(('/usr/lib/', '/System/Library/', '@')):
                continue
            source = Path(name)
            if not source.is_file():
                raise SystemExit(f'Unresolved macOS dependency {name} in {path}')
            if variant == 'core' and ('/qt' in name.lower() or 'QtCore' in name):
                raise SystemExit(f'Headless executable links Qt: {path}')
            dest = library / source.name
            if source.resolve() == path.resolve():
                continue
            if dest.name in copied and copied[dest.name] != source.resolve():
                raise SystemExit(f'Conflicting macOS libraries named {dest.name}')
            if not dest.exists():
                copy_file(source, dest)
                copied[dest.name] = source.resolve()
                if dest.suffix == '.dylib':
                    subprocess.check_call(['install_name_tool', '-id', '@rpath/' + dest.name, str(dest)])
                pending.append(dest)
            relative = os.path.relpath(dest, path.parent)
            subprocess.check_call(['install_name_tool', '-change', name, '@loader_path/' + relative, str(path)])
    if variant == 'core':
        for path in list(library.glob('*')) + candidates:
            subprocess.check_call(['codesign', '--force', '--sign', '-', str(path)])


if __name__ == '__main__':
    platform, variant, path = sys.argv[1:]
    {'linux-x86_64': linux, 'windows-x86_64': windows, 'macos': macos}[platform](Path(path), variant)
