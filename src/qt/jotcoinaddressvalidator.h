// Copyright (c) 2011-2014 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef JOTCOIN_QT_ADDRESSVALIDATOR_H
#define JOTCOIN_QT_ADDRESSVALIDATOR_H

#include <QValidator>

/** Base58 entry widget validator, checks for valid characters and
 * removes some whitespace.
 */
class JotcoinAddressEntryValidator : public QValidator
{
    Q_OBJECT

public:
    explicit JotcoinAddressEntryValidator(QObject *parent);

    State validate(QString &input, int &pos) const;
};

/** Bitcoin address widget validator, checks for a valid bitcoin address.
 */
class JotcoinAddressCheckValidator : public QValidator
{
    Q_OBJECT

public:
    explicit JotcoinAddressCheckValidator(QObject *parent);

    State validate(QString &input, int &pos) const;
};

#endif // JOTCOIN_QT_ADDRESSVALIDATOR_H
