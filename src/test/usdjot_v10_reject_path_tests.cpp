// Copyright (c) 2026 Soqucoin Labs Inc.
// Distributed under the MIT software license.
//
// usdjot_v10_reject_path_tests.cpp — reject-path coverage for witness v10
// (confidential USDJOT, JotPrivacy Tier A), written against the Gate 0
// acceptance criterion in bead r0vn:
//
//   A reject rule is NOT DONE until a test drives a FAILING INPUT through
//   ConnectBlock and observes THAT EXACT REJECT STRING.
//
// Every rule exercised here was previously unreachable while the full suite ran
// 597/597 green, which is the whole reason the criterion exists:
//
//   * bad-txns-usdjot-authority-must-be-transparent (ARCH-004, GENIUS Act
//     §4(a)(2)) — the loop was gated on IsUSDJOT() (v7) while every branch inside
//     it tested IsConfidential(), and one scriptPubKey byte cannot be two
//     opcodes. Empty set, so the rule could not fire (bead don9).
//   * bad-txns-usdjot-conf-input — the identical defect in the authority BURN
//     input loop, left behind when the output loop was widened (bead n1vf).
//   * bad-txns-usdjot-confidential-not-active — until 2026-09 SHADOWED by
//     ARCH-001, a generic all-assets rejection of confidential outputs that
//     ran earlier in the same ConnectBlock. ARCH-001 was retired with the
//     additive-asset genesis door (rejecting a dormant shape's CREATION made
//     JotPrivacy activation a hard fork), so this asset-specific, USDJOT-gated
//     backstop is now the rule that fires. Pinned below.
//
// Two things had to exist before any of this could be tested at all, and their
// absence is why it never was:
//
//  1. A way to ACTIVATE a height-gated deployment on regtest.
//     UpdateRegtestBIP9Parameters only writes nStartTime/nTimeout, which
//     DeploymentActiveAtHeight never reads. JotPrivacy ships NOT_SCHEDULED on
//     all four networks, so every SCRIPT_VERIFY_JOTPRIVACY-gated path was
//     unreachable from any test. See UpdateRegtestActivationHeight.
//  2. Reject-string observation. ProcessNewBlock returns a bool, so the existing
//     harness can only assert "the tip did not move" — which passes for the
//     WRONG reject just as happily as the right one. These tests solve the block
//     first and run TestBlockValidity, which yields the CValidationState.
//
// Fixture shape (Dilithium v1 coinbase, 240 blocks, direct coins-view seeding)
// follows usdjot_v7_conservation_harness_tests.cpp.

#include "consensus/params.h"
#include "policy/policy.h"
#include "script/standard.h"
#include "test/dilithium_chain_setup.h"
#include "test/testutil.h"   // ScopedRegtestActivation

#include <boost/test/unit_test.hpp>

// The chain fixture, SeedCoin, SignInput and RejectReasonFor now live in
// test/dilithium_chain_setup.h — four near-identical copies of that fixture
// already existed and this suite was about to be the fifth.

// USDJOT-specific on top of the shared chain fixture.
struct V10RejectPathSetup : public DilithiumChainSetup {
    // I009: a real 2-of-3 ML-DSA-44 authority. This fixture used to run with
    // g_usdjot_authority uninitialized, so ConnectBlock fell straight through the
    // `isAuthorityTx && IsInitialized()` guard and the marker alone conferred
    // authority. That fall-through is now a default-deny
    // (bad-usdjot-authority-unavailable), so these tests sign for real — which
    // also means the reject-path assertions below now prove the rule fires
    // AFTER a valid authority signature, not instead of one.
    UsdjotTestAuthority auth;

