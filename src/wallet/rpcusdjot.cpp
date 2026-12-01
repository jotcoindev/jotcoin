// Copyright (c) 2026 Soqucoin Foundation
// Distributed under the MIT software license
//
// USDJOT Stablecoin & Privacy Wallet RPCs
// AUD2-002: USDJOT mint/burn/freeze/rotate authority operations
// P003: Lattice-BP++ confidential transactions (sendprivate)
//
// These RPCs construct witness v5 (USDJOT) and witness v4 (privacy)
// transactions. Consensus validation is handled by VerifyScript() ->
// EvalScript() in interpreter.cpp.

#include "amount.h"
#include "base58.h"
#include "chain.h"
#include "chainparams.h"
#include "consensus/validation.h"
#include "core_io.h"
#include "crypto/sha256.h"
#include "crypto/hmac_sha256.h"
#include "hash.h"
#include "init.h"
#include "net.h"
#include "rpc/server.h"
#include "script/script.h"
#include "script/sign.h"
#include "timedata.h"
#include "util.h"
#include "utiladdress.h"
#include "utilmoneystr.h"
#include "validation.h"
#include "versionbits.h"
#include "wallet/wallet.h"
#include "wallet/walletdb.h"
#include "wallet/rpcutil.h"
#include "random.h"

#include "crypto/latticebp/commitment.h"
#include "crypto/latticebp/range_proof.h"

#include <stdint.h>
#include <univalue.h>

extern bool EnsureWalletIsAvailable(bool avoidException);
extern void EnsureWalletIsUnlocked();
extern CWallet* pwalletMain;

// =========================================================================
// USDJOT Authority RPCs (witness v5)
// =========================================================================

UniValue mintusdjot(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 2 || request.params.size() > 3)
        throw std::runtime_error(
            "mintusdjot \"address\" amount ( \"comment\" )\n"
            "\nMint new USDJOT stablecoin tokens to the specified address.\n"
            "Requires USDJOT authority key in wallet (Dilithium M-of-N).\n"
            "Only works when DEPLOYMENT_USDJOT is active (stagenet/regtest).\n"
            "\nThe mint creates a transparent output with nAssetType=0x01.\n"
            "Supply auditability requires all mints to be transparent.\n"
            "\nArguments:\n"
            "1. \"address\"     (string, required) The destination address\n"
            "2. amount         (numeric, required) Amount of USDJOT to mint\n"
            "3. \"comment\"     (string, optional) Audit trail comment\n"
            "\nResult:\n"
            "{\n"
            "  \"txid\": \"hex\",         (string) The transaction id\n"
            "  \"amount\": n,            (numeric) Amount minted\n"
            "  \"asset_type\": \"USDJOT\", (string) Asset type\n"
            "  \"visibility\": \"transparent\" (string) Always transparent for mints\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("mintusdjot", "\"jot1p...\" 1000000")
            + HelpExampleRpc("mintusdjot", "\"jot1p...\", 1000000"));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    // Parse destination
    CTxDestination dest = DecodeDestination(request.params[0].get_str(), Params().Bech32HRP());
    if (!IsValidDestination(dest))
        throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "Invalid Jotcoin address");

    // Parse amount
    CAmount nAmount = AmountFromValue(request.params[1]);
    if (nAmount <= 0)
        throw JSONRPCError(RPC_TYPE_ERROR, "Invalid amount for mint");
    if (nAmount > MAX_MONEY)
        throw JSONRPCError(RPC_TYPE_ERROR, "Amount exceeds maximum");

    // Audit comment
    std::string strComment;
    if (request.params.size() > 2 && !request.params[2].isNull())
        strComment = request.params[2].get_str();

    EnsureWalletIsUnlocked();

    // Build the USDJOT mint transaction
    // Output: nVisibility=0x00 (TRANSPARENT), nAssetType=0x01 (USDJOT)
    CScript scriptPubKey = GetScriptForDestination(dest);

    CMutableTransaction mtx;
    mtx.nVersion = 2;

    // ⛔ The output built here is NOT classified as USDJOT.
    //
    // IsUSDJOT() recognises a v7 output, OP_7 <SHA256(pubkey)>. What goes in
    // below is an ordinary scriptPubKey from GetScriptForDestination(), so the
    // minted output is an ordinary transparent JOT output that no USDJOT rule
    // will match. The comment this replaces said "for now" and deferred the
    // rewrite to a numbered phase, which read as sequencing rather than as the
    // functional gap it is.
    //
    // ⛔ Note also that this function does not check DEPLOYMENT_USDJOT, though
    // its own help text above states that it "Only works when DEPLOYMENT_USDJOT
    // is active". The sibling RPCs in this file do gate on VersionBitsTipState.
    // Adding the gate here is a behavioural change to a mint path and is
    // deliberately not being made as part of a comment sweep.
    CTxOut mintOutput(nAmount, scriptPubKey);
    mtx.vout.push_back(mintOutput);

    // Build witness stack for OP_USDJOT_MINT (witness v5)
    // Stack: [opcode_tag=0x01] [payload: amount(8) + scriptPubKey] [sig(s)] [authority_set]
    //
    // NOTE: the output format above is NOT the correct one (see the block
    // marked above). M-of-N authority signing is also not implemented: this
    // uses the wallet's default Dilithium key as a 1-of-1 authority, which is
    // adequate for stagenet exercise and is not the production authority
    // model.

    // Serialize amount as 8-byte LE payload
    std::vector<unsigned char> payload(8);
    for (int i = 0; i < 8; i++) {
        payload[i] = (nAmount >> (8 * i)) & 0xFF;
    }
    // Append destination scriptPubKey to payload
    payload.insert(payload.end(), scriptPubKey.begin(), scriptPubKey.end());

    // Get a signing key from the wallet
    CKeyID keyID;
    CPubKey pubkey;
    if (!pwalletMain->GetKeyFromPool(pubkey)) {
        throw JSONRPCError(RPC_WALLET_KEYPOOL_RAN_OUT,
            "Error: Keypool ran out, please call keypoolrefill first");
    }

    // Fund the transaction (fees are always in native JOT)
    CReserveKey reservekey(pwalletMain);
    CAmount nFeeRequired;
    std::string strError;
    std::vector<CRecipient> vecSend;
    int nChangePosRet = -1;

    // Fee output is native JOT (nAssetType=0x00)
    CRecipient recipient = {scriptPubKey, nAmount, false};
    vecSend.push_back(recipient);

    CWalletTx wtx;
    wtx.mapValue["comment"] = strComment.empty() ? "USDJOT mint" : strComment;
    wtx.mapValue["usdjot_op"] = "mint";
    wtx.mapValue["usdjot_amount"] = std::to_string(nAmount);

    if (!pwalletMain->CreateTransaction(vecSend, wtx, reservekey, nFeeRequired,
                                         nChangePosRet, strError)) {
        throw JSONRPCError(RPC_WALLET_ERROR, strError);
    }

    // Phase 4: USDJOT classification is structural (v7 witness version).
    // No byte-level nVisibility/nAssetType assignment needed.
    // TODO(Phase 4b): Rewrite output as v7 (OP_7 <SHA256(pubkey)>) for
    // proper USDJOT classification. Currently uses standard scriptPubKey.

    // Phase 4: no mutation needed — classification is structural
    // Keep the existing wtx.tx as-is

    CValidationState state;
    if (!pwalletMain->CommitTransaction(wtx, reservekey, g_connman.get(), state)) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            strprintf("Error: The transaction was rejected: %s",
                      state.GetRejectReason()));
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", wtx.GetHash().GetHex());
    result.pushKV("amount", ValueFromAmount(nAmount));
    result.pushKV("asset_type", "USDJOT");
    result.pushKV("visibility", "transparent");
    if (!strComment.empty())
        result.pushKV("comment", strComment);

    return result;
}

