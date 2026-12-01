#!/usr/bin/env python3
"""Check exactly three fixed genesis headers against the release constants."""
import hashlib
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TIMESTAMP = 1795856400
MESSAGE = b'Bitcoin was born as digital gold. Litecoin followed as silver. Jotcoin brings bronze into the quantum age.'
REWARD = 99_000_000
NETWORK_BITS = {'main': 0x1e0ffff0, 'test': 0x1e0ffff0, 'regtest': 0x207fffff}


def sha256d(data):
    return hashlib.sha256(hashlib.sha256(data).digest()).digest()


def verify():
    vectors = json.loads((ROOT / 'doc/jotcoin-genesis.json').read_text())
    source = (ROOT / 'src/jotcoin_genesis_vectors.h').read_text()
    params = (ROOT / 'src/chainparams.cpp').read_text()
    assert ('GENESIS_MESSAGE[] = "' + MESSAGE.decode() + '";') in params
    assert [vector['network'] for vector in vectors] == list(NETWORK_BITS)
    assert len({vector['block_id'] for vector in vectors}) == len(NETWORK_BITS)

    script = bytes.fromhex('04ffff001d01044c') + bytes([len(MESSAGE)]) + MESSAGE
    script += b'\x04' + struct.pack('<I', TIMESTAMP)
    transaction = struct.pack('<IB32sIB', 1, 1, bytes(32), 0xffffffff, len(script)) + script
    transaction += struct.pack('<IBqBBI', 0xffffffff, 1, REWARD, 1, 0x6a, 0)
    merkle = sha256d(transaction)
    for vector in vectors:
        network = vector['network']
        bits = NETWORK_BITS[network]
        nonce = vector['nonce']
        header = struct.pack('<I32s32sIII', 1, bytes(32), merkle, TIMESTAMP, bits, nonce)
        proof = hashlib.scrypt(header, salt=header, n=1024, r=1, p=1, dklen=32)
        target = (bits & 0x007fffff) << (8 * ((bits >> 24) - 3))
        expected = {
            'network': network,
            'utc': '2026-11-28T09:00:00+00:00',
            'timestamp': TIMESTAMP,
            'version': 1,
            'bits': f'0x{bits:08x}',
            'nonce': nonce,
            'coinbase': transaction.hex(),
            'txid': merkle[::-1].hex(),
            'merkle': merkle[::-1].hex(),
            'header': header.hex(),
            'block_id': sha256d(header)[::-1].hex(),
            'scrypt': proof[::-1].hex(),
            'target': f'{target:064x}',
            'message': MESSAGE.decode(),
            'subsidy_jotoshi': REWARD,
        }
        assert vector == expected, f'{network}: documentation differs from derived values'
        assert int.from_bytes(proof, 'little') <= target, f'{network}: Scrypt proof above target'
        match = re.search(rf'constexpr GenesisVector {network.upper()}_GENESIS\{{([^}}]+)\}};', source)
        assert match and re.findall(r'0x[0-9a-f]+|"[0-9a-f]+"|\d+', match[1]) == [
            str(TIMESTAMP), str(nonce), expected['bits'],
            *(f'"{expected[key]}"' for key in ('block_id', 'merkle', 'scrypt', 'coinbase', 'header')),
        ], f'{network}: documentation differs from C++ constants'
        print(f"{network}: {expected['block_id']} (fixed Scrypt proof valid)")


if __name__ == '__main__':
    verify()
