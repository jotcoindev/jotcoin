#!/usr/bin/env python3
"""Preflight Ubuntu release inputs and expose only their static link metadata."""
import argparse
from pathlib import Path
import runpy
import shlex
import subprocess
import sys
import tempfile


BOOST = ('atomic', 'chrono', 'filesystem', 'program_options', 'system', 'thread')
CORE_MODULES = ('libssl', 'libcrypto', 'libevent', 'libevent_pthreads')
DESKTOP = ('dbus-1', 'fontconfig', 'freetype2', 'libpng', 'zlib', 'xcb', 'xcb-icccm',
           'xcb-image', 'xcb-keysyms', 'xcb-randr', 'xcb-render', 'xcb-renderutil',
           'xcb-shape', 'xcb-shm', 'xcb-sync', 'xcb-xfixes', 'xcb-xinerama', 'xcb-xkb')
OPTIONAL = {'libzmq': 'zeromq', 'libqrencode': 'qrencode', 'xkbcommon-x11': 'xkbcommon'}


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def pkg(*args):
    return output('pkg-config', '--static', *args)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('variant', choices=('core', 'qt'))
    parser.add_argument('--prefix', type=Path)
    parser.add_argument('--link-check', action='store_true')
    args = parser.parse_args()
    system = Path('/usr/lib') / output('gcc', '-print-multiarch')
    linker = runpy.run_path(str(Path(__file__).with_name('static-qt-link.py')))
    boost = [f'libboost_{name}.a' for name in BOOST]
    if args.variant == 'core':
        boost.append('libboost_unit_test_framework.a')
    archives = [system / name for name in (*boost, 'libdb_cxx-5.3.a', 'libminiupnpc.a')]
    for archive in archives:
        if not archive.is_file():
            raise SystemExit(f'Missing required Ubuntu static archive: {archive}')
    headers = Path('/usr/include')
    if '#define BOOST_VERSION 108300' not in (headers / 'boost/version.hpp').read_text():
        raise SystemExit('Expected Ubuntu Boost 1.83 development headers')
    if args.variant == 'core' and not Path('/usr/bin/hexdump').is_file():
        raise SystemExit('Missing hexdump from bsdextrautils for the Core regression suite')

    with tempfile.TemporaryDirectory() as directory:
        prefix = args.prefix or Path(directory)
        (prefix / 'licenses').mkdir(exist_ok=True)
        (prefix / 'lib/pkgconfig').mkdir(parents=True, exist_ok=True)
        modules = list(CORE_MODULES)
        if args.variant == 'qt':
            modules.extend(DESKTOP)
        for module in modules:
            try:
                flags = shlex.split(pkg('--libs', module))
                resolved = linker['resolve_linux'](flags, prefix)
                print(f'{module}: {pkg("--modversion", module)} static archive closure verified', file=sys.stderr)
                if module in CORE_MODULES:
                    write_pc(prefix, module, resolved)
                    archives.append(system / f'{module}.a')
            except (SystemExit, subprocess.CalledProcessError) as error:
                raise SystemExit(f'Ubuntu static preflight failed for {module}: {error}') from error

        fallbacks = []
        for module, fallback in OPTIONAL.items():
            if args.variant == 'core' and module != 'libzmq':
                continue
            try:
                resolved = linker['resolve_linux'](shlex.split(pkg('--libs', module)), prefix)
            except (SystemExit, subprocess.CalledProcessError) as error:
                print(f'{module}: building {fallback} from source ({error})', file=sys.stderr)
                fallbacks.append(fallback)
            else:
                print(f'{module}: Ubuntu static archives selected', file=sys.stderr)
                write_pc(prefix, module, resolved)
                if module.startswith('lib'):
                    archives.append(system / f'{module}.a')

        if args.variant == 'qt':
            # qtbase5-dev ships shared Qt 5; use an installed lrelease as a host tool only.
            if not Path('/usr/lib/qt5/bin/lrelease').is_file():
                raise SystemExit('Missing Ubuntu Qt 5 host tool /usr/lib/qt5/bin/lrelease')
            if args.link_check:
                probe_desktop(prefix, linker)

        linker['linux_archive_notices'](archives, prefix)
        if args.prefix:
            (prefix / 'include/boost').symlink_to(headers / 'boost', target_is_directory=True)
            for archive in archives:
                (prefix / 'lib' / archive.name).symlink_to(archive)
        print(' '.join(fallbacks))


def write_pc(prefix, module, flags):
    contents = (f'Name: {module}\nDescription: Ubuntu static release selection\n'
                f'Version: {pkg("--modversion", module)}\n'
                f'Libs: {" ".join(flags[1:-1])}\nCflags: {pkg("--cflags", module)}\n')
    (prefix / 'lib/pkgconfig' / f'{module}.pc').write_text(contents)


def probe_desktop(prefix, linker):
    modules = ('libssl', 'fontconfig', 'freetype2', 'dbus-1', 'xcb')
    source = r'''
#include <openssl/ssl.h>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <dbus/dbus.h>
#include <xcb/xcb.h>
int main(void) {
    FT_Library library;
    return SSL_CTX_new(TLS_method()) == 0 || !FcInit()
        || FT_Init_FreeType(&library)
        || dbus_bus_get_private(DBUS_BUS_SESSION, 0) == 0
        || xcb_connect(0, 0) == 0;
}
'''
    flags = linker['resolve_linux'](shlex.split(pkg('--libs', *modules)), prefix)
    with tempfile.TemporaryDirectory() as directory:
        probe = Path(directory) / 'probe.c'
        probe.write_text(source)
        # Link only. A display server or D-Bus session is unnecessary for this probe.
        subprocess.run(['gcc', *shlex.split(pkg('--cflags', *modules)), str(probe),
                        *flags, '-o', str(probe.with_suffix(''))], check=True)


if __name__ == '__main__':
    main()
