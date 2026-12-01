// Copyright (c) 2014-2016 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "networkstyle.h"

#include "guiconstants.h"

#include <QApplication>

static const struct {
    const char *networkId;
    const char *appName;
    const char *titleAddText;
} network_styles[] = {
    {"main", QAPP_APP_NAME_DEFAULT, ""},
    {"test", QAPP_APP_NAME_TESTNET, QT_TRANSLATE_NOOP("SplashScreen", "[testnet]")},
    {"regtest", QAPP_APP_NAME_TESTNET, "[regtest]"}
};
static const unsigned network_styles_count = sizeof(network_styles)/sizeof(*network_styles);

QIcon NetworkStyle::applicationIcon()
{
    QIcon icon(QStringLiteral(":/icons/jotcoin"));
    icon.addFile(QStringLiteral(":/icons/jotcoin-32"), QSize(32, 32));
    icon.addFile(QStringLiteral(":/icons/jotcoin-64"), QSize(64, 64));
    icon.addFile(QStringLiteral(":/icons/jotcoin-128"), QSize(128, 128));
    return icon;
}

// titleAddText needs to be const char* for tr()
NetworkStyle::NetworkStyle(const QString& appName, const char* titleAddText)
    : appName(appName),
      appIcon(applicationIcon()),
      titleAddText(qApp->translate("SplashScreen", titleAddText))
{
}

const NetworkStyle *NetworkStyle::instantiate(const QString &networkId)
{
    for (unsigned x=0; x<network_styles_count; ++x)
    {
        if (networkId == network_styles[x].networkId)
        {
            return new NetworkStyle(
                    network_styles[x].appName,
                    network_styles[x].titleAddText);
        }
    }
    return 0;
}