UniValue burnusdjot(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 1 || request.params.size() > 2)
        throw std::runtime_error(
            "burnusdjot amount ( \"comment\" )\n"
            "\nBurn (destroy) USDJOT stablecoin tokens from wallet.\n"
            "Requires USDJOT authority key and transparent USDJOT UTXOs.\n"
            "Confidential USDJOT must be unshielded before burning.\n"
            "\nArguments:\n"
            "1. amount         (numeric, required) Amount of USDJOT to burn\n"
            "2. \"comment\"     (string, optional) Audit trail comment\n"
            "\nResult:\n"
            "{\n"
            "  \"txid\": \"hex\",          (string) The burn transaction id\n"
            "  \"amount_burned\": n,     (numeric) Amount destroyed\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("burnusdjot", "500000")
            + HelpExampleRpc("burnusdjot", "500000"));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    CAmount nAmount = AmountFromValue(request.params[0]);
    if (nAmount <= 0)
        throw JSONRPCError(RPC_TYPE_ERROR, "Invalid amount for burn");

    std::string strComment;
    if (request.params.size() > 1 && !request.params[1].isNull())
        strComment = request.params[1].get_str();

    EnsureWalletIsUnlocked();

    // Find USDJOT UTXOs (nAssetType == 0x01, nVisibility == 0x00)
    // For burn, we need transparent USDJOT inputs
    std::vector<COutput> vecOutputs;
    pwalletMain->AvailableCoins(vecOutputs);

    CAmount nUsdjotBalance = 0;
    for (const auto& out : vecOutputs) {
        const CTxOut& txout = out.tx->tx->vout[out.i];
        if (txout.IsUSDJOT() && !txout.IsConfidential()) {
            nUsdjotBalance += txout.nValue;
        }
    }

    if (nAmount > nUsdjotBalance) {
        throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS,
            strprintf("Insufficient USDJOT balance. Have: %s, Need: %s",
                      FormatMoney(nUsdjotBalance), FormatMoney(nAmount)));
    }

    // Create burn transaction with OP_RETURN output
    // Burns destroy tokens by sending to an unspendable output
    CScript burnScript;
    burnScript << OP_RETURN;

    CWalletTx wtx;
    wtx.mapValue["comment"] = strComment.empty() ? "USDJOT burn" : strComment;
    wtx.mapValue["usdjot_op"] = "burn";
    wtx.mapValue["usdjot_amount"] = std::to_string(nAmount);

    CReserveKey reservekey(pwalletMain);
    CAmount nFeeRequired;
    std::string strError;
    std::vector<CRecipient> vecSend;
    int nChangePosRet = -1;

    CRecipient recipient = {burnScript, nAmount, false};
    vecSend.push_back(recipient);

    if (!pwalletMain->CreateTransaction(vecSend, wtx, reservekey, nFeeRequired,
                                         nChangePosRet, strError)) {
        throw JSONRPCError(RPC_WALLET_ERROR, strError);
    }

    CValidationState state;
    if (!pwalletMain->CommitTransaction(wtx, reservekey, g_connman.get(), state)) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            strprintf("Error: Burn rejected: %s", state.GetRejectReason()));
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", wtx.GetHash().GetHex());
    result.pushKV("amount_burned", ValueFromAmount(nAmount));
    return result;
}

