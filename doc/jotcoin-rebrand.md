# Phase 1 · Jotcoin Core v1.0.0 rebranding

> Historical record of the first rebranding phase. The filenames and verification status below describe that phase.


The native C++ source and Autotools targets use Jotcoin, JOT and Greek lowercase
iota (ι, U+03B9). GUI and CLI balances offer ι, mι, µι and jsh. All currency
display conversions retain the existing integer precision. The project’s five
programs are `jotcoind`, `jotcoin-cli`, `jotcoin-tx`, `jotcoin-wallet` and
`jotcoin-qt`. Core and PQ wallet cases are listed in the Core test build
manifest. Qt tests and benchmarks retain separate targets.

Qt source and class names, UI custom widgets, translation catalogs, resource
names and application identities were updated together. The circular main
window, embedded wallet views, splash, shutdown window and Qt signal paths
remain in the original implementation. The wallet title is Jotcoin Core —
Wallet. About identifies Jotcoin Developers and retains upstream attribution
and the MIT license. The wallet, splash, shutdown, tray and package artwork use the supplied Jotcoin logo. Version is
1.0.0.

## Address and data isolation

| Network | Native address | P2P | RPC | Wire magic |
| --- | --- | ---: | ---: | --- |
| Mainnet | `jot1p…` | 33600 | 33601 | `C3 4E 74 A1` |
| Testnet | `tjot1p…` | 33602 | 33603 | `C3 4E 74 B2` |
| Regtest | `rjot1p…` | 33604 | 33605 | `C3 4E 74 C4` |

Native generation and validation use Bech32m with the active network HRP.
The inputs to witness-program hashing and the transaction encodings remain
the same. QR requests use the current receiving addresses and the `jotcoin:`
URI scheme. Previous HRPs appear in negative test cases. The source contains
no compatibility decoder or migration for them. Native address-book records
use Jotcoin-specific record keys. Startup selects its own default data
directory and keeps the standard `wallet.dat` filename. No existing user wallet
or chain database was opened or changed.

## Static verification

- The complete bodies of all three genesis vector definitions matched the
  pre-edit source byte for byte, including block IDs, headers, coinbases, proof
  hashes, timestamps, nonces, roots and bits.
- Comparing the chain parameter source after normalizing the new project
  names and HRPs matched the pre-edit source. The historical genesis message
  and serialization code matched. The AuxPoW and subsidy implementation
  matched after normalizing branding and include names.
- Qt XML parsed, all 64 translation catalogs and their resource entries
  matched, and the Jotcoin source entries checked in the Autotools manifests
  resolved. `git diff --check` passed.
- The existing link library order and implementation source lists for
  `BlockMerkleRoot`, `base_blob<256>`, `CScriptWitness` and `CPubKey`
  were retained. Headless daemon, CLI and wallet client remain Qt-independent
  in their target definitions.
- Compilation and runtime tests have not been performed. Generated build
  files from the previous local build were retained. Use an unconfigured
  source tree when preparing release builds. Linux, Windows and macOS
  packaging and linking still require verification. The C++ PQ sources use
  C++17 features. The macOS SDK, Qt runtime deployment and Windows installer
  need independent platform qualification.

## Retained legacy references

Upstream copyrights and licenses remain verbatim. Historical previous-project
release notes, operator guides, engineering records and the earlier rename
inventory remain as historical documentation. Third-party code, Bitcoin
transaction terminology, inherited Base58 and script types, parent-chain
AuxPoW examples and test fixtures carry their original meaning. Asset names,
RPC interfaces, serialization tags and cryptographic domain separators preserve
protocol behavior. The historical genesis tool and its provenance comment are
outside the build. Pre-existing CI and publishing workflows were left for
separate release work. Ignored generated files and binaries may still contain
the old name and are not Jotcoin source or release artifacts.

## File moves

