#!/usr/bin/env python3
"""Prepare verified pacman or Homebrew static archives for the release build."""
import argparse
import os
from pathlib import Path
import runpy
import shlex
import shutil
import subprocess
import tempfile


def output(*command, env=None):
    return subprocess.check_output(command, text=True, env=env).strip()


def packages(platform):
    common = {
        'libevent': ('libevent', 'libevent_pthreads') if platform == 'macos' else ('libevent',),
        'zeromq': ('libzmq',),
        'libsodium': ('libsodium',),
        'miniupnpc': ('miniupnpc',),
    }
    if platform == 'macos':
        common['openssl@3'] = ('libssl', 'libcrypto')
    return common


def windows_path(value):
    if len(value) > 2 and value[1:3] in (':/', ':\\'):
        return Path(output('cygpath', '-u', value))
    return Path(value)


def resolve_flags(flags, roots, platform, owners):
    windows = platform == 'windows-x86_64'
    native = {'c', 'm', 'dl', 'pthread', 'System'} if not windows else {'stdc++'}
    if windows:
        runtime = runpy.run_path(str(Path(__file__).with_name('package-runtime.py')))
        native.update(name.rsplit('.', 1)[0] for name in runtime['WINDOWS_SYSTEM_DLLS'])
    search = [windows_path(flag[2:]) for flag in flags if flag.startswith('-L')]
    search.extend(roots)
    resolved = []
    for flag in flags:
        if flag.startswith('-L'):
            continue
        if not windows and flag == '-lstdc++':
            # Apple clang++ supplies libc++; the libzmq Autotools .pc uses GCC's name.
            continue
        if flag.startswith('-l') and flag[2:] not in native:
            name = f'lib{flag[2:]}.a'
            archive = next((directory / name for directory in search if (directory / name).is_file()), None)
            if archive is None:
                raise SystemExit(f'No compatible static archive for {flag}; searched {search}')
            owners.add(archive)
            flag = str(archive)
        elif flag.endswith(('.a', '.so', '.dylib', '.dll')) or '.so.' in flag:
            raise SystemExit(f'Unexpected absolute library in package metadata: {flag}')
        resolved.append(flag)
    return resolved


def validate_archive(archive, platform):
    with archive.open('rb') as stream:
        if stream.read(8) != b'!<arch>\n' or archive.name.endswith('.dll.a'):
            raise SystemExit(f'Expected a static archive: {archive}')
    if platform == 'macos':
        subprocess.run(['lipo', archive, '-verify_arch', 'arm64'], check=True)
    else:
        formats = {line.split()[-1] for line in output('objdump', '-f', archive).splitlines()
                   if 'file format ' in line}
        if formats != {'pe-x86-64'}:
            raise SystemExit(f'Expected UCRT64 x86_64 object files in {archive}: {formats}')
        if archive.name == 'libzmq.a':
            for line in output('nm', '-u', archive).splitlines():
                if '__imp_' in line and any(token in line for token in ('sodium_', 'crypto_', 'randombytes_')):
                    raise SystemExit(f'{archive} imports libsodium as a DLL: {line.strip()}')


def staging_archives(paths):
    archives = {}
    for path in sorted(paths):
        source = path.resolve(strict=True)
        installed = archives.setdefault(path.name, source)
        if installed != source and not installed.samefile(source):
            raise SystemExit(f'Conflicting static archives for {path.name}: {installed} and {source}')
    return archives


def notices(prefix, platform, package, root):
    if platform == 'macos':
        files = [path for path in root.iterdir() if path.is_file() and path.name.startswith(('LICENSE', 'COPYING', 'NOTICE'))]
    else:
        files = [Path(path) for path in output('pacman', '-Qql', f'mingw-w64-ucrt-x86_64-{package}').splitlines()
                 if path.startswith('/ucrt64/share/licenses/') and Path(path).is_file()]
    # MSYS2's ZeroMQ package omits the license file; the recipe records it from source.
    if not files and (platform, package) != ('windows-x86_64', 'zeromq'):
        raise SystemExit(f'Missing license notices in {package}')
    destination = prefix / 'licenses' / package
    destination.mkdir(parents=True, exist_ok=True)
    for path in files:
        shutil.copy2(path, destination / path.name)