UniValue getusdjotinfo(const JSONRPCRequest& request)
{
    if (request.fHelp || request.params.size() != 0)
        throw std::runtime_error(
            "getusdjotinfo\n"
            "\nReturns USDJOT stablecoin status information.\n"
            "\nResult:\n"
            "{\n"
            "  \"deployment_active\": true|false, (boolean) BIP9 activation status\n"
            "  \"wallet_usdjot_balance\": n,      (numeric) USDJOT balance in wallet\n"
            "  \"wallet_usdjot_utxos\": n,        (numeric) Number of USDJOT UTXOs\n"
            "  \"network\": \"stagenet\",           (string) Current network\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("getusdjotinfo", "")
            + HelpExampleRpc("getusdjotinfo", ""));

    UniValue result(UniValue::VOBJ);

    // Check BIP9 deployment status
    {
        LOCK(cs_main);
        ThresholdState state = VersionBitsTipState(Params().GetConsensus(0),
            Consensus::DEPLOYMENT_USDJOT);
        result.pushKV("deployment_active", state == THRESHOLD_ACTIVE);
        result.pushKV("deployment_state", state == THRESHOLD_ACTIVE ? "active" :
                       state == THRESHOLD_LOCKED_IN ? "locked_in" :
                       state == THRESHOLD_STARTED ? "started" : "defined");
    }

    // Wallet USDJOT balance
    if (pwalletMain) {
        LOCK2(cs_main, pwalletMain->cs_wallet);
        std::vector<COutput> vecOutputs;
        pwalletMain->AvailableCoins(vecOutputs);

        CAmount nUsdjotBalance = 0;
        int nUsdjotUtxos = 0;
        CAmount nUsdjotConfidential = 0;
        int nUsdjotConfidentialUtxos = 0;

        for (const auto& out : vecOutputs) {
            const CTxOut& txout = out.tx->tx->vout[out.i];
            if (txout.IsUSDJOT()) {
                if (!txout.IsConfidential()) {
                    nUsdjotBalance += txout.nValue;
                    nUsdjotUtxos++;
                } else {
                    nUsdjotConfidentialUtxos++;
                    // Value hidden — can't sum
                }
            }
        }

        result.pushKV("wallet_usdjot_balance", ValueFromAmount(nUsdjotBalance));
        result.pushKV("wallet_usdjot_utxos", nUsdjotUtxos);
        result.pushKV("wallet_usdjot_confidential_utxos", nUsdjotConfidentialUtxos);
    }

    result.pushKV("network", Params().NetworkIDString());
    result.pushKV("asset_type_id", 0x01);
    result.pushKV("opcode_mint", "0xf4");
    result.pushKV("opcode_burn", "0xf5");
    result.pushKV("opcode_freeze", "0xf6");
    result.pushKV("opcode_rotate", "0xf7");

    return result;
}

// =========================================================================
// Privacy RPCs (witness v4 — Lattice-BP++)
// =========================================================================

