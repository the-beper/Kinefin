// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonObject>

namespace Kinefin {

// The skip lengths of the signed-in user's jellyfin-web playback settings, in whole seconds; the defaults are jellyfin-web's
struct SkipLengths {
    int backSeconds = 10;
    int forwardSeconds = 30;
    bool operator==(const SkipLengths &) const = default;
};

// The lengths that the `CustomPrefs` of the `usersettings` display preferences hold (`skipBackLength` and `skipForwardLength`, in milliseconds, which jellyfin-web's `userSettings.js` writes as strings), rounded to whole seconds; a missing key, or one that is not an integer number of milliseconds between 1 s and 10 min, keeps its default
SkipLengths skipLengthsFrom(const QJsonObject &customPrefs);

} // namespace Kinefin