    // An AUTHORITY tx: it carries the OP_5 marker, so it is exempt from per-asset
    // conservation and takes the ARCH-004 authority branch. `assetIn` is an
    // optional USDJOT input to burn; `extraOut` an optional extra output.
    // `prevMarker` chains to an already-tracked authority UTXO; without it this is
    // a bootstrap authority tx (the tracked outpoint is null).
    CMutableTransaction BuildAuthorityTx(const CTransaction& feeCoinbase,
                                         const COutPoint* assetIn, CAmount assetInVal,
                                         const CScript& assetInSpk,
                                         const CTxOut* extraOut,
                                         const COutPoint* prevMarker = nullptr)
    {
        const CAmount feeVal = feeCoinbase.vout[0].nValue;
        CMutableTransaction tx; tx.nVersion = 2;

        // vin[0] is always the authority input: ConnectBlock's bootstrap path
        // reads input 0, and its chained path requires the tracked outpoint.
        unsigned int next = 0;
        if (prevMarker) {
            CTxIn m; m.prevout = *prevMarker; m.nSequence = CTxIn::SEQUENCE_FINAL;
            tx.vin.push_back(m); next++;
        }
        unsigned int assetIdx = 0;
        if (assetIn) {
            CTxIn a; a.prevout = *assetIn; a.nSequence = CTxIn::SEQUENCE_FINAL;
            tx.vin.push_back(a); assetIdx = next++;
        }
        CTxIn f; f.prevout = COutPoint(feeCoinbase.GetHash(), 0);
        f.nSequence = CTxIn::SEQUENCE_FINAL; tx.vin.push_back(f);
        const unsigned int feeIdx = next;

        CTxOut mark; mark.nValue = 10000; mark.scriptPubKey = auth.MarkerSpk();
        tx.vout.push_back(mark);
        if (extraOut) tx.vout.push_back(*extraOut);
        CTxOut chg; chg.nValue = feeVal - 20000 - (extraOut ? extraOut->nValue : 0);
        chg.scriptPubKey = Spk(OP_1); tx.vout.push_back(chg);

        if (assetIn) SignInput(tx, assetIdx, assetInSpk, assetInVal);
        SignInput(tx, feeIdx, coinbaseSpk, feeVal);
        // Authority witness LAST: it overwrites input 0's stack, and the M-of-N
        // sighash covers outputs and prevouts but not witness data, so ordering
        // against the per-input signatures above is immaterial.
        auth.Sign(tx, 0, auth.MarkerSpk());
        return tx;
    }
};

BOOST_FIXTURE_TEST_SUITE(usdjot_v10_reject_path_tests, V10RejectPathSetup)

// ---------------------------------------------------------------------------
// GUARD ON THE TEST LEVER ITSELF. Everything below depends on being able to turn
// JotPrivacy on, and the obvious lever (UpdateRegtestBIP9Parameters) silently
// does nothing for a height-gated deployment. If this ever regresses, the other
// tests would go green by never reaching the rule they claim to exercise —
// exactly the failure mode this file exists to close.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(regtest_activation_lever_actually_activates)
{
    const int h = chainActive.Height() + 1;
    BOOST_REQUIRE_MESSAGE(
        !Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                             Consensus::DEPLOYMENT_JOTPRIVACY),
        "JotPrivacy must ship DORMANT on regtest (bead 2pru)");

    // The BIP9 lever must be a no-op here — nStartTime/nTimeout are not consulted
    // once nActivationHeight is set.
    UpdateRegtestBIP9Parameters(Consensus::DEPLOYMENT_JOTPRIVACY, 0, Consensus::BIP9Deployment::NO_TIMEOUT);
    BOOST_CHECK_MESSAGE(
        !Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                             Consensus::DEPLOYMENT_JOTPRIVACY),
        "UpdateRegtestBIP9Parameters must NOT activate a height-gated deployment "
        "(if this fails, the F8 no-op footgun has been fixed and this test should "
        "be updated rather than deleted)");
    UpdateRegtestBIP9Parameters(Consensus::DEPLOYMENT_JOTPRIVACY, 0, 0);

    {
        ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);
        BOOST_CHECK_MESSAGE(
            Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                                Consensus::DEPLOYMENT_JOTPRIVACY),
            "the activation-height lever must reach the consensus struct that covers "
            "height " + std::to_string(h) + " (regtest indexes three of them)");
    }
    BOOST_CHECK_MESSAGE(
        !Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                             Consensus::DEPLOYMENT_JOTPRIVACY),
        "the guard must restore dormancy on scope exit");
}

// ---------------------------------------------------------------------------
// don9 REMAINDER — ARCH-004 / GENIUS Act §4(a)(2).
// An authority transaction (mint/burn/freeze/rotate) that emits a CONFIDENTIAL
// USDJOT output must be rejected: supply auditability requires the mint/burn
// boundary to be visible. Before witness v10 existed this rule could not fire at
// all, and it was "true" only because the state was unconstructable.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(connectblock_rejects_confidential_usdjot_authority_output)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    CTxOut v10Out; v10Out.nValue = 1 * COIN; v10Out.scriptPubKey = Spk(OP_10);
    CMutableTransaction bad = BuildAuthorityTx(coinbaseTxns[0], nullptr, 0, CScript(), &v10Out);

    BOOST_CHECK_EQUAL(RejectReasonFor({bad}), "bad-txns-usdjot-authority-must-be-transparent");
}

