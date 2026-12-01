# Copyright (c) 2013-2016 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

DIST_SUBDIRS = univalue

AM_LDFLAGS = $(PTHREAD_CFLAGS) $(LIBTOOL_LDFLAGS) $(HARDENED_LDFLAGS)
AM_CXXFLAGS = $(HARDENED_CXXFLAGS) $(ERROR_CXXFLAGS)
CXXFLAGS += -std=c++17
AM_CPPFLAGS = $(HARDENED_CPPFLAGS)
EXTRA_LIBRARIES =

include univalue/sources.mk

noinst_LIBRARIES =
if EMBEDDED_UNIVALUE
LIBUNIVALUE = libjotcoin_univalue.a
noinst_LIBRARIES += libjotcoin_univalue.a
libjotcoin_univalue_a_SOURCES = $(UNIVALUE_LIB_SOURCES_INT) $(UNIVALUE_LIB_HEADERS_INT) $(UNIVALUE_DIST_HEADERS_INT)
libjotcoin_univalue_a_CPPFLAGS = $(AM_CPPFLAGS) $(UNIVALUE_CFLAGS)
else
LIBUNIVALUE = $(UNIVALUE_LIBS)
endif

# secp256k1 REMOVED (June 2026) — all crypto uses ML-DSA-44 (Dilithium)
# See SOQ-SECP-001 in SECURITY_ISSUE_REGISTRY.md

BITCOIN_CONFIG_INCLUDES=-I$(builddir)/config
BITCOIN_INCLUDES=-I$(builddir) -I$(builddir)/obj $(BDB_CPPFLAGS) $(BOOST_CPPFLAGS) $(LEVELDB_CPPFLAGS) $(CRYPTO_CFLAGS) $(SSL_CFLAGS)


BITCOIN_INCLUDES += $(UNIVALUE_CFLAGS)

LIBJOTCOIN_SERVER=libjotcoin_server.a
LIBJOTCOIN_COMMON=libjotcoin_common.a
LIBJOTCOIN_CONSENSUS=libjotcoin_consensus.a
LIBJOTCOIN_CLI=libjotcoin_cli.a
LIBJOTCOIN_UTIL=libjotcoin_util.a
LIBJOTCOIN_CRYPTO=crypto/libjotcoin_crypto.a
LIBJOTCOINQT=qt/libjotcoinqt.a


if ENABLE_ZMQ
LIBJOTCOIN_ZMQ=libjotcoin_zmq.a
endif
if BUILD_BITCOIN_LIBS
LIBJOTCOINCONSENSUS=libjotcoinconsensus.la
endif
if ENABLE_WALLET
LIBJOTCOIN_WALLET=libjotcoin_wallet.a
endif



# Make is not made aware of per-object dependencies to avoid limiting building parallelization
# But to build the less dependent modules first, we manually select their order here:
EXTRA_LIBRARIES += \
  $(LIBJOTCOIN_CRYPTO) \
  $(LIBJOTCOIN_UTIL) \
  $(LIBJOTCOIN_COMMON) \
  $(LIBJOTCOIN_CONSENSUS) \
  $(LIBJOTCOIN_SERVER) \
  $(LIBJOTCOIN_CLI) \
  $(LIBJOTCOIN_WALLET) \
  $(LIBJOTCOIN_ZMQ)

lib_LTLIBRARIES = $(LIBJOTCOINCONSENSUS)

bin_PROGRAMS =
noinst_PROGRAMS =
TESTS =
BENCHMARKS =

if BUILD_BITCOIND
  bin_PROGRAMS += jotcoind
endif

if BUILD_BITCOIN_UTILS
  bin_PROGRAMS += jotcoin-cli jotcoin-tx jotcoin-wallet
endif

