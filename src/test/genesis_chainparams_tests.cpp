// Copyright (c) 2026 The Soqucoin Core developers
// Copyright (c) 2026 The Centcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "arith_uint256.h"
#include "jotcoin.h"
#include "chainparams.h"
#include "consensus/consensus.h"
#include "consensus/merkle.h"
#include "consensus/validation.h"
#include "pow.h"
#include "protocol.h"
#include "streams.h"
#include "test/test_bitcoin.h"
#include "utiladdress.h"
#include "utilstrencodings.h"
#include "validation.h"
#include "version.h"

#include <boost/test/unit_test.hpp>

namespace {

struct GenesisVector {
    uint32_t time;
    uint32_t nonce;
    uint32_t bits;
    const char* blockId;
    const char* merkle;
    const char* powHash;
    const char* coinbase;
    const char* header;
};
#include "jotcoin_genesis_vectors.h"

struct NetworkVector {
    const std::string& chain;
    int p2p;
    int rpc;
    const char* hrp;
    unsigned char lastMagicByte;
    const GenesisVector& genesis;
};

} // namespace

BOOST_AUTO_TEST_SUITE(genesis_chainparams_tests)

BOOST_AUTO_TEST_CASE(genesis_and_network_vectors)
{
    const NetworkVector networks[] = {
        {CBaseChainParams::MAIN, 33600, 33601, "jot", 0xa1, MAIN_GENESIS},
        {CBaseChainParams::TESTNET, 33602, 33603, "tjot", 0xb2, TEST_GENESIS},
        {CBaseChainParams::REGTEST, 33604, 33605, "rjot", 0xc4, REGTEST_GENESIS},
    };
    for (const auto& expected : networks) {
        const auto& params = Params(expected.chain);
        const auto& genesis = params.GenesisBlock();
        const auto& consensus = params.GetConsensus(0);
        const auto& vector = expected.genesis;
        BOOST_REQUIRE_EQUAL(genesis.vtx.size(), 1U);
        BOOST_REQUIRE(genesis.vtx[0]->IsCoinBase());
        BOOST_REQUIRE_EQUAL(genesis.vtx[0]->vout.size(), 1U);
        BOOST_CHECK_EQUAL(genesis.vtx[0]->vout[0].nValue, 99000000);
        BOOST_CHECK(genesis.vtx[0]->vout[0].scriptPubKey.IsUnspendable());
        BOOST_CHECK(genesis.hashPrevBlock.IsNull());
        BOOST_CHECK_EQUAL(genesis.nVersion, 1);
        BOOST_CHECK_EQUAL(genesis.nTime, vector.time);
        BOOST_CHECK_EQUAL(genesis.nNonce, vector.nonce);
        BOOST_CHECK_EQUAL(genesis.nBits, vector.bits);
        BOOST_CHECK_EQUAL(GetNextWorkRequired(nullptr, &genesis, consensus), vector.bits);
        BOOST_CHECK_EQUAL(genesis.GetHash().GetHex(), vector.blockId);
        BOOST_CHECK_EQUAL(consensus.hashGenesisBlock.GetHex(), vector.blockId);
        BOOST_CHECK_EQUAL(genesis.GetPoWHash().GetHex(), vector.powHash);
        BOOST_CHECK_EQUAL(genesis.hashMerkleRoot.GetHex(), vector.merkle);
        BOOST_CHECK_EQUAL(genesis.vtx[0]->GetHash().GetHex(), vector.merkle);
        BOOST_CHECK(CheckProofOfWork(genesis.GetPoWHash(), genesis.nBits, consensus));
        const arith_uint256 target = arith_uint256().SetCompact(genesis.nBits);
        BOOST_CHECK(!CheckProofOfWork(ArithToUint256(target + 1), genesis.nBits, consensus));

        CDataStream header(SER_NETWORK, PROTOCOL_VERSION);
        header << genesis.GetBlockHeader();
        BOOST_CHECK_EQUAL(header.size(), 80U);
        BOOST_CHECK_EQUAL(HexStr(header.begin(), header.end()), vector.header);
        CDataStream coinbase(SER_NETWORK, PROTOCOL_VERSION);
        coinbase << *genesis.vtx[0];
        BOOST_CHECK_EQUAL(HexStr(coinbase.begin(), coinbase.end()), vector.coinbase);
        const unsigned char magic[] = {0xc3, 0x4e, 0x74, expected.lastMagicByte};
        BOOST_CHECK_EQUAL_COLLECTIONS(params.MessageStart(), params.MessageStart() + sizeof(magic),
                                      magic, magic + sizeof(magic));
        BOOST_CHECK_EQUAL(params.GetDefaultPort(), expected.p2p);
        BOOST_CHECK_EQUAL(BaseParams(expected.chain).RPCPort(), expected.rpc);
        BOOST_CHECK(params.FixedSeeds().empty());
        if (expected.chain == CBaseChainParams::MAIN) {
            BOOST_REQUIRE_EQUAL(params.DNSSeeds().size(), 2U);
            BOOST_CHECK_EQUAL(params.DNSSeeds()[0].host, "seednode1.digitalbronze.org");
            BOOST_CHECK_EQUAL(params.DNSSeeds()[1].host, "seednode2.digitalbronze.org");
        } else {
            BOOST_CHECK(params.DNSSeeds().empty());
        }
        BOOST_CHECK_EQUAL(params.Bech32HRP(), expected.hrp);

        uint256 program = uint256S("01");
        const CTxDestination destination = WitnessV1ScriptHash(program);
        const std::string address = EncodeDestination(destination, expected.hrp);
        BOOST_CHECK(address.find(std::string(expected.hrp) + "1p") == 0);
        BOOST_CHECK(DecodeDestination(address, expected.hrp) == destination);
        BOOST_CHECK(!IsValidDestination(DecodeDestination(address, "sq")));
        for (const auto& other : networks) {
            if (other.chain != expected.chain)
                BOOST_CHECK(!IsValidDestination(DecodeDestination(address, other.hrp)));
        }

        BOOST_CHECK_EQUAL(consensus.nCoinbaseMaturity, 400U);
        BOOST_CHECK_EQUAL(consensus.nPowTargetSpacingMillis, 37500);
        BOOST_CHECK_EQUAL(consensus.nPowTargetTimespan, 302400);
        BOOST_CHECK_EQUAL(consensus.DifficultyAdjustmentInterval(), 8064);
        BOOST_CHECK_EQUAL(consensus.nAuxpowChainId, 0x434e);
        BOOST_CHECK_EQUAL(consensus.nAuxpowStartHeight, 1);
    }
}

