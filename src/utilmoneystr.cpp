// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2015 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "utilmoneystr.h"

#include "primitives/transaction.h"
#include "tinyformat.h"
#include <cctype>

using namespace std;

std::string FormatMoney(const CAmount& n)
{
    // Note: not using straight sprintf here because we do NOT want
    // localized number formatting.
    const uint64_t n_abs = n < 0 ? uint64_t{0} - static_cast<uint64_t>(n) : n;
    int64_t quotient = n_abs/COIN;
    int64_t remainder = n_abs%COIN;
    string str = strprintf("%d.%08d", quotient, remainder);

    // Right-trim excess zeros before the decimal point:
    int nTrim = 0;
    for (int i = str.size()-1; (str[i] == '0' && std::isdigit(str[i-2])); --i)
        ++nTrim;
    if (nTrim)
        str.erase(str.size()-nTrim, nTrim);

    if (n < 0)
        str.insert((unsigned int)0, 1, '-');
    return str;
}


bool ParseMoney(const string& str, CAmount& nRet)
{
    return ParseMoney(str.c_str(), nRet);
}

bool ParseMoney(const char* input, CAmount& result)
{
    while (std::isspace(static_cast<unsigned char>(*input)))
        ++input;

    CAmount whole = 0;
    bool hasDigits = false;
    while (*input >= '0' && *input <= '9') {
        const int digit = *input++ - '0';
        if (whole > (MAX_MONEY / COIN - digit) / 10)
            return false;
        whole = whole * 10 + digit;
        hasDigits = true;
    }

    CAmount fraction = 0;
    if (*input == '.') {
        ++input;
        CAmount place = COIN / 10;
        while (*input >= '0' && *input <= '9') {
            if (place == 0)
                return false;
            fraction += (*input++ - '0') * place;
            place /= 10;
            hasDigits = true;
        }
    }
    while (std::isspace(static_cast<unsigned char>(*input)))
        ++input;
    if (!hasDigits || *input != '\0' || fraction > MAX_MONEY - whole * COIN)
        return false;

    result = whole * COIN + fraction;
    return true;
}

std::string FormatJotcoinAmount(CAmount amount, JotcoinUnit unit, bool groupThousands)
{
    CAmount factor = COIN;
    unsigned int decimals = 8;
    const char* symbol = u8"ι";
    switch (unit) {
    case JotcoinUnit::JOTCOIN: break;
    case JotcoinUnit::MILLIJOT: factor = MILLI_JOT; decimals = 5; symbol = u8"mι"; break;
    case JotcoinUnit::MICROJOT: factor = MICRO_JOT; decimals = 2; symbol = u8"µι"; break;
    case JotcoinUnit::JOTOSHI: factor = JOTOSHI; decimals = 0; symbol = "jsh"; break;
    }

    const uint64_t magnitude = amount < 0 ? uint64_t{0} - static_cast<uint64_t>(amount) : amount;
    std::string whole = std::to_string(magnitude / factor);
    if (groupThousands) {
        for (size_t position = whole.size(); position > 3;) {
            position -= 3;
            whole.insert(position, 1, ',');
        }
    }
    if (amount < 0)
        whole.insert(0, 1, '-');
    if (decimals != 0)
        whole += strprintf(".%0*d", decimals, magnitude % factor);
    return whole + " " + symbol;
}
