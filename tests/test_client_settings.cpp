// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "api/DeviceProfile.h"
#include "settings/ClientSettings.h"
#include "settings/SettingDefinitions.h"

#include <QAbstractItemModel>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <limits>

#include <unistd.h>

using Kinefin::ClientSettings;

namespace {
QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

// The settings that have another default in the TV layout: section, key, desktop default, TV default
struct TvDefault {
    QString section;
    QString key;
    QVariant desktop;
    QVariant tv;
};
QList<TvDefault> tvDefaults()
{
    return {{QStringLiteral("main"), QStringLiteral("uiScale"), 100, 150},
            {QStringLiteral("main"), QStringLiteral("uiDensity"), QStringLiteral("default"),
             QStringLiteral("comfortable")},
            {QStringLiteral("main"), QStringLiteral("screensaver"), QStringLiteral("none"),
             QStringLiteral("backdropscreensaver")}};
}
} // namespace

class TestClientSettings : public QObject {
    Q_OBJECT
  private:
    QTemporaryDir m_dir;
    QString path() const { return m_dir.filePath(QStringLiteral("kinefin.conf")); }

  private Q_SLOTS:
    void init()
    {
        QFile::remove(path());
        QFile::remove(path() + QStringLiteral(".broken"));
    }

    void defaultsAreServedAndNothingIsWritten()
    {
        {
            ClientSettings settings(path());
            for (const auto &definition : Kinefin::settingDefinitions()) {
                QCOMPARE(settings.value(definition.section, definition.key),
                         definition.defaultValue);
                QVERIFY(settings.isDefault(definition.section, definition.key));
            }
            QVERIFY(!settings.value(QStringLiteral("video"), QStringLiteral("nope")).isValid());
        }
        QVERIFY(!QFile::exists(path()));
    }

    void theTvLayoutHasItsOwnDefaults()
    {
        const auto tv = tvDefaults();
        {
            ClientSettings settings(path(), Kinefin::InterfaceLayout::Tv);
            for (const auto &definition : Kinefin::settingDefinitions()) {
                const auto match = std::find_if(tv.cbegin(), tv.cend(), [&](const TvDefault &d) {
                    return d.section == definition.section && d.key == definition.key;
                });
                const QVariant expected = match == tv.cend() ? definition.defaultValue : match->tv;
                QCOMPARE(settings.value(definition.section, definition.key), expected);
                QVERIFY(settings.isDefault(definition.section, definition.key));
            }
        }
        QVERIFY(!QFile::exists(path()));
    }

    void anExplicitValueStaysInTheTvLayout()
    {
        const QString section = QStringLiteral("main");
        const QString key = QStringLiteral("uiScale");
        {
            ClientSettings settings(path(), Kinefin::InterfaceLayout::Tv);
            QVERIFY(settings.setValue(section, key, 100));
            QVERIFY(!settings.isDefault(section, key));
        }
        QVERIFY(readAll(path()).contains("uiScale=100"));
        {
            ClientSettings reopened(path(), Kinefin::InterfaceLayout::Tv);
            QCOMPARE(reopened.value(section, key), 100);
            QVERIFY(!reopened.isDefault(section, key));
            // The default of the TV layout is not stored: the key goes and the scale follows the layout again
            QVERIFY(reopened.setValue(section, key, 150));
            QVERIFY(reopened.isDefault(section, key));
        }
        QVERIFY(!readAll(path()).contains("uiScale"));
        ClientSettings desktop(path(), Kinefin::InterfaceLayout::Desktop);
        QCOMPARE(desktop.value(section, key), 100);
    }

    void untouchedSettingsFollowTheLayout()
    {
        writeFile(path(), "[General]\nversion=1\n");
        ClientSettings desktop(path(), Kinefin::InterfaceLayout::Desktop);
        ClientSettings tv(path(), Kinefin::InterfaceLayout::Tv);
        for (const auto &d : tvDefaults()) {
            QCOMPARE(desktop.value(d.section, d.key), d.desktop);
            QCOMPARE(tv.value(d.section, d.key), d.tv);
        }
    }

