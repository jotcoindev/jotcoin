// Copyright (c) 2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2022-2024 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "chainparams.h"

#include "consensus/merkle.h"
#include "arith_uint256.h"
#include "tinyformat.h"
#include "utilstrencodings.h"

#include <array>
#include <cassert>
#include <iterator>

namespace {

constexpr CAmount GENESIS_REWARD = 99 * CENT;
constexpr char GENESIS_MESSAGE[] = "Bitcoin was born as digital gold. Litecoin followed as silver. Jotcoin brings bronze into the quantum age.";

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

CBlock CreateGenesisBlock(const GenesisVector& vector)
{
    const std::vector<unsigned char> timestamp{
        static_cast<unsigned char>(vector.time),
        static_cast<unsigned char>(vector.time >> 8),
        static_cast<unsigned char>(vector.time >> 16),
        static_cast<unsigned char>(vector.time >> 24),
    };
    CMutableTransaction tx;
    tx.nVersion = 1;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vin[0].scriptSig = CScript() << 486604799 << CScriptNum(4)
        << std::vector<unsigned char>(GENESIS_MESSAGE, GENESIS_MESSAGE + sizeof(GENESIS_MESSAGE) - 1)
        << timestamp;
    tx.vout[0] = CTxOut(GENESIS_REWARD, CScript() << OP_RETURN);

    CBlock block;
    block.nVersion = 1;
    block.nTime = vector.time;
    block.nBits = vector.bits;
    block.nNonce = vector.nonce;
    block.vtx.push_back(MakeTransactionRef(std::move(tx)));
    block.hashMerkleRoot = BlockMerkleRoot(block);
    return block;
}

class CJotcoinParams : public CChainParams
{
public:
    CJotcoinParams(const char* network, const char* hrp, int port,
                    const std::array<unsigned char, 4>& magic,
                    const GenesisVector& vector, bool regtest, int reorgDepth,
                    unsigned char keyPrefix, unsigned char scriptPrefix, unsigned char secretPrefix)
    {
        strNetworkID = network;
        bech32HRP = hrp;
        nDefaultPort = port;
        for (size_t i = 0; i < magic.size(); ++i)
            pchMessageStart[i] = magic[i];

        if (strNetworkID == "main") {
            vSeeds.emplace_back("seednode1.digitalbronze.org", "seednode1.digitalbronze.org");
            vSeeds.emplace_back("seednode2.digitalbronze.org", "seednode2.digitalbronze.org");
        }

        consensus.nSubsidyReductionInterval = 840960;
        consensus.nMajorityEnforceBlockUpgrade = 1500;
        consensus.nMajorityRejectBlockOutdated = 1900;
        consensus.nMajorityWindow = 2000;
        consensus.BIP34Height = strNetworkID == "main" ? 100 : 1;
        consensus.BIP65Height = 1;
        consensus.BIP66Height = 1;
        consensus.nPowTargetTimespan = 302400;
        consensus.nPowTargetSpacingMillis = 37500;
        consensus.nCoinbaseMaturity = 400;
        consensus.nMaxReorgDepth = reorgDepth;
        consensus.fPowAllowMinDifficultyBlocks = false;
        consensus.fPowNoRetargeting = false;
        consensus.fDigishieldDifficultyCalculation = false;
        consensus.fPowAllowDigishieldMinDifficultyBlocks = false;
        consensus.fSimplifiedRewards = true;
        consensus.nRuleChangeActivationThreshold = 7661;
        consensus.nMinerConfirmationWindow = 8064;
        for (int i = 0; i < Consensus::MAX_VERSION_BITS_DEPLOYMENTS; ++i) {
            auto& deployment = consensus.vDeployments[i];
            deployment.bit = i;
            deployment.nStartTime = 0;
            deployment.nTimeout = 0;
            deployment.nActivationHeight = Consensus::BIP9Deployment::NOT_SCHEDULED;
        }
        for (auto pos : {Consensus::DEPLOYMENT_CSV, Consensus::DEPLOYMENT_SEGWIT}) {
            auto& deployment = consensus.vDeployments[pos];
            deployment.nStartTime = Consensus::BIP9Deployment::ALWAYS_ACTIVE;
            deployment.nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
            deployment.nActivationHeight = Consensus::BIP9Deployment::NO_HEIGHT_ACTIVATION;
        }
        consensus.dilithiumOnlyHeight = 0;
        consensus.nLatticeFoldActivationHeight = 0;
        consensus.nAuxpowChainId = 0x434e;
        consensus.fStrictChainId = true;
        consensus.fAllowLegacyBlocks = true;
        consensus.nAuxpowStartHeight = 1;
        consensus.nHeightEffective = 0;
        pConsensusRoot = &consensus;

        consensus.powLimit = uint256S(regtest
            ? "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
            : "00000fffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.nGenesisBits = vector.bits;
        genesis = CreateGenesisBlock(vector);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256S(vector.blockId));
        assert(genesis.hashMerkleRoot == uint256S(vector.merkle));
#ifndef NDEBUG
        const uint256 genesisWork = genesis.GetPoWHash();
        const arith_uint256 genesisTarget = arith_uint256().SetCompact(genesis.nBits);
        assert(genesisWork == uint256S(vector.powHash));
        assert(UintToArith256(genesisWork) <= genesisTarget);
        assert(genesisTarget <= UintToArith256(consensus.powLimit));
#endif

        base58Prefixes[PUBKEY_ADDRESS] = {keyPrefix};
        base58Prefixes[SCRIPT_ADDRESS] = {scriptPrefix};
        base58Prefixes[SECRET_KEY] = {secretPrefix};
        base58Prefixes[EXT_PUBLIC_KEY] = {0x43, 0x4e, keyPrefix, 0x01};
        base58Prefixes[EXT_SECRET_KEY] = {0x43, 0x4e, keyPrefix, 0x02};

        nPruneAfterHeight = regtest ? 1000 : 100000;
        fMiningRequiresPeers = false;
        fDefaultConsistencyChecks = regtest;
        fRequireStandard = !regtest;
        fMineBlocksOnDemand = regtest;
        checkpointData.mapCheckpoints.emplace(0, consensus.hashGenesisBlock);
        chainTxData = {0, 0, 0};
    }

