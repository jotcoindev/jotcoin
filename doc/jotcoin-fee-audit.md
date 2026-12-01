# Jotcoin Core v1.0.0 transaction fee audit

## Approved v1.0.0 defaults

A kilobyte of virtual transaction size is 1,000 vB.

| Setting | jsh/kB | JOT/kB | jsh/vB |
| --- | ---: | ---: | ---: |
| Minimum relay, standard mining lane minimum, incremental relay and native v1 dust rate, each | 1,000 | 0.00001000 | 1 |
| Wallet payment, minimum and fallback rate, each | 5,000 | 0.00005000 | 5 |

The minimum wallet recipient amount and default discard threshold are
10,000 jsh (0.00010000 JOT). Native v1 relay dust is 1,020 jsh
(0.00001020 JOT). Policy charges the 43-byte output plus the estimated
spending input at the dust rate. The v1 input is 41 stripped bytes and
3,741 witness bytes, giving 3,905 weight units or 977 vB after rounding up.
The rule measures the marginal cost of the output and its spending input.
A typical 1,073-vB native payment with change costs 5,365 jsh
(0.00005365 JOT) at the wallet rate, provided its change is kept.

The flat `-dustlimit` and `-harddustlimit` overrides default to zero.
Standard relay still rejects native v1 outputs below the calculated dust
threshold. The inherited per-output-byte floor remains in standardness policy
for other spendable output types and applies to native v1 relay when the
corresponding consensus deployment is active. It is dormant in the shipped
chain parameters. Mempool congestion, standardness, eviction, the bulk mining
lane and the 100 JOT maximum transaction-fee guard still apply. The fallback
is used when no positive wallet pay rate or preset supplies a fee. The fee
estimator starts new buckets when an older estimate cache omits the new
low-rate range.

## Prior audit

The data and alternatives below describe the inherited configuration
before the approved fee changes.

### Inherited defaults

| Setting | Jotoshi | JOT | Jotoshi/vB | Source |
| --- | ---: | ---: | ---: | --- |
| P2P minimum relay, per kB | 100,000 | 0.001 | 100 | `validation.h`, `DEFAULT_MIN_RELAY_TX_FEE` |
| Wallet pay rate, minimum and fallback, each per kB | 1,000,000 | 0.01 | 1,000 | `wallet/wallet.h`, `DEFAULT_TRANSACTION_FEE`, `DEFAULT_TRANSACTION_MINFEE`, `DEFAULT_FALLBACK_FEE` |
| Incremental relay, per kB | 10,000 | 0.0001 | 10 | `policy/policy.h`, `DEFAULT_INCREMENTAL_RELAY_FEE` |
| Wallet replacement increment, configured per kB | 100,000 | 0.001 | 100 | `wallet/wallet.h`, `WALLET_INCREMENTAL_RELAY_FEE` |
| Hard dust, per output | 100,000 | 0.001 | — | `policy/policy.h`, `DEFAULT_HARD_DUST_LIMIT` |
| Soft dust, per output | 1,000,000 | 0.01 | — | `policy/policy.h`, `DEFAULT_DUST_LIMIT` |
| Wallet discard threshold, per output | 1,000,000 | 0.01 | — | `wallet/wallet.h`, `DEFAULT_DISCARD_THRESHOLD` |
| Wallet target minimum change | 3,000,000 | 0.03 | — | `wallet/wallet.cpp`, `GetMinChange` |
| UTXO cost, per serialized output byte | 6,500 | 0.000065 | — | `consensus/consensus.h`, `UTXO_COST_PER_BYTE` |
| Miner standard lane minimum, per kB | 1,000,000 | 0.01 | 1,000 | `policy/policy.h`, `DEFAULT_BLOCK_MIN_TX_FEE` |
| Miner bulk lane, per kB | 1,000,000,000 | 10 | 1,000,000 | `policy/policy.h`, `DEFAULT_BLOCK_BULK_TX_FEE` |
| Default maximum transaction fee, absolute | 10,000,000,000 | 100 | — | `validation.h`, `DEFAULT_TRANSACTION_MAXFEE` |
| High rate startup warning, per kB | 1,000,000,000 | 10 | 1,000,000 | `validation.h`, `HIGH_TX_FEE_PER_KB` |
| High maximum startup warning, absolute | 100,000,000,000 | 1,000 | — | `validation.h`, `HIGH_MAX_TX_FEE` |

**Consensus.** Native fees are derived from input value less output value.
The relay and miner rates do not impose a fee minimum on valid blocks.
`ConnectBlock` contains a deployment-gated minimum output value using
`UTXO_COST_PER_BYTE`. `CJotcoinParams`'s deployment initializer sets this
deployment to `NOT_SCHEDULED` on mainnet, testnet and regtest. The BTC-backed
and dollar-denominated asset paths have separate conservation rules. The
proposals concern native JOT.