- `centcoin-logo.png` → `jotcoin-logo.png`
- `contrib/bitcoin-qt.pro` → `contrib/jotcoin-qt.pro`
- `contrib/centcoin-cli.bash-completion` → `contrib/jotcoin-cli.bash-completion`
- `contrib/centcoin-tx.bash-completion` → `contrib/jotcoin-tx.bash-completion`
- `contrib/centcoind.bash-completion` → `contrib/jotcoind.bash-completion`
- `contrib/debian/centcoin-qt.desktop` → `contrib/debian/jotcoin-qt.desktop`
- `contrib/debian/centcoin-qt.install` → `contrib/debian/jotcoin-qt.install`
- `contrib/debian/centcoin-qt.lintian-overrides` → `contrib/debian/jotcoin-qt.lintian-overrides`
- `contrib/debian/centcoin-qt.manpages` → `contrib/debian/jotcoin-qt.manpages`
- `contrib/debian/centcoin-qt.protocol` → `contrib/debian/jotcoin-qt.protocol`
- `contrib/debian/centcoin-tx.bash-completion` → `contrib/debian/jotcoin-tx.bash-completion`
- `contrib/debian/centcoin-tx.install` → `contrib/debian/jotcoin-tx.install`
- `contrib/debian/centcoin-tx.manpages` → `contrib/debian/jotcoin-tx.manpages`
- `contrib/debian/centcoind.bash-completion` → `contrib/debian/jotcoind.bash-completion`
- `contrib/debian/centcoind.examples` → `contrib/debian/jotcoind.examples`
- `contrib/debian/centcoind.install` → `contrib/debian/jotcoind.install`
- `contrib/debian/centcoind.lintian-overrides` → `contrib/debian/jotcoind.lintian-overrides`
- `contrib/debian/centcoind.manpages` → `contrib/debian/jotcoind.manpages`
- `contrib/debian/examples/centcoin.conf` → `contrib/debian/examples/jotcoin.conf`
- `contrib/init/centcoind.conf` → `contrib/init/jotcoind.conf`
- `contrib/init/centcoind.init` → `contrib/init/jotcoind.init`
- `contrib/init/centcoind.local.service` → `contrib/init/jotcoind.local.service`
- `contrib/init/centcoind.openrc` → `contrib/init/jotcoind.openrc`
- `contrib/init/centcoind.openrcconf` → `contrib/init/jotcoind.openrcconf`
- `contrib/init/centcoind.opt.service` → `contrib/init/jotcoind.opt.service`
- `contrib/init/centcoind.service` → `contrib/init/jotcoind.service`
- `contrib/init/org.centcoin.centcoind.plist` → `contrib/init/org.jotcoin.jotcoind.plist`
- `contrib/systemd/centcoind.service` → `contrib/systemd/jotcoind.service`
- `doc/centcoin-core-release.md` → `doc/jotcoin-core-release.md`
- `doc/centcoin-genesis.json` → `doc/jotcoin-genesis.json`
- `doc/man/centcoin-cli.1` → `doc/man/jotcoin-cli.1`
- `doc/man/centcoin-qt.1` → `doc/man/jotcoin-qt.1`
- `doc/man/centcoin-tx.1` → `doc/man/jotcoin-tx.1`
- `doc/man/centcoin-wallet.1` → `doc/man/jotcoin-wallet.1`
- `doc/man/centcoind.1` → `doc/man/jotcoind.1`
- `docker/Dockerfile.centcoind` → `docker/Dockerfile.jotcoind`
- `libcentcoinconsensus.pc.in` → `libjotcoinconsensus.pc.in`
- `share/dogecoin.conf` → `share/jotcoin.conf`
- `share/pixmaps/centcoin.ico` → `share/pixmaps/jotcoin.ico`
- `share/pixmaps/centcoin128.png` → `share/pixmaps/jotcoin128.png`
- `share/pixmaps/centcoin128.svg` → `share/pixmaps/jotcoin128.svg`
- `share/pixmaps/centcoin128.xpm` → `share/pixmaps/jotcoin128.xpm`
- `share/pixmaps/centcoin16.png` → `share/pixmaps/jotcoin16.png`
- `share/pixmaps/centcoin16.svg` → `share/pixmaps/jotcoin16.svg`
- `share/pixmaps/centcoin16.xpm` → `share/pixmaps/jotcoin16.xpm`
- `share/pixmaps/centcoin256.png` → `share/pixmaps/jotcoin256.png`
- `share/pixmaps/centcoin256.svg` → `share/pixmaps/jotcoin256.svg`
- `share/pixmaps/centcoin256.xpm` → `share/pixmaps/jotcoin256.xpm`
- `share/pixmaps/centcoin32.png` → `share/pixmaps/jotcoin32.png`
- `share/pixmaps/centcoin32.svg` → `share/pixmaps/jotcoin32.svg`
- `share/pixmaps/centcoin32.xpm` → `share/pixmaps/jotcoin32.xpm`
- `share/pixmaps/centcoin64.png` → `share/pixmaps/jotcoin64.png`
- `share/pixmaps/centcoin64.svg` → `share/pixmaps/jotcoin64.svg`
- `share/pixmaps/centcoin64.xpm` → `share/pixmaps/jotcoin64.xpm`
- `src/bench/bench_centcoin_blocks.cpp` → `src/bench/bench_jotcoin_blocks.cpp`
- `src/centcoin-cli-res.rc` → `src/jotcoin-cli-res.rc`
- `src/centcoin-cli.cpp` → `src/jotcoin-cli.cpp`
- `src/centcoin-fees.cpp` → `src/jotcoin-fees.cpp`
- `src/centcoin-fees.h` → `src/jotcoin-fees.h`
- `src/centcoin-tx-res.rc` → `src/jotcoin-tx-res.rc`
- `src/centcoin-tx.cpp` → `src/jotcoin-tx.cpp`
- `src/centcoin.cpp` → `src/jotcoin.cpp`
- `src/centcoin.h` → `src/jotcoin.h`
- `src/centcoin_genesis_vectors.h` → `src/jotcoin_genesis_vectors.h`
- `src/centcoind-res.rc` → `src/jotcoind-res.rc`
- `src/centcoind.cpp` → `src/jotcoind.cpp`
- `src/qt/bitcoin.qrc` → `src/qt/jotcoin.qrc`
- `src/qt/bitcoin_locale.qrc` → `src/qt/jotcoin_locale.qrc`
- `src/qt/bitcoinaddressvalidator.cpp` → `src/qt/jotcoinaddressvalidator.cpp`
- `src/qt/bitcoinaddressvalidator.h` → `src/qt/jotcoinaddressvalidator.h`
- `src/qt/bitcoinamountfield.cpp` → `src/qt/jotcoinamountfield.cpp`
- `src/qt/bitcoinamountfield.h` → `src/qt/jotcoinamountfield.h`
- `src/qt/bitcoingui.cpp` → `src/qt/jotcoingui.cpp`
- `src/qt/bitcoingui.h` → `src/qt/jotcoingui.h`
- `src/qt/bitcoinstrings.cpp` → `src/qt/jotcoinstrings.cpp`
- `src/qt/bitcoinunits.cpp` → `src/qt/jotcoinunits.cpp`
- `src/qt/bitcoinunits.h` → `src/qt/jotcoinunits.h`
- `src/qt/centcoin.cpp` → `src/qt/jotcoin.cpp`
- `src/qt/locale/bitcoin_af.ts` → `src/qt/locale/jotcoin_af.ts`
- `src/qt/locale/bitcoin_af_ZA.ts` → `src/qt/locale/jotcoin_af_ZA.ts`
- `src/qt/locale/bitcoin_ar.ts` → `src/qt/locale/jotcoin_ar.ts`
- `src/qt/locale/bitcoin_be_BY.ts` → `src/qt/locale/jotcoin_be_BY.ts`
- `src/qt/locale/bitcoin_bg.ts` → `src/qt/locale/jotcoin_bg.ts`
- `src/qt/locale/bitcoin_ca.ts` → `src/qt/locale/jotcoin_ca.ts`
- `src/qt/locale/bitcoin_cs.ts` → `src/qt/locale/jotcoin_cs.ts`
- `src/qt/locale/bitcoin_cy.ts` → `src/qt/locale/jotcoin_cy.ts`
- `src/qt/locale/bitcoin_da.ts` → `src/qt/locale/jotcoin_da.ts`
- `src/qt/locale/bitcoin_de.ts` → `src/qt/locale/jotcoin_de.ts`
- `src/qt/locale/bitcoin_el.ts` → `src/qt/locale/jotcoin_el.ts`
- `src/qt/locale/bitcoin_en.ts` → `src/qt/locale/jotcoin_en.ts`
- `src/qt/locale/bitcoin_en_GB.ts` → `src/qt/locale/jotcoin_en_GB.ts`
- `src/qt/locale/bitcoin_eo.ts` → `src/qt/locale/jotcoin_eo.ts`
- `src/qt/locale/bitcoin_es.ts` → `src/qt/locale/jotcoin_es.ts`
- `src/qt/locale/bitcoin_et.ts` → `src/qt/locale/jotcoin_et.ts`
- `src/qt/locale/bitcoin_eu_ES.ts` → `src/qt/locale/jotcoin_eu_ES.ts`
- `src/qt/locale/bitcoin_fa.ts` → `src/qt/locale/jotcoin_fa.ts`
- `src/qt/locale/bitcoin_fi.ts` → `src/qt/locale/jotcoin_fi.ts`
- `src/qt/locale/bitcoin_fr.ts` → `src/qt/locale/jotcoin_fr.ts`
- `src/qt/locale/bitcoin_fr_CA.ts` → `src/qt/locale/jotcoin_fr_CA.ts`
- `src/qt/locale/bitcoin_gl.ts` → `src/qt/locale/jotcoin_gl.ts`
- `src/qt/locale/bitcoin_he.ts` → `src/qt/locale/jotcoin_he.ts`
- `src/qt/locale/bitcoin_hi_IN.ts` → `src/qt/locale/jotcoin_hi_IN.ts`
- `src/qt/locale/bitcoin_hr.ts` → `src/qt/locale/jotcoin_hr.ts`
- `src/qt/locale/bitcoin_hu.ts` → `src/qt/locale/jotcoin_hu.ts`
- `src/qt/locale/bitcoin_id_ID.ts` → `src/qt/locale/jotcoin_id_ID.ts`
- `src/qt/locale/bitcoin_it.ts` → `src/qt/locale/jotcoin_it.ts`
- `src/qt/locale/bitcoin_ja.ts` → `src/qt/locale/jotcoin_ja.ts`
- `src/qt/locale/bitcoin_ka.ts` → `src/qt/locale/jotcoin_ka.ts`
- `src/qt/locale/bitcoin_kk_KZ.ts` → `src/qt/locale/jotcoin_kk_KZ.ts`
- `src/qt/locale/bitcoin_ko_KR.ts` → `src/qt/locale/jotcoin_ko_KR.ts`
- `src/qt/locale/bitcoin_ku_IQ.ts` → `src/qt/locale/jotcoin_ku_IQ.ts`
- `src/qt/locale/bitcoin_ky.ts` → `src/qt/locale/jotcoin_ky.ts`
- `src/qt/locale/bitcoin_la.ts` → `src/qt/locale/jotcoin_la.ts`
- `src/qt/locale/bitcoin_lt.ts` → `src/qt/locale/jotcoin_lt.ts`
- `src/qt/locale/bitcoin_lv_LV.ts` → `src/qt/locale/jotcoin_lv_LV.ts`
- `src/qt/locale/bitcoin_mk_MK.ts` → `src/qt/locale/jotcoin_mk_MK.ts`
- `src/qt/locale/bitcoin_mn.ts` → `src/qt/locale/jotcoin_mn.ts`
- `src/qt/locale/bitcoin_ms_MY.ts` → `src/qt/locale/jotcoin_ms_MY.ts`
- `src/qt/locale/bitcoin_nb.ts` → `src/qt/locale/jotcoin_nb.ts`
- `src/qt/locale/bitcoin_ne.ts` → `src/qt/locale/jotcoin_ne.ts`
- `src/qt/locale/bitcoin_nl.ts` → `src/qt/locale/jotcoin_nl.ts`
- `src/qt/locale/bitcoin_pam.ts` → `src/qt/locale/jotcoin_pam.ts`
- `src/qt/locale/bitcoin_pl.ts` → `src/qt/locale/jotcoin_pl.ts`
- `src/qt/locale/bitcoin_pt_BR.ts` → `src/qt/locale/jotcoin_pt_BR.ts`
- `src/qt/locale/bitcoin_pt_PT.ts` → `src/qt/locale/jotcoin_pt_PT.ts`
- `src/qt/locale/bitcoin_ro.ts` → `src/qt/locale/jotcoin_ro.ts`
- `src/qt/locale/bitcoin_ru.ts` → `src/qt/locale/jotcoin_ru.ts`
- `src/qt/locale/bitcoin_sk.ts` → `src/qt/locale/jotcoin_sk.ts`
- `src/qt/locale/bitcoin_sl_SI.ts` → `src/qt/locale/jotcoin_sl_SI.ts`
- `src/qt/locale/bitcoin_sq.ts` → `src/qt/locale/jotcoin_sq.ts`
- `src/qt/locale/bitcoin_sr.ts` → `src/qt/locale/jotcoin_sr.ts`
- `src/qt/locale/bitcoin_sr@latin.ts` → `src/qt/locale/jotcoin_sr@latin.ts`
- `src/qt/locale/bitcoin_sv.ts` → `src/qt/locale/jotcoin_sv.ts`
- `src/qt/locale/bitcoin_ta.ts` → `src/qt/locale/jotcoin_ta.ts`
- `src/qt/locale/bitcoin_th_TH.ts` → `src/qt/locale/jotcoin_th_TH.ts`
- `src/qt/locale/bitcoin_tr.ts` → `src/qt/locale/jotcoin_tr.ts`
- `src/qt/locale/bitcoin_uk.ts` → `src/qt/locale/jotcoin_uk.ts`
- `src/qt/locale/bitcoin_ur_PK.ts` → `src/qt/locale/jotcoin_ur_PK.ts`
- `src/qt/locale/bitcoin_uz@Cyrl.ts` → `src/qt/locale/jotcoin_uz@Cyrl.ts`
- `src/qt/locale/bitcoin_vi.ts` → `src/qt/locale/jotcoin_vi.ts`
- `src/qt/locale/bitcoin_zh_CN.ts` → `src/qt/locale/jotcoin_zh_CN.ts`
- `src/qt/locale/bitcoin_zh_TW.ts` → `src/qt/locale/jotcoin_zh_TW.ts`
- `src/qt/res/centcoin-qt-res.rc` → `src/qt/res/jotcoin-qt-res.rc`
- `src/qt/res/icons/centcoin.icns` → `src/qt/res/icons/jotcoin.icns`
- `src/qt/res/icons/centcoin.ico` → `src/qt/res/icons/jotcoin.ico`
- `src/qt/res/icons/centcoin.png` → `src/qt/res/icons/jotcoin.png`
- `src/script/centcoinconsensus.cpp` → `src/script/jotcoinconsensus.cpp`
- `src/script/centcoinconsensus.h` → `src/script/jotcoinconsensus.h`
- `src/test/centcoin_tests.cpp` → `src/test/jotcoin_tests.cpp`