    // A stored value that is the default of the other layout is a plain value in this one
    void aStoredDesktopDefaultIsKeptInTheTvLayout()
    {
        writeFile(path(), "[General]\nversion=1\n[main]\nuiDensity=default\nscreensaver=none\n");
        ClientSettings tv(path(), Kinefin::InterfaceLayout::Tv);
        QCOMPARE(tv.value(QStringLiteral("main"), QStringLiteral("uiDensity")),
                 QStringLiteral("default"));
        QCOMPARE(tv.value(QStringLiteral("main"), QStringLiteral("screensaver")),
                 QStringLiteral("none"));
        QVERIFY(!tv.isDefault(QStringLiteral("main"), QStringLiteral("uiDensity")));
    }

    void onlyThreeSettingsHaveATvDefault()
    {
        QSet<QString> withTvDefault;
        for (const auto &definition : Kinefin::settingDefinitions()) {
            if (!definition.tvDefaultValue.isValid()) {
                QCOMPARE(definition.defaultFor(Kinefin::InterfaceLayout::Tv),
                         definition.defaultValue);
                continue;
            }
            withTvDefault.insert(definition.section + QLatin1Char('.') + definition.key);
            QVERIFY(definition.tvDefaultValue != definition.defaultValue);
            QCOMPARE(definition.defaultFor(Kinefin::InterfaceLayout::Desktop),
                     definition.defaultValue);
            QVERIFY(
                Kinefin::validatedSettingValue(definition, definition.tvDefaultValue).isValid());
        }
        QCOMPARE(withTvDefault,
                 (QSet<QString>{QStringLiteral("main.uiScale"), QStringLiteral("main.uiDensity"),
                                QStringLiteral("main.screensaver")}));
    }

