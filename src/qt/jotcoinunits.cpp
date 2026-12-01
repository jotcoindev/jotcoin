// Copyright (c) 2011-2016 The Bitcoin Core developers
// Copyright (c) 2018-2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "jotcoinunits.h"

#include "primitives/transaction.h"

#include <QStringList>

JotcoinUnits::JotcoinUnits(QObject *parent):
        QAbstractListModel(parent),
        unitlist(availableUnits())
{
}

QList<JotcoinUnits::Unit> JotcoinUnits::availableUnits()
{
    return {JOT, mJOT, uJOT, JSH};
}

bool JotcoinUnits::valid(int unit)
{
    return unit >= JOT && unit <= JSH;
}

QString JotcoinUnits::name(int unit)
{
    switch (unit) {
    case JOT: return QString::fromUtf8("ι");
    case mJOT: return QString::fromUtf8("mι");
    case uJOT: return QString::fromUtf8("µι");
    case JSH: return QStringLiteral("jsh");
    default: return QString();
    }
}

QString JotcoinUnits::description(int unit)
{
    switch (unit) {
    case JOT: return tr("Jotcoin");
    case mJOT: return tr("Millijot");
    case uJOT: return tr("Microjot");
    case JSH: return tr("Jotoshi");
    default: return QString();
    }
}

qint64 JotcoinUnits::factor(int unit)
{
    switch (unit) {
    case mJOT: return MILLI_JOT;
    case uJOT: return MICRO_JOT;
    case JSH: return JOTOSHI;
    default: return COIN;
    }
}

int JotcoinUnits::decimals(int unit)
{
    switch (unit) {
    case JOT: return 8;
    case mJOT: return 5;
    case uJOT: return 2;
    default: return 0;
    }
}

QString JotcoinUnits::format(int unit, const CAmount& nIn, bool fPlus, SeparatorStyle separators)
{
    // Note: not using straight sprintf here because we do NOT want
    // localized number formatting.
    if(!valid(unit))
        return QString(); // Refuse to format invalid unit
    qint64 n = (qint64)nIn;
    qint64 coin = factor(unit);
    int num_decimals = decimals(unit);
    const quint64 n_abs = n < 0 ? quint64(-(n + 1)) + 1 : quint64(n);
    qint64 quotient = n_abs / coin;
    qint64 remainder = n_abs % coin;
    QString quotient_str = QString::number(quotient);
    QString remainder_str = QString::number(remainder).rightJustified(num_decimals, '0');

    // Use SI-style thin space separators as these are locale independent and can't be
    // confused with the decimal marker.
    QChar thin_sp(THIN_SP_CP);
    int q_size = quotient_str.size();
    if (separators == separatorAlways || (separators == separatorStandard && q_size > 4))
        for (int i = 3; i < q_size; i += 3)
            quotient_str.insert(q_size - i, thin_sp);

    if (n < 0)
        quotient_str.insert(0, '-');
    else if (fPlus && n > 0)
        quotient_str.insert(0, '+');
    return num_decimals ? quotient_str + QStringLiteral(".") + remainder_str : quotient_str;
}


// NOTE: Using formatWithUnit in an HTML context risks wrapping
// quantities at the thousands separator. More subtly, it also results
// in a standard space rather than a thin space, due to a bug in Qt's
// XML whitespace canonicalisation
//
// Please take care to use formatHtmlWithUnit instead, when
// appropriate.

QString JotcoinUnits::formatWithUnit(int unit, const CAmount& amount, bool plussign, SeparatorStyle separators)
{
    return format(unit, amount, plussign, separators) + QString(" ") + name(unit);
}

QString JotcoinUnits::formatHtmlWithUnit(int unit, const CAmount& amount, bool plussign, SeparatorStyle separators)
{
    QString str(formatWithUnit(unit, amount, plussign, separators));
    str.replace(QChar(THIN_SP_CP), QString(THIN_SP_HTML));
    return QString("<span style='white-space: nowrap;'>%1</span>").arg(str);
}


bool JotcoinUnits::parse(int unit, const QString &value, CAmount *val_out)
{
    if(!valid(unit) || value.isEmpty())
        return false; // Refuse to parse invalid unit or empty string
    int num_decimals = decimals(unit);

    // Ignore spaces and thin spaces when parsing
    QStringList parts = removeSpaces(value).split(".");

    if(parts.size() > 2)
    {
        return false; // More than one dot
    }
    QString whole = parts[0];
    QString decimals;

    if(parts.size() > 1)
    {
        decimals = parts[1];
    }
    if(decimals.size() > num_decimals)
    {
        return false; // Exceeds max precision
    }
    if ((whole.isEmpty() || whole == "+" || whole == "-") && decimals.isEmpty())
        return false;
    if (num_decimals == 0 && parts.size() > 1)
        return false;
    bool ok = false;
    const QString str = whole + decimals.leftJustified(num_decimals, '0');
    const CAmount retvalue = str.toLongLong(&ok);
    if (ok && val_out)
        *val_out = retvalue;
    return ok;
}

QString JotcoinUnits::getAmountColumnTitle(int unit)
{
    QString amountTitle = QObject::tr("Amount");
    if (JotcoinUnits::valid(unit))
    {
        amountTitle += " ("+JotcoinUnits::name(unit) + ")";
    }
    return amountTitle;
}

int JotcoinUnits::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return unitlist.size();
}

QVariant JotcoinUnits::data(const QModelIndex &index, int role) const
{
    int row = index.row();
    if(row >= 0 && row < unitlist.size())
    {
        Unit unit = unitlist.at(row);
        switch(role)
        {
        case Qt::EditRole:
        case Qt::DisplayRole:
            return QVariant(name(unit));
        case Qt::ToolTipRole:
            return QVariant(description(unit));
        case UnitRole:
            return QVariant(static_cast<int>(unit));
        }
    }
    return QVariant();
}

CAmount JotcoinUnits::maxMoney()
{
    return MAX_MONEY;
}
