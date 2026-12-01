#!/usr/bin/env python3
"""Check the exact release archive on the runner that built it."""
import argparse
import base64
import http.client
import json
import os
from pathlib import Path
import re
import runpy
import socket
import subprocess
import tempfile
import time


SCRIPTS = Path(__file__).resolve().parent
CORE = ('jotcoind', 'jotcoin-cli', 'jotcoin-tx', 'jotcoin-wallet')
NETWORK_ARGS = {'main': ('', ()), 'test': ('testnet', ('-testnet',)),
                'regtest': ('regtest', ('-regtest',))}
QT_PLATFORMS = {'linux-x86_64': 'xcb', 'windows-x86_64': 'windows', 'macos-arm64': 'cocoa'}
LINUX_SYSTEM = re.compile(
    r'(?:ld-linux-x86-64\.so\.2|lib(?:c|m|dl|pthread|rt|util|resolv|anl)\.so\.[0-9]+)'
)


def programs(root, platform):
    extension = '.exe' if platform == 'windows-x86_64' else ''
    core = [root / (name + extension) for name in CORE]
    gui = (root / 'Jotcoin-Qt.app/Contents/MacOS/Jotcoin-Qt' if platform == 'macos-arm64'
           else root / ('jotcoin-qt' + extension))
    return [*core, gui]


def command_output(*args):
    return subprocess.check_output(args, stderr=subprocess.STDOUT, text=True)


def verify_standalone(root, platform, executables):
    # Reject bundled runtime payloads as well as third-party imports from the host.
    for path in root.rglob('*'):
        if path.is_dir() and path.name.lower() in {'lib', 'plugins', 'frameworks'}:
            raise RuntimeError(f'Bundled runtime directory: {path.relative_to(root)}')
        if re.search(r'\.(?:dll|dylib|so)(?:\..*)?$', path.name, re.I):
            raise RuntimeError(f'Bundled runtime library: {path.relative_to(root)}')

    if platform == 'windows-x86_64':
        runtime = runpy.run_path(str(SCRIPTS / 'package-runtime.py'))
        for executable in executables:
            if 'file format pei-x86-64' not in command_output('objdump', '-f', executable):
                raise RuntimeError(f'Expected a Windows x86_64 executable: {executable}')
            imports = re.findall(r'DLL Name:\s*(\S+)', command_output('objdump', '-p', executable))
            if not imports:
                raise RuntimeError(f'No PE import metadata found: {executable}')
            print(f'{executable.name} (Windows x86_64): {", ".join(imports)}')
            unexpected = [
                name for name in imports if name.lower() not in runtime['WINDOWS_SYSTEM_DLLS']
                and not runtime['WINDOWS_API_SET'].fullmatch(name.lower())
            ]
            if unexpected:
                raise RuntimeError(f'{executable.name} has non-system DLL imports: {unexpected}')
    elif platform == 'linux-x86_64':
        for executable in executables:
            header = command_output('readelf', '-h', executable)
            if 'Advanced Micro Devices X86-64' not in header:
                raise RuntimeError(f'Expected a Linux x86_64 executable: {executable}')
            imports = re.findall(r'\(NEEDED\).*?\[([^\]]+)\]', command_output('readelf', '-d', executable))
            print(f'{executable.name} (Linux x86_64): {", ".join(imports)}')
            unexpected = [name for name in imports if not LINUX_SYSTEM.fullmatch(name)]
            if unexpected:
                raise RuntimeError(f'{executable.name} has non-system ELF imports: {unexpected}')
    else:
        for executable in executables:
            if command_output('lipo', '-archs', executable).split() != ['arm64']:
                raise RuntimeError(f'Expected a native ARM64 Mach-O executable: {executable}')
            imports = command_output('otool', '-L', executable).splitlines()[1:]
            for entry in imports:
                name = entry.strip().split(' (compatibility version ', 1)[0]
                print(f'{executable.name} (macOS ARM64): {name}')
                if not name.startswith(('/System/Library/', '/usr/lib/')):
                    raise RuntimeError(f'{executable.name} has a non-system Mach-O import: {name}')
    print('Standalone dependency check passed')


def rpc(port, credentials, method):
    connection = http.client.HTTPConnection('127.0.0.1', port, timeout=2)
    try:
        body = json.dumps({'jsonrpc': '1.0', 'id': 'release-smoke', 'method': method, 'params': []})
        connection.request('POST', '/', body, {'Authorization': f'Basic {credentials}'})
        response = json.loads(connection.getresponse().read())
        if response['error']:
            raise RuntimeError(str(response['error']))
        return response['result']
    finally:
        connection.close()


def read_log(path):
    return path.read_text(encoding='utf-8', errors='replace') if path.is_file() else ''