**Relay.** `IsStandardTx` applies a separate unconditional policy check of
6,500 jsh per serialized output byte whenever standardness is required.
A 43-byte native witness-v1 output thus requires at least 279,500 jsh
(0.002795 JOT). The 100,000-jsh hard dust limit is lower for this output.
Between 279,500 and 999,999 jsh an otherwise standard payment also incurs
1,000,000 jsh in additional P2P fees per affected output.
`CTxOut::IsDust` exempts unspendable outputs. `IsStandardTx` has separate
authority-marker exemptions. Standardness defaults on for mainnet and testnet.
`AcceptToMemoryPoolWorker` applies the rolling fee floor, relay priority and
the P2P minimum plus soft dust where `fLimitFree` is set. Local
`sendrawtransaction` bypasses that last check and still faces other admission
checks. Local acceptance therefore gives limited evidence of peer propagation.
`TrimToSize` raises the rolling floor when evicting transactions. Default
capacity is 300 MB, expiry 24 hours, and ancestor and descendant limits each
25 transactions and 101 kB. Free relay is disabled by the default rate limit.

**Wallet.** The wallet sizes a transaction using dummy signatures, rejects
recipient outputs below the discard threshold and normally absorbs below-limit
change into the fee. Both receiver and change matter. `GetMinimumFee` uses the
configured pay rate and required floor. The smart estimate and fallback
branches are commented out. The six-block wallet confirmation target is
approximately 225 seconds at the target block interval and is unused for
ordinary fee pricing. The recommended Qt slider offers the wallet floor,
multiples of 2, 5, 10 and 100, and a separate 5.21 JOT/kB extreme preset.
The fee confirmation displays the computed fee. Wallet preparation uses
`maxTxFee` for the absurd-fee threshold. `sendrawtransaction` passes it to
mempool admission unless `allowhighfees` is true. Default zero-fee wallet
sending and wallet RBF signalling are off.

**Fee estimation and replacement.** `estimatefee` and `estimatesmartfee`
consult the mempool estimator and current mining-lane pressure. The inherited
tracking range is 100,000 to 1,000,000,000 jsh/kB (0.001 to 10 JOT/kB,
100 to 1,000,000 jsh/vB). The lower bucket must move with a lower relay default
if low rates are to be measured. BIP125-style replacement is enabled at the
node. Replacement checks include signalling, conflict fee/rate comparisons,
the new transaction's incremental relay fee, dependency checks and an eviction
limit. `bumpfee` requires wallet-owned inputs and a usable change output
among other checks. Its ordinary path initially adds the larger of the wallet
increment and node increment as an absolute amount, and tests rate constraints
as well. It quantizes the old size to 1,024 vB when deriving the old fee rate.

**PQ helper RPCs.** `pqestimatefee` uses heuristic target rates of 1,000,
2,000, 5,000, 10,000 or 20,000 jsh/kB (0.00001–0.00020 JOT/kB,
1–20 jsh/vB), then adjusts for mode and mempool occupancy. These figures can
undercut core relay. Its separate 1,000-jsh/kB relay and 3,000-jsh/kB dust
constants are not the node's policy. Its L2 helper uses a 546-jsh dust/reserve
floor and 1,000-jsh HTLC floor. PQ coin selection has separate defaults of
10,000 and 5,000 jsh/kB for current and long-term rates, 546 jsh for dust,
and a 2,500-vB input cost heuristic in the consolidation path. The RPC
`pqselectcoins` also defaults to integer 10,000 per kB although its help says
per vB. These helpers do not set Core wallet or relay fees.

**Operators.** `init.cpp` parses `-minrelaytxfee`, `-incrementalrelayfee`,
`-dustlimit`, `-harddustlimit`, `-maxtxfee`, `-relaypriority`,
`-limitfreerelay`, `-mempoolreplacement`, `-maxmempool` and mining lane
settings. `CWallet::ParameterInteraction` handles `-paytxfee`, `-mintxfee`,
`-fallbackfee`, `-discardthreshold`, `-txconfirmtarget` and `-walletrbf`.
The node normalizes soft dust up to hard dust. An explicit wallet discard
threshold below node soft dust is rejected. The syntactic `dustRelayFee`
declaration has no operative default in this admission path.

## Native ML-DSA-44 transaction sizes

A native input has 41 stripped bytes. Its serialized witness is 3,741 bytes,
including the stack count, two three-byte CompactSize lengths, a 2,421-byte
signature with sighash byte and a 1,313-byte public-key item with its prefix.
Witness marker and flag add two bytes once per transaction. Each native v1
output is 43 bytes, and fixed transaction overhead is 10 bytes for these
input/output counts. Weight is four times stripped size plus witness bytes.
The signature-operation adjustment at default settings is below the weight
term. The fee uses the resulting rounded-up virtual size and integer division.

| Shape | Wire bytes | Weight | vB | P2P floor without dust | Wallet default without dust |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 input, 1 output | 3,837 | 4,119 | 1,030 | 103,000 jsh / 0.00103000 JOT | 1,030,000 jsh / 0.01030000 JOT |
| 1 input, payment and change | 3,880 | 4,291 | 1,073 | 107,300 jsh / 0.00107300 JOT | 1,073,000 jsh / 0.01073000 JOT |
| 1 input, 3 outputs | 3,923 | 4,463 | 1,116 | 111,600 jsh / 0.00111600 JOT | 1,116,000 jsh / 0.01116000 JOT |
| 2 inputs, 2 outputs | 7,662 | 8,196 | 2,049 | 204,900 jsh / 0.00204900 JOT | 2,049,000 jsh / 0.02049000 JOT |
| 3 inputs, 2 outputs | 11,444 | 12,101 | 3,026 | 302,600 jsh / 0.00302600 JOT | 3,026,000 jsh / 0.03026000 JOT |