// Reachability control for the case above: the SAME authority tx shape with a
// TRANSPARENT v7 output must connect. Without this, a rejection for any unrelated
// reason would read as the rule working.
BOOST_AUTO_TEST_CASE(authority_tx_with_transparent_usdjot_output_is_accepted)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    CTxOut v7Out; v7Out.nValue = 1 * COIN; v7Out.scriptPubKey = Spk(OP_7);
    CMutableTransaction good = BuildAuthorityTx(coinbaseTxns[1], nullptr, 0, CScript(), &v7Out);

    BOOST_CHECK_MESSAGE(RejectReasonFor({good}).empty(),
        "an authority MINT to a transparent v7 output must connect — otherwise the "
        "confidential-output rejection above proves nothing");
}

// ---------------------------------------------------------------------------
// n1vf — bad-txns-usdjot-conf-input.
// An authority transaction that SPENDS a confidential USDJOT input must be
// rejected. nUSDJOTBurned is a plaintext sum read from the block undo, so a
// hidden burn amount would desynchronise the supply counter from the chain.
// This is the reject whose own error text says the state "should not exist";
// what did not exist was the rule, because the enclosing guard was v7-only.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(connectblock_rejects_confidential_usdjot_input_in_authority_tx)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    const CAmount v10Val = 5 * COIN;
    COutPoint v10op = SeedCoin(Spk(OP_10), v10Val, 0xa0);
    CMutableTransaction burn = BuildAuthorityTx(coinbaseTxns[2], &v10op, v10Val, Spk(OP_10), nullptr);

    BOOST_CHECK_EQUAL(RejectReasonFor({burn}), "bad-txns-usdjot-conf-input");
}

// Reachability control: the identical authority burn of a TRANSPARENT v7 input
// must connect, isolating the confidentiality of the input as the cause.
BOOST_AUTO_TEST_CASE(authority_burn_of_transparent_usdjot_input_is_accepted)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    // A burn must be backed by real supply, so MINT first and CONNECT that block:
    // TestBlockValidity runs with fJustCheck, which deliberately does not commit the
    // supply delta (BUG-18), so a dry-run mint would leave the counter at zero and
    // the burn would fail with bad-usdjot-supply-underflow instead of the reason
    // under test. Seeding the coin directly has the same problem — a seeded v7 coin
    // is USDJOT the supply counter never saw.
    const CAmount v7Val = 5 * COIN;
    CTxOut v7Out; v7Out.nValue = v7Val; v7Out.scriptPubKey = Spk(OP_7);
    CMutableTransaction mint = BuildAuthorityTx(coinbaseTxns[3], nullptr, 0, CScript(), &v7Out);
    CBlock mintBlock = CreateAndProcessBlock({mint}, coinbaseSpk);
    BOOST_REQUIRE_MESSAGE(chainActive.Tip()->GetBlockHash() == mintBlock.GetHash(),
        "the authority mint block must connect before anything can be burned");

    // BuildAuthorityTx lays out [0] = OP_5 marker, [1] = extra output, [2] = change.
    // I008/I009: the burn is a CHAINED authority tx, so it must spend the
    // tracked authority UTXO (the mint's marker at index 0). Previously the
    // "must spend the tracked outpoint" rule was gated on a hardcoded height of
    // 54300, which no regtest fixture ever reaches, so this requirement was
    // silently inactive in every test.
    COutPoint v7op(mint.GetHash(), 1);
    COutPoint prevMarker(mint.GetHash(), 0);
    CMutableTransaction burn = BuildAuthorityTx(coinbaseTxns[4], &v7op, v7Val, Spk(OP_7),
                                                nullptr, &prevMarker);

    BOOST_CHECK_MESSAGE(RejectReasonFor({burn}).empty(),
        "an authority burn of a transparent v7 input must connect");
}

