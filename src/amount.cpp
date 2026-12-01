// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2021-2022 The Soqucoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "amount.h"

#include "utilmoneystr.h"

#include <boost/multiprecision/cpp_int.hpp>

const std::string CURRENCY_UNIT = "JOT";

namespace {

CAmount ClampFeeAmount(const boost::multiprecision::int128_t& value)
{
    if (value > INT64_MAX)
        return INT64_MAX;
    if (value < INT64_MIN)
        return INT64_MIN;
    return static_cast<CAmount>(value);
}

} // namespace

CFeeRate::CFeeRate(const CAmount& feePaid, size_t bytes)
{
    nSatoshisPerK = bytes == 0 ? 0 :
        ClampFeeAmount(boost::multiprecision::int128_t(feePaid) * 1000 / bytes);
}

CAmount CFeeRate::GetFee(size_t bytes) const
{
    const CAmount fee = ClampFeeAmount(boost::multiprecision::int128_t(nSatoshisPerK) * bytes / 1000);
    if (fee == 0 && bytes != 0)
        return (nSatoshisPerK > 0) - (nSatoshisPerK < 0);
    return fee;
}

CFeeRate& CFeeRate::operator+=(const CFeeRate& other)
{
    nSatoshisPerK = ClampFeeAmount(boost::multiprecision::int128_t(nSatoshisPerK) + other.nSatoshisPerK);
    return *this;
}

std::string CFeeRate::ToString() const
{
    return FormatJotcoinAmount(nSatoshisPerK) + "/kB";
}
