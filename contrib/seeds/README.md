# Jotcoin seed nodes

Mainnet bootstrap hostnames are configured in `src/chainparams.cpp`.
The node resolves them at runtime and uses the default mainnet P2P port, 33600.
Testnet and regtest have no configured seeds.

To generate a fixed-seed header from IP addresses and ports in the
`nodes_main.txt` and `nodes_test.txt` input files, run from the repository root.

```sh
python3 contrib/seeds/generate-seeds.py contrib/seeds
```
