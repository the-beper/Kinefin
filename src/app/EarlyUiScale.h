// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings/InterfaceLayout.h"

#include <QString>
#include <QStringList>

namespace Kinefin {
struct StartupInterface {
    InterfaceLayout layout = InterfaceLayout::Desktop;
    int scalePercent = 100;
    bool operator==(const StartupInterface &) const = default;
};

// The interface scale in percent that the profile of this run stores (`main.uiScale`), for the one place that cannot wait for QApplication: Qt reads QT_SCALE_FACTOR only while it is constructed. `arguments` are the command-line arguments after the program name; `--config-dir` and `--profile` pick the settings file the way the rest of the start does. Read-only, and needs no QCoreApplication. A missing or unreadable file or key, a value outside the setting's choices or a file of a newer format gives the default of `layout`, the layout of this run (see `startupTvLayout`)
int startupUiScalePercent(const QStringList &arguments, InterfaceLayout layout);

// Whether this run uses the TV layout, resolved before QApplication from the raw arguments, because QCommandLineParser runs after it: the last of `--tv` and `--desktop` wins; otherwise the profile's `main.layout`, where `auto` (also the value of a missing, unreadable or unknown one) means TV when a `:`-separated part of PLASMA_PLATFORM is `mediacenter`. Same file and profile rules as `startupUiScalePercent`
bool startupTvLayout(const QStringList &arguments);

// The layout and the interface scale in percent that a start on the settings file at `settingsPath` uses without `--tv`, `--desktop` or QT_SCALE_FACTOR, by the file rules of the two functions above. It leaves the profile root alone, so a running app can call it
StartupInterface startupInterface(const QString &settingsPath);
} // namespace Kinefin
