#!/usr/bin/env bash
# Build against an existing depends prefix and package the installed programs.
set -euo pipefail

target=$1
host=$2
version=$3
root=$(pwd -P)
prefix="$root/depends/$host"
build="$root/build/$target"
stage="$build/package"
options=(--enable-c++17 --with-gui=qt5 --enable-wallet --enable-tests --disable-gui-tests
  --disable-bench --disable-ccache --enable-zmq --with-qrencode --without-qtdbus --disable-shared
  --disable-dependency-tracking)
core=(jotcoind jotcoin-cli jotcoin-tx jotcoin-wallet)
suffix=
extension=tar.gz

mkdir -p "$build" "$stage" "$root/dist"
case "$target" in
  linux-x86_64)
    export LDFLAGS="-static-libgcc -static-libstdc++"
    # Qt 5.7's static package metadata omits Fontconfig's Expat dependency.
    # LIBS follows the Qt archives in both the configure probe and the final link.
    test -s "$prefix/lib/libexpat.a"
    export LIBS="-lboost_atomic $prefix/lib/libexpat.a"
    ;;
  windows-x86_64)
    suffix=.exe
    extension=zip
    # libtool's -all-static also selects the archive versions of the MinGW runtime.
    export LIBTOOL_APP_LDFLAGS=-all-static
    export LIBS="-lboost_atomic -lws2_32 -liphlpapi -lbcrypt"
    options+=("--build=$("$root/build-aux/config.guess")")
    ;;
  macos-arm64)
    test "$(uname -m)" = arm64
    qt_probe="$build/qt-link"
    mkdir -p "$qt_probe"
    cp "$root/.github/scripts/qt-release-link.pro" "$qt_probe/"
    printf 'int main() { return 0; }\n' > "$qt_probe/link-probe.cpp"
    (
      cd "$qt_probe"
      "$prefix/bin/qmake" qt-release-link.pro
    )
    grep -Fq 'Q_IMPORT_PLUGIN(QCocoaIntegrationPlugin)' "$qt_probe/jotcoin_release_link_plugin_import.cpp"
    cp "$qt_probe/jotcoin_release_link_plugin_import.cpp" "$build/jotcoin_qt_plugins.h"
    export CPPFLAGS="-I$build"
    export JOTCOIN_QT_STATIC_LIBS
    JOTCOIN_QT_STATIC_LIBS=$(python3 "$root/.github/scripts/static-qt-link.py" macos "$prefix" "$qt_probe/Makefile")
    test -n "$JOTCOIN_QT_STATIC_LIBS"
    options+=("--with-qt-bindir=$prefix/bin")
    ;;
  *) exit 2 ;;
esac
export LIBS="${LIBS:--lboost_atomic}"

cd "$build"
if ! CONFIG_SITE="$prefix/share/config.site" "$root/configure" --prefix=/ --host="$host" "${options[@]}"; then
  test ! -f config.log || tail -n 250 config.log
  exit 1
fi
make -j2
make install DESTDIR="$build/install"
for name in "${core[@]}"; do
  cp "$build/install/bin/$name$suffix" "$stage/"
done

if [[ $target == macos-arm64 ]]; then
  make -j2 appbundle
  cp -R Jotcoin-Qt.app "$stage/"
  codesign --force --deep --sign - "$stage/Jotcoin-Qt.app"
  codesign --verify --deep --strict "$stage/Jotcoin-Qt.app"
else
  cp "$build/install/bin/jotcoin-qt$suffix" "$stage/"
fi

cp "$root/COPYING" "$root/ATTRIBUTION.md" "$stage/"
python3 "$root/.github/scripts/collect-release-licenses.py" "$root" "$stage"
archive="$root/dist/jotcoin-$version-$target.$extension"
if [[ $extension == zip ]]; then
  (cd "$stage" && zip -q -r "$archive" .)
else
  tar -czf "$archive" -C "$stage" .
fi
