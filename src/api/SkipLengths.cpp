// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "api/SkipLengths.h"

#include <QJsonValue>

#include <algorithm>
#include <cmath>

namespace Kinefin {
namespace {
constexpr qint64 kShortestMs = 1000;
constexpr qint64 kLongestMs = 600000;

// A length in milliseconds as whole seconds: a string of ASCII digits, as jellyfin-web writes it, or a whole JSON number; 0 for anything else or a length out of range
int secondsOf(const QJsonValue &value)
{
    qint64 ms = -1;
    if (value.isString()) {
        const QString text = value.toString();
        const bool digits = !text.isEmpty() && text.size() <= 7
                            && std::all_of(text.cbegin(), text.cend(),
                                           [](QChar c) { return c >= u'0' && c <= u'9'; });
        if (digits)
            ms = text.toLongLong();
    } else if (value.isDouble()) {
        const double number = value.toDouble();
        if (number >= kShortestMs && number <= kLongestMs && number == std::floor(number))
            ms = static_cast<qint64>(number);
    }
    if (ms < kShortestMs || ms > kLongestMs)
        return 0;
    return static_cast<int>((ms + 500) / 1000);
}
} // namespace

SkipLengths skipLengthsFrom(const QJsonObject &customPrefs)
{
    SkipLengths lengths;
    if (const int back = secondsOf(customPrefs.value(QStringLiteral("skipBackLength"))); back > 0)
        lengths.backSeconds = back;
    if (const int forward = secondsOf(customPrefs.value(QStringLiteral("skipForwardLength")));
        forward > 0)
        lengths.forwardSeconds = forward;
    return lengths;
}

} // namespace Kinefin
