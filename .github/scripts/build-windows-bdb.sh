#!/usr/bin/env bash
# Build the same Berkeley DB 5.3.28 release pinned by depends.
set -euo pipefail

root=$PWD
prefix=$1
work=$2
mkdir -p "$work"
cd "$work"
archive=db-5.3.28.NC.tar.gz
curl --fail --location --retry 3 "https://download.oracle.com/berkeley-db/$archive" -o "$archive"
printf '%s  %s\n' 76a25560d9e52a198d37a31440fd07632b5f1f8f9f2b6d5438f4bc3e7c9013ef "$archive" | sha256sum -c -
tar -xf "$archive"
cd db-5.3.28.NC
sed -i 's/__atomic_compare_exchange/__atomic_compare_exchange_db/g' src/dbinc/atomic.h
sed -i 's/atomic_init/atomic_init_db/g' src/dbinc/atomic.h src/mp/mp_region.c src/mp/mp_mvcc.c src/mp/mp_fget.c src/mutex/mut_method.c src/mutex/mut_tas.c
sed -i 's/WinIoCtl\.h/winioctl.h/g' src/dbinc/win_db.h
cp "$root/build-aux/config.guess" "$root/build-aux/config.sub" dist/
cd build_unix
CC=gcc CXX=g++ CFLAGS='-O2 -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types' \
  ../dist/configure --build="$(../dist/config.guess)" --host=x86_64-w64-mingw32 --enable-mingw --enable-cxx \
    --disable-shared --disable-replication --prefix="$prefix"
make -j2 libdb_cxx-5.3.a libdb-5.3.a
make install_lib install_include