// ---------------------------------------------------------------------------
// n1vf — THE FORMERLY SHADOWED RULE, NOW LIVE.
// With ARCH-001 retired (additive-asset genesis door, 2026-09), a v10
// output created on a chain where USDJOT is active but JotPrivacy is not is
// rejected by the asset-specific backstop. This rule is gated on USDJOT being
// active, so it is a tightening the activation release keeps; the Tier A path
// stays fail-closed until the privacy layer is live. On a chain where USDJOT
// is ALSO dormant (mainnet), a v10 shape is plain anyone-can-spend JOT and its
// creation is valid — see witness_version_reservation_tests.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(preactivation_v10_output_is_rejected_by_the_usdjot_rule)
{
    // Deliberately NO ScopedRegtestActivation — this is the shipped dormant state.
    const int h = chainActive.Height() + 1;
    BOOST_REQUIRE(!Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                                       Consensus::DEPLOYMENT_JOTPRIVACY));

    // The v10 output is funded by a v7 USDJOT input of the SAME value, so per-asset
    // conservation is satisfied. That matters: conservation lives in
    // Consensus::CheckTxInputs, which runs in ConnectBlock's FIRST pass, strictly
    // before ARCH-001. Funding a v10 output from plain JOT would trip
    // bad-txns-usdjot-not-conserved first and this test would pin the wrong rule.
    const CAmount val = 5 * COIN;
    COutPoint v7op = SeedCoin(Spk(OP_7), val, 0xb7);

    CMutableTransaction tx; tx.nVersion = 2;
    CTxIn in; in.prevout = v7op; in.nSequence = CTxIn::SEQUENCE_FINAL;
    tx.vin.push_back(in);
    CTxOut o; o.nValue = val; o.scriptPubKey = Spk(OP_10); tx.vout.push_back(o);
    SignInput(tx, 0, Spk(OP_7), val);

    // USDJOT is active on regtest, so the USDJOT-gated backstop is reachable.
    BOOST_REQUIRE(Consensus::DeploymentActiveAtHeight(h, Params().GetConsensus(h),
                                                      Consensus::DEPLOYMENT_USDJOT));
    const std::string why = RejectReasonFor({tx});
    BOOST_CHECK_EQUAL(why, "bad-txns-usdjot-confidential-not-active");
    BOOST_CHECK_MESSAGE(why != "bad-txns-confidential-not-active",
        "ARCH-001 is back: a generic rejection of dormant confidential shapes makes "
        "JotPrivacy activation a hard fork. Read the additive-asset genesis door design "
        "before reintroducing it.");
}

// ---------------------------------------------------------------------------
// PER-ASSET CONSERVATION MUST SEE BOTH USDJOT MODES.
// The mirror of usdjot_v7_conservation_harness_tests::v7_minted_from_jot_is_rejected,
// for v10. With the conservation predicate v7-only, a v10 output was invisible to
// this rule AND to the IsNativeJOT() fee filters, so a tx emitting one from plain
// JOT inputs both minted confidential USDJOT from nothing and pushed the same value
// into nFees for the miner to claim. Unreachable pre-activation, which is why it
// could sit here; catastrophic the moment JotPrivacy activates.
//
// Note the rule is deliberately NOT deployment-gated, so it fires in the dormant
// state too — that is what makes the v10 shape reserved from genesis rather than
// something a later soft fork has to add.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(v10_minted_from_jot_is_rejected)
{
    CMutableTransaction tx; tx.nVersion = 2;
    const CTransaction& cb = coinbaseTxns[6];
    const CAmount inVal = cb.vout[0].nValue;
    CTxIn in; in.prevout = COutPoint(cb.GetHash(), 0); in.nSequence = CTxIn::SEQUENCE_FINAL;
    tx.vin.push_back(in);
    CTxOut o; o.nValue = inVal - 10000; o.scriptPubKey = Spk(OP_10); tx.vout.push_back(o);
    SignInput(tx, 0, coinbaseSpk, inVal);

    BOOST_CHECK_EQUAL(RejectReasonFor({tx}), "bad-txns-usdjot-not-conserved");
}

