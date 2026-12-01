#!/usr/bin/env bash
# Build third-party release dependencies in an isolated, static-only prefix.
set -euo pipefail

platform=$1
variant=$2
root=$(pwd -P)
prefix="$root/build/deps-$platform-$variant"
work="$root/build/sources-$platform-$variant"
jobs=${JOTCOIN_BUILD_JOBS:-2}
if [[ -n ${JOTCOIN_SOURCE_ARCHIVES:-} ]]; then
  JOTCOIN_SOURCE_ARCHIVES=$(cd "$JOTCOIN_SOURCE_ARCHIVES" && pwd -P)
fi

case "$platform" in
  linux-x86_64)
    test "$(uname -m)" = x86_64
    export CC=gcc CXX=g++
    openssl_target=linux-x86_64
    boost_toolset=gcc
    qt_make=make
    ;;
  windows-x86_64)
    test "$MSYSTEM" = UCRT64
    export CC=gcc CXX=g++
    openssl_target=mingw64
    boost_toolset=gcc
    qt_make=mingw32-make
    native_python=/usr/bin/python3
    ;;
  macos)
    test "$(uname -m)" = arm64
    export CC=clang CXX=clang++ MACOSX_DEPLOYMENT_TARGET=15.0
    openssl_target=darwin64-arm64-cc
    boost_toolset=clang
    qt_make=make
    native_python=python3
    ;;
  *) exit 2 ;;
esac

cache_inputs() {
  printf '%s\n' "$root"
  uname -m
  "$CXX" --version
  case "$platform" in
    linux-x86_64)
      dpkg-query -W -f='${binary:Package}=${Version}\n' | grep -E '^(lib|gcc|g\+\+|pkgconf|qt|meson)'
      ;;
    windows-x86_64)
      pacman -Q | grep '^mingw-w64-ucrt-x86_64-'
      ;;
    macos)
      xcodebuild -version
      xcrun --sdk macosx --show-sdk-version
      sw_vers -productVersion
      brew list --versions
      ;;
  esac
}

if [[ ${3:-} == --preflight ]]; then
  for tool in "$CC" "$CXX" pkg-config "$qt_make"; do
    command -v "$tool" >/dev/null || { echo "Missing release tool: $tool" >&2; exit 1; }
  done
  if [[ $platform == linux-x86_64 ]]; then
    python3 "$root/.github/scripts/ubuntu-static-deps.py" "$variant" --link-check
  else
    "$native_python" "$root/.github/scripts/native-static-deps.py" "$platform" --link-check
  fi
  if [[ -n ${GITHUB_OUTPUT:-} ]]; then
    if [[ $platform == macos ]]; then
      fingerprint=$(cache_inputs | shasum -a 256)
    else
      fingerprint=$(cache_inputs | sha256sum)
    fi
    printf 'fingerprint=%s\n' "${fingerprint%% *}" >> "$GITHUB_OUTPUT"
  fi
  exit 0
fi

mkdir -p "$root/build"
mkdir "$prefix" "$work"
mkdir -p "$prefix"/{bin,include,lib/pkgconfig,licenses} "$work/downloads"

native_path() {
  if [[ $platform == windows-x86_64 ]]; then cygpath -m "$1"; else printf '%s\n' "$1"; fi
}

fetch() {
  local name=$1 url=$2 digest=$3
  local archive="$work/downloads/${url##*/}"
  if [[ -n ${JOTCOIN_SOURCE_ARCHIVES:-} ]]; then
    cp "$JOTCOIN_SOURCE_ARCHIVES/${url##*/}" "$archive"
  else
    curl --fail --location --retry 3 "$url" -o "$archive"
  fi
  if [[ $platform == macos ]]; then
    printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 -c -
  else
    printf '%s  %s\n' "$digest" "$archive" | sha256sum -c -
  fi
  source_dir="$work/$name"
  mkdir "$source_dir"
  tar -xf "$archive" -C "$source_dir" --strip-components=1
  cd "$source_dir"
}

notice() {
  local package=$1
  shift
  mkdir -p "$prefix/licenses/$package"
  cp "$@" "$prefix/licenses/$package/"
}

qt_notices() {
  local file
  while IFS= read -r -d '' file; do
    notice "qtbase/${file%/*}" "$file"
  done < <(find src/3rdparty -type f \( -iname 'license*' -o -iname 'copying*' \
    -o -iname 'copyright*' -o -name 'qt_attribution.json' \) -print0)
}

