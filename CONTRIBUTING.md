# Contributing to Jotcoin Core

Follow the existing C++ style in [the developer notes](doc/developer-notes.md).
Keep changes focused and describe their behavior and verification in the pull
request. Document changes to configuration, wallet behavior or platform support.

The [release build guide](doc/jotcoin-core-release.md) describes the C++17
Autotools build and separate Qt and Core archives. Build and test changes
in an isolated data directory. Never run a miner in GitHub Actions.

Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).
Jotcoin Core and its inherited code are distributed under the terms in
[COPYING](COPYING) and the relevant upstream license notices.
