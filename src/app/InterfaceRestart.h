// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/EarlyUiScale.h"

#include <QObject>
#include <QString>
#include <QStringList>

namespace Kinefin {
class ClientSettings;

// The interface layout and scale apply only at start: `needed` tells whether the next start would use others than `started`, and `request` records the restart the user asks for from Settings. The settings file is compared, not the values in memory, so a change that could not be written asks for nothing; with `scaleFromEnvironment` (QT_SCALE_FACTOR was set) only the layout counts
class InterfaceRestart final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool needed READ needed NOTIFY neededChanged)

  public:
    // `program` is what the restart runs (see `restartProgram`)
    InterfaceRestart(ClientSettings &settings, StartupInterface started, bool scaleFromEnvironment,
                     QString program, QObject *parent = nullptr);

    [[nodiscard]] bool needed() const { return m_needed; }
    // Records that the app runs `program` again once it quits; false, with nothing recorded, when `program` is not an executable file
    Q_INVOKABLE bool request();
    [[nodiscard]] bool requested() const { return m_requested; }
    [[nodiscard]] QString program() const { return m_program; }

  Q_SIGNALS:
    void neededChanged();

  private:
    void update();

    ClientSettings &m_settings;
    const StartupInterface m_started;
    const bool m_scaleFromEnvironment;
    const QString m_program;
    bool m_needed = false;
    bool m_requested = false;
};

// The arguments after the program name for the restarted run: the same profile, profile root (empty for the XDG folders), log level (empty when none was given) and certificate override, and `--open-settings`. The layout flags, the window mode and a link are left out, so the settings decide the next run
QStringList restartArguments(const QString &profileId, const QString &profileRoot,
                             const QString &logLevel, bool ignoreCertificateErrors);

// `<appDir>/AppRun` when `applicationFilePath` lies under `appDir`, the AppImage's APPDIR, because AppRun prepares the environment the binary needs; otherwise `applicationFilePath`
QString restartProgram(const QString &applicationFilePath, const QString &appDir);
} // namespace Kinefin
