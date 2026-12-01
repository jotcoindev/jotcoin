# Jotcoin (JOT)

![Jotcoin Logo](jotcoin-logo.png)

**Digital Bronze for the Quantum Age.**

Jotcoin is an independent, decentralized Proof-of-Work cryptocurrency combining Scrypt mining, Auxiliary Proof-of-Work (AuxPoW), and post-quantum ML-DSA-44 digital signatures.

Built around predictable monetary emission, low transaction fees, and long-term network sustainability, Jotcoin brings a new identity to the Scrypt ecosystem.

**Every ι Counts.**

## Core Features

- **Scrypt Proof of Work** — An established mining algorithm.
- **AuxPoW / Merged Mining** — Supports shared mining security with compatible parent chains.
- **ML-DSA-44** — NIST-standardized post-quantum digital signatures.
- **37.5-Second Block Target** — Designed for frequent block production.
- **Low Transaction Fees** — Fee policy designed for affordable payments.
- **Gradual Reward Reduction** — Predictable reductions instead of traditional halvings.
- **Permanent Tail Emission** — An ongoing block subsidy supporting miner incentives.
- **Native Bech32m Addresses** — SegWit v1 addresses with Jotcoin-specific prefixes.
- **Jotcoin Core Wallet** — A distinctive circular Qt wallet interface.

## Network Specifications

| Parameter | Value |
|---|---|
| Name | Jotcoin |
| Ticker | JOT |
| Currency symbol | ι |
| Smallest unit | Jotoshi (jsh) |
| Precision | 8 decimal places |
| Consensus | Proof of Work |
| Mining algorithm | Scrypt |
| Merged mining | AuxPoW |
| AuxPoW Chain ID | 17230 (`0x434E`) |
| Digital signatures | ML-DSA-44 |
| Target block time | 37.5 seconds |
| Difficulty adjustment | Every 8,064 blocks |
| Coinbase maturity | 400 blocks |
| Initial block subsidy | 0.99 JOT |
| Reward reduction | 0.09 JOT every 840,960 blocks |
| Permanent block subsidy | 0.01 JOT |
| Maximum supply | No fixed maximum |

**1 JOT = 100,000,000 jsh**

## Monetary Policy

Jotcoin follows a gradual reward reduction model rather than a conventional halving schedule.

The initial block subsidy is **0.99 JOT**, decreasing by **0.09 JOT every 840,960 blocks** until it reaches a permanent subsidy of **0.01 JOT per block**.

| Block range | Reward |
|---|---:|
| 1–840,960 | 0.99 JOT |
| 840,961–1,681,920 | 0.90 JOT |
| 1,681,921–2,522,880 | 0.81 JOT |
| 2,522,881–3,363,840 | 0.72 JOT |
| 3,363,841–4,204,800 | 0.63 JOT |
| 4,204,801–5,045,760 | 0.54 JOT |
| 5,045,761–5,886,720 | 0.45 JOT |
| 5,886,721–6,727,680 | 0.36 JOT |
| 6,727,681–7,568,640 | 0.27 JOT |
| 7,568,641–8,409,600 | 0.18 JOT |
| 8,409,601–9,250,560 | 0.09 JOT |
| 9,250,561 onward | 0.01 JOT |

Jotcoin has no fixed maximum supply. The permanent tail emission is intended to provide a continuing subsidy for miners.

Transaction fees are paid to miners in addition to the block subsidy.

## Transaction Fees

Jotcoin uses a low-fee transaction policy.

| Parameter | Default |
|---|---:|
| Minimum relay fee | 1,000 jsh/kB |
| Default wallet fee rate | 5,000 jsh/kB |
| Fallback fee rate | 5,000 jsh/kB |
| Incremental relay fee | 1,000 jsh/kB |
| Dust relay fee rate | 1,000 jsh/kB |

At the default fee rate, a representative **1,073 vB** ML-DSA-44 transaction has an estimated fee of **0.00005365 JOT**.

Actual fees depend on transaction size, wallet configuration, and network policy.

## Post-Quantum Cryptography

Jotcoin uses **ML-DSA-44**, a digital signature algorithm standardized by NIST.

ML-DSA-44 is designed to resist attacks from both classical and quantum computers against the digital signature scheme.

This does not imply that every component of the blockchain is quantum-resistant. Jotcoin continues to use Scrypt Proof of Work and conventional hashing primitives.

## Genesis Block

**Genesis date:** November 28, 2026  
**Timestamp:** 09:00:00 UTC  
**Unix timestamp:** 1795856400  
**Genesis subsidy:** 0.99000000 JOT

The genesis message is:

> Bitcoin was born as digital gold. Litecoin followed as silver. Jotcoin brings bronze into the quantum age.

### Genesis Block Identifiers

| Network | Genesis block hash |
|---|---|
| Mainnet | `5e75acddb491c5bcdb51e04574cf23ac7eb2778ebc88b20783924569732e7d9d` |
| Testnet | `6bf5c9e898d1d3a592a7711fce36f9ceefbd0443fc1811fc230c932fce05d06d` |
| Regtest | `2fc4bf1a171e7df3348f44190f018132f50c11432b5a81410969e97870d9b29b` |

The genesis coinbase does not introduce a spendable initial allocation.

## Network Configuration

| Network | P2P port | RPC port | Address prefix |
|---|---:|---:|---|
| Mainnet | 33600 | 33601 | `jot1p` |
| Testnet | 33602 | 33603 | `tjot1p` |
| Regtest | 33604 | 33605 | `rjot1p` |

The default Linux data directory is:

`~/.jotcoin/`

The wallet uses the standard `wallet.dat` database filename.

## Jotcoin Core

The source project provides the following application targets:

| Executable | Purpose |
|---|---|
| `jotcoind` | Full node daemon |
| `jotcoin-cli` | Command-line RPC client |
| `jotcoin-tx` | Transaction utility |
| `jotcoin-wallet` | Wallet utility |
| `jotcoin-qt` | Qt graphical wallet |

## Building from Source

Jotcoin Core is a C++17 project using Autotools.

A typical Linux build process is:

```bash
./autogen.sh
./configure --with-gui=qt5
make -j6
```

Required development dependencies include Boost, OpenSSL, libevent, Berkeley DB, and additional Qt dependencies for the graphical wallet.

Exact dependency versions and platform-specific build requirements should be verified before producing release binaries.

## License

See the repository's `LICENSE` file and applicable third-party copyright and attribution notices.

---

**JOTCOIN — DIGITAL BRONZE FOR THE QUANTUM AGE.**
