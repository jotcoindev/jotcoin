Sample init scripts and service configuration for jotcoind
==========================================================

Sample scripts and configuration files for systemd, Upstart and OpenRC
can be found in the contrib/init folder.

    contrib/init/jotcoind.service:    systemd service unit configuration
    contrib/init/jotcoind.openrc:     OpenRC compatible SysV style init script
    contrib/init/jotcoind.openrcconf: OpenRC conf.d file
    contrib/init/jotcoind.conf:       Upstart service configuration file
    contrib/init/jotcoind.init:       CentOS compatible SysV style init script

1. Service User
---------------------------------

All three Linux startup configurations assume the existence of a "jotcoin" user
and group.  They must be created before attempting to use these scripts.
The OS X configuration assumes jotcoind will be set up for the current user.

2. Configuration
---------------------------------

The sample Upstart script requires an explicit `rpcpassword` in the configuration file.

This password does not have to be remembered or typed as it is mostly used
as a fixed token that jotcoind and client programs read from the configuration
file, however it is recommended that a strong and secure password be used
as this password is security critical to securing the wallet should the
wallet be enabled.

If jotcoind is run with the "-server" flag (set by default), and no rpcpassword is set,
it will use a special cookie file for authentication. The cookie is generated with random
content when the daemon starts, and deleted when it exits. Read access to this file
controls who can access it through RPC.

By default the cookie is stored in the data directory, but its location can be overridden
with the option '-rpccookiefile'.

This allows for running jotcoind without having to do any manual configuration.

`conf`, `pid`, and `wallet` accept relative paths which are interpreted as
relative to the data directory. `wallet` *only* supports relative paths.

For an example configuration file that describes the configuration settings,
see `contrib/debian/examples/jotcoin.conf`.

3. Paths
---------------------------------

3a) Linux

All three configurations assume several paths that might need to be adjusted.

- Binary:              `/usr/bin/jotcoind`
- Configuration file:  `/etc/jotcoin/jotcoin.conf`
- Data directory:      `/var/lib/jotcoind` (OpenRC and Upstart) or `/var/lib/jotcoin` (systemd)
- PID file:            `/var/run/jotcoind/jotcoin.pid` (OpenRC and Upstart)
- Lock file:           `/var/lock/subsys/jotcoind` (CentOS)

The configuration file, PID directory (if applicable) and data directory
should all be owned by the jotcoin user and group.  It is advised for security
reasons to make the configuration file and data directory only readable by the
jotcoin user and group.  Access to jotcoin-cli and other jotcoind rpc clients
can then be controlled by group membership.

3b) Mac OS X

- Binary:              `/usr/local/bin/jotcoind`
- Configuration file:  `~/Library/Application Support/Jotcoin/jotcoin.conf`
- Data directory:      `~/Library/Application Support/Jotcoin`
- Lock file:           `~/Library/Application Support/Jotcoin/.lock`

4. Installing Service Configuration
-----------------------------------

4a) systemd

Installing this .service file consists of just copying it to
/usr/lib/systemd/system directory, followed by the command
`systemctl daemon-reload` in order to update running systemd configuration.

To test, run `systemctl start jotcoind` and to enable for system startup run
`systemctl enable jotcoind`

4b) OpenRC

Rename jotcoind.openrc to jotcoind and drop it in /etc/init.d.  Double
check ownership and permissions and make it executable.  Test it with
`/etc/init.d/jotcoind start` and configure it to run on startup with
`rc-update add jotcoind`

4c) Upstart (for Debian/Ubuntu based distributions)

Drop jotcoind.conf in /etc/init.  Test by running `service jotcoind start`
it will automatically start on reboot.

NOTE: This script is incompatible with CentOS 5 and Amazon Linux 2014 as they
use old versions of Upstart and do not supply the start-stop-daemon utility.

4d) CentOS

Copy jotcoind.init to /etc/init.d/jotcoind. Test by running `service jotcoind start`.

Using this script, you can adjust the path and flags to the jotcoind program by
setting the JOTCOIND and FLAGS environment variables in the file
/etc/sysconfig/jotcoind. You can also use the DAEMONOPTS environment variable here.

4e) Mac OS X

Copy org.jotcoin.jotcoind.plist into ~/Library/LaunchAgents. Load the launch agent by
running `launchctl load ~/Library/LaunchAgents/org.jotcoin.jotcoind.plist`.

This Launch Agent will cause jotcoind to start whenever the user logs in.

NOTE: This approach is intended for those wanting to run jotcoind as the current user.
You will need to modify org.jotcoin.jotcoind.plist if you intend to use it as a
Launch Daemon with a dedicated jotcoin user.

5. Auto-respawn
-----------------------------------

Auto respawning is currently only configured for Upstart and systemd.
Reasonable defaults have been chosen but YMMV.
