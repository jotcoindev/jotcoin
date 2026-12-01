# Jotcoin Core 1.0.0

Jotcoin Developers maintain two release variants from the same source revision. Both use the same C++ libraries, chain parameters and finalized genesis constants. Build each variant in a fresh source checkout or in a separate build directory with an unconfigured source tree.

| Variant | Installed programs | Configure options |
| --- | --- | --- |
| GUI wallet | `jotcoin-qt` | `--with-gui=qt5 --with-qrencode --without-daemon --without-utils --without-libs --disable-tests --disable-bench` |
| CLI/Daemon | `jotcoind`, `jotcoin-cli`, `jotcoin-tx`, `jotcoin-wallet` | `--with-gui=no --with-daemon --with-utils --without-libs --disable-tests --disable-bench` |

Pass `--enable-c++17` for both variants. Keep wallet support enabled in both variants. `jotcoin-qt` embeds node and wallet services. `jotcoin-wallet` is the existing wallet RPC client and connects to a running node. Build and stage each variant with `make` and `make install DESTDIR=/absolute/path/to/stage`. On Linux, include the Jotcoin desktop entry and matching icons from `contrib/debian` and `share/pixmaps` when assembling the GUI package. Stage distinct GUI and CLI/Daemon archives for each OS and architecture. Use an empty staging root per variant. Build dependencies for the CLI/Daemon variant without Qt or QR libraries (set `NO_QT=1` when using depends). Keep `COPYING` and applicable third-party notices with both variants.

The manual [release workflow](../.github/workflows/release.yml) builds two
variants on each supported runner. Ubuntu 22.04 x86-64 packages ELF binaries,
non-system shared libraries and the Qt XCB plugin. Windows x86-64 uses the
MSYS2 UCRT64 GCC toolchain, pinned Berkeley DB 5.3.28, and bundles imported
runtime DLLs and the Qt Windows plugin. macOS 15 arm64 uses Apple Clang and
Homebrew Qt 5. The Qt job deploys and ad hoc signs the application bundle.
There is no Developer ID signing or notarization in the workflow.

Linux produces `jotcoin-1.0.0-linux-x86_64-{qt,core}.tar.gz`.
Windows produces `jotcoin-1.0.0-windows-x86_64-{qt,core}.zip`.
macOS produces `jotcoin-1.0.0-macos-qt.zip` and
`jotcoin-1.0.0-macos-core.tar.gz`; `BUILD-PLATFORM.txt` identifies arm64.
The last job computes and verifies `SHA256SUMS.txt` against the six final
archive files and uploads them together. The workflow does not create a
GitHub Release.

## Toolchains and platform verification

The current Autotools and Libtool GUI configuration selects Qt5 Widgets, MOC, UIC and RCC, with QR support provided by libqrencode. Qt5.15 is the preferred foundation for initial releases. The coin uses per-pixel translucency, an elliptical window mask and native system moves when supported by Qt 5.15 and the compositor. On older Qt5 or a window system without native moves, Qt pointer events provide manual dragging. A platform that honors the window mask can still show a shaped window when full alpha composition is unavailable. The resize grip also has click-to-select presets.

Use pinned target toolchains, Qt packages and dependency versions when assembling platform releases. The checked-in depends configuration has older Qt and Darwin SDK recipes. It needs separate qualification from the system Qt5 build, especially on Apple Silicon. Qt6 migration requires an independent update of the existing Qt modules, APIs, build scripts, deployment tooling and tests.

- Linux x86_64 needs validation on X11 and a native Wayland desktop, with the desired glibc baseline and Qt platform plugins. WSLg is a separate graphics configuration.
- Windows x64 needs a native toolchain or the MinGW target, matching Qt platform libraries and independent GUI and headless packaging. Verify per-monitor DPI, taskbar restore, the frameless hit region, and shutdown through the Windows session.
- macOS x86_64 and arm64 need separate native builds with appropriate SDK deployment targets. The legacy cross-build recipe uses an Intel-era SDK. Verify bundle deployment, signing, notarization, the application menu, Retina rendering and native window behavior on each architecture.

## Release provenance and genesis

`configure.ac` defines version 1.0.0. The build generator emits `v1.0.0` when the source is clean and HEAD matches that exact release tag. An untagged or dirty build retains its revision, with a dirty suffix where appropriate. Builds from archives without tag metadata retain their commit or unknown-source marker. Publish only artifacts built from the authorized clean tag, with checksums and pinned dependencies. No tag, commit, workflow or release is created by these commands.

The workflow verifies the three fixed [genesis vectors](jotcoin-genesis.json) before it builds. It hashes exactly one fixed serialized header per network, checks the proof against the target and compares the values with the C++ constants. The workflow disables unit tests and benchmarks and never starts a node or searches for a nonce.

## GUI integration

The Qt entry point runs core initialization and shutdown on the existing worker thread. It owns the client and wallet models and passes them to the main window. The circular face is a Qt widget with cached device-pixel-ratio-aware artwork. Its elapsed-time rim animation applies only to the rim artwork. Native Qt controls and fixed radial coordinates keep the center stationary and keyboard accessible.

