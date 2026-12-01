// Copyright (c) 2015-2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef JOTCOIN_CORE_H
#define JOTCOIN_CORE_H
#include "amount.h"

#include "chain.h"
#include "chainparams.h"

CAmount GetJotcoinBlockSubsidy(int nHeight, const Consensus::Params& consensusParams);

/**
 * Check proof-of-work of a block header, taking auxpow into account.
 * @param block The block header.
 * @param params Consensus parameters.
 * @return True iff the PoW is correct.
 */
bool CheckAuxPowProofOfWork(const CBlockHeader& block, const Consensus::Params& params);


#endif // JOTCOIN_CORE_H
