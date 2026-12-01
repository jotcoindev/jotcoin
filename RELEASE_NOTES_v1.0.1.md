# Jotcoin Core v1.0.1

Jotcoin Core v1.0.1 updates wallet pricing and block-template policy for future large ML-DSA-44 payments.

- The standard mining lane remains 200,000 weight units. The default bulk rate is now 10 jotoshi/vB (0.00010000 JOT per 1,000 virtual bytes). The ordinary wallet rate remains 5 jotoshi/vB and the relay and mining floors remain 1 jotoshi/vB.
- The wallet prices payments using estimated signed virtual size. The graphical wallet displays the total bulk fee and asks for approval before signing. It checks the signed transaction's fee and size before sending.
- RPC users can authorize a maximum absolute bulk fee in JOT with the optional `maxbulkfee` argument to `sendtoaddress` and `sendmany`. If approval is required, the RPC reports the quote so the caller can decide whether to authorize it.
- Pool operators should review explicit mining overrides. Set `blockbulktxfee=0.00010000` and retain `blocklaneweight=200000` to use the new policy. The same assembler settings apply to standard and AuxPoW templates.

Consensus rules, block limits, network parameters, the P2P protocol version, and emission are unchanged. No fork is required.