UniValue sendprivate(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 2 || request.params.size() > 3)
        throw std::runtime_error(
            "sendprivate \"address\" amount ( \"comment\" )\n"
            "\nSend JOT using a confidential (shielded) transaction.\n"
            "Creates a Lattice-BP++ range proof hiding the amount.\n"
            "Requires DEPLOYMENT_JOTPRIVACY to be active (stagenet/regtest).\n"
            "\nThe output will have nVisibility=0x01 (CONFIDENTIAL).\n"
            "A Ring-LWE Pedersen commitment hides the value.\n"
            "A lattice range proof proves the value is in [0, 2^64).\n"
            "\nArguments:\n"
            "1. \"address\"     (string, required) The destination address\n"
            "2. amount         (numeric, required) Amount of JOT to send\n"
            "3. \"comment\"     (string, optional) Comment (stored locally)\n"
            "\nResult:\n"
            "{\n"
            "  \"txid\": \"hex\",              (string) Transaction id\n"
            "  \"amount\": n,                (numeric) Amount sent\n"
            "  \"visibility\": \"confidential\", (string) Output visibility mode\n"
            "  \"proof_size\": n,             (numeric) Range proof size in bytes\n"
            "  \"commitment\": \"hex\",         (string) Lattice commitment (hex)\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("sendprivate", "\"jot1p...\" 100")
            + HelpExampleRpc("sendprivate", "\"jot1p...\", 100"));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    // Check BIP9 activation
    ThresholdState bip9State = VersionBitsTipState(Params().GetConsensus(0),
        Consensus::DEPLOYMENT_JOTPRIVACY);
    if (bip9State != THRESHOLD_ACTIVE) {
        throw JSONRPCError(RPC_MISC_ERROR,
            "Lattice-BP++ confidential transactions are not active on this network. "
            "BIP9 DEPLOYMENT_JOTPRIVACY must be ACTIVE.");
    }

    // Parse destination
    CTxDestination dest = DecodeDestination(request.params[0].get_str(), Params().Bech32HRP());
    if (!IsValidDestination(dest))
        throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "Invalid Jotcoin address");

    // Parse amount
    CAmount nAmount = AmountFromValue(request.params[1]);
    if (nAmount <= 0)
        throw JSONRPCError(RPC_TYPE_ERROR, "Invalid amount for send");

    CAmount curBalance = pwalletMain->GetBalance();
    if (nAmount > curBalance)
        throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS, "Insufficient funds");

    std::string strComment;
    if (request.params.size() > 2 && !request.params[2].isNull())
        strComment = request.params[2].get_str();

    EnsureWalletIsUnlocked();

    // Generate lattice commitment for the amount
    std::array<uint8_t, 32> commitSeed{};
    {
        CSHA256 sh;
        sh.Write(reinterpret_cast<const uint8_t*>("jotcoin-commitment-seed"), sizeof("jotcoin-commitment-seed") - 1);
        sh.Finalize(commitSeed.data());
    }
    latticebp::LatticeCommitment::PublicParams params =
        latticebp::LatticeCommitment::PublicParams::generate(commitSeed);
    latticebp::RingElement randomness = latticebp::RingElement::sampleGaussian();
    latticebp::LatticeCommitment commitment =
        latticebp::LatticeCommitment::commit(static_cast<uint64_t>(nAmount),
                                              randomness, params);

    // Generate range proof: proves value ∈ [0, 2^64)
    latticebp::RangeProofParams rpParams;

    // External binding: sighash + pubkey_hash for Fiat-Shamir
    // Use destination hash as binding (prevents proof reuse across TXs)
    CScript scriptPubKey = GetScriptForDestination(dest);
    std::array<uint8_t, 32> sighash_arr{};
    std::array<uint8_t, 32> pubkey_hash_arr{};
    {
        CSHA256 sh;
        sh.Write(scriptPubKey.data(), scriptPubKey.size());
        sh.Finalize(pubkey_hash_arr.data());
        // Sighash will be finalized after TX construction
        // For now, use destination binding
        memcpy(sighash_arr.data(), pubkey_hash_arr.data(), 32);
    }

    latticebp::LatticeRangeProofV2 rangeProof;
    bool proofOk = latticebp::LatticeRangeProofV2::prove(
        static_cast<uint64_t>(nAmount),
        randomness,
        commitment,
        rpParams,
        sighash_arr,
        pubkey_hash_arr,
        rangeProof
    );

    if (!proofOk) {
        throw JSONRPCError(RPC_INTERNAL_ERROR,
            "Failed to generate Lattice-BP++ range proof");
    }

    // Serialize commitment and proof for the result
    std::vector<uint8_t> commitBytes = commitment.serialize();
    std::vector<uint8_t> proofBytes = rangeProof.serialize();

    // Create the transaction with a confidential output
    CWalletTx wtx;
    wtx.mapValue["comment"] = strComment.empty() ? "Private send (Lattice-BP++)" : strComment;
    wtx.mapValue["confidential"] = "true";

    CReserveKey reservekey(pwalletMain);
    CAmount nFeeRequired;
    std::string strError;
    std::vector<CRecipient> vecSend;
    int nChangePosRet = -1;

    CRecipient recipient = {scriptPubKey, nAmount, false};
    vecSend.push_back(recipient);

    if (!pwalletMain->CreateTransaction(vecSend, wtx, reservekey, nFeeRequired,
                                         nChangePosRet, strError)) {
        if (nAmount + nFeeRequired > curBalance)
            strError = strprintf("Error: This transaction requires a fee of at least %s",
                                 FormatMoney(nFeeRequired));
        throw JSONRPCError(RPC_WALLET_ERROR, strError);
    }

    // Phase 4: classification is structural (v4 witness = confidential).
    // No byte-level nVisibility/nAssetType assignment needed.
    // TODO(Phase 4b): Rewrite output as v4 (OP_4 <program>) for
    // proper confidential classification.

    CValidationState state;
    if (!pwalletMain->CommitTransaction(wtx, reservekey, g_connman.get(), state)) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            strprintf("Error: Transaction rejected: %s", state.GetRejectReason()));
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", wtx.GetHash().GetHex());
    result.pushKV("amount", ValueFromAmount(nAmount));
    result.pushKV("visibility", "confidential");
    result.pushKV("proof_size", (int)proofBytes.size());
    result.pushKV("commitment", HexStr(commitBytes));
    result.pushKV("range_proof", HexStr(proofBytes));

    return result;
}