// Same shape with JotPrivacy ACTIVE: conservation is structural, not gated, so
// activation must not open the mint path. This is the assertion that would have
// caught the defect at activation time rather than after it.
BOOST_AUTO_TEST_CASE(v10_minted_from_jot_is_rejected_after_activation_too)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    CMutableTransaction tx; tx.nVersion = 2;
    const CTransaction& cb = coinbaseTxns[7];
    const CAmount inVal = cb.vout[0].nValue;
    CTxIn in; in.prevout = COutPoint(cb.GetHash(), 0); in.nSequence = CTxIn::SEQUENCE_FINAL;
    tx.vin.push_back(in);
    CTxOut o; o.nValue = inVal - 10000; o.scriptPubKey = Spk(OP_10); tx.vout.push_back(o);
    SignInput(tx, 0, coinbaseSpk, inVal);

    BOOST_CHECK_EQUAL(RejectReasonFor({tx}), "bad-txns-usdjot-not-conserved");
}

// Reachability control: a CONSERVING v10 transfer must still be accepted once the
// privacy layer is active, so the rule above rejects minting rather than rejecting
// v10 outright. Also pins that the widened input-isolation predicate lets a v10
// input pay for its own transfer.
BOOST_AUTO_TEST_CASE(conserving_v10_transfer_is_accepted_after_activation)
{
    ScopedRegtestActivation on(Consensus::DEPLOYMENT_JOTPRIVACY, 0);

    const CAmount val = 5 * COIN;
    COutPoint v10op = SeedCoin(Spk(OP_10), val, 0xb1);
    const CTransaction& cb = coinbaseTxns[8];
    const CAmount feeVal = cb.vout[0].nValue;

    CMutableTransaction tx; tx.nVersion = 2;
    { CTxIn i0; i0.prevout = v10op; i0.nSequence = CTxIn::SEQUENCE_FINAL; tx.vin.push_back(i0); }
    { CTxIn i1; i1.prevout = COutPoint(cb.GetHash(), 0); i1.nSequence = CTxIn::SEQUENCE_FINAL; tx.vin.push_back(i1); }
    { CTxOut o; o.nValue = val;             o.scriptPubKey = Spk(OP_10);  tx.vout.push_back(o); }
    { CTxOut o; o.nValue = feeVal - 10000;  o.scriptPubKey = Spk(OP_1);   tx.vout.push_back(o); }
    SignInput(tx, 0, Spk(OP_10), val);
    SignInput(tx, 1, coinbaseSpk, feeVal);

    BOOST_CHECK_MESSAGE(RejectReasonFor({tx}).empty(),
        "a conserving v10 -> v10 transfer with a JOT fee input must connect once "
        "JotPrivacy is active");
}

// ---------------------------------------------------------------------------
// DORMANCY, OUTPUT SIDE (r0vn definition-of-done #4, F3 class).
// A witness version that consensus does not yet enforce must never be relayable:
// such an output confirms and is then anyone-can-spend, which is fund loss, not
// a soft failure. That was the live mainnet defect fixed for v5-v9 in
// upstream#37. v10 carries the same exposure and must stay non-standard even
// with every currently-allocated version switched on.
// ---------------------------------------------------------------------------
BOOST_AUTO_TEST_CASE(v10_output_is_never_relay_standard)
{
    WitnessVersionMask everyAllocated = 0;
    for (int v = 2; v <= 9; ++v) everyAllocated |= WitnessVersionBit(v);

    txnouttype whichType = TX_NONSTANDARD;
    BOOST_CHECK_MESSAGE(!::IsStandard(Spk(OP_10), whichType, everyAllocated),
        "a v10 output must be non-standard even when v2-v9 are all active — v10 has "
        "no deployment, so it is anyone-can-spend at the script layer");
    // Two independent reasons hold it shut, and the test asserts both survive:
    // the activeWitnessVersions gate in policy.cpp, and Solver having no
    // classification for OP_10 <32> at all (TX_NONSTANDARD). Forcing the mask bit
    // on isolates the second one.
    BOOST_CHECK_MESSAGE(!::IsStandard(Spk(OP_10), whichType, everyAllocated | WitnessVersionBit(10)),
        "v10 must still be non-standard with its mask bit forced on: Solver has no "
        "TX_WITNESS_V10 form, so granting a deployment alone would NOT make it "
        "relayable — the allocation has to be completed in Solver too");
    // Solver leaves typeRet untouched when it returns false, so assert on Solver's
    // return value rather than on whichType (which is only meaningful on true).
    std::vector<std::vector<unsigned char> > vSolutions;
    BOOST_CHECK_MESSAGE(!Solver(Spk(OP_10), whichType, vSolutions),
        "Solver must have no template for OP_10 <32>");
}

BOOST_AUTO_TEST_SUITE_END()
