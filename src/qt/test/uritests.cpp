// Copyright (c) 2009-2014 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "uritests.h"

#include "jotcoinaddressvalidator.h"
#include "jotcoinunits.h"
#include "chainparams.h"
#include "utiladdress.h"
#include "guiutil.h"
#include "walletmodel.h"

#include <QUrl>

void URITests::uriTests()
{
    SendCoinsRecipient rv;
    QUrl uri;
    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?req-dontexist="));
    QVERIFY(!GUIUtil::parseJotcoinURI(uri, &rv));

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?dontexist="));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString());
    QVERIFY(rv.amount == 0);

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?label=Wikipedia Example Address"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString("Wikipedia Example Address"));
    QVERIFY(rv.amount == 0);

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?amount=0.001"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString());
    QVERIFY(rv.amount == 100000);

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?amount=1.001"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString());
    QVERIFY(rv.amount == 100100000);

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?amount=100&label=Wikipedia Example"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.amount == 10000000000LL);
    QVERIFY(rv.label == QString("Wikipedia Example"));

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?message=Wikipedia Example Address"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString());

    QVERIFY(GUIUtil::parseJotcoinURI("jotcoin://D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?message=Wikipedia Example Address", &rv));
    QVERIFY(rv.address == QString("D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W"));
    QVERIFY(rv.label == QString());

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?req-message=Wikipedia Example Address"));
    QVERIFY(GUIUtil::parseJotcoinURI(uri, &rv));

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?amount=1,000&label=Wikipedia Example"));
    QVERIFY(!GUIUtil::parseJotcoinURI(uri, &rv));

    uri.setUrl(QString("jotcoin:D75tWpb8K1S7NmH4Zx6rewF9WQrcZv245W?amount=1,000.0&label=Wikipedia Example"));
    QVERIFY(!GUIUtil::parseJotcoinURI(uri, &rv));
}

void URITests::denominationRoundTrip()
{
    QCOMPARE(JotcoinUnits::formatWithUnit(JotcoinUnits::JOT, 0), QString::fromUtf8("0.00000000 ι"));
    QCOMPARE(JotcoinUnits::format(JotcoinUnits::JSH, 1), QString("1"));
    QCOMPARE(JotcoinUnits::format(JotcoinUnits::mJOT, 1), QString("0.00001"));
    QCOMPARE(JotcoinUnits::format(JotcoinUnits::uJOT, 1), QString("0.01"));
    QVERIFY(!JotcoinUnits::parse(JotcoinUnits::JSH, "1.0", nullptr));
    for (const auto unit : JotcoinUnits::availableUnits()) {
        for (CAmount amount : {CAmount(0), CAmount(1), -CAmount(1), MAX_MONEY, -MAX_MONEY}) {
            CAmount parsed = 0;
            QVERIFY(JotcoinUnits::parse(unit, JotcoinUnits::format(unit, amount), &parsed));
            QCOMPARE(parsed, amount);
        }
    }
}

void URITests::walletAddressNetworks()
{
    WitnessV1ScriptHash witness;
    *witness.begin() = 1;
    const auto check = [&witness](const std::string& network, const QString& prefix, const char* obsoleteHrp) {
        SelectParams(network);
        const std::string address = EncodeWalletAddress(witness);
        QVERIFY(QString::fromStdString(address).startsWith(prefix));
        QVERIFY(DecodeWalletAddress(address) == CTxDestination(witness));
        const std::string oldAddress = EncodeDestination(witness, obsoleteHrp);
        QVERIFY(!IsValidDestination(DecodeWalletAddress(oldAddress)));
        SendCoinsRecipient request;
        request.address = QString::fromStdString(address);
        SendCoinsRecipient parsed;
        QVERIFY(GUIUtil::parseJotcoinURI(GUIUtil::formatJotcoinURI(request), &parsed));
        QCOMPARE(parsed.address, request.address);
        QString input = QString::fromStdString(address);
        int position = input.size();
        JotcoinAddressEntryValidator entry(nullptr);
        JotcoinAddressCheckValidator check(nullptr);
        QCOMPARE(entry.validate(input, position), QValidator::Acceptable);
        QCOMPARE(check.validate(input, position), QValidator::Acceptable);
        const auto wrongNetwork = EncodeDestination(witness, prefix.startsWith("jot") ? "tjot" : "jot");
        QVERIFY(!IsValidDestination(DecodeWalletAddress(wrongNetwork)));
    };
    check(CBaseChainParams::MAIN, "jot1p", "cnt");
    check(CBaseChainParams::TESTNET, "tjot1p", "tcnt");
    check(CBaseChainParams::REGTEST, "rjot1p", "rcnt");
    SelectParams(CBaseChainParams::MAIN);
}