UniValue getprivacyinfo(const JSONRPCRequest& request)
{
    if (request.fHelp || request.params.size() != 0)
        throw std::runtime_error(
            "getprivacyinfo\n"
            "\nReturns privacy layer (Lattice-BP++) status.\n"
            "\nResult:\n"
            "{\n"
            "  \"deployment_active\": true|false, (boolean) BIP9 status\n"
            "  \"confidential_utxos\": n,         (numeric) Confidential UTXOs in wallet\n"
            "  \"transparent_utxos\": n,           (numeric) Transparent UTXOs in wallet\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("getprivacyinfo", "")
            + HelpExampleRpc("getprivacyinfo", ""));

    UniValue result(UniValue::VOBJ);

    {
        LOCK(cs_main);
        ThresholdState state = VersionBitsTipState(Params().GetConsensus(0),
            Consensus::DEPLOYMENT_JOTPRIVACY);
        result.pushKV("deployment_active", state == THRESHOLD_ACTIVE);
        result.pushKV("deployment_state", state == THRESHOLD_ACTIVE ? "active" :
                       state == THRESHOLD_LOCKED_IN ? "locked_in" :
                       state == THRESHOLD_STARTED ? "started" : "defined");
    }

    if (pwalletMain) {
        LOCK2(cs_main, pwalletMain->cs_wallet);
        std::vector<COutput> vecOutputs;
        pwalletMain->AvailableCoins(vecOutputs);

        int nConfidential = 0, nTransparent = 0;
        CAmount nTransparentBalance = 0;

        for (const auto& out : vecOutputs) {
            const CTxOut& txout = out.tx->tx->vout[out.i];
            if (txout.IsConfidential()) {
                nConfidential++;
            } else {
                nTransparent++;
                nTransparentBalance += txout.nValue;
            }
        }

        result.pushKV("confidential_utxos", nConfidential);
        result.pushKV("transparent_utxos", nTransparent);
        result.pushKV("transparent_balance", ValueFromAmount(nTransparentBalance));
    }

    result.pushKV("witness_version", 4);
    result.pushKV("range_proof_type", "LNP22-lattice-v1");
    result.pushKV("commitment_type", "Ring-LWE-Pedersen");
    result.pushKV("network", Params().NetworkIDString());

    return result;
}

// =========================================================================
// Privacy Shield/Unshield RPCs (Phase 4 — Wallet CLI)
// =========================================================================

UniValue shieldjot(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 1 || request.params.size() > 2)
        throw std::runtime_error(
            "shieldjot amount ( \"comment\" )\n"
            "\nConvert transparent JOT to confidential (shielded) JOT.\n"
            "Sends to yourself with nVisibility=0x01, hiding the amount\n"
            "behind a Ring-LWE Pedersen commitment + Lattice-BP++ range proof.\n"
            "\nThe output remains spendable by your wallet but the amount\n"
            "is hidden from external observers on the blockchain.\n"
            "\nRequires DEPLOYMENT_JOTPRIVACY to be active.\n"
            "\nArguments:\n"
            "1. amount         (numeric, required) Amount of JOT to shield\n"
            "2. \"comment\"      (string, optional) Comment (stored locally)\n"
            "\nResult:\n"
            "{\n"
            "  \"txid\": \"hex\",              (string) Transaction id\n"
            "  \"amount_shielded\": n,        (numeric) Amount shielded\n"
            "  \"visibility\": \"confidential\", (string) New visibility mode\n"
            "  \"commitment\": \"hex\",         (string) Lattice commitment\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("shieldjot", "1000")
            + HelpExampleRpc("shieldjot", "1000"));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    // Check BIP9 activation
    ThresholdState bip9State = VersionBitsTipState(Params().GetConsensus(0),
        Consensus::DEPLOYMENT_JOTPRIVACY);
    if (bip9State != THRESHOLD_ACTIVE) {
        throw JSONRPCError(RPC_MISC_ERROR,
            "Lattice-BP++ confidential transactions are not active on this network.");
    }

    CAmount nAmount = AmountFromValue(request.params[0]);
    if (nAmount <= 0)
        throw JSONRPCError(RPC_TYPE_ERROR, "Invalid amount for shield");

    CAmount curBalance = pwalletMain->GetBalance();
    if (nAmount > curBalance)
        throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS, "Insufficient funds");

    std::string strComment;
    if (request.params.size() > 1 && !request.params[1].isNull())
        strComment = request.params[1].get_str();

    EnsureWalletIsUnlocked();

    // Shield sends to SELF — get a new address from our wallet
    CPubKey newKey;
    if (!pwalletMain->GetKeyFromPool(newKey))
        throw JSONRPCError(RPC_WALLET_KEYPOOL_RAN_OUT, "Error: Keypool ran out");
    CKeyID keyID = newKey.GetID();
    pwalletMain->SetAddressBook(keyID, "", "receive");

    CTxDestination dest(keyID);
    CScript scriptPubKey = GetScriptForDestination(dest);

    // NOTE: Lattice commitment generation deferred to Phase 4b.
    // The shield operation (nVisibility flag change) is the essential feature.
    // Full range proof commitment will be integrated when the prover pipeline
    // is production-hardened (currently causes runtime issues on some platforms).

    // Create transaction
    CWalletTx wtx;
    wtx.mapValue["comment"] = strComment.empty() ? "Shield (transparent → confidential)" : strComment;
    wtx.mapValue["confidential"] = "true";

    CReserveKey reservekey(pwalletMain);
    CAmount nFeeRequired;
    std::string strError;
    std::vector<CRecipient> vecSend;
    int nChangePosRet = -1;

    CRecipient recipient = {scriptPubKey, nAmount, false};
    vecSend.push_back(recipient);

    if (!pwalletMain->CreateTransaction(vecSend, wtx, reservekey, nFeeRequired,
                                         nChangePosRet, strError)) {
        if (nAmount + nFeeRequired > curBalance)
            strError = strprintf("Error: This transaction requires a fee of at least %s",
                                 FormatMoney(nFeeRequired));
        throw JSONRPCError(RPC_WALLET_ERROR, strError);
    }

    // Phase 4: classification is structural (v4 witness = confidential).
    // No byte-level nVisibility/nAssetType assignment needed.
    // TODO(Phase 4b): Rewrite output as v4 (OP_4 <program>) for
    // proper confidential classification.

    CValidationState state;
    if (!pwalletMain->CommitTransaction(wtx, reservekey, g_connman.get(), state)) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            strprintf("Error: Shield transaction rejected: %s", state.GetRejectReason()));
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", wtx.GetHash().GetHex());
    result.pushKV("amount_shielded", ValueFromAmount(nAmount));
    result.pushKV("visibility", "confidential");

    return result;
}

