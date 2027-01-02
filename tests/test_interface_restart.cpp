// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/EarlyUiScale.h"
#include "app/InterfaceRestart.h"
#include "settings/ClientSettings.h"
#include "settings/ProfilePaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using Kinefin::ClientSettings;
using Kinefin::InterfaceLayout;
using Kinefin::InterfaceRestart;
using Kinefin::restartArguments;
using Kinefin::restartProgram;
using Kinefin::StartupInterface;

namespace {
void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

bool setMain(ClientSettings &settings, const char *key, const QVariant &value)
{
    return settings.setValue(QStringLiteral("main"), QLatin1String(key), value);
}

// Any file that can run: the test itself
QString runnableProgram()
{
    return QCoreApplication::applicationFilePath();
}
} // namespace

class TestInterfaceRestart : public QObject {
    Q_OBJECT
  private:
    QTemporaryDir m_dir;
    QString path() const { return m_dir.filePath(QStringLiteral("kinefin.conf")); }

  private Q_SLOTS:
    void init()
    {
        QFile::remove(path());
        qunsetenv("PLASMA_PLATFORM");
    }

    void cleanup() { Kinefin::setProfileRoot({}); }

    void aChangeIsNeededAndChangingBackIsNot()
    {
        {
            ClientSettings settings(path(), InterfaceLayout::Desktop);
            InterfaceRestart restart(settings, {InterfaceLayout::Desktop, 100}, false,
                                     runnableProgram());
            QSignalSpy spy(&restart, &InterfaceRestart::neededChanged);
            QVERIFY(!restart.needed());
            QVERIFY(setMain(settings, "uiScale", 125));
            QVERIFY(restart.needed());
            QCOMPARE(spy.count(), 1);
            QVERIFY(setMain(settings, "uiScale", 150));
            QVERIFY(restart.needed());
            QCOMPARE(spy.count(), 1);
            QVERIFY(setMain(settings, "uiScale", 100));
            QVERIFY(!restart.needed());
            QCOMPARE(spy.count(), 2);
            QVERIFY(setMain(settings, "layout", QStringLiteral("tv")));
            QVERIFY(restart.needed());
            QVERIFY(setMain(settings, "layout", QStringLiteral("desktop")));
            QVERIFY(!restart.needed());
            // Outside Plasma Bigscreen `auto` is the desktop layout this run started with
            QVERIFY(setMain(settings, "layout", QStringLiteral("auto")));
            QVERIFY(!restart.needed());
            QCOMPARE(spy.count(), 4);
            // Only the two settings that apply at start count
            QVERIFY(setMain(settings, "uiDensity", QStringLiteral("compact")));
            QCOMPARE(spy.count(), 4);
            // What the file already holds counts from the start
            QVERIFY(setMain(settings, "uiScale", 200));
            const InterfaceRestart later(settings, {InterfaceLayout::Desktop, 100}, false,
                                         runnableProgram());
            QVERIFY(later.needed());
        }
        QFile::remove(path());
        // A TV run compares with the TV default, which is not stored
        qputenv("PLASMA_PLATFORM", "mediacenter");
        ClientSettings settings(path(), InterfaceLayout::Tv);
        InterfaceRestart restart(settings, {InterfaceLayout::Tv, 150}, false, runnableProgram());
        QVERIFY(!restart.needed());
        QVERIFY(setMain(settings, "uiScale", 100));
        QVERIFY(restart.needed());
        QVERIFY(setMain(settings, "uiScale", 150));
        QVERIFY(!restart.needed());
        QVERIFY(setMain(settings, "layout", QStringLiteral("desktop")));
        QVERIFY(restart.needed());
        QVERIFY(setMain(settings, "layout", QStringLiteral("auto")));
        QVERIFY(!restart.needed());
    }

    void theScaleFromTheEnvironmentOnlyWatchesTheLayout()
    {
        ClientSettings settings(path(), InterfaceLayout::Desktop);
        InterfaceRestart restart(settings, {InterfaceLayout::Desktop, 100}, true,
                                 runnableProgram());
        QSignalSpy spy(&restart, &InterfaceRestart::neededChanged);
        QVERIFY(setMain(settings, "uiScale", 200));
        QVERIFY(!restart.needed());
        QCOMPARE(spy.count(), 0);
        QVERIFY(setMain(settings, "layout", QStringLiteral("tv")));
        QVERIFY(restart.needed());
        QCOMPARE(spy.count(), 1);
        QVERIFY(setMain(settings, "layout", QStringLiteral("desktop")));
        QVERIFY(!restart.needed());
        QCOMPARE(spy.count(), 2);
    }