.PHONY: FORCE check-symbols check-security
# bitcoin core #
BITCOIN_CORE_H = \
  addrdb.h \
  addrman.h \
  attributes.h \
  auxpow.h \
  base58.h \
  bech32.h \
  bloom.h \
  blockencodings.h \
  chain.h \
  chainparams.h \
  chainparamsbase.h \
  jotcoin_genesis_vectors.h \
  checkpoints.h \
  checkqueue.h \
  clientversion.h \
  coins.h \
  compat.h \
  compat/byteswap.h \
  compat/endian.h \
  compat/sanity.h \
  compressor.h \
  consensus/consensus.h \
  core_io.h \
  core_memusage.h \
  cuckoocache.h \
  jotcoin.cpp \
  jotcoin.h \
  jotcoin-fees.cpp \
  jotcoin-fees.h \
  fs.h \
  httprpc.h \
  httpserver.h \
  indirectmap.h \
  init.h \
  key.h \
  keystore.h \
  dbwrapper.h \
  memusage.h \
  merkleblock.h \
  miner.h \
  net.h \
  net_processing.h \
  netaddress.h \
  netbase.h \
  netmessagemaker.h \
  noui.h \
  policy/fees.h \
  policy/policy.h \
  policy/rbf.h \
  pow.h \
  primitives/block.h \
  primitives/pureheader.h \
  protocol.h \
  random.h \
  reverselock.h \
  rpc/auxcache.h \
  rpc/blockchain.h \
  rpc/client.h \
  rpc/mining.h \
  rpc/protocol.h \
  rpc/server.h \
  rpc/register.h \
  scheduler.h \
  script/sigcache.h \
  script/sign.h \
  script/standard.h \
  script/ismine.h \
  streams.h \
  support/allocators/secure.h \
  support/allocators/zeroafterfree.h \
  support/cleanse.h \
  support/events.h \
  support/experimental.h \
  support/lockedpool.h \
  sync.h \
  threadsafety.h \
  threadinterrupt.h \
  timedata.h \
  torcontrol.h \
  txdb.h \
  txmempool.h \
  txrequest.h \
  ui_interface.h \
  undo.h \
  util.h \
  utiladdress.h \
  utilmemory.h \
  utilmoneystr.h \
  utiltime.h \
  utilstring.h \
  validation.h \
  validationinterface.h \
  versionbits.h \
  wallet/coincontrol.h \
  wallet/crypter.h \
  wallet/db.h \
  wallet/rpcutil.h \
  wallet/rpcwallet.h \
  wallet/wallet.h \
  wallet/walletdb.h \
  wallet/pqwallet/pqaddress.h \
  wallet/pqwallet/pqaggregation.h \
  wallet/pqwallet/pqcoinselection.h \
  wallet/pqwallet/pqcost.h \
  wallet/pqwallet/pqcrypto.h \
  wallet/pqwallet/pqderive.h \
  wallet/pqwallet/pqfee.h \
  wallet/pqwallet/pqkeys.h \
  wallet/pqwallet/pqtransaction.h \
  wallet/pqwallet/pqwallet.h \
  wallet/pqwallet/rpc_pqwallet.h \
  wallet/rpcusdsoq.h \
  warnings.h \
  zmq/zmqabstractnotifier.h \
  zmq/zmqconfig.h\
  zmq/zmqnotificationinterface.h \
  zmq/zmqpublishnotifier.h


obj/build.h: FORCE
	@$(MKDIR_P) $(builddir)/obj
	@"$(top_srcdir)/share/genbuild.sh" "$(abs_top_builddir)/src/obj/build.h" \
	  "$(abs_top_srcdir)" "$(PACKAGE_VERSION)"
libjotcoin_util_a-clientversion.$(OBJEXT): obj/build.h