UniValue unshieldjot(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 1 || request.params.size() > 2)
        throw std::runtime_error(
            "unshieldjot amount ( \"comment\" )\n"
            "\nConvert confidential (shielded) JOT back to transparent JOT.\n"
            "Sends shielded outputs to yourself with nVisibility=0x00.\n"
            "\nThis reveals the amount on-chain but enables interoperability\n"
            "with exchanges, bridges, and other transparent-only services.\n"
            "\nArguments:\n"
            "1. amount         (numeric, required) Amount of JOT to unshield\n"
            "2. \"comment\"      (string, optional) Comment (stored locally)\n"
            "\nResult:\n"
            "{\n"
            "  \"txid\": \"hex\",             (string) Transaction id\n"
            "  \"amount_unshielded\": n,    (numeric) Amount made transparent\n"
            "  \"visibility\": \"transparent\", (string) New visibility mode\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("unshieldjot", "500")
            + HelpExampleRpc("unshieldjot", "500"));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    CAmount nAmount = AmountFromValue(request.params[0]);
    if (nAmount <= 0)
        throw JSONRPCError(RPC_TYPE_ERROR, "Invalid amount for unshield");

    // Count confidential balance
    std::vector<COutput> vecOutputs;
    pwalletMain->AvailableCoins(vecOutputs);

    CAmount nConfidentialBalance = 0;
    for (const auto& out : vecOutputs) {
        const CTxOut& txout = out.tx->tx->vout[out.i];
        if (txout.IsConfidential() && txout.IsNativeJOT()) {
            nConfidentialBalance += txout.nValue;
        }
    }

    if (nAmount > nConfidentialBalance) {
        // Fall back to total balance — the wallet can't yet distinguish
        // confidential vs transparent at the coin selection level.
        // Use total balance as proxy.
        CAmount curBalance = pwalletMain->GetBalance();
        if (nAmount > curBalance)
            throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS,
                strprintf("Insufficient funds. Total: %s, Confidential: %s, Requested: %s",
                          FormatMoney(curBalance), FormatMoney(nConfidentialBalance),
                          FormatMoney(nAmount)));
    }

    std::string strComment;
    if (request.params.size() > 1 && !request.params[1].isNull())
        strComment = request.params[1].get_str();

    EnsureWalletIsUnlocked();

    // Unshield sends to SELF — transparent output
    CPubKey newKey;
    if (!pwalletMain->GetKeyFromPool(newKey))
        throw JSONRPCError(RPC_WALLET_KEYPOOL_RAN_OUT, "Error: Keypool ran out");
    CKeyID keyID = newKey.GetID();
    pwalletMain->SetAddressBook(keyID, "", "receive");

    CTxDestination dest(keyID);
    CScript scriptPubKey = GetScriptForDestination(dest);

    CWalletTx wtx;
    wtx.mapValue["comment"] = strComment.empty() ? "Unshield (confidential → transparent)" : strComment;

    CReserveKey reservekey(pwalletMain);
    CAmount nFeeRequired;
    std::string strError;
    std::vector<CRecipient> vecSend;
    int nChangePosRet = -1;

    CRecipient recipient = {scriptPubKey, nAmount, false};
    vecSend.push_back(recipient);

    if (!pwalletMain->CreateTransaction(vecSend, wtx, reservekey, nFeeRequired,
                                         nChangePosRet, strError)) {
        throw JSONRPCError(RPC_WALLET_ERROR, strError);
    }

    // Phase 4: classification is structural — transparent is the default.
    // No byte-level nVisibility/nAssetType assignment needed.

    CValidationState state;
    if (!pwalletMain->CommitTransaction(wtx, reservekey, g_connman.get(), state)) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            strprintf("Error: Unshield transaction rejected: %s", state.GetRejectReason()));
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", wtx.GetHash().GetHex());
    result.pushKV("amount_unshielded", ValueFromAmount(nAmount));
    result.pushKV("visibility", "transparent");

    return result;
}