    void roundTripOfEveryType()
    {
        const QString multiline = QStringLiteral(" profile=gpu-hq\n# comment $x [a] =\nsub=\\n ");
        {
            ClientSettings settings(path());
            QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
            QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 150));
            QVERIFY(settings.setValue(QStringLiteral("video"),
                                      QStringLiteral("default_playback_speed"), 1.5));
            QVERIFY(settings.setValue(QStringLiteral("audio"), QStringLiteral("channels"),
                                      QStringLiteral("7.1,5.1,2.0")));
            QVERIFY(settings.setValue(QStringLiteral("other"), QStringLiteral("other_conf"),
                                      multiline));
            QVERIFY(settings.setValue(QStringLiteral("audio"), QStringLiteral("passthrough.dts-hd"),
                                      true));
        }
        ClientSettings reopened(path());
        QCOMPARE(reopened.value(QStringLiteral("main"), QStringLiteral("fullscreen")), true);
        QCOMPARE(reopened.value(QStringLiteral("video"), QStringLiteral("cache")), 150);
        QCOMPARE(reopened.value(QStringLiteral("video"), QStringLiteral("default_playback_speed")),
                 1.5);
        QCOMPARE(reopened.value(QStringLiteral("audio"), QStringLiteral("channels")),
                 QStringLiteral("7.1,5.1,2.0"));
        QCOMPARE(reopened.value(QStringLiteral("other"), QStringLiteral("other_conf")), multiline);
        QCOMPARE(reopened.value(QStringLiteral("audio"), QStringLiteral("passthrough.dts-hd")),
                 true);
    }

    void aValueEqualToTheDefaultIsNotStored()
    {
        ClientSettings settings(path());
        QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 500));
        QVERIFY(readAll(path()).contains("cache=500"));
        QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 75));
        QVERIFY(!readAll(path()).contains("cache"));
        QVERIFY(settings.isDefault(QStringLiteral("video"), QStringLiteral("cache")));
    }

    // The early reader of the interface scale (src/app/EarlyUiScale.cpp) reads this key before the application exists
    void theInterfaceScaleKeepsToItsSixChoices()
    {
        const auto *definition =
            Kinefin::findSetting(QStringLiteral("main"), QStringLiteral("uiScale"));
        QVERIFY(definition && !definition->hidden && !definition->label.isEmpty());
        QCOMPARE(QString::fromUtf8(definition->group.untranslatedText()),
                 QStringLiteral("Application"));
        QCOMPARE(definition->defaultValue, 100);
        QList<int> choices;
        for (const auto &option : definition->options)
            choices.append(option.value.toInt());
        QCOMPARE(choices, (QList<int>{100, 110, 125, 150, 175, 200}));
        {
            ClientSettings settings(path());
            QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("uiScale")), 100);
            QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 150));
            QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 130));
            QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"),
                                       QStringLiteral("175")));
        }
        QVERIFY(readAll(path()).contains("uiScale=150"));
        ClientSettings reopened(path());
        QCOMPARE(reopened.value(QStringLiteral("main"), QStringLiteral("uiScale")), 150);
        QVERIFY(reopened.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 100));
        QVERIFY(!readAll(path()).contains("uiScale"));
    }

    // The screensaver keeps jellyfin-web's keys and defaults; the two times take only the listed seconds
    void theScreensaverSettingsKeepTheirChoices()
    {
        const auto choices = [](const QString &key) {
            QList<int> values;
            const auto *definition = Kinefin::findSetting(QStringLiteral("main"), key);
            if (definition) {
                for (const auto &option : definition->options)
                    values.append(option.value.toInt());
            }
            return values;
        };
        ClientSettings settings(path());
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("screensaver")),
                 QStringLiteral("none"));
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("screensaverTime")), 180);
        QCOMPARE(
            settings.value(QStringLiteral("main"), QStringLiteral("backdropScreensaverInterval")),
            5);
        QCOMPARE(choices(QStringLiteral("screensaverTime")),
                 (QList<int>{60, 120, 180, 300, 600, 900, 1800}));
        QCOMPARE(choices(QStringLiteral("backdropScreensaverInterval")),
                 (QList<int>{5, 10, 15, 30, 60}));
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("screensaver"),
                                  QStringLiteral("backdropscreensaver")));
        QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("screensaver"),
                                   QStringLiteral("logoscreensaver")));
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("screensaverTime"), 900));
        QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("screensaverTime"), 45));
        QVERIFY(!settings.setValue(QStringLiteral("main"),
                                   QStringLiteral("backdropScreensaverInterval"), 7));
    }

    void invalidWritesAreRefused()
    {
        ClientSettings settings(path());
        QSignalSpy changed(&settings, &ClientSettings::valueChanged);
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("nope"), 1));
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("cache"),
                                   999)); // outside the list
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("cache"),
                                   QStringLiteral("75"))); // wrong type
        QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), 1));
        QVERIFY(!settings.setValue(QStringLiteral("video"),
                                   QStringLiteral("default_playback_speed"), 9.0));
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("hardwareDecoding"),
                                   QStringLiteral("osx_compat")));
        QVERIFY(!settings.setValue(QStringLiteral("main"), QStringLiteral("logLevel"),
                                   QStringLiteral("info"))); // hidden
        QCOMPARE(changed.size(), 0);
        QVERIFY(!QFile::exists(path()));
        // Numbers that are not finite or do not fit are refused, not converted
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 1e20));
        QVERIFY(!settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), std::nan("")));
        QVERIFY(!settings.setValue(QStringLiteral("video"),
                                   QStringLiteral("default_playback_speed"), std::nan("")));
        QVERIFY(!settings.setValue(QStringLiteral("video"),
                                   QStringLiteral("default_playback_speed"),
                                   std::numeric_limits<double>::infinity()));
        // Line breaks only where the setting is multiline
        QVERIFY(!settings.setValue(QStringLiteral("subtitles"), QStringLiteral("font"),
                                   QStringLiteral("a\nb")));
        QVERIFY(settings.setValue(QStringLiteral("other"), QStringLiteral("other_conf"),
                                  QStringLiteral("a\nb")));
        // A number from QML arrives as a double
        QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 150.0));
        QCOMPARE(settings.value(QStringLiteral("video"), QStringLiteral("cache")), 150);
    }

    void aHandEditedInvalidValueFallsBackToTheDefault()
    {
        writeFile(path(), "[video]\ncache=999\nhardwareDecoding=osx_compat\ndeinterlace=maybe\n\n["
                          "main]\nlogLevel=info\ndisablemouse=true\n");
        ClientSettings settings(path());
        QCOMPARE(settings.value(QStringLiteral("video"), QStringLiteral("cache")), 75);
        QCOMPARE(settings.value(QStringLiteral("video"), QStringLiteral("hardwareDecoding")),
                 QStringLiteral("copy"));
        QCOMPARE(settings.value(QStringLiteral("video"), QStringLiteral("deinterlace")), false);
        // Hidden values are read from the file even though the UI cannot set them
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("logLevel")),
                 QStringLiteral("info"));
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("disablemouse")), true);
    }

    void valueChangedFiresOnlyOnARealChange()
    {
        ClientSettings settings(path());
        QSignalSpy changed(&settings, &ClientSettings::valueChanged);
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"),
                                  false)); // already false
        QCOMPARE(changed.size(), 0);
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.at(0).at(0).toString(), QStringLiteral("main"));
        QCOMPARE(changed.at(0).at(1).toString(), QStringLiteral("fullscreen"));
    }

    void certificateErrorsIgnoredFollowsTheStoredValue()
    {
        ClientSettings settings(path());
        QSignalSpy changed(&settings, &ClientSettings::certificateErrorsIgnoredChanged);
        QVERIFY(!settings.certificateErrorsIgnored());
        QVERIFY(!settings.certificateErrorsIgnoredByCommandLine());
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
        QVERIFY(settings.certificateErrorsIgnored());
        QCOMPARE(changed.size(), 1);
        // The same value again is no change
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
        QCOMPARE(changed.size(), 1);
        QVERIFY(
            settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), false));
        QVERIFY(!settings.certificateErrorsIgnored());
        QCOMPARE(changed.size(), 2);
        // A visible setting of the Application group
        QVERIFY(
            Kinefin::findSetting(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"))->hidden
            == false);
    }

    void theCommandLineOverridesWithoutWritingTheStoredValue()
    {
        {
            ClientSettings settings(path());
            QSignalSpy changed(&settings, &ClientSettings::certificateErrorsIgnoredChanged);
            settings.setCertificateErrorsIgnoredByCommandLine(true);
            QVERIFY(settings.certificateErrorsIgnored());
            QVERIFY(settings.certificateErrorsIgnoredByCommandLine());
            QCOMPARE(changed.size(), 1);
            QVERIFY(!settings.value(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"))
                         .toBool());
            // The stored value changes under the flag: the effective value stays on and nothing is announced
            QVERIFY(
                settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
            QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"),
                                      false));
            QVERIFY(settings.certificateErrorsIgnored());
            QCOMPARE(changed.size(), 1);
        }
        // Nothing but the explicit writes above reached the file
        ClientSettings reopened(path());
        QVERIFY(!reopened.certificateErrorsIgnored());
        QVERIFY(reopened.isDefault(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors")));
    }

    void unknownKeysSurviveAWrite()
    {
        writeFile(path(), "[video]\nfuture_key=7\n");
        {
            ClientSettings settings(path());
            QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
        }
        QVERIFY(readAll(path()).contains("future_key=7"));
    }

    // A key of a setting that no longer exists is never read, listed or warned about, and stays in the file
    void aRemovedSettingStaysInTheFileAndIsIgnored()
    {
        writeFile(path(), "[downloads]\nparallel=3\nunmeteredOnly=false\n");
        const QString section = QStringLiteral("downloads");
        const QString removed = QStringLiteral("unmeteredOnly");
        {
            ClientSettings settings(path());
            QCOMPARE(settings.value(section, QStringLiteral("parallel")), 3);
            QVERIFY(!settings.value(section, removed).isValid());
            QVERIFY(!settings.setValue(section, removed, true));
            QVERIFY(settings.setValue(section, QStringLiteral("parallel"), 4));
        }
        QVERIFY(readAll(path()).contains("unmeteredOnly=false"));
    }

    void aNewerFileIsMovedAsideAndReplacedByDefaults()
    {
        const QByteArray newer = "[General]\nversion=2\n\n[main]\nfullscreen=true\n";
        writeFile(path(), newer);
        writeFile(path() + QStringLiteral(".broken"), "older broken file");
        ClientSettings settings(path());
        QCOMPARE(readAll(path() + QStringLiteral(".broken")), newer);
        QVERIFY(!QFile::exists(path()));
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("fullscreen")), false);
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
        QCOMPARE(readAll(path() + QStringLiteral(".broken")), newer); // untouched by later writes
    }

    void aNewerFileThatCannotBeMovedIsNeverOverwritten()
    {
        // A directory where the staging file must go makes the rename fail on every platform
        const QByteArray newer = "[General]\nversion=2\n\n[main]\nfullscreen=true\n";
        writeFile(path(), newer);
        QVERIFY(QDir().mkpath(path() + QStringLiteral(".broken.new/keep")));
        {
            ClientSettings settings(path());
            QSignalSpy failed(&settings, &ClientSettings::saveFailed);
            QVERIFY(
                settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
            QCOMPARE(failed.size(), 1);
            // The change lives in memory for this session
            QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors")),
                     true);
        }
        QCOMPARE(readAll(path()), newer);
        QDir(path() + QStringLiteral(".broken.new")).removeRecursively();
    }

    void withoutAPathTheSettingsLiveInMemory()
    {
        ClientSettings settings{QString()};
        QSignalSpy failed(&settings, &ClientSettings::saveFailed);
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
        QCOMPARE(failed.size(), 1);
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("fullscreen")), true);
    }

    void anUnwritableFileKeepsTheChangeInMemory()
    {
        if (geteuid() == 0)
            QSKIP("root ignores file permissions");
        ClientSettings settings(path());
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
        QVERIFY(
            QFile::setPermissions(m_dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QSignalSpy failed(&settings, &ClientSettings::saveFailed);
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreen"), true));
        QCOMPARE(failed.size(), 1);
        QCOMPARE(settings.value(QStringLiteral("main"), QStringLiteral("fullscreen")), true);
        QVERIFY(QFile::setPermissions(m_dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                                        | QFileDevice::ExeOwner));
    }

    void profilesHaveTheirOwnFile()
    {
        qputenv("XDG_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8());
        QStandardPaths::setTestModeEnabled(false);
        const QString first = ClientSettings::pathForProfile(QStringLiteral("one"));
        const QString second = ClientSettings::pathForProfile(QStringLiteral("two"));
        QVERIFY(!first.isEmpty());
        QVERIFY(first != second);
        QVERIFY(first.endsWith(QStringLiteral("/profiles/one/kinefin.conf")));
        QVERIFY(ClientSettings::pathForProfile(QStringLiteral("../x")).isEmpty());
    }

    void theSectionModelFollowsTheSettings()
    {
        ClientSettings settings(path());
        auto *model =
            qobject_cast<QAbstractItemModel *>(settings.sectionModel(QStringLiteral("video")));
        QVERIFY(model);
        QVERIFY(model->rowCount() > 0);
        QHash<QString, int> rows;
        const auto roles = model->roleNames();
        const int keyRole = roles.key("key");
        const int valueRole = roles.key("value");
        for (int row = 0; row < model->rowCount(); ++row)
            rows.insert(model->index(row, 0).data(keyRole).toString(), row);
        QVERIFY(rows.contains(QStringLiteral("cache")));
        QVERIFY(!rows.contains(QStringLiteral("aspect"))); // hidden
        QVERIFY(!rows.contains(QStringLiteral("audio_delay.normal")));

        QSignalSpy changed(model, &QAbstractItemModel::dataChanged);
        QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("cache"), 500));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.at(0).at(0).value<QModelIndex>().row(),
                 rows.value(QStringLiteral("cache")));
        QCOMPARE(model->index(rows.value(QStringLiteral("cache")), 0).data(valueRole), 500);
        QVERIFY(model->setData(model->index(rows.value(QStringLiteral("deinterlace")), 0), true,
                               valueRole));
        QCOMPARE(settings.value(QStringLiteral("video"), QStringLiteral("deinterlace")), true);
        QVERIFY(
            !model->setData(model->index(rows.value(QStringLiteral("cache")), 0), 3, valueRole));
        // The same model object serves every request of a section
        QCOMPARE(settings.sectionModel(QStringLiteral("video")), model);
    }

    void settingsGroupsCoverEveryVisibleSetting()
    {
        ClientSettings settings(path());
        QHash<QString, QStringList> visible;
        for (const auto &definition : Kinefin::settingDefinitions()) {
            if (!definition.hidden)
                visible[definition.section].append(definition.key);
        }
        QVERIFY(!visible.isEmpty());
        for (auto it = visible.cbegin(); it != visible.cend(); ++it) {
            const QString &section = it.key();
            const QStringList groups = settings.sectionGroups(section);
            QVERIFY2(!groups.isEmpty(), qPrintable(section));
            QStringList unique = groups;
            unique.removeDuplicates();
            QVERIFY2(unique.size() == groups.size(), qPrintable(section));
            // A section is one card without a heading, or only named groups
            QVERIFY2(groups == QStringList{QString()} || !groups.contains(QString()),
                     qPrintable(section));
            QStringList covered;
            for (const QString &group : groups) {
                auto *model =
                    qobject_cast<QAbstractItemModel *>(settings.sectionModel(section, group));
                QVERIFY2(model && model->rowCount() > 0, qPrintable(section + group));
                const int keyRole = model->roleNames().key("key");
                QStringList keys;
                for (int row = 0; row < model->rowCount(); ++row)
                    keys.append(model->index(row, 0).data(keyRole).toString());
                // The rows of a group are consecutive in the table
                QCOMPARE(it.value().mid(it.value().indexOf(keys.constFirst()), keys.size()), keys);
                covered += keys;
            }
            QStringList expected = it.value();
            expected.sort();
            covered.sort();
            QCOMPARE(covered, expected);
            // The whole section is still one model of every visible row
            QVERIFY(qobject_cast<QAbstractItemModel *>(settings.sectionModel(section))->rowCount()
                    == it.value().size());
        }
        // Hidden-only and unknown sections have no group
        QVERIFY(settings.sectionGroups(QStringLiteral("state")).isEmpty());
        QVERIFY(settings.sectionGroups(QStringLiteral("nope")).isEmpty());
        // The group model follows the same settings
        auto *passthrough = qobject_cast<QAbstractItemModel *>(settings.sectionModel(
            QStringLiteral("audio"), settings.sectionGroups(QStringLiteral("audio")).constLast()));
        QSignalSpy changed(passthrough, &QAbstractItemModel::dataChanged);
        QVERIFY(
            settings.setValue(QStringLiteral("audio"), QStringLiteral("passthrough.ac3"), true));
        QCOMPARE(changed.size(), 1);
    }

    void theDeviceProfileOptionsStartAtTheirDefaults()
    {
        ClientSettings settings(path());
        const Kinefin::DeviceProfileOptions defaults;
        Kinefin::DeviceProfileOptions fromSettings = settings.deviceProfileOptions();
        QCOMPARE(fromSettings.channels, defaults.channels);
        QCOMPARE(fromSettings.preferTranscodeToH265, defaults.preferTranscodeToH265);
        QCOMPARE(fromSettings.allowTranscodeToHevc, defaults.allowTranscodeToHevc);
        QCOMPARE(fromSettings.forceTranscodeHevc, defaults.forceTranscodeHevc);
        QCOMPARE(fromSettings.forceTranscode4k, defaults.forceTranscode4k);
        QCOMPARE(fromSettings.forceTranscodeAv1, defaults.forceTranscodeAv1);
        QCOMPARE(fromSettings.forceTranscodeHdr, defaults.forceTranscodeHdr);
        QCOMPARE(fromSettings.forceTranscodeHi10p, defaults.forceTranscodeHi10p);
        QCOMPARE(fromSettings.forceTranscodeDovi, defaults.forceTranscodeDovi);
        QCOMPARE(fromSettings.alwaysForceTranscode, defaults.alwaysForceTranscode);
        QVERIFY(settings.setValue(QStringLiteral("video"), QStringLiteral("force_transcode_dovi"),
                                  false));
        QVERIFY(settings.setValue(QStringLiteral("audio"), QStringLiteral("channels"),
                                  QStringLiteral("auto")));
        fromSettings = settings.deviceProfileOptions();
        QVERIFY(!fromSettings.forceTranscodeDovi);
        QCOMPARE(fromSettings.channels, QStringLiteral("auto"));
    }

    void windowGeometryRoundTripsAndStaysOutOfTheSettingsPage()
    {
        {
            ClientSettings settings(path());
            QVERIFY(settings.windowGeometry().isEmpty());
            settings.setWindowGeometry(QRect(10, -20, 1280, 720));
            QCOMPARE(settings.windowGeometry(), QRect(10, -20, 1280, 720));
            // Hidden: the generic setter refuses it
            QVERIFY(!settings.setValue(QStringLiteral("state"), QStringLiteral("geometry"),
                                       QStringLiteral("0,0,800,600")));
        }
        ClientSettings reopened(path());
        QCOMPARE(reopened.windowGeometry(), QRect(10, -20, 1280, 720));
        auto *model =
            qobject_cast<QAbstractItemModel *>(reopened.sectionModel(QStringLiteral("state")));
        QCOMPARE(model->rowCount(), 0);
    }

    void aNonsenseGeometryIsIgnoredOnRead()
    {
        const QStringList bad = {QStringLiteral("1,2,3"),
                                 QStringLiteral("a,b,c,d"),
                                 QStringLiteral("0,0,10,10"),
                                 QStringLiteral("0,0,99999,600"),
                                 QStringLiteral("999999,0,800,600"),
                                 QStringLiteral("0,0,800,-600"),
                                 QStringLiteral("2147483647,0,800,600"),
                                 QStringLiteral("-2147483648,0,800,600"),
                                 QStringLiteral("0,0,2147483647,600")};
        for (const QString &text : bad) {
            writeFile(path(), "[General]\nversion=1\n\n[state]\ngeometry=" + text.toUtf8() + "\n");
            ClientSettings settings(path());
            QVERIFY2(settings.windowGeometry().isEmpty(), qPrintable(text));
        }
    }

    void anEmptyGeometryIsNotStored()
    {
        ClientSettings settings(path());
        settings.setWindowGeometry(QRect());
        QVERIFY(settings.windowGeometry().isEmpty());
        QVERIFY(!QFile::exists(path()));
    }
};
QTEST_GUILESS_MAIN(TestClientSettings)
#include "test_client_settings.moc"