def smoke(datadir, executable, platform, variant, vector, version, reindex=False):
    network = vector['network']
    network_dir, network_args = NETWORK_ARGS[network]
    debug_log = datadir / network_dir / 'jotcoin.log'
    start = len(read_log(debug_log))
    console_log = datadir / 'smoke-console.log'
    with socket.socket() as reservation:
        reservation.bind(('127.0.0.1', 0))
        port = reservation.getsockname()[1]
    credentials = base64.b64encode(b'release-smoke:local-smoke-only').decode()
    data_path = command_output('cygpath', '-m', datadir).strip() if platform == 'windows-x86_64' else datadir
    args = [
        str(executable), f'-datadir={data_path}', *network_args, '-server=1',
        '-connect=0', '-listen=0', '-dnsseed=0', '-discover=0', '-listenonion=0', '-upnp=0',
        '-rpcuser=release-smoke', '-rpcpassword=local-smoke-only', f'-rpcport={port}',
        '-rpcbind=127.0.0.1', '-shrinkdebugfile=0',
    ]
    env = os.environ.copy()
    gui_marker = f'Release GUI smoke: Jotcoin Core v{version}; platform={QT_PLATFORMS[platform]}; startup scrollbars hidden'
    if variant == 'qt':
        env.pop('QT_PLUGIN_PATH', None)
        env.pop('QT_QPA_PLATFORM_PLUGIN_PATH', None)
        env['JOTCOIN_RELEASE_GUI_SMOKE'] = '1'
        env['QT_QPA_PLATFORM'] = QT_PLATFORMS[platform]
        args += ['-splash=1', '-lang=en']
    if reindex:
        args.append('-reindex')

    print(f'{executable.name}: {network} {"reindex" if reindex else "fresh startup"}', flush=True)
    with console_log.open('w') as console:
        process = subprocess.Popen(args, stdout=console, stderr=subprocess.STDOUT, env=env)
        try:
            deadline = time.monotonic() + 120
            last_wait = 'RPC server did not respond'
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise RuntimeError(f'Node exited during startup with status {process.returncode}')
                try:
                    info = rpc(port, credentials, 'getblockchaininfo')
                except (OSError, ValueError, RuntimeError) as error:
                    last_wait = str(error)
                else:
                    if (info['chain'], info['blocks'], info['bestblockhash']) != (network, 0, vector['block_id']):
                        raise RuntimeError(f'Unexpected active genesis: {info}')
                    if variant == 'core' or gui_marker in read_log(debug_log)[start:]:
                        break
                    last_wait = 'GUI startup checks did not report success'
                time.sleep(0.25)
            else:
                raise RuntimeError(f'Startup timed out: {last_wait}')

            major, minor, revision = (int(part) for part in version.split('.'))
            expected_version = major * 1000000 + minor * 10000 + revision * 100
            if rpc(port, credentials, 'getnetworkinfo')['version'] != expected_version:
                raise RuntimeError(f'RPC did not report client version {version}')
            rpc(port, credentials, 'getwalletinfo')
            rpc(port, credentials, 'stop')
            if process.wait(timeout=45) != 0:
                raise RuntimeError(f'Node shutdown exited with status {process.returncode}')
            log = read_log(debug_log)[start:]
            if f'Jotcoin version v{version}' not in log:
                raise RuntimeError(f'Startup did not report version {version}')
            if 'Shutdown: done' not in log:
                raise RuntimeError('Clean shutdown was not logged')
            if re.search(r'assertion.*fail|assertion failed|fatal error', log + read_log(console_log), re.I):
                raise RuntimeError('Assertion or fatal error logged')
        except Exception:
            print(read_log(debug_log)[start:][-16000:])
            print(read_log(console_log)[-16000:])
            raise
        finally:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=15)


def verify_startup(root, platform, executables, version):
    for tool in executables[:4]:
        result = subprocess.run([tool, '-version'], check=True, timeout=15,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if not re.search(rf'\bv{re.escape(version)}(?![.0-9])', result.stdout):
            raise RuntimeError(f'{tool.name} did not report version {version}: {result.stdout}')
    vectors = json.loads((SCRIPTS.parent.parent / 'doc/jotcoin-genesis.json').read_text(encoding='utf-8'))
    for executable, variant in ((executables[0], 'core'), (executables[-1], 'qt')):
        for vector in vectors:
            datadir = root / variant / vector['network']
            datadir.mkdir(parents=True)
            smoke(datadir, executable, platform, variant, vector, version)
            smoke(datadir, executable, platform, variant, vector, version, reindex=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('check', choices=('startup', 'standalone'))
    parser.add_argument('platform', choices=QT_PLATFORMS)
    parser.add_argument('--version', default='1.0.0')
    args = parser.parse_args()
    zipped = args.platform == 'windows-x86_64'
    extension = 'zip' if zipped else 'tar.gz'
    archive = Path(f'dist/jotcoin-{args.version}-{args.platform}.{extension}').resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix='jotcoin-release-') as directory:
        root = Path(directory)
        if zipped:
            subprocess.run(['unzip', '-q', archive, '-d', root], check=True)
        else:
            subprocess.run(['tar', '-xf', archive, '-C', root], check=True)
        executables = programs(root, args.platform)
        for executable in executables:
            if not executable.is_file():
                raise RuntimeError(f'Missing release executable: {executable.relative_to(root)}')
        if args.check == 'startup':
            verify_startup(root, args.platform, executables, args.version)
        else:
            verify_standalone(root, args.platform, executables)


if __name__ == '__main__':
    main()