# server: shared between jotcoind and jotcoin-qt
libjotcoin_server_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES) $(MINIUPNPC_CPPFLAGS) $(EVENT_CFLAGS) $(EVENT_PTHREADS_CFLAGS)
libjotcoin_server_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_server_a_SOURCES = \
  addrman.cpp \
  addrdb.cpp \
  bloom.cpp \
  blockencodings.cpp \
  chain.cpp \
  checkpoints.cpp \
  httprpc.cpp \
  httpserver.cpp \
  init.cpp \
  dbwrapper.cpp \
  merkleblock.cpp \
  miner.cpp \
  net.cpp \
  net_processing.cpp \
  noui.cpp \
  policy/fees.cpp \
  policy/policy.cpp \
  pat/keys.cpp \
  pat/randombytes.cpp \
  pow.cpp \
  rest.cpp \
  rpc/auxcache.cpp \
  rpc/auxpow.cpp \
  rpc/blockchain.cpp \
  rpc/mining.cpp \
  rpc/misc.cpp \
  rpc/net.cpp \
  rpc/pat.cpp \
  rpc/privacy.cpp \
  rpc/batch.cpp \
  rpc/usdsoq.cpp \
  rpc/rawtransaction.cpp \
  rpc/server.cpp \
  script/sigcache.cpp \
  script/ismine.cpp \
  timedata.cpp \
  torcontrol.cpp \
  txdb.cpp \
  txmempool.cpp \
  txrequest.cpp \
  ui_interface.cpp \
  validation.cpp \
  validationinterface.cpp \
  versionbits.cpp \
  crypto/latticebp/stealth_address.cpp \
  crypto/latticebp/stealth_address.h \
  crypto/latticebp/capi.cpp \
  crypto/latticebp/capi.h \
  $(BITCOIN_CORE_H)

if ENABLE_ZMQ
libjotcoin_zmq_a_CPPFLAGS = $(BITCOIN_INCLUDES) $(ZMQ_CFLAGS)
libjotcoin_zmq_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_zmq_a_SOURCES = \
  zmq/zmqabstractnotifier.cpp \
  zmq/zmqnotificationinterface.cpp \
  zmq/zmqpublishnotifier.cpp
endif


# wallet: shared between jotcoind and jotcoin-qt, but only linked
# when wallet enabled
libjotcoin_wallet_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
libjotcoin_wallet_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_wallet_a_SOURCES = \
  wallet/crypter.cpp \
  wallet/db.cpp \
  wallet/rpcdump.cpp \
  wallet/rpcutil.cpp \
  wallet/rpcwallet.cpp \
  wallet/wallet.cpp \
  wallet/walletdb.cpp \
  wallet/pqwallet/pqwallet.cpp \
  wallet/pqwallet/pqcoinselection.cpp \
  wallet/pqwallet/pqcrypto.cpp \
  wallet/pqwallet/pqderive.cpp \
  wallet/pqwallet/pqfee.cpp \
  wallet/pqwallet/rpc_pqwallet.cpp \
  wallet/rpcusdsoq.cpp \
  policy/rbf.cpp \
  $(BITCOIN_CORE_H)

# crypto primitives library
crypto_libjotcoin_crypto_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_CONFIG_INCLUDES)
crypto_libjotcoin_crypto_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
crypto_libjotcoin_crypto_a_SOURCES = \
  crypto/aes.cpp \
  crypto/aes.h \
  crypto/chacha20.h \
  crypto/chacha20.cpp \
  crypto/common.h \
  crypto/binius64/field.cpp \
  crypto/binius64/field.h \
  crypto/hmac_sha256.cpp \
  crypto/hmac_sha256.h \
  crypto/hmac_sha512.cpp \
  crypto/hmac_sha512.h \
  crypto/ripemd160.cpp \
  crypto/ripemd160.h \
  crypto/scrypt.cpp \
  crypto/scrypt.h \
  crypto/sha1.cpp \
  crypto/sha1.h \
  crypto/sha256.cpp \
  crypto/sha256.h \
  crypto/sha512.cpp \
  crypto/sha512.h \
  crypto/sha3.cpp \
  crypto/sha3.h \
  crypto/blake2b.cpp \
  crypto/blake2b.h \
  crypto/dilithium/sign.c \
  crypto/dilithium/packing.c \
  crypto/dilithium/polyvec.c \
  crypto/dilithium/poly.c \
  crypto/dilithium/ntt.c \
  crypto/dilithium/reduce.c \
  crypto/dilithium/rounding.c \
  crypto/dilithium/symmetric-shake.c \
  crypto/dilithium/fips202.c \
  crypto/dilithium/randombytes.c