BOOST_AUTO_TEST_CASE(genesis_connects_on_each_network)
{
    for (const auto& network : {CBaseChainParams::MAIN, CBaseChainParams::TESTNET, CBaseChainParams::REGTEST}) {
        BOOST_TEST_CONTEXT(network) {
            TestingSetup setup(network);
            LOCK(cs_main);
            const CBlock& genesis = Params().GenesisBlock();
            BOOST_REQUIRE_EQUAL(genesis.vtx[0]->vin[0].scriptSig.size(), 120U);
            BOOST_REQUIRE_EQUAL(chainActive.Height(), 0);
            BOOST_CHECK(chainActive.Tip()->GetBlockHash() == genesis.GetHash());
            BOOST_CHECK(pcoinsTip->GetBestBlock() == genesis.GetHash());
            BOOST_CHECK(!pcoinsTip->HaveCoins(genesis.vtx[0]->GetHash()));

            CBlock altered(genesis.GetBlockHeader());
            CMutableTransaction coinbase(*genesis.vtx[0]);
            coinbase.vin[0].scriptWitness.stack = {{0}};
            altered.vtx = {MakeTransactionRef(coinbase)};
            BOOST_REQUIRE(altered.GetHash() == genesis.GetHash());
            BOOST_REQUIRE(altered.vtx[0]->GetHash() == genesis.vtx[0]->GetHash());
            CValidationState state;
            BOOST_CHECK(!CheckBlock(altered, state));
            BOOST_CHECK_EQUAL(state.GetRejectReason(), "bad-cb-length");
        }
    }
}

BOOST_FIXTURE_TEST_CASE(ordinary_blocks_enforce_coinbase_script_length, BasicTestingSetup)
{
    const CBlock& genesis = Params().GenesisBlock();
    for (const unsigned int size : {1U, 2U, 100U, 101U, 120U}) {
        BOOST_TEST_CONTEXT("coinbase script length " << size) {
            CMutableTransaction coinbase(*genesis.vtx[0]);
            // At 120 bytes, reuse the exact genesis coinbase under a different header.
            if (size != 120)
                coinbase.vin[0].scriptSig.assign(size, static_cast<unsigned char>(OP_0));
            BOOST_REQUIRE_EQUAL(coinbase.vin[0].scriptSig.size(), size);
            CBlock block(genesis.GetBlockHeader());
            block.hashPrevBlock = genesis.GetHash();
            block.vtx = {MakeTransactionRef(coinbase)};
            block.hashMerkleRoot = BlockMerkleRoot(block);

            CValidationState txState;
            CValidationState blockState;
            const bool validLength = size >= 2 && size <= 100;
            BOOST_CHECK_EQUAL(CheckTransaction(*block.vtx[0], txState), validLength);
            // The test exercises transaction and Merkle validation without mining.
            BOOST_CHECK_EQUAL(CheckBlock(block, blockState, false), validLength);
            if (!validLength) {
                BOOST_CHECK_EQUAL(txState.GetRejectReason(), "bad-cb-length");
                BOOST_CHECK_EQUAL(blockState.GetRejectReason(), "bad-cb-length");
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
