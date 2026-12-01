// Copyright (c) 2024-2026 Soqucoin Labs Inc.
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

// JotPrivacy consensus types. This header defines the persistent key-image
// identifier used by the confidential-output validation code.

#ifndef JOTCOIN_CONSENSUS_PRIVACY_H
#define JOTCOIN_CONSENSUS_PRIVACY_H

#include "serialize.h"
#include "uint256.h"
#include "hash.h"

#include <cstdint>
#include <vector>

// =========================================================================
// LatticeKeyImageHash — Double-spend detection identifier
// =========================================================================
// A 32-byte SHA256 hash of the serialized lattice key image. This is what
// gets stored in the spent-key-image set (DB prefix 'K' in txdb.cpp).
//
// The full key image is ~2KB (LatticeParams::N * sizeof(int64_t) = 256*8).
// Hashing to 32 bytes provides collision resistance while being efficient
// for LevelDB storage and in-memory set lookups.
//
// Usage in ConnectBlock():
//   1. Extract key images from confidential TX witness data
//   2. Hash each: ki_hash = SHA256(key_image.serialize())
//   3. Check: if HaveKeyImage(ki_hash) → reject (double-spend)
//   4. Store: WriteKeyImage(ki_hash, block_height)
//
// Usage in DisconnectBlock():
//   1. Extract key images from the block being disconnected
//   2. EraseKeyImage(ki_hash) for each

struct LatticeKeyImageHash
{
    uint256 hash;

    LatticeKeyImageHash() : hash() {}
    explicit LatticeKeyImageHash(const uint256& h) : hash(h) {}

    //! Compute the key-image hash from raw serialized key-image bytes
    static LatticeKeyImageHash FromSerializedKeyImage(const std::vector<uint8_t>& serialized)
    {
        uint256 h;
        CHash256().Write(serialized.data(), serialized.size()).Finalize((unsigned char*)&h);
        return LatticeKeyImageHash(h);
    }

    bool operator==(const LatticeKeyImageHash& other) const { return hash == other.hash; }
    bool operator!=(const LatticeKeyImageHash& other) const { return hash != other.hash; }
    bool operator<(const LatticeKeyImageHash& other) const { return hash < other.hash; }

    bool IsNull() const { return hash.IsNull(); }

    ADD_SERIALIZE_METHODS;

    template <typename Stream, typename Operation>
    inline void SerializationOp(Stream& s, Operation ser_action) {
        READWRITE(hash);
    }
};

// =========================================================================
// (removed) ViewKeyData — Auditor/regulator transparency payload
// =========================================================================
#endif // JOTCOIN_CONSENSUS_PRIVACY_H
