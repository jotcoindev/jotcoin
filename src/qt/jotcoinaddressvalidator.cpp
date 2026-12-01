// Copyright (c) 2011-2014 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "utiladdress.h"
#include "jotcoinaddressvalidator.h"

#include "base58.h"

JotcoinAddressEntryValidator::JotcoinAddressEntryValidator(QObject *parent) :
    QValidator(parent)
{
}

QValidator::State JotcoinAddressEntryValidator::validate(QString &input, int &pos) const
{
    Q_UNUSED(pos);

    // Empty address is "intermediate" input
    if (input.isEmpty())
        return QValidator::Intermediate;

    // Correction
    for (int idx = 0; idx < input.size();)
    {
        bool removeChar = false;
        QChar ch = input.at(idx);
        // Corrections made are very conservative on purpose, to avoid
        // users unexpectedly getting away with typos that would normally
        // be detected, and thus sending to the wrong address.
        switch(ch.unicode())
        {
        // Qt categorizes these as "Other_Format" not "Separator_Space"
        case 0x200B: // ZERO WIDTH SPACE
        case 0xFEFF: // ZERO WIDTH NO-BREAK SPACE
            removeChar = true;
            break;
        default:
            break;
        }

        // Remove whitespace
        if (ch.isSpace())
            removeChar = true;

        // To next character
        if (removeChar)
            input.remove(idx, 1);
        else
            ++idx;
    }

    for (QChar ch : input) {
        const ushort c = ch.unicode();
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
            return QValidator::Invalid;
    }
    return QValidator::Acceptable;
}

JotcoinAddressCheckValidator::JotcoinAddressCheckValidator(QObject *parent) :
    QValidator(parent)
{
}

QValidator::State JotcoinAddressCheckValidator::validate(QString &input, int &pos) const
{
    Q_UNUSED(pos);
    // Validate the supplied Jotcoin address
    if (IsValidDestination(DecodeWalletAddress(input.toStdString())))
        return QValidator::Acceptable;

    return QValidator::Invalid;
}
