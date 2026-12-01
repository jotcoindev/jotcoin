package=qt_native_macos
$(package)_version=5.15.19
$(package)_download_path=https://download.qt.io/archive/qt/5.15/$($(package)_version)/submodules
$(package)_file_name=qtbase-everywhere-opensource-src-$($(package)_version).tar.xz
$(package)_sha256_hash=51e91c73abacab81e64efd01bf95794e79c0e605ad80947a024769f0dd620a32
$(package)_tools_file=qttools-everywhere-opensource-src-$($(package)_version).tar.xz
$(package)_tools_hash=2694af886130d63b8a42bcd138f4035fd8108273ebd16781f87300da352f1aa6
$(package)_extra_sources=$($(package)_tools_file)

define $(package)_fetch_cmds
  $(call fetch_file,$(package),$($(package)_download_path),$($(package)_file_name),$($(package)_file_name),$($(package)_sha256_hash)) && \
  $(call fetch_file,$(package),$($(package)_download_path),$($(package)_tools_file),$($(package)_tools_file),$($(package)_tools_hash))
endef

define $(package)_preprocess_cmds
  echo "$($(package)_tools_hash)  $($(package)_source_dir)/$($(package)_tools_file)" | $(build_SHA256SUM) -c && \
  mkdir qttools qt-build && \
  tar --strip-components=1 -xf $($(package)_source_dir)/$($(package)_tools_file) -C qttools
endef

define $(package)_config_cmds
  cd qt-build && ../configure -prefix $(host_prefix) -opensource -confirm-license -release \
    -static -no-framework -c++std c++17 -nomake tests -nomake examples \
    -no-opengl -no-vulkan -no-feature-sql -no-feature-zstd -no-icu -no-glib -no-dbus \
    -qt-pcre -qt-harfbuzz -qt-libpng -qt-libjpeg -qt-zlib -securetransport -no-openssl \
    QMAKE_APPLE_DEVICE_ARCHS=arm64 QMAKE_MACOSX_DEPLOYMENT_TARGET=$(OSX_MIN_VERSION)
endef

# Build the standalone tool in its module tree so qmake can generate its tool metadata.
define $(package)_build_cmds
  $(MAKE) -C qt-build && \
  cd qttools/src/linguist/lrelease && \
  ../../../../qt-build/bin/qmake lrelease.pro "CONFIG+=force_independent" "MODULE_QMAKE_OUTDIR=$$$$PWD/../../.." && \
  $(MAKE)
endef

define $(package)_stage_cmds
  $(MAKE) -C qt-build INSTALL_ROOT=$($(package)_staging_dir) install && \
  $(MAKE) -C qttools/src/linguist/lrelease INSTALL_ROOT=$($(package)_staging_dir) install
endef