def link_probe(platform, roots, metadata):
    windows = platform == 'windows-x86_64'
    modules = ['libevent', 'libzmq', 'miniupnpc']
    if not windows:
        modules += ['libevent_pthreads', 'libssl']
    flags = [flag for module in modules for flag in metadata[module][1]]
    includes = [f'-I{root}/include' for root in sorted(set(roots.values()))]
    options = ['-static', '-DZMQ_STATIC', '-DMINIUPNP_STATICLIB'] if windows else ['-DJOTCOIN_PROBE_OPENSSL']
    source = '''
#include <event2/event.h>
#include <event2/thread.h>
#include <miniupnpc/upnpdev.h>
#include <zmq.h>
#ifdef JOTCOIN_PROBE_OPENSSL
#include <openssl/ssl.h>
#endif
int main() {
    freeUPNPDevlist(nullptr);
#ifdef JOTCOIN_PROBE_OPENSSL
    if (evthread_use_pthreads() != 0 || SSL_CTX_new(TLS_method()) == nullptr)
        return 1;
#else
    if (evthread_use_windows_threads() != 0)
        return 1;
#endif
    return event_base_new() == nullptr || zmq_ctx_new() == nullptr;
}
'''
    with tempfile.TemporaryDirectory(prefix='jotcoin-static-probe-') as directory:
        probe = Path(directory) / 'probe.cpp'
        probe.write_text(source)
        subprocess.run([os.environ['CXX'], *options, *includes, str(probe), *flags,
                        '-o', str(probe.with_suffix('.exe'))], check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('platform', choices=('macos', 'windows-x86_64'))
    parser.add_argument('--prefix', type=Path)
    parser.add_argument('--link-check', action='store_true')
    args = parser.parse_args()
    windows = args.platform == 'windows-x86_64'
    roots = {name: Path('/ucrt64') if windows else Path(output('brew', '--prefix', name))
             for name in packages(args.platform)}
    libdirs = {root / 'lib' for root in roots.values()}
    pcdirs = [str(path / 'pkgconfig') for path in sorted(libdirs)]
    env = dict(os.environ, PKG_CONFIG_PATH='', PKG_CONFIG_LIBDIR=';'.join(
        output('cygpath', '-m', path) for path in pcdirs) if windows else ':'.join(pcdirs))
    archive_paths = set()
    metadata = {}
    for package, modules in packages(args.platform).items():
        for module in modules:
            archive = roots[package] / 'lib' / (f'{module}.a' if module.startswith('lib') else f'lib{module}.a')
            if not archive.is_file():
                raise SystemExit(f'Missing static archive in {package}: {archive}')
            flags = shlex.split(output('pkg-config', '--static', '--libs', module, env=env))
            # MSYS2's libzmq.pc omits Winsock. Its import library must follow libzmq.a.
            if windows and module == 'libzmq' and '-lws2_32' not in flags:
                flags.append('-lws2_32')
            flags = resolve_flags(flags, sorted(libdirs), args.platform, archive_paths)
            version = output('pkg-config', '--modversion', module, env=env)
            if windows and module == 'libzmq' and version != '4.3.5':
                raise SystemExit(f'Update the ZeroMQ source and license pin for MSYS2 version {version}')
            metadata[module] = (version, flags)
            archive_paths.add(archive)
            print(f'{package}: {archive.name} {version}')
    archives = staging_archives(archive_paths)
    for archive in sorted(set(archives.values())):
        validate_archive(archive, args.platform)
    if args.link_check:
        link_probe(args.platform, roots, metadata)
    if not args.prefix:
        return
    prefix = args.prefix
    for name, archive in archives.items():
        shutil.copy2(archive, prefix / 'lib' / name)
    for package, root in roots.items():
        notices(prefix, args.platform, package, root)
    headers = {'libevent': ('event2',), 'zeromq': ('zmq.h', 'zmq_utils.h'),
               'miniupnpc': ('miniupnpc',), 'openssl@3': ('openssl',)}
    for package, root in roots.items():
        for name in headers.get(package, ()):
            src, dst = root / 'include' / name, prefix / 'include' / name
            if src.is_dir():
                shutil.copytree(src, dst)
            else:
                shutil.copy2(src, dst)
    for module, (version, flags) in metadata.items():
        libs = ' '.join(str(prefix / 'lib' / Path(flag).name) if flag.startswith('/') else flag for flag in flags)
        (prefix / 'lib/pkgconfig' / f'{module}.pc').write_text(
            f'Name: {module}\nDescription: Static release dependencies\nVersion: {version}\n'
            f'Libs: {libs}\nCflags: -I{prefix}/include\n')


if __name__ == '__main__':
    main()
