// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/InterfaceRestart.h"

#include "settings/ClientSettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <unistd.h>
#include <utility>

namespace Kinefin {
InterfaceRestart::InterfaceRestart(ClientSettings &settings, StartupInterface started,
                                   bool scaleFromEnvironment, QString program, QObject *parent)
    : QObject(parent), m_settings(settings), m_started(started),
      m_scaleFromEnvironment(scaleFromEnvironment), m_program(std::move(program))
{
    connect(&m_settings, &ClientSettings::valueChanged, this,
            [this](const QString &section, const QString &key) {
                if (section == QLatin1String("main")
                    && (key == QLatin1String("uiScale") || key == QLatin1String("layout")))
                    update();
            });
    update();
}

void InterfaceRestart::update()
{
    const StartupInterface next = startupInterface(m_settings.path());
    const bool needed = next.layout != m_started.layout
                        || (!m_scaleFromEnvironment && next.scalePercent != m_started.scalePercent);
    if (needed == m_needed)
        return;
    m_needed = needed;
    Q_EMIT neededChanged();
}

bool InterfaceRestart::request()
{
    // Checked while the app can still stay open: an exec that fails after the quit leaves no window
    if (!QFileInfo(m_program).isFile()
        || ::access(QFile::encodeName(m_program).constData(), X_OK) != 0) {
        qWarning("Kinefin cannot restart through %s", qPrintable(m_program));
        return false;
    }
    m_requested = true;
    return true;
}

QStringList restartArguments(const QString &profileId, const QString &profileRoot,
                             const QString &logLevel, bool ignoreCertificateErrors)
{
    QStringList arguments{QStringLiteral("--profile=") + profileId};
    if (!profileRoot.isEmpty())
        arguments << QStringLiteral("--config-dir=") + profileRoot;
    if (!logLevel.isEmpty())
        arguments << QStringLiteral("--log-level=") + logLevel;
    if (ignoreCertificateErrors)
        arguments << QStringLiteral("--ignore-certificate-errors");
    arguments << QStringLiteral("--open-settings");
    return arguments;
}

QString restartProgram(const QString &applicationFilePath, const QString &appDir)
{
    if (appDir.isEmpty())
        return applicationFilePath;
    const QString root = QDir::cleanPath(appDir);
    if (!QDir::cleanPath(applicationFilePath).startsWith(root + QLatin1Char('/')))
        return applicationFilePath;
    return root + QStringLiteral("/AppRun");
}
} // namespace Kinefin
