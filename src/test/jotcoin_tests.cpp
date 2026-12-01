// Copyright (c) 2018-2022 The Soqucoin Core developers
// Copyright (c) 2026 The Centcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "jotcoin.h"
#include "consensus/consensus.h"
#include "crypto/sha256.h"
#include "key.h"
#include "keystore.h"
#include "script/interpreter.h"
#include "script/sign.h"
#include "test/test_bitcoin.h"
#include "utilmoneystr.h"
#include "validation.h"

#include <boost/test/unit_test.hpp>
#include <limits>

BOOST_FIXTURE_TEST_SUITE(jotcoin_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(jotoshi_precision_and_denomination_display)
{
    CAmount parsed = 0;
    BOOST_REQUIRE(ParseMoney("0.00000001", parsed));
    BOOST_CHECK_EQUAL(parsed, JOTOSHI);
    BOOST_CHECK(!ParseMoney("0.000000001", parsed));
    BOOST_CHECK_EQUAL(COIN, 100000000);
    BOOST_CHECK_EQUAL(MILLI_JOT, 100000);
    BOOST_CHECK_EQUAL(MICRO_JOT, 100);
    const CAmount example = 276500000;
    BOOST_CHECK_EQUAL(FormatJotcoinAmount(example), u8"2.76500000 ι");
    BOOST_CHECK_EQUAL(FormatJotcoinAmount(example, JotcoinUnit::MILLIJOT, true), u8"2,765.00000 mι");
    BOOST_CHECK_EQUAL(FormatJotcoinAmount(example, JotcoinUnit::MICROJOT, true), u8"2,765,000.00 µι");
    BOOST_CHECK_EQUAL(FormatJotcoinAmount(example, JotcoinUnit::JOTOSHI, true), "276,500,000 jsh");
    BOOST_CHECK_EQUAL(FormatJotcoinAmount(std::numeric_limits<CAmount>::min()), u8"-92233720368.54775808 ι");
}

BOOST_AUTO_TEST_CASE(subsidy_boundaries)
{
    for (const auto& network : {CBaseChainParams::MAIN, CBaseChainParams::TESTNET, CBaseChainParams::REGTEST}) {
        const auto& consensus = Params(network).GetConsensus(0);
        BOOST_CHECK_EQUAL(GetJotcoinBlockSubsidy(0, consensus), 99000000);
        const CAmount rewards[] = {99000000, 90000000, 81000000, 72000000, 63000000, 54000000,
                                   45000000, 36000000, 27000000, 18000000, 9000000};
        for (int epoch = 0; epoch < 11; ++epoch) {
            BOOST_CHECK_EQUAL(GetJotcoinBlockSubsidy(epoch * 840960 + 1, consensus), rewards[epoch]);
            BOOST_CHECK_EQUAL(GetJotcoinBlockSubsidy((epoch + 1) * 840960, consensus), rewards[epoch]);
        }
        BOOST_CHECK_EQUAL(GetJotcoinBlockSubsidy(9250561, consensus), 1000000);
        BOOST_CHECK_EQUAL(GetJotcoinBlockSubsidy(std::numeric_limits<int>::max(), consensus), 1000000);
    }
}

BOOST_AUTO_TEST_CASE(auxpow_version_fields_and_limits)
{
    CPureBlockHeader header;
    header.SetBaseVersion(4, 0x434e);
    header.nVersion |= 0x9600;
    BOOST_CHECK(!header.IsAuxpow());
    header.SetAuxpowFlag(true);
    BOOST_CHECK(header.IsAuxpow());
    BOOST_CHECK_EQUAL(header.GetChainId(), 0x434e);
    BOOST_CHECK_EQUAL(header.GetBaseVersion(), 4);
    BOOST_CHECK_EQUAL(header.nVersion & 0xfe00, 0x9600);
    header.SetChainId(0xc34e);
    BOOST_CHECK_EQUAL(header.GetChainId(), 0xc34e);
    BOOST_CHECK_EQUAL(header.nVersion & 0xffff, 0x9704);
    header.SetAuxpowFlag(false);
    BOOST_CHECK_EQUAL(header.nVersion & 0xffff, 0x9604);
    BOOST_CHECK_EQUAL(MAX_BLOCK_BASE_SIZE, 1000000U);
    BOOST_CHECK_EQUAL(MAX_BLOCK_WEIGHT, 1000000U);
    BOOST_CHECK_EQUAL(MAX_BLOCK_SIGOPS_COST, 20000);
    BOOST_CHECK_EQUAL(MAX_SCRIPT_SIZE, 10000);
    BOOST_CHECK_EQUAL(CBlockIndex::nMedianTimeSpan, 45);
    BOOST_CHECK_EQUAL(MAX_FUTURE_BLOCK_TIME, 7200);
}

BOOST_AUTO_TEST_CASE(coinbase_maturity_and_mldsa44_spend)
{
    CKey key;
    key.MakeNewKey(true);
    const CPubKey pubkey = key.GetPubKey();
    BOOST_REQUIRE_EQUAL(pubkey.size(), 1312U);
    uint256 program;
    CSHA256().Write(pubkey.begin(), pubkey.size()).Finalize(program.begin());
    const CScript output = CScript() << OP_1 << ToByteVector(program);
    CBasicKeyStore keys;
    BOOST_REQUIRE(keys.AddKey(key));

    CMutableTransaction coinbase;
    coinbase.vin.resize(1);
    coinbase.vin[0].scriptSig = CScript() << CScriptNum(1) << OP_0;
    coinbase.vout.emplace_back(99000000, output);
    const CTransaction funding(coinbase);

    CCoinsView base;
    CCoinsViewCache coins(&base);
    {
        auto entry = coins.ModifyNewCoins(funding.GetHash(), true);
        *entry = CCoins(funding, 1);
    }

    CMutableTransaction spend;
    spend.vin.emplace_back(funding.GetHash(), 0);
    spend.vout.emplace_back(98999999, output);
    BOOST_REQUIRE(SignSignature(keys, funding, spend, 0, SIGHASH_ALL));
    BOOST_REQUIRE_EQUAL(spend.vin[0].scriptWitness.stack.size(), 2U);
    BOOST_REQUIRE_EQUAL(spend.vin[0].scriptWitness.stack[1].size(), 1313U);
    BOOST_REQUIRE_EQUAL(spend.vin[0].scriptWitness.stack[0].size(), 2421U); // signature and sighash byte

    const CTransaction signedTx(spend);
    CValidationState premature;
    BOOST_CHECK(!Consensus::CheckTxInputs(Params(), signedTx, premature, coins, 400));
    BOOST_CHECK_EQUAL(premature.GetRejectReason(), "bad-txns-premature-spend-of-coinbase");
    CValidationState mature;
    BOOST_CHECK(Consensus::CheckTxInputs(Params(), signedTx, mature, coins, 401));

    const unsigned int flags = SCRIPT_VERIFY_P2SH | SCRIPT_VERIFY_WITNESS;
    ScriptError error;
    BOOST_CHECK(VerifyScript(spend.vin[0].scriptSig, output, &spend.vin[0].scriptWitness,
                            flags, TransactionSignatureChecker(&signedTx, 0, 99000000), &error));
    spend.vin[0].scriptWitness.stack[0][0] ^= 1;
    BOOST_CHECK(!VerifyScript(spend.vin[0].scriptSig, output, &spend.vin[0].scriptWitness,
                             flags, TransactionSignatureChecker(&signedTx, 0, 99000000), &error));
}

BOOST_AUTO_TEST_SUITE_END()