    void restartArgumentsKeepProfileRootAndOverrides()
    {
        const QStringList plain{QStringLiteral("--profile=default"),
                                QStringLiteral("--open-settings")};
        QCOMPARE(restartArguments(QStringLiteral("default"), {}, {}, false), plain);
        const QString root = QStringLiteral("/srv/kinefin data");
        const QStringList everything{
            QStringLiteral("--profile=kids"), QStringLiteral("--config-dir=/srv/kinefin data"),
            QStringLiteral("--log-level=debug"), QStringLiteral("--ignore-certificate-errors"),
            QStringLiteral("--open-settings")};
        QCOMPARE(restartArguments(QStringLiteral("kids"), root, QStringLiteral("debug"), true),
                 everything);
    }

    void theRestartArgumentsReadTheSameProfileBeforeQApplication()
    {
        // A root whose name needs the `=` form of the option, with two profiles; the restarted one is not the default
        const QString root = m_dir.filePath(QStringLiteral("config dir=1"));
        QJsonArray profiles;
        profiles.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("default")},
                                    {QStringLiteral("name"), QStringLiteral("default")}});
        profiles.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("other")},
                                    {QStringLiteral("name"), QStringLiteral("kids")}});
        const QJsonObject index{{QStringLiteral("defaultProfile"), QStringLiteral("default")},
                                {QStringLiteral("profiles"), profiles}};
        writeFile(QDir(root).filePath(QStringLiteral("profiles.json")),
                  QJsonDocument(index).toJson());
        writeFile(QDir(root).filePath(QStringLiteral("profiles/default/kinefin.conf")),
                  "[main]\nuiScale=125\n");
        writeFile(QDir(root).filePath(QStringLiteral("profiles/other/kinefin.conf")),
                  "[main]\nlayout=tv\nuiScale=175\n");
        // Built from the running app's profile root, then read with none set, as a new process does
        const QString other = QStringLiteral("other");
        Kinefin::setProfileRoot(root);
        const QStringList arguments = restartArguments(other, Kinefin::profileRoot(), {}, false);
        const QString settingsPath = ClientSettings::pathForProfile(other);
        Kinefin::setProfileRoot({});
        QVERIFY(Kinefin::startupTvLayout(arguments));
        QCOMPARE(Kinefin::startupUiScalePercent(arguments, InterfaceLayout::Tv), 175);
        // The file the running app compares with is the one the restart reads
        const StartupInterface next = Kinefin::startupInterface(settingsPath);
        QCOMPARE(next.layout, InterfaceLayout::Tv);
        QCOMPARE(next.scalePercent, 175);
    }

    void theAppImageRestartsThroughAppRun()
    {
        const QString appDir = QStringLiteral("/tmp/.mount_KinefiAb12");
        const QString appRun = appDir + QStringLiteral("/AppRun");
        const QString bundled = appDir + QStringLiteral("/usr/bin/kinefin");
        QCOMPARE(restartProgram(bundled, appDir), appRun);
        QCOMPARE(restartProgram(bundled, appDir + QStringLiteral("/")), appRun);
        // Outside an AppImage, the Flatpak included, the binary runs again
        const QString installed = QStringLiteral("/app/bin/kinefin");
        QCOMPARE(restartProgram(installed, {}), installed);
        // An APPDIR inherited from another AppImage, or a folder that only starts with its name
        QCOMPARE(restartProgram(installed, appDir), installed);
        const QString lookalike = appDir + QStringLiteral("x/usr/bin/kinefin");
        QCOMPARE(restartProgram(lookalike, appDir), lookalike);
    }

    void aProgramThatCannotRunIsNotRequested()
    {
        const QString plainFile = m_dir.filePath(QStringLiteral("not-executable"));
        writeFile(plainFile, "#!/bin/sh\n");
        QVERIFY(QFile::setPermissions(plainFile, QFile::ReadOwner | QFile::WriteOwner));
        const QStringList programs{QString(), m_dir.filePath(QStringLiteral("missing")), plainFile,
                                   m_dir.path()};
        const QRegularExpression warning(QStringLiteral("cannot restart"));
        ClientSettings settings(path(), InterfaceLayout::Desktop);
        for (const QString &program : programs) {
            InterfaceRestart restart(settings, {InterfaceLayout::Desktop, 100}, false, program);
            QTest::ignoreMessage(QtWarningMsg, warning);
            QVERIFY2(!restart.request(), qPrintable(program));
            QVERIFY2(!restart.requested(), qPrintable(program));
        }
    }

    void aProgramThatCanRunIsRequested()
    {
        ClientSettings settings(path(), InterfaceLayout::Desktop);
        InterfaceRestart restart(settings, {InterfaceLayout::Desktop, 100}, false,
                                 runnableProgram());
        QVERIFY(!restart.requested());
        QVERIFY(restart.request());
        QVERIFY(restart.requested());
        QCOMPARE(restart.program(), runnableProgram());
    }
};
QTEST_GUILESS_MAIN(TestInterfaceRestart)
#include "test_interface_restart.moc"