# only include SSE2 scrypt sources if USE_SCRYPT_SSE2 is defined
if USE_SCRYPT_SSE2
crypto_libjotcoin_crypto_a_SOURCES += crypto/scrypt-sse2.cpp
endif

# consensus: shared between all executables that validate any consensus rules.
libjotcoin_consensus_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
libjotcoin_consensus_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_consensus_a_SOURCES = \
  amount.h \
  arith_uint256.cpp \
  arith_uint256.h \
  consensus/merkle.cpp \
  consensus/merkle.h \
  consensus/params.h \
  consensus/block_accumulator.cpp \
  consensus/block_accumulator.h \
  consensus/pat_attestation.cpp \
  consensus/pat_attestation.h \
  consensus/usdsoq.cpp \
  consensus/usdsoq.h \
  consensus/btcsoq.cpp \
  consensus/btcsoq.h \
  consensus/validation.h \
  hash.cpp \
  hash.h \
  prevector.h \
  primitives/block.cpp \
  primitives/block.h \
  primitives/pureheader.cpp \
  primitives/pureheader.h \
  primitives/transaction.cpp \
  primitives/transaction.h \
  pubkey.cpp \
  pubkey.h \
  script/jotcoinconsensus.cpp \
  script/interpreter.cpp \
  script/interpreter.h \
  script/script.cpp \
  script/script.h \
  script/script_error.cpp \
  script/script_error.h \
  crypto/binius/commitment.cpp \
  crypto/latticefold/verifier.cpp \
  crypto/latticefold/verifier.h \
  crypto/latticebp/commitment.cpp \
  crypto/latticebp/commitment.h \
  crypto/latticebp/range_proof.cpp \
  crypto/latticebp/range_proof.h \
  crypto/latticebp/ring_signature.cpp \
  crypto/latticebp/ring_signature.h \
  crypto/pat/logarithmic.cpp \
  crypto/pat/logarithmic.h \
  serialize.h \
  tinyformat.h \
  uint256.cpp \
  uint256.h \
  utilstrencodings.cpp \
  utilstrencodings.h \
  version.h

# common: shared between jotcoind, and jotcoin-qt and non-server tools
libjotcoin_common_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
libjotcoin_common_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_common_a_SOURCES = \
  amount.cpp \
  arith_uint256.cpp \
  auxpow.cpp \
  base58.cpp \
  bech32.cpp \
  chainparams.cpp \
  coins.cpp \
  compressor.cpp \
  core_read.cpp \
  core_write.cpp \
  key.cpp \
  keystore.cpp \
  netaddress.cpp \
  netbase.cpp \
  primitives/block.cpp \
  primitives/pureheader.cpp \
  primitives/transaction.cpp \
  protocol.cpp \
  scheduler.cpp \
  script/sign.cpp \
  script/standard.cpp \
  utiladdress.cpp \
  warnings.cpp \
  $(BITCOIN_CORE_H)

# util: shared between all executables.
# This library *must* be included to make sure that the glibc
# backward-compatibility objects and their sanity checks are linked.
libjotcoin_util_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
libjotcoin_util_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_util_a_SOURCES = \
  support/lockedpool.cpp \
  chainparamsbase.cpp \
  clientversion.cpp \
  compat/glibc_sanity.cpp \
  compat/glibcxx_sanity.cpp \
  compat/strnlen.cpp \
  fs.cpp \
  random.cpp \
  rpc/protocol.cpp \
  support/cleanse.cpp \
  sync.cpp \
  threadinterrupt.cpp \
  util.cpp \
  utilmoneystr.cpp \
  utilstrencodings.cpp \
  utiltime.cpp \
  $(BITCOIN_CORE_H)

if GLIBC_BACK_COMPAT

libjotcoin_util_a_SOURCES += compat/glibc_compat.cpp
AM_LDFLAGS += $(COMPAT_LDFLAGS)

endif

# cli: shared between jotcoin-cli and jotcoin-qt
libjotcoin_cli_a_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
libjotcoin_cli_a_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
libjotcoin_cli_a_SOURCES = \
  rpc/client.cpp \
  $(BITCOIN_CORE_H)