The typical default payment costs about 1.084% of the initial 0.99 JOT
subsidy and 107.3% of the 0.01 JOT tail subsidy. The P2P floor alone costs
10.73% of the tail before any surcharge.

## Alternatives evaluated before approval

Rates use **jsh/kB / JOT/kB**. Output floors and the absolute cap use
**jsh / JOT**. The proposed relay-only UTXO cost is expressed per serialized
output byte and leaves the deployment-gated consensus value intact.

| Proposed parameter | A. Conservative | B. Balanced | C. Very low-cost |
| --- | ---: | ---: | ---: |
| Relay and standard-lane mining minimum | 25,000 / 0.00025 | 5,000 / 0.00005 | 1,000 / 0.00001 |
| Wallet pay, wallet minimum and fallback, each | 100,000 / 0.001 | 25,000 / 0.00025 | 5,000 / 0.00005 |
| Node incremental relay | 5,000 / 0.00005 | 1,000 / 0.00001 | 500 / 0.000005 |
| Wallet replacement increment | 25,000 / 0.00025 | 5,000 / 0.00005 | 1,000 / 0.00001 |
| Hard dust | 100,000 / 0.001 | 20,000 / 0.0002 | 4,000 / 0.00004 |
| Soft dust and wallet discard threshold, each | 300,000 / 0.003 | 50,000 / 0.0005 | 10,000 / 0.0001 |
| Relay-only UTXO cost per serialized byte | 6,500 / 0.000065 | 1,000 / 0.00001 | 200 / 0.000002 |
| Effective minimum native v1 relay output | 279,500 / 0.002795 | 43,000 / 0.00043 | 8,600 / 0.000086 |
| Derived target minimum wallet change | 500,000 / 0.005 | 100,000 / 0.001 | 20,000 / 0.0002 |
| Estimator lowest rate bucket | 25,000 / 0.00025 | 5,000 / 0.00005 | 1,000 / 0.00001 |

The rate rows correspond to 25/5/1 jsh/vB for relay, 100/25/5 for wallet,
5/1/0.5 for incremental relay and 25/5/1 for wallet replacement.
Each option retains the existing fee formulas, congestion eviction,
bulk-lane price and capacity, and maximum fee guards. The configured fallback
still has the existing limited role. Existing user overrides retain precedence.
The PQ RPC heuristics should be treated as advisory until reviewed separately.
The smaller mining minimum permits transactions priced at the relay floor
to compete for standard-lane space.

| Default wallet cost | A. Conservative | B. Balanced | C. Very low-cost |
| --- | ---: | ---: | ---: |
| 1 input, 1 output | 103,000 / 0.00103000 | 25,750 / 0.00025750 | 5,150 / 0.00005150 |
| 1 input, payment and change | 107,300 / 0.00107300 | 26,825 / 0.00026825 | 5,365 / 0.00005365 |
| 1 input, 3 outputs | 111,600 / 0.00111600 | 27,900 / 0.00027900 | 5,580 / 0.00005580 |
| 2 inputs, 2 outputs | 204,900 / 0.00204900 | 51,225 / 0.00051225 | 10,245 / 0.00010245 |
| 3 inputs, 2 outputs | 302,600 / 0.00302600 | 75,650 / 0.00075650 | 15,130 / 0.00015130 |

**A.** The typical wallet fee falls tenfold to 10.73% of tail subsidy. This
option retains the current byte-based relay output floor. It preserves the
highest deterrent against repeated relays and the highest miner revenue per
otherwise identical payment among the proposals. The wallet still refuses
payments below 0.003 JOT.

**B.** The typical wallet fee falls fortyfold to 2.6825% of tail subsidy.
The wallet accepts native outputs from 0.0005 JOT, and the 0.00043 JOT relay
floor is about 1.76 times the incremental spend-cost estimate at the proposed
wallet rate. This keeps a meaningful output floor while lowering routine
fees. Relay operators should expect cheaper traffic and additional UTXO
creation compared with A.

**C.** The typical wallet fee falls two hundredfold to 0.5365% of tail subsidy.
The wallet output minimum is 0.0001 JOT. This has the lowest per-payment miner
revenue and makes costly signature verification, replacement churn, bandwidth
and UTXO growth cheapest to trigger. Rolling mempool fees may become the
effective price under sustained demand.

**Recommendation.** Select B for a lower native payment threshold and a
routine fee under 3% of the tail subsidy. In mixed-policy deployments, old
nodes can reject both the lower fees and the smaller outputs. Miners retaining
the old inclusion minimum may ignore transactions that propagate. Coordinate
relay nodes and miners when enabling any option. The 200,000-WU standard lane
and bulk-lane rate can still limit availability during demand spikes.

Compilation and runtime tests have not been performed.
