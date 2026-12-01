// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_TXDB_H
#define BITCOIN_TXDB_H

#include "coins.h"
#include "consensus/usdjot.h"
#include "consensus/btcjot.h"
#include "dbwrapper.h"
#include "chain.h"
#include "primitives/transaction.h"

#include <map>
#include <string>
#include <utility>
#include <vector>
#include <functional>

class CBlockIndex;
class CCoinsViewDBCursor;
class uint256;

//! Compensate for extra memory peak (x1.5-x1.9) at flush time.
static constexpr int DB_PEAK_USAGE_FACTOR = 2;
//! No need to periodic flush if at least this much space still available.
static constexpr int MAX_BLOCK_COINSDB_USAGE = 200 * DB_PEAK_USAGE_FACTOR;
//! Always periodic flush if less than this much space still available.
static constexpr int MIN_BLOCK_COINSDB_USAGE = 50 * DB_PEAK_USAGE_FACTOR;
//! -dbcache default (MiB)
static const int64_t nDefaultDbCache = 450;
//! max. -dbcache (MiB)
static const int64_t nMaxDbCache = sizeof(void*) > 4 ? 16384 : 1024;
//! min. -dbcache (MiB)
static const int64_t nMinDbCache = 4;
//! Max memory allocated to block tree DB specific cache, if no -txindex (MiB)
static const int64_t nMaxBlockDBCache = 2;
//! Max memory allocated to block tree DB specific cache, if -txindex (MiB)
// Unlike for the UTXO database, for the txindex scenario the leveldb cache make
// a meaningful difference: https://github.com/bitcoin/bitcoin/pull/8273#issuecomment-229601991
static const int64_t nMaxBlockDBAndTxIndexCache = 1024;
//! Max memory allocated to coin DB specific cache (MiB)
static const int64_t nMaxCoinsDBCache = 8;

struct CDiskTxPos : public CDiskBlockPos
{
    unsigned int nTxOffset; // after header

    ADD_SERIALIZE_METHODS;

    template <typename Stream, typename Operation>
    inline void SerializationOp(Stream& s, Operation ser_action) {
        READWRITE(*(CDiskBlockPos*)this);
        READWRITE(VARINT(nTxOffset));
    }

    CDiskTxPos(const CDiskBlockPos &blockIn, unsigned int nTxOffsetIn) : CDiskBlockPos(blockIn.nFile, blockIn.nPos), nTxOffset(nTxOffsetIn) {
    }

    CDiskTxPos() {
        SetNull();
    }

    void SetNull() {
        CDiskBlockPos::SetNull();
        nTxOffset = 0;
    }
};

/** CCoinsView backed by the coin database (chainstate/) */
class CCoinsViewDB : public CCoinsView
{
protected:
    CDBWrapper db;
public:
    CCoinsViewDB(size_t nCacheSize, bool fMemory = false, bool fWipe = false);

    bool GetCoins(const uint256 &txid, CCoins &coins) const;
    bool HaveCoins(const uint256 &txid) const;
    uint256 GetBestBlock() const;
    bool BatchWrite(CCoinsMap &mapCoins, const uint256 &hashBlock);
    CCoinsViewCursor *Cursor() const;

    // AUD2-002: USDJOT supply counter persistence
    //! Read the USDJOT supply counter from LevelDB. Returns false if not found.
    bool ReadUSDJOTSupply(CUSDJOTSupply &supply) const;

    //! Write the USDJOT supply counter to LevelDB.
    bool WriteUSDJOTSupply(const CUSDJOTSupply &supply);

    // ARCH-001: Spent key-image set (double-spend prevention for confidential TXs)
    //! Check if a key-image hash has been seen (spent) before.
    bool HaveKeyImage(const uint256 &keyImageHash) const;

    //! Read the block height at which a key-image was spent. Returns false if not found.
    bool ReadKeyImageHeight(const uint256 &keyImageHash, int32_t &nHeight) const;

    //! Record a key-image as spent at the given block height.
    bool WriteKeyImage(const uint256 &keyImageHash, int32_t nHeight);

    //! Remove a key-image from the spent set (for reorg/disconnect).
    bool EraseKeyImage(const uint256 &keyImageHash);

    // AUD2-002: USDJOT authority persistence
    //! Read the USDJOT authority key set from LevelDB. Returns false if not found.
    bool ReadUSDJOTAuthority(CUSDJOTAuthority &authority) const;

    //! Write the USDJOT authority key set to LevelDB.
    bool WriteUSDJOTAuthority(const CUSDJOTAuthority &authority);