The main window remains the owner of wallet actions, URI handling, the client model, progress and shutdown UI, and the tray menu. The existing WalletFrame and WalletView pages live in a secondary native dialog. Send, Receive and Transactions open those pages directly. The coin menu reaches overview and synchronization details, denominations, options, security, backup, addresses, import, network controls, RPC tools and About.

The wallet model still handles preparation, fee and change selection, signing, commit and transaction notifications. ClientModel still supplies network and chain state. Address handling uses the existing Bech32m codec for current addresses and stores address-book and receive-request data in the Jotcoin wallet. The application starts with a separate data directory and wallet file. Monetary displays use integer jotoshi amounts across all four denominations.

## Startup splash

The splash and wallet draw the same copper coin geometry. The splash uses the official Jotcoin icon and shows the configured release version alongside build provenance when it differs. A translucent, frameless Qt window and an elliptical mask shape the splash. The text area uses logical pixels and wraps messages inside the coin, with a scrollable history for earlier updates.

The status text comes from the original Core initialization and progress signals and the loaded wallet’s progress signal. Updates are queued to Qt’s GUI thread in callback order. Block index and chainstate rebuilds publish their actual database phase through the same initialization callback. The splash closes when initialization returns and leaves the main window or existing shutdown/error UI to take over. Its window-close action continues to request safe shutdown during startup.

## Source audit

| Component | Integration boundary |
| --- | --- |
| Entry point, startup, shutdown | `src/qt/jotcoin.cpp` owns the worker, calls the existing initialization and shutdown APIs, builds Qt models after core startup, and handles signals from those services. |
| Main window and overview | `JotcoinGUI` owns actions, tray notifications, URI handoff and progress. The coin presents wallet and client state. The native overview remains available for watch-only balances and transaction preview. |
| Send and receive | `WalletModel` prepares and commits transactions through `CWallet`. The forms continue to own fee, change, confirmation and unlock behavior. Receive requests use the wallet keypool, the active network codec and QR rendering. |
| History and export | The existing transaction table, proxy, details and CSV paths continue to read wallet state via their model. |
| Client and peer state | `ClientModel` supplies connection count, processing source, chain height and model verification progress. The coin displays the local height without a network progress percentage when offline. |
| Options and diagnostics | `OptionsModel` persists normal settings, including display units. The RPC console and its executor retain access to the same RPC table, node information, peers and traffic views. |
| Security, backup, recovery | Existing passphrase dialogs call wallet encryption and unlock APIs. Backup uses the wallet backup API. Startup still selects or creates the wallet and retains the existing recovery options. |
| Assets and build | Qt5 MOC, UIC and RCC remain in the existing Autotools/Libtool targets. Runtime rendering uses Qt Widgets and Qt painting. Platform icon files and desktop metadata can be staged independently. |

Standalone message signing and verification still use the inherited compact-signature workflow. The underlying ML-DSA implementation does not support compact signing or public-key recovery.

## Source changes for the circular wallet

| Area | Files |
| --- | --- |
| Circular geometry, painting, window controls, navigation | `src/qt/coinface.{h,cpp}`, `src/qt/jotcoingui.{h,cpp}`, `src/qt/walletframe.cpp`, `src/qt/walletview.cpp` |
| Jotoshi display and settings | `src/qt/jotcoinunits.{h,cpp}`, `src/qt/optionsmodel.cpp` |
| Wallet address, URI and persistence integration | `src/utiladdress.{h,cpp}`, `src/wallet/{wallet,walletdb}.cpp`, `src/qt/{addresstablemodel,jotcoinaddressvalidator,coincontroldialog,guiutil,importkeysdialog,paymentserver,receivecoinsdialog,receiverequestdialog,sendcoinsdialog,transactiondesc,transactionrecord,walletmodel}.cpp`, `src/qt/walletmodel.h` |
| Branding and active resources | `src/qt/{askpassphrasedialog,networkstyle,openuridialog,overviewpage,splashscreen,utilitydialog}.cpp`, `src/qt/jotcoin.qrc`, `src/qt/forms/{coincontroldialog,helpmessagedialog,modaloverlay,overviewpage,paperwalletdialog,sendcoinsdialog,sendcoinsentry,signverifymessagedialog}.ui`, `src/qt/res/jotcoin-qt-res.rc`, `src/qt/res/icons/{jotcoin.icns,jotcoin.ico,jotcoin.png,paper_wallet.png}`, `share/pixmaps/jotcoin*` |
| Build and release metadata | `.gitignore`, `Makefile.am`, `src/Makefile.am`, `src/{Makefile.qt.include,Makefile.test.include,jotcoin-tx.cpp,clientversion.cpp}`, `share/genbuild.sh`, `share/qt/Info.plist.in` |
| Fixed genesis verification | `src/test/genesis_chainparams_tests.cpp`, `.github/scripts/verify-genesis.py` |