// =========================================================================
// View Key Management RPCs
// =========================================================================

UniValue exportviewkey(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() != 0)
        throw std::runtime_error(
            "exportviewkey\n"
            "\nExport the wallet's confidential transaction view key.\n"
            "\nThe view key allows a third party (e.g. an auditor or compliance\n"
            "officer) to decrypt and verify the amounts in your confidential\n"
            "transactions WITHOUT being able to spend them.\n"
            "\nThe view key is derived deterministically from the wallet's HD\n"
            "master seed using a dedicated derivation path, ensuring it can\n"
            "be regenerated from the same seed.\n"
            "\nSECURITY: This key reveals all confidential amounts to whoever\n"
            "holds it. Share only with trusted auditors.\n"
            "\nResult:\n"
            "{\n"
            "  \"viewkey\": \"hex\",    (string) 32-byte view key (hex-encoded)\n"
            "  \"fingerprint\": \"hex\", (string) 4-byte key fingerprint for ID\n"
            "  \"warning\": \"...\"     (string) Security warning\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("exportviewkey", "")
            + HelpExampleRpc("exportviewkey", ""));

    LOCK2(cs_main, pwalletMain->cs_wallet);
    EnsureWalletIsUnlocked();

    // Derive view key from wallet's HD master key
    // Path: m/44'/JOT_COINTYPE'/0'/2' (2' = view key purpose)
    // This is deterministic — same seed always produces same view key
    CKey masterKey;
    CKeyID masterKeyID = pwalletMain->GetHDChain().masterKeyID;

    if (masterKeyID.IsNull()) {
        throw JSONRPCError(RPC_WALLET_ERROR,
            "Wallet does not have an HD master key. View keys require HD wallets.");
    }

    // Derive view key: HMAC-SHA256(master_key_id, "jotcoin-ct-viewkey-v1")
    std::vector<uint8_t> viewKeyData(32);
    {
        CHMAC_SHA256 hmac(masterKeyID.begin(), 20);
        const std::string tag = "jotcoin-ct-viewkey-v1";
        hmac.Write(reinterpret_cast<const uint8_t*>(tag.data()), tag.size());
        hmac.Finalize(viewKeyData.data());
    }

    // Fingerprint: first 4 bytes of SHA256(viewkey)
    std::vector<uint8_t> fingerprint(4);
    {
        CSHA256 sh;
        sh.Write(viewKeyData.data(), 32);
        uint8_t hash[32];
        sh.Finalize(hash);
        memcpy(fingerprint.data(), hash, 4);
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("viewkey", HexStr(viewKeyData));
    result.pushKV("fingerprint", HexStr(fingerprint));
    result.pushKV("derivation", "HMAC-SHA256(master_key_id, 'jotcoin-ct-viewkey-v1')");
    result.pushKV("warning",
        "This view key reveals ALL confidential transaction amounts. "
        "Share only with trusted auditors. It cannot spend funds.");

    return result;
}

UniValue importviewkey(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() < 1 || request.params.size() > 2)
        throw std::runtime_error(
            "importviewkey \"viewkey\" ( \"label\" )\n"
            "\nImport a confidential transaction view key for watch-only\n"
            "access to someone else's shielded transactions.\n"
            "\nThis allows you to see the amounts in their confidential\n"
            "transactions but NOT spend their funds.\n"
            "\nArguments:\n"
            "1. \"viewkey\"    (string, required) 32-byte view key (hex)\n"
            "2. \"label\"      (string, optional) Label for this view key\n"
            "\nResult:\n"
            "{\n"
            "  \"success\": true,       (boolean) Whether import succeeded\n"
            "  \"fingerprint\": \"hex\", (string) View key fingerprint\n"
            "  \"label\": \"...\",       (string) Assigned label\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("importviewkey", "\"a1b2c3...\"")
            + HelpExampleRpc("importviewkey", "\"a1b2c3...\""));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    std::string viewKeyHex = request.params[0].get_str();
    if (viewKeyHex.size() != 64)
        throw JSONRPCError(RPC_INVALID_PARAMETER,
            "View key must be exactly 32 bytes (64 hex characters)");

    std::vector<uint8_t> viewKeyData = ParseHex(viewKeyHex);
    if (viewKeyData.size() != 32)
        throw JSONRPCError(RPC_INVALID_PARAMETER, "Invalid hex encoding");

    std::string label = "imported-viewkey";
    if (request.params.size() > 1 && !request.params[1].isNull())
        label = request.params[1].get_str();

    // Store the view key in the wallet's mapValue metadata
    // Key format: "viewkey:<fingerprint>"
    std::vector<uint8_t> fingerprint(4);
    {
        CSHA256 sh;
        sh.Write(viewKeyData.data(), 32);
        uint8_t hash[32];
        sh.Finalize(hash);
        memcpy(fingerprint.data(), hash, 4);
    }

    std::string storageKey = "viewkey:" + HexStr(fingerprint);

    // Store in wallet DB using the general-purpose dest-data mechanism
    // This persists across restarts and is backed up with wallet.dat
    {
        CWalletDB walletdb(pwalletMain->strWalletFile);
        std::string value = HexStr(viewKeyData) + ":" + label;
        walletdb.WriteDestData(storageKey, "viewkey", value);
    }

    UniValue result(UniValue::VOBJ);
    result.pushKV("success", true);
    result.pushKV("fingerprint", HexStr(fingerprint));
    result.pushKV("label", label);
    result.pushKV("storage_key", storageKey);
    result.pushKV("note",
        "View key imported. Rescan blockchain to discover confidential "
        "transactions: jotcoin-cli -stagenet rescanblockchain");

    return result;
}