    // I005: USDJOT authority UTXO outpoint tracking
    //! Read the current authority UTXO outpoint from LevelDB. Returns false if not set.
    bool ReadUSDJOTAuthorityOutpoint(COutPoint &outpoint) const;

    //! Write the current authority UTXO outpoint to LevelDB.
    bool WriteUSDJOTAuthorityOutpoint(const COutPoint &outpoint);

    // FREEZE (CTxOut migration Phase 1): USDJOT frozen-outpoint set.
    // Replaces the overloaded nVisibility 0x80 freeze bit (consensus/usdjot.h) with an
    // authority-maintained set keyed by outpoint — presence == frozen. Modelled on the
    // key-image set above (pure DB, no in-memory cache → no reorg-coherence bug class).
    // GENIUS Act §4(a)(2): stablecoin issuers must be able to freeze.
    //! True if the outpoint is currently frozen.
    bool IsFrozenOutpoint(const COutPoint &outpoint) const;

    //! Mark an outpoint frozen (authority FREEZE op applied at ConnectBlock).
    bool WriteFrozenOutpoint(const COutPoint &outpoint);

    //! Unfreeze an outpoint (authority UNFREEZE op, or DisconnectBlock reversal of a FREEZE).
    bool EraseFrozenOutpoint(const COutPoint &outpoint);

    // DL-BTCJOT-CONSENSUS-NATIVE: BTCJOT consensus-native asset persistence (mirrors USDJOT).
    bool ReadBTCJOTSupply(CBTCJOTSupply &supply) const;
    bool WriteBTCJOTSupply(const CBTCJOTSupply &supply);
    bool ReadBTCJOTAuthority(CBTCJOTAuthority &authority) const;
    bool WriteBTCJOTAuthority(const CBTCJOTAuthority &authority);
    bool ReadBTCJOTAuthorityOutpoint(COutPoint &outpoint) const;
    bool WriteBTCJOTAuthorityOutpoint(const COutPoint &outpoint);
    //! BTCJOT frozen-outpoint set (presence == frozen).
    bool IsBTCJOTFrozen(const COutPoint &outpoint) const;
    bool WriteBTCJOTFrozen(const COutPoint &outpoint);
    bool EraseBTCJOTFrozen(const COutPoint &outpoint);
    //! BTCJOT minted-Bitcoin-outpoint set — anti-replay (presence == already minted).
    bool IsBTCJOTMinted(const COutPoint &btcOutpoint) const;
    bool WriteBTCJOTMinted(const COutPoint &btcOutpoint);
    bool EraseBTCJOTMinted(const COutPoint &btcOutpoint);
};

/** Specialization of CCoinsViewCursor to iterate over a CCoinsViewDB */
class CCoinsViewDBCursor: public CCoinsViewCursor
{
public:
    ~CCoinsViewDBCursor() {}

    bool GetKey(uint256 &key) const;
    bool GetValue(CCoins &coins) const;
    unsigned int GetValueSize() const;

    bool Valid() const;
    void Next();

private:
    CCoinsViewDBCursor(CDBIterator* pcursorIn, const uint256 &hashBlockIn):
        CCoinsViewCursor(hashBlockIn), pcursor(pcursorIn) {}
    std::unique_ptr<CDBIterator> pcursor;
    std::pair<char, uint256> keyTmp;

    friend class CCoinsViewDB;
};

/** Access to the block database (blocks/index/) */
class CBlockTreeDB : public CDBWrapper
{
public:
    CBlockTreeDB(size_t nCacheSize, bool fMemory = false, bool fWipe = false);
private:
    CBlockTreeDB(const CBlockTreeDB&);
    void operator=(const CBlockTreeDB&);
public:
    bool WriteBatchSync(const std::vector<std::pair<int, const CBlockFileInfo*> >& fileInfo, int nLastFile, const std::vector<const CBlockIndex*>& blockinfo);
    bool ReadBlockFileInfo(int nFile, CBlockFileInfo &fileinfo);
    bool ReadLastBlockFile(int &nFile);
    bool WriteReindexing(bool fReindex);
    bool ReadReindexing(bool &fReindex);
    bool ReadTxIndex(const uint256 &txid, CDiskTxPos &pos);
    bool WriteTxIndex(const std::vector<std::pair<uint256, CDiskTxPos> > &list);
    bool WriteFlag(const std::string &name, bool fValue);
    bool ReadFlag(const std::string &name, bool &fValue);
    bool LoadBlockIndexGuts(std::function<CBlockIndex*(const uint256&)> insertBlockIndex);
};

#endif // BITCOIN_TXDB_H