nodist_libjotcoin_util_a_SOURCES = $(srcdir)/obj/build.h
#

# jotcoind binary #
jotcoind_SOURCES = jotcoind.cpp
jotcoind_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
jotcoind_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
jotcoind_LDFLAGS = $(RELDFLAGS) $(AM_LDFLAGS) $(LIBTOOL_APP_LDFLAGS)

if TARGET_WINDOWS
jotcoind_SOURCES += jotcoind-res.rc
endif

jotcoind_LDADD = \
  $(LIBJOTCOIN_SERVER) \
  $(LIBJOTCOIN_COMMON) \
  $(LIBUNIVALUE) \
  $(LIBJOTCOIN_UTIL) \
  $(LIBJOTCOIN_WALLET) \
  $(LIBJOTCOIN_ZMQ) \
  $(LIBJOTCOIN_CONSENSUS) \
  $(LIBJOTCOIN_CRYPTO) \
  $(LIBLEVELDB) \
  $(LIBLEVELDB_SSE42) \
  $(LIBMEMENV)

jotcoind_LDADD += $(BOOST_LIBS) $(BDB_LIBS) $(SSL_LIBS) $(CRYPTO_LIBS) $(MINIUPNPC_LIBS) $(EVENT_PTHREADS_LIBS) $(EVENT_LIBS) $(ZMQ_LIBS)

# jotcoin-cli binary #
jotcoin_cli_SOURCES = jotcoin-cli.cpp
jotcoin_cli_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES) $(EVENT_CFLAGS)
jotcoin_cli_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
jotcoin_cli_LDFLAGS = $(RELDFLAGS) $(AM_LDFLAGS) $(LIBTOOL_APP_LDFLAGS)

if TARGET_WINDOWS
jotcoin_cli_SOURCES += jotcoin-cli-res.rc
endif

jotcoin_cli_LDADD = \
  $(LIBJOTCOIN_CLI) \
  $(LIBUNIVALUE) \
  $(LIBJOTCOIN_UTIL) \
  $(LIBJOTCOIN_CRYPTO)

jotcoin_cli_LDADD += $(BOOST_LIBS) $(SSL_LIBS) $(CRYPTO_LIBS) $(EVENT_LIBS)
jotcoin_wallet_SOURCES = jotcoin-cli.cpp
jotcoin_wallet_CPPFLAGS = $(jotcoin_cli_CPPFLAGS) -DJOTCOIN_WALLET_CLIENT
jotcoin_wallet_CXXFLAGS = $(jotcoin_cli_CXXFLAGS)
jotcoin_wallet_LDFLAGS = $(jotcoin_cli_LDFLAGS)
jotcoin_wallet_LDADD = $(jotcoin_cli_LDADD)
#

# bitcoin-tx binary #
jotcoin_tx_SOURCES = jotcoin-tx.cpp
jotcoin_tx_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES)
jotcoin_tx_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)
jotcoin_tx_LDFLAGS = $(RELDFLAGS) $(AM_LDFLAGS) $(LIBTOOL_APP_LDFLAGS)

if TARGET_WINDOWS
jotcoin_tx_SOURCES += jotcoin-tx-res.rc
endif

jotcoin_tx_LDADD = \
  $(LIBUNIVALUE) \
  $(LIBJOTCOIN_COMMON) \
  $(LIBJOTCOIN_CONSENSUS) \
  $(LIBJOTCOIN_UTIL) \
  $(LIBJOTCOIN_CRYPTO)

jotcoin_tx_LDADD += $(BOOST_LIBS) $(CRYPTO_LIBS)
#

# jotcoinconsensus library #
if BUILD_BITCOIN_LIBS
include_HEADERS = script/jotcoinconsensus.h
libjotcoinconsensus_la_SOURCES = $(crypto_libjotcoin_crypto_a_SOURCES) $(libjotcoin_consensus_a_SOURCES)

if GLIBC_BACK_COMPAT
  libjotcoinconsensus_la_SOURCES += compat/glibc_compat.cpp
