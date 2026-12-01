#!/usr/bin/env python3
"""Read qmake's static library order and resolve Linux desktop archives."""
import re
import shlex
import subprocess
import sys
from pathlib import Path


def output(*command):
    return subprocess.check_output(command, text=True).strip()


def link_flags(makefile, platform):
    contents = makefile.read_text(encoding='utf-8').replace('\\\n', ' ')
    match = re.search(r'^LIBS\s*[:+]?=\s*(.*)$', contents, re.M)
    if not match:
        raise SystemExit(f'qmake emitted no LIBS assignment in {makefile}')
    value = match[1].replace('\\', '/') if platform == 'windows-x86_64' else match[1]
    return [flag for flag in shlex.split(value) if flag != '$(SUBLIBS)']


def resolve_linux(flags, prefix):
    system_dir = Path('/usr/lib') / output('gcc', '-print-multiarch')
    search = [Path(flag[2:]) for flag in flags if flag.startswith('-L')]
    search += [prefix / 'lib', system_dir, Path('/usr/lib')]
    native = {'c', 'dl', 'm', 'pthread', 'rt', 'util', 'resolv'}
    resolved = []
    for flag in flags:
        if flag.startswith('-l') and flag[2:] not in native:
            name = flag[3:] if flag.startswith('-l:') else f'lib{flag[2:]}.a'
            archive = next((directory / name for directory in search
                            if name.endswith('.a') and (directory / name).is_file()), None)
            if archive is None and flag in ('-lstdc++', '-latomic', '-lgcc'):
                compiler_archive = Path(output('g++', f'-print-file-name={name}'))
                if compiler_archive.is_file():
                    archive = compiler_archive
            if archive is None:
                raise SystemExit(f'No static archive for Qt dependency {flag}; searched {search}')
            flag = str(archive)
        if re.search(r'\.so(?:\.|$)', flag):
            raise SystemExit(f'qmake selected a shared Linux Qt dependency: {flag}')
        resolved.append(flag)
    linux_archive_notices((Path(flag) for flag in resolved if flag.startswith('/usr/lib/') and flag.endswith('.a')), prefix)
    return ['-Wl,--start-group', *resolved, '-Wl,--end-group']


def linux_archive_notices(archives, prefix):
    for archive in archives:
        package = output('dpkg-query', '-S', str(archive)).split(': ', 1)[0]
        copyright_file = Path('/usr/share/doc', package.split(':')[0], 'copyright')
        if not copyright_file.is_file():
            raise SystemExit(f'Missing copyright notice for {archive} ({package})')
        (prefix / 'licenses' / f'{package.replace(":", "-")}.txt').write_bytes(copyright_file.read_bytes())


def windows_path(flag):
    match = re.fullmatch(r'(-[LI])?([A-Za-z]:/.*)', flag)
    if match:
        return (match[1] or '') + output('cygpath', '-u', match[2])
    return flag


def main():
    platform, prefix, makefile = sys.argv[1:]
    prefix = Path(prefix)
    flags = link_flags(Path(makefile), platform)
    if platform == 'linux-x86_64':
        flags = resolve_linux(flags, prefix)
    elif platform == 'windows-x86_64':
        flags = [windows_path(flag) for flag in flags]
    for flag in flags:
        if '$' in flag or any(char.isspace() for char in flag):
            raise SystemExit(f'Unsupported qmake linker argument: {flag!r}')
        if re.search(r'(?:\.dll(?:\.a)?|\.dylib)$', flag, re.I):
            raise SystemExit(f'qmake selected a shared Qt dependency: {flag}')
    print(' '.join(flags))


if __name__ == '__main__':
    main()
