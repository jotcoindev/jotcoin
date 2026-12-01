# Invoking the absolute Clang path bypasses xcrun's SDK environment.
build_darwin_sdk := $(shell xcrun --sdk macosx --show-sdk-path)
build_darwin_CC := $(shell xcrun -f clang) -isysroot $(build_darwin_sdk)
build_darwin_CXX := $(shell xcrun -f clang++) -isysroot $(build_darwin_sdk)
build_darwin_AR:= $(shell xcrun -f ar)
build_darwin_RANLIB:= $(shell xcrun -f ranlib)
build_darwin_STRIP:= $(shell xcrun -f strip)
build_darwin_OTOOL:= $(shell xcrun -f otool)
build_darwin_NM:= $(shell xcrun -f nm)
build_darwin_INSTALL_NAME_TOOL:=$(shell xcrun -f install_name_tool)
build_darwin_SHA256SUM = shasum -a 256
build_darwin_DOWNLOAD = curl --location --fail --connect-timeout $(DOWNLOAD_CONNECT_TIMEOUT) --retry $(DOWNLOAD_RETRIES) -o

# Use the installed SDK and native toolchain for Apple Silicon.
ifeq ($(host_arch),aarch64)
# Qt 5.15 Cocoa still references an API obsoleted at deployment target 15.0.
OSX_MIN_VERSION=14.0
endif

# Darwin host on a Darwin builder overrides cross-toolchain preferences.
darwin_CC=$(build_darwin_CC) -mmacosx-version-min=$(OSX_MIN_VERSION)
darwin_CXX=$(build_darwin_CXX) -mmacosx-version-min=$(OSX_MIN_VERSION) -stdlib=libc++
darwin_AR:=$(shell xcrun -f ar)
darwin_RANLIB:=$(shell xcrun -f ranlib)
darwin_STRIP:=$(shell xcrun -f strip)
darwin_LIBTOOL:=$(shell xcrun -f libtool)
darwin_OTOOL:=$(shell xcrun -f otool)
darwin_NM:=$(shell xcrun -f nm)
darwin_INSTALL_NAME_TOOL:=$(shell xcrun -f install_name_tool)
darwin_native_toolchain=
