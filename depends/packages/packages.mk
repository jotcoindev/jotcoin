packages:=boost openssl libevent zeromq
native_packages :=
ifneq ($(NO_CCACHE),1)
native_packages += native_ccache
endif

qt_packages = qrencode

qt_x86_64_linux_packages:=qt zlib expat libxcb xcb_proto libXau xproto freetype fontconfig libxkbcommon
qt_i686_linux_packages:=$(qt_x86_64_linux_packages)

qt_darwin_packages=$(if $(and $(filter darwin,$(build_os)),$(filter aarch64,$(host_arch))),qt_native_macos,qt zlib)
qt_mingw32_packages=qt zlib

wallet_packages=bdb

upnp_packages=miniupnpc

avx2_native_packages:=native_nasm
avx2_x86_64_linux_packages:=intel-ipsec-mb
avx2_x86_64_mingw32_packages:=intel-ipsec-mb

ifneq ($(NO_DMG),1)
darwin_native_packages = native_biplist native_ds_store native_mac_alias
endif

ifneq ($(build_os),darwin)
darwin_native_packages += native_cctools native_cdrkit native_libdmg-hfsplus
endif