endif

libjotcoinconsensus_la_LDFLAGS = $(AM_LDFLAGS) -no-undefined $(RELDFLAGS)
libjotcoinconsensus_la_LIBADD =
libjotcoinconsensus_la_CPPFLAGS = $(AM_CPPFLAGS) $(BITCOIN_INCLUDES) -I$(builddir)/obj -DBUILD_BITCOIN_INTERNAL
libjotcoinconsensus_la_CXXFLAGS = $(AM_CXXFLAGS) $(PIE_FLAGS)

endif
#

CTAES_DIST =  crypto/ctaes/bench.c
CTAES_DIST += crypto/ctaes/ctaes.c
CTAES_DIST += crypto/ctaes/ctaes.h
CTAES_DIST += crypto/ctaes/README.md
CTAES_DIST += crypto/ctaes/test.c

CLEANFILES = $(EXTRA_LIBRARIES)

CLEANFILES += *.gcda *.gcno
CLEANFILES += compat/*.gcda compat/*.gcno
CLEANFILES += consensus/*.gcda consensus/*.gcno
CLEANFILES += crypto/*.gcda crypto/*.gcno
CLEANFILES += policy/*.gcda policy/*.gcno
CLEANFILES += primitives/*.gcda primitives/*.gcno
CLEANFILES += script/*.gcda script/*.gcno
CLEANFILES += support/*.gcda support/*.gcno
CLEANFILES += univalue/*.gcda univalue/*.gcno
CLEANFILES += wallet/*.gcda wallet/*.gcno
CLEANFILES += wallet/test/*.gcda wallet/test/*.gcno
CLEANFILES += zmq/*.gcda zmq/*.gcno

DISTCLEANFILES = obj/build.h

EXTRA_DIST = $(CTAES_DIST)


config/bitcoin-config.h: config/stamp-h1
	@$(MAKE) -C $(top_builddir) $(subdir)/$(@)
config/stamp-h1: $(top_srcdir)/$(subdir)/config/bitcoin-config.h.in $(top_builddir)/config.status
	$(AM_V_at)$(MAKE) -C $(top_builddir) $(subdir)/$(@)
$(top_srcdir)/$(subdir)/config/bitcoin-config.h.in:  $(am__configure_deps)
	$(AM_V_at)$(MAKE) -C $(top_srcdir) $(subdir)/config/bitcoin-config.h.in

clean-local:

	-$(MAKE) -C univalue clean
	-rm -f leveldb/*/*.gcda leveldb/*/*.gcno leveldb/helpers/memenv/*.gcda leveldb/helpers/memenv/*.gcno
	-rm -f config.h
	-rm -rf test/__pycache__

.rc.o:
	@test -f $(WINDRES)
	## FIXME: How to get the appropriate modulename_CPPFLAGS in here?
	$(AM_V_GEN) $(WINDRES) $(DEFS) $(DEFAULT_INCLUDES) $(INCLUDES) $(CPPFLAGS) -DWINDRES_PREPROC -i $< -o $@

check-symbols: $(bin_PROGRAMS)
	@echo "Checking glibc back compat..."
	$(AM_V_at) $(PYTHON) $(top_srcdir)/contrib/devtools/symbol-check.py $(bin_PROGRAMS)

check-security: $(bin_PROGRAMS)
if HARDEN
	@echo "Checking binary security..."
	$(AM_V_at) $(PYTHON) $(top_srcdir)/contrib/devtools/security-check.py $(bin_PROGRAMS)
endif

%.pb.cc %.pb.h: %.proto
	@test -f $(PROTOC)
	$(AM_V_GEN) $(PROTOC) --cpp_out=$(@D) --proto_path=$(<D) $<

if EMBEDDED_LEVELDB
include Makefile.leveldb.include
endif

if ENABLE_TESTS
include Makefile.test.include
endif

if ENABLE_BENCH
include Makefile.bench.include
endif

if ENABLE_QT
include Makefile.qt.include
endif

if ENABLE_QT_TESTS
include Makefile.qttest.include
endif
