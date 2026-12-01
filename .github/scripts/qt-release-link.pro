TEMPLATE = app
TARGET = jotcoin_release_link
CONFIG -= debug debug_and_release app_bundle
CONFIG += release
QT = core gui widgets network printsupport
SOURCES = link-probe.cpp

linux: QTPLUGIN.platforms = qxcb
linux: QT += dbus
win32: QTPLUGIN.platforms = qwindows
win32: QTPLUGIN.printsupport = windowsprintersupport
macos: QTPLUGIN.platforms = qcocoa
