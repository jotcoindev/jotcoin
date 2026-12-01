#!/usr/bin/env bash
# Build one package variant on a CI runner. Runtime checks run separately.
set -euo pipefail

platform=$1
variant=$2
root=$(pwd -P)
build="$root/build/$platform-$variant"
prefix="$root/build/deps-$platform-$variant"
test -f "$prefix/.complete" || { echo "Static dependency build is incomplete: $prefix" >&2; exit 1; }
test -f "$prefix/share/config.site" || { echo "Missing dependency config.site in $prefix" >&2; exit 1; }
mkdir -p "$build" "$root/stage" "$root/dist"
stage=$(mktemp -d "$root/stage/$platform-$variant.XXXXXX")
export LDFLAGS=
options=(--with-miniupnpc --enable-c++17 --disable-tests --disable-bench
  --disable-shared --disable-dependency-tracking --without-libs)
case "$variant" in
  qt) options+=(--with-gui=qt5 --with-qrencode --without-daemon --without-utils) ;;
  core) options+=(--with-gui=no --with-daemon --with-utils) ;;
  *) exit 2 ;;
esac

case "$platform" in
  linux-x86_64)
    test "$(uname -m)" = x86_64
    export CC=gcc CXX=g++
    export CFLAGS='-O2 -std=gnu11'
    LDFLAGS+=" -static-libgcc -static-libstdc++"
    extension=tar.gz
    if [[ $variant == core ]]; then
      options+=(--enable-tests)
    fi
    ;;
  windows-x86_64)
    test "$MSYSTEM" = UCRT64
    export CC=gcc CXX=g++ LIBTOOL_APP_LDFLAGS=-all-static
    LDFLAGS+=" -static -static-libgcc -static-libstdc++"
    export ZMQ_CFLAGS="-I$prefix/include -DZMQ_STATIC"
    options+=(--build="$("$root/build-aux/config.guess")" --host=x86_64-w64-mingw32 --enable-mingw-pkgconfig)
    extension=zip
    ;;
  macos)
    test "$(uname -m)" = arm64
    export CC=clang CXX=clang++ MACOSX_DEPLOYMENT_TARGET=15.0
    extension=tar.gz
    if [[ $variant == qt ]]; then extension=zip; fi
    ;;
  *) exit 2 ;;
esac

for library in boost_filesystem crypto db_cxx-5.3 event miniupnpc ssl zmq; do
  test -s "$prefix/lib/lib$library.a" || { echo "Missing static library: $library" >&2; exit 1; }
done
if [[ $variant == qt ]]; then
  options+=("--with-qt-bindir=$prefix/qt/bin")
  if [[ $platform == linux-x86_64 ]]; then
    options+=(--with-qtdbus)
    export QT_DBUS_CFLAGS="-I$prefix/qt/include/QtDBus"
    export QT_DBUS_LIBS="$prefix/qt/lib/libQt5DBus.a"
  else
    options+=(--without-qtdbus)
  fi
  export QT_CFLAGS="-I$prefix/qt/include"
  for module in QtCore QtGui QtWidgets QtNetwork QtPrintSupport; do
    QT_CFLAGS+=" -I$prefix/qt/include/$module"
  done
  export JOTCOIN_QT_STATIC_LIBS
  JOTCOIN_QT_STATIC_LIBS=$(cat "$prefix/qt-link-flags")
  test -n "$JOTCOIN_QT_STATIC_LIBS"
  export QT_LIBS="$JOTCOIN_QT_STATIC_LIBS"
fi

version=${RELEASE_VERSION:-1.0.0}
archive="$root/dist/jotcoin-$version-$platform-$variant.$extension"
cd "$build"
CONFIG_SITE="$prefix/share/config.site" "$root/configure" --prefix=/ "${options[@]}"
if [[ $platform == macos && $variant == qt ]]; then
  make -j2 appbundle
  cp -R Jotcoin-Qt.app "$stage/"
  app="$stage/Jotcoin-Qt.app"
  printf '[Paths]\nPrefix=.\nPlugins=.\n' > "$app/Contents/Resources/qt.conf"
  codesign --force --deep --sign - "$app"
  codesign --verify --deep --strict "$app"
else
  make -j2
  install_root="$stage.install"
  ext=
  if [[ $platform == windows-x86_64 ]]; then ext=.exe; fi
  if [[ $variant == qt ]]; then
    programs=("jotcoin-qt$ext")
    build_programs=("qt/jotcoin-qt$ext")
  else
    programs=("jotcoind$ext" "jotcoin-cli$ext" "jotcoin-tx$ext" "jotcoin-wallet$ext")
    build_programs=("${programs[@]}")
  fi
  make -C src install-binPROGRAMS DESTDIR="$install_root" "bin_PROGRAMS=${build_programs[*]}"
  for program in "${programs[@]}"; do
    cp "$install_root/bin/$program" "$stage/"
  done
  if [[ $variant == qt ]]; then
    printf '[Paths]\nPrefix=.\nPlugins=.\n' > "$stage/qt.conf"
    if [[ $platform == linux-x86_64 ]]; then
      cp "$root/contrib/debian/jotcoin-qt.desktop" "$root/share/pixmaps/jotcoin-qt.png" "$stage/"
    fi
  fi
fi

cp "$root/COPYING" "$root/ATTRIBUTION.md" "$stage/"
cp -R "$prefix/licenses" "$stage/"
while IFS= read -r -d '' notice; do
  directory="$stage/licenses/jotcoin/${notice%/*}"
  mkdir -p "$directory"
  cp "$root/$notice" "$directory/"
done < <(cd "$root" && find src -type f \( -name 'LICENSE*' -o -name 'COPYING*' -o -name 'NOTICE*' \) -print0)
printf 'Corresponding source and build recipes: source-%s-%s CI artifact.\n' \
  "$platform" "$variant" > "$stage/licenses/SOURCE.txt"
cp "$root/share/jotcoin.conf" "$stage/jotcoin.conf.example"
printf '%s %s %s\n' "$platform" "$(if [[ $platform == macos ]]; then echo arm64; else echo x86_64; fi)" "$variant" > "$stage/BUILD-PLATFORM.txt"
packed="$stage.$extension"
case "$extension" in
  tar.gz) tar -czf "$packed" -C "$stage" . ;;
  zip)
    if [[ $platform == macos ]]; then
      ditto -c -k "$stage" "$packed"
    else
      (cd "$stage" && zip -qry "$packed" .)
    fi
    ;;
esac
mv -f "$packed" "$archive"