    void UpdateBIP9Parameters(Consensus::DeploymentPos d, int64_t start, int64_t timeout)
    {
        consensus.vDeployments[d].nStartTime = start;
        consensus.vDeployments[d].nTimeout = timeout;
    }

    void UpdateActivationHeight(Consensus::DeploymentPos d, int height)
    {
        consensus.vDeployments[d].nActivationHeight = height;
    }

    void UpdateMaxReorgDepth(int depth) { consensus.nMaxReorgDepth = depth; }
    void UpdateMinBlock1Time(int64_t time) { consensus.nMinBlock1Time = time; }
    void UpdateChainIdRequiredHeight(int32_t height) { consensus.nChainIdRequiredHeight = height; }
    void UpdatePatCommitmentMandatoryHeight(int height) { consensus.nPatCommitmentMandatoryHeight = height; }

    void UpdateMigrationParams(const uint256& hash, CAmount total, int height,
                               const std::vector<CTxOut>& outputs)
    {
        consensus.hashMigrationOutputs = hash;
        consensus.nMigrationTotal = total;
        consensus.nMigrationHeight = height;
        vMigrationOutputs = outputs;
    }
};

CJotcoinParams mainParams("main", "jot", 33600, {{0xc3, 0x4e, 0x74, 0xa1}},
                           MAIN_GENESIS, false, 288, 28, 50, 156);
CJotcoinParams testNetParams("test", "tjot", 33602, {{0xc3, 0x4e, 0x74, 0xb2}},
                              TEST_GENESIS, false, 288, 65, 91, 193);
CJotcoinParams regTestParams("regtest", "rjot", 33604, {{0xc3, 0x4e, 0x74, 0xc4}},
                              REGTEST_GENESIS, true, 0, 66, 92, 194);

} // namespace

static CChainParams* pCurrentParams = 0;

const CChainParams& Params()
{
    assert(pCurrentParams);
    return *pCurrentParams;
}

const Consensus::Params* Consensus::Params::GetConsensus(uint32_t nTargetHeight) const
{
    if (nTargetHeight < this->nHeightEffective && this->pLeft != NULL) {
        return this->pLeft->GetConsensus(nTargetHeight);
    } else if (nTargetHeight > this->nHeightEffective && this->pRight != NULL) {
        const Consensus::Params* pCandidate = this->pRight->GetConsensus(nTargetHeight);
        if (pCandidate->nHeightEffective <= nTargetHeight) {
            return pCandidate;
        }
    }

    // No better match below the target height
    return this;
}

CChainParams& Params(const std::string& chain)
{
    if (chain == CBaseChainParams::MAIN)
        return mainParams;
    else if (chain == CBaseChainParams::TESTNET)
        return testNetParams;
    else if (chain == CBaseChainParams::REGTEST)
        return regTestParams;
    else
        throw std::runtime_error(strprintf("%s: Unknown chain %s.", __func__, chain));
}

void SelectParams(const std::string& network)
{
    SelectBaseParams(network);
    pCurrentParams = &Params(network);
}

void UpdateRegtestBIP9Parameters(Consensus::DeploymentPos d, int64_t nStartTime, int64_t nTimeout)
{
    regTestParams.UpdateBIP9Parameters(d, nStartTime, nTimeout);
}

void UpdateRegtestActivationHeight(Consensus::DeploymentPos d, int nActivationHeight)
{
    regTestParams.UpdateActivationHeight(d, nActivationHeight);
}

void UpdateRegtestMaxReorgDepth(int nMaxReorgDepth)
{
    regTestParams.UpdateMaxReorgDepth(nMaxReorgDepth);
}

void UpdateRegtestMinBlock1Time(int64_t nMinBlock1Time)
{
    regTestParams.UpdateMinBlock1Time(nMinBlock1Time);
}

void UpdateRegtestChainIdRequiredHeight(int32_t nHeight)
{
    regTestParams.UpdateChainIdRequiredHeight(nHeight);
}

void UpdateRegtestMigrationParams(const uint256& hashOutputs, CAmount nTotal, int nHeight,
                                  const std::vector<CTxOut>& vOutputs)
{
    regTestParams.UpdateMigrationParams(hashOutputs, nTotal, nHeight, vOutputs);
}

void UpdateRegtestPatCommitmentMandatoryHeight(int nHeight)
{
    regTestParams.UpdatePatCommitmentMandatoryHeight(nHeight);
}