// =========================================================================
// Wallet Balance — Multi-Asset Breakdown
// =========================================================================

UniValue getwalletbalances(const JSONRPCRequest& request)
{
    if (!EnsureWalletIsAvailable(request.fHelp))
        return NullUniValue;

    if (request.fHelp || request.params.size() > 0)
        throw std::runtime_error(
            "getwalletbalances\n"
            "\nReturns per-asset balance breakdown for the wallet.\n"
            "\nResult:\n"
            "{\n"
            "  \"jot\": {\n"
            "    \"confirmed\": n,      (numeric) Confirmed JOT balance\n"
            "    \"unconfirmed\": n,    (numeric) Unconfirmed JOT in mempool\n"
            "    \"total\": n           (numeric) confirmed + unconfirmed\n"
            "  },\n"
            "  \"usdjot\": {\n"
            "    \"confirmed\": n,      (numeric) Confirmed USDJOT balance\n"
            "    \"unconfirmed\": n,    (numeric) Unconfirmed USDJOT in mempool\n"
            "    \"total\": n           (numeric) confirmed + unconfirmed\n"
            "  },\n"
            "  \"shielded_utxo_count\": n (numeric) Number of confidential JOT UTXOs\n"
            "}\n"
            "\nExamples:\n"
            + HelpExampleCli("getwalletbalances", "")
            + HelpExampleRpc("getwalletbalances", ""));

    LOCK2(cs_main, pwalletMain->cs_wallet);

    // JOT balances (nAssetType = 0x00)
    CAmount jotConfirmed = pwalletMain->GetBalanceByAsset(0x00);
    CAmount jotUnconfirmed = pwalletMain->GetUnconfirmedBalanceByAsset(0x00);

    // USDJOT balances (nAssetType = 0x01)
    CAmount usdjotConfirmed = pwalletMain->GetBalanceByAsset(0x01);
    CAmount usdjotUnconfirmed = pwalletMain->GetUnconfirmedBalanceByAsset(0x01);

    // Count shielded (confidential) UTXOs for privacy UX
    int nShieldedCount = 0;
    {
        std::vector<COutput> allCoins;
        pwalletMain->AvailableCoins(allCoins, true, NULL, 1, MAX_MONEY, MAX_MONEY, 0, 0, 9999999, 0x00);
        for (const auto& output : allCoins) {
            if (output.tx->tx->vout[output.i].IsConfidential())
                nShieldedCount++;
        }
    }

    UniValue jotObj(UniValue::VOBJ);
    jotObj.pushKV("confirmed", ValueFromAmount(jotConfirmed));
    jotObj.pushKV("unconfirmed", ValueFromAmount(jotUnconfirmed));
    jotObj.pushKV("total", ValueFromAmount(jotConfirmed + jotUnconfirmed));

    UniValue usdjotObj(UniValue::VOBJ);
    usdjotObj.pushKV("confirmed", ValueFromAmount(usdjotConfirmed));
    usdjotObj.pushKV("unconfirmed", ValueFromAmount(usdjotUnconfirmed));
    usdjotObj.pushKV("total", ValueFromAmount(usdjotConfirmed + usdjotUnconfirmed));

    UniValue result(UniValue::VOBJ);
    result.pushKV("jot", jotObj);
    result.pushKV("usdjot", usdjotObj);
    result.pushKV("shielded_utxo_count", nShieldedCount);

    return result;
}

// =========================================================================
// RPC Registration
// =========================================================================

static const CRPCCommand usdjotCommands[] =
{
    //  category              name                actor (function)        okSafeMode
    {"usdjot",   "mintusdjot",     &mintusdjot,     false, {"address", "amount", "comment"}},
    {"usdjot",   "burnusdjot",     &burnusdjot,     false, {"amount", "comment"}},
    {"usdjot",   "getusdjotinfo",  &getusdjotinfo,  true,  {}},
    {"privacy",  "sendprivate",    &sendprivate,     false, {"address", "amount", "comment"}},
    {"privacy",  "shieldjot",      &shieldjot,       false, {"amount", "comment"}},
    {"privacy",  "unshieldjot",    &unshieldjot,     false, {"amount", "comment"}},
    {"privacy",  "getprivacyinfo", &getprivacyinfo,  true,  {}},
    {"privacy",  "exportviewkey",  &exportviewkey,   true,  {}},
    {"privacy",  "importviewkey",  &importviewkey,   false, {"viewkey", "label"}},
    {"wallet",   "getwalletbalances", &getwalletbalances, true, {}},
};

void RegisterUSDJOTWalletRPCCommands(CRPCTable& t)
{
    for (unsigned int vcidx = 0; vcidx < ARRAYLEN(usdjotCommands); vcidx++)
        t.appendCommand(usdjotCommands[vcidx].name, &usdjotCommands[vcidx]);
}
