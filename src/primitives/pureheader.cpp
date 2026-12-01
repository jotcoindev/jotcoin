// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2014 The Bitcoin developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "primitives/pureheader.h"

#include "crypto/common.h"
#include "crypto/scrypt.h"
#include "hash.h"
#include <cstring>

void CPureBlockHeader::SetBaseVersion(int32_t nBaseVersion, int32_t nChainId)
{
    assert(nBaseVersion >= 1 && nBaseVersion < VERSION_AUXPOW);
    assert(!IsAuxpow());
    nVersion = nBaseVersion;
    SetChainId(nChainId);
}

uint256 CPureBlockHeader::GetHash() const
{
    return SerializeHash(*this);
}

uint256 CPureBlockHeader::GetPoWHash() const
{
    uint256 thash;
    unsigned char header[80];
    WriteLE32(header, static_cast<uint32_t>(nVersion));
    std::memcpy(header + 4, hashPrevBlock.begin(), 32);
    std::memcpy(header + 36, hashMerkleRoot.begin(), 32);
    WriteLE32(header + 68, nTime);
    WriteLE32(header + 72, nBits);
    WriteLE32(header + 76, nNonce);
    scrypt_1024_1_1_256(reinterpret_cast<const char*>(header),
                       reinterpret_cast<char*>(thash.begin()));
    return thash;
}
