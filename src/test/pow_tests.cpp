// Copyright (c) 2015 The Bitcoin Core developers
// Copyright (c) 2018-2022 The Soqucoin Core developers
// Distributed under the MIT software license, see COPYING.

#include "chain.h"
#include "chainparams.h"
#include "pow.h"
#include "test/test_bitcoin.h"

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(pow_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(retarget_bound_and_exact_ratio)
{
    const auto& params = Params(CBaseChainParams::MAIN).GetConsensus(0);
    CBlockIndex last;
    last.nHeight = 8063;
    last.nBits = 0x1e010000;
    last.nTime = 2000000;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&last, last.nTime - 1, params), 0x1d400000U);
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&last, last.nTime - 302400, params), last.nBits);
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&last, last.nTime - 2000000, params), 0x1e040000U);

    // Regtest's limit is close enough to 2^255 to exercise intermediate overflow.
    const auto& regtest = Params(CBaseChainParams::REGTEST).GetConsensus(0);
    last.nBits = 0x207fffff;
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&last, last.nTime - 302400, regtest), last.nBits);
    BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&last, last.nTime - 604800, regtest), last.nBits);
}

BOOST_AUTO_TEST_CASE(inherited_target_between_retargets)
{
    const auto& params = Params(CBaseChainParams::MAIN).GetConsensus(0);
    CBlockIndex last;
    last.nHeight = 8062;
    last.nBits = 0x1e010000;
    CBlockHeader next;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&last, &next, params), last.nBits);
}

BOOST_AUTO_TEST_CASE(block_proof_equivalent_time)
{
    const auto& params = Params(CBaseChainParams::MAIN).GetConsensus(0);
    CBlockIndex older;
    older.nBits = 0x1e010000;
    CBlockIndex newer;
    newer.nBits = older.nBits;
    newer.nChainWork = GetBlockProof(older) * 4;
    BOOST_CHECK_EQUAL(GetBlockProofEquivalentTime(newer, older, newer, params), 150);
    BOOST_CHECK_EQUAL(GetBlockProofEquivalentTime(older, newer, newer, params), -150);
}

BOOST_AUTO_TEST_SUITE_END()
