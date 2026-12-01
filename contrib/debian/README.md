
Debian
====================
This directory contains files used to package jotcoind/jotcoin-qt
for Debian-based Linux systems. If you compile jotcoind/jotcoin-qt yourself, there are some useful files here.

## jotcoin: URI support ##


jotcoin-qt.desktop  (Gnome / Open Desktop)
To install:

	sudo desktop-file-install jotcoin-qt.desktop
	sudo update-desktop-database

If you build yourself, you will either need to modify the paths in
the .desktop file or copy or symlink your jotcoin-qt binary to `/usr/bin`
and the `../../share/pixmaps/jotcoin-qt.png` to `/usr/share/pixmaps`

jotcoin-qt.protocol (KDE)

