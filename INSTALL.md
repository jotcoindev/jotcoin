# Installing Jotcoin Core 1.0.0

Jotcoin Core uses native C++ and the existing Autotools and Libtool build. The
[release build guide](doc/jotcoin-core-release.md) lists headless and Qt5
configuration options, packaging inputs and platform qualification steps.

Use a fresh source checkout or an unconfigured source tree and a separate build
directory. When you are ready to compile, run `./autogen.sh` from the source
tree, then configure the desired targets. Use a C++17 compiler and pass `--enable-c++17` when configuring. Headless builds use `--with-gui=no`.
Qt wallet builds use `--with-gui=qt5 --with-qrencode`. The installed tools are
`jotcoind`, `jotcoin-cli`, `jotcoin-tx`, `jotcoin-wallet` and `jotcoin-qt`
when their targets are enabled.

| System | Default data directory |
| --- | --- |
| Linux | `~/.jotcoin` |
| macOS | `~/Library/Application Support/Jotcoin` |
| Windows | `%APPDATA%\Jotcoin` |

The application uses `jotcoin.conf`, `jotcoin.pid`, `jotcoin.log` and
`wallet.dat`. Testnet and regtest have separate `testnet` and `regtest`
subdirectories. Use a fresh directory when setting `-datadir` explicitly.
Older project directories and wallets are outside the Jotcoin startup path.

With a Jotcoin node running and its wallet enabled, `jotcoin-cli getnewaddress`
returns a native ML-DSA-44 receiving address. Mainnet uses `jot1p`, testnet
`tjot1p` and regtest `rjot1p`. Payment links use the `jotcoin:` scheme.