compiler_notices() {
  case "$platform" in
    linux-x86_64)
      local archive package
      for archive in libgcc.a libstdc++.a; do
        package=$(dpkg-query -S "$("$CXX" -print-file-name="$archive")")
        package=${package%%:*}
        mkdir -p "$prefix/licenses/compiler"
        cp "/usr/share/doc/$package/copyright" "$prefix/licenses/compiler/$package.txt"
      done
      ;;
    windows-x86_64)
      local package file
      # These runtimes are linked into the Windows binaries.
      for package in gcc gcc-libs crt libwinpthread libwinpthread-git winpthreads winpthreads-git; do
        if ! pacman -Q "mingw-w64-ucrt-x86_64-$package" >/dev/null 2>&1; then continue; fi
        while IFS= read -r file; do
          if [[ $file == /ucrt64/share/licenses/* && -f $file ]]; then
            notice "compiler/$package" "$file"
          fi
        done < <(pacman -Qql "mingw-w64-ucrt-x86_64-$package")
      done
      test -d "$prefix/licenses/compiler"
      ;;
  esac
}

build_boost() (
  fetch boost https://archives.boost.io/release/1.85.0/source/boost_1_85_0.tar.bz2 \
    7009fe1faa1697476bdc7027703a2badb84e849b7b0baad5086b087b971f8617
  local libraries=chrono,filesystem,program_options,system,thread
  local opts=(--layout=system link=static threading=multi variant=release cxxstd=17)
  if [[ $platform == windows-x86_64 ]]; then opts+=(runtime-link=static); fi
  ./bootstrap.sh --with-toolset="$boost_toolset" --with-libraries="$libraries"
  ./b2 "-j$jobs" "toolset=$boost_toolset" "${opts[@]}" --prefix="$(native_path "$prefix")" install
  notice boost LICENSE_1_0.txt
)

build_openssl() (
  fetch openssl https://github.com/openssl/openssl/releases/download/openssl-3.5.9/openssl-3.5.9.tar.gz \
    603f5602e2eef00d77fbd429d34dcd5822bb301757a1bc9cdb24c670f1eb859a
  perl Configure "$openssl_target" no-shared no-module no-tests --libdir=lib \
    --prefix="$(native_path "$prefix")"
  make "-j$jobs" build_libs
  make install_dev
  notice openssl LICENSE.txt
)

build_bdb() (
  fetch bdb https://download.oracle.com/berkeley-db/db-5.3.28.NC.tar.gz \
    76a25560d9e52a198d37a31440fd07632b5f1f8f9f2b6d5438f4bc3e7c9013ef
  # Rename Berkeley DB's private atomics for modern libc and compilers.
  sed -i.bak 's/__atomic_compare_exchange/__atomic_compare_exchange_db/g' src/dbinc/atomic.h
  sed -i.bak 's/atomic_init/atomic_init_db/g' src/dbinc/atomic.h src/mp/mp_region.c \
    src/mp/mp_mvcc.c src/mp/mp_fget.c src/mutex/mut_method.c src/mutex/mut_tas.c
  sed -i.bak 's/WinIoCtl\.h/winioctl.h/g' src/dbinc/win_db.h
  cp "$root/build-aux"/config.{guess,sub} dist/
  local opts=()
  if [[ $platform == windows-x86_64 ]]; then
    opts+=(--build="$(dist/config.guess)" --host=x86_64-w64-mingw32 --enable-mingw)
  else
    opts+=(--with-pic)
  fi
  notice berkeley-db LICENSE
  cd build_unix
  CFLAGS='-O2 -std=gnu11 -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types' \
    CXXFLAGS='-O2 -std=c++11' ../dist/configure --prefix="$prefix" "${opts[@]}" \
    --enable-static --disable-shared --enable-cxx --disable-replication
  make "-j$jobs" libdb_cxx-5.3.a libdb-5.3.a
  make install_lib install_include
)

fetch_zmq() {
  fetch zeromq https://github.com/zeromq/libzmq/releases/download/v4.3.5/zeromq-4.3.5.tar.gz \
    6653ef5910f17954861fe72332e68b03ca6e4d9c7160eb3a8de5a5a913bfab43
  notice zeromq LICENSE
}

build_zmq() (
  fetch_zmq
  cp "$root/build-aux"/config.{guess,sub} config/
  ./configure "${autoconf_opts[@]}" --without-docs --without-libsodium --disable-libbsd \
    --disable-libunwind --disable-perf --disable-Werror
  make "-j$jobs" src/libzmq.la
  make install-libLTLIBRARIES install-includeHEADERS install-pkgconfigDATA
)

build_qrencode() (
  fetch qrencode https://bitcoincore.org/depends-sources/qrencode-3.4.4.tar.bz2 \
    efe5188b1ddbcbf98763b819b146be6a90481aac30cfc8d858ab78a19cde1fa5
  cp "$root/build-aux"/config.{guess,sub} use/
  CFLAGS='-O2 -std=gnu11' ./configure "${autoconf_opts[@]}" --without-tools --disable-sdltest
  make "-j$jobs"
  make install
  notice qrencode COPYING
)

build_xkbcommon() (
  fetch xkbcommon https://xkbcommon.org/download/libxkbcommon-1.4.0.tar.xz \
    106cec5263f9100a7e79b5f7220f889bc78e7d7ffc55d2b6fdb1efefb8024031
  meson setup build --prefix="$prefix" --libdir=lib --buildtype=release --default-library=static \
    -Denable-x11=true -Denable-wayland=false -Denable-docs=false -Denable-tools=false \
    -Denable-xkbregistry=false -Dxkb-config-root=/usr/share/X11/xkb -Dx-locale-root=/usr/share/X11/locale
  ninja -C build "-j$jobs" install
  notice xkbcommon LICENSE
)

build_qt() (
  local qtbase qttools native_prefix qmake
  local qt_url=https://download.qt.io/archive/qt/5.15/5.15.19/submodules
  fetch qtbase "$qt_url/qtbase-everywhere-opensource-src-5.15.19.tar.xz" \
    51e91c73abacab81e64efd01bf95794e79c0e605ad80947a024769f0dd620a32
  qtbase=$source_dir
  notice qtbase LICENSE*
  qt_notices
  # QtBase includes the platform plugins and the software renderer.
  local opts=(-opensource -confirm-license -release -static -c++std c++17 -nomake tests -nomake examples
    -no-glib -no-icu -no-opengl -no-vulkan -no-feature-zstd -qt-pcre -qt-harfbuzz
    -qt-libjpeg -no-feature-sql -no-feature-gtk3)
  native_prefix=$(native_path "$prefix/qt")
  mkdir "$work/qt-build"
  cd "$work/qt-build"
  trap 'echo "Static Qt configuration failed before compiling Qt libraries; see the configure output and config.log" >&2' ERR
  case "$platform" in
    linux-x86_64)
      # Qt's fallback probe uses bare -lssl -lcrypto and misses OpenSSL's private static dependencies.
      local openssl_libs
      openssl_libs=$("$prefix/bin/pkg-config-static" --libs libssl)
      OPENSSL_LIBS="$openssl_libs" PKG_CONFIG="$prefix/bin/pkg-config-static" \
        "$qtbase/configure" "${opts[@]}" -prefix "$native_prefix" \
        -xcb -no-xcb-xlib -no-feature-xcb-sm -bundled-xcb-xinput -no-feature-libinput \
        -no-feature-mtdev -no-feature-tslib -fontconfig -system-freetype -system-libpng -system-zlib \
        -no-cups -no-feature-gssapi -dbus-linked -openssl-linked -I "$prefix/include" -L "$prefix/lib"
      ;;
    macos)
      "$qtbase/configure" "${opts[@]}" -prefix "$native_prefix" -no-framework \
        -qt-libpng -qt-zlib -no-dbus -securetransport -no-openssl \
        QMAKE_APPLE_DEVICE_ARCHS=arm64 QMAKE_MACOSX_DEPLOYMENT_TARGET=15.0
      ;;
    windows-x86_64)
      MSYS2_ARG_CONV_EXCL='*' cmd.exe /d /c "$(cygpath -w "$qtbase/configure.bat")" "${opts[@]}" \
        -prefix "$native_prefix" -platform win32-g++ -static-runtime \
        -qt-libpng -qt-zlib -no-dbus -schannel -no-openssl
      ;;
  esac
  trap - ERR
  "$qt_make" "-j$jobs"
  "$qt_make" install
  qmake="$prefix/qt/bin/qmake"
  if [[ $platform == windows-x86_64 ]]; then qmake+=.exe; fi

  if [[ $platform == linux-x86_64 ]]; then
    # lrelease is a host tool. Its Ubuntu Qt libraries never enter the archive.
    ln -s /usr/lib/qt5/bin/lrelease "$prefix/qt/bin/lrelease"
  else
    fetch qttools "$qt_url/qttools-everywhere-opensource-src-5.15.19.tar.xz" \
      2694af886130d63b8a42bcd138f4035fd8108273ebd16781f87300da352f1aa6
    qttools=$source_dir
    notice qttools LICENSE*
    mkdir "$work/qt-lrelease"
    cd "$work/qt-lrelease"
    "$qmake" "$(native_path "$qttools/src/linguist/lrelease/lrelease.pro")"
    "$qt_make" "-j$jobs"
    "$qt_make" install
  fi

  # qmake provides the exact plugin import unit and Qt's ordered private link dependencies.
  mkdir "$work/qt-link"
  cd "$work/qt-link"
  cp "$root/.github/scripts/qt-release-link.pro" .
  printf 'int main() { return 0; }\n' > link-probe.cpp
  "$qmake" qt-release-link.pro
  test -s jotcoin_release_link_plugin_import.cpp
  cp jotcoin_release_link_plugin_import.cpp "$prefix/include/jotcoin_qt_plugins.h"
  case "$platform" in
    linux-x86_64) grep -Fq 'Q_IMPORT_PLUGIN(QXcbIntegrationPlugin)' jotcoin_release_link_plugin_import.cpp ;;
    windows-x86_64) grep -Fq 'Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)' jotcoin_release_link_plugin_import.cpp ;;
    macos) grep -Fq 'Q_IMPORT_PLUGIN(QCocoaIntegrationPlugin)' jotcoin_release_link_plugin_import.cpp ;;
  esac
  local python=python3
  if [[ $platform == windows-x86_64 ]]; then python=/usr/bin/python3; fi
  "$python" "$root/.github/scripts/static-qt-link.py" "$platform" "$prefix" Makefile > "$prefix/qt-link-flags"
)

autoconf_opts=(--prefix="$prefix" --libdir="$prefix/lib" --enable-static --disable-shared --with-pic)
if [[ $platform == windows-x86_64 ]]; then
  autoconf_opts+=(--build="$("$root/build-aux/config.guess")" --host=x86_64-w64-mingw32)
fi
# Keep static Requires.private and Libs.private entries when probing desktop libraries.
pkgconf_tool=$(command -v pkg-config)
printf '#!/bin/sh\nexec "%s" --static "$@"\n' "$pkgconf_tool" > "$prefix/bin/pkg-config-static"
chmod +x "$prefix/bin/pkg-config-static"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig"

if [[ $platform == linux-x86_64 ]]; then
  fallbacks=$(env -u PKG_CONFIG_PATH python3 "$root/.github/scripts/ubuntu-static-deps.py" "$variant" --prefix "$prefix")
  {
    printf '%s\n' 'Ubuntu 26.04 archive: https://archive.ubuntu.com/ubuntu/' \
      'Enable deb-src for the matching Ubuntu suite, then use apt-get source source-package=source-version.' \
      'Binary package | binary version | source package | source version'
    dpkg-query -W -f='${binary:Package} | ${Version} | ${source:Package} | ${source:Version}\n'
  } > "$work/downloads/ubuntu-packages.txt"
  for dependency in $fallbacks; do
    case "$dependency" in
      zeromq) build_zmq ;;
      qrencode) build_qrencode ;;
      xkbcommon) build_xkbcommon ;;
      *) echo "Unknown source fallback: $dependency" >&2; exit 1 ;;
    esac
  done
else
  "$native_python" "$root/.github/scripts/native-static-deps.py" "$platform" --prefix "$prefix"
  build_boost
  build_bdb
  if [[ $platform == windows-x86_64 ]]; then
    build_openssl
    # Keep the upstream license and source with the pacman ZeroMQ archive.
    (fetch_zmq)
    pacman -Qi \
      mingw-w64-ucrt-x86_64-{libevent,zeromq,libsodium,miniupnpc} > "$work/downloads/msys2-packages.txt"
  else
    brew info --json=v2 openssl@3 libevent zeromq libsodium miniupnpc > "$work/downloads/homebrew-packages.json"
  fi
  if [[ $variant == qt ]]; then build_qrencode; fi
fi
compiler_notices
if [[ $variant == qt ]]; then build_qt; fi

# Refuse contaminated dependency prefixes before configuring Jotcoin.
if find "$prefix" \( -type f -o -type l \) \( -name '*.so*' -o -name '*.dll*' -o -name '*.dylib' \) | grep .; then
  echo 'Shared library found in the static dependency prefix' >&2
  exit 1
fi
mkdir -p "$prefix/share"
cp "$root/.github/scripts/release-config.site" "$prefix/share/config.site"
touch "$prefix/.complete"
