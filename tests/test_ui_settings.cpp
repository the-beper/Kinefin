// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// UI tests of the settings pages and the user preferences
#include "UiHarness.h"
#include "app/EarlyUiScale.h"
#include "app/InterfaceRestart.h"

namespace {
// The focus item as a failure message names it
QString settingsFocusText(const Ui &ui)
{
    const QQuickItem *focus = ui.window->activeFocusItem();
    return focus ? Ui::describe(focus) : QStringLiteral("no focus item");
}

// An InterfaceRestart on the settings of the Ui, given to the shell as src/main.cpp gives it; declared after the Ui, it takes itself back from the shell before it goes
struct ShellRestart {
    explicit ShellRestart(Ui &ui, const QString &program = QStringLiteral("/bin/true"))
        : restart(ui.settings, Kinefin::startupInterface(ui.settings.path()), false, program),
          m_ui(&ui)
    {
        attached = attach(ui, "interfaceRestart", &restart);
    }
    ~ShellRestart()
    {
        if (attached)
            attach(*m_ui, "interfaceRestart", nullptr);
    }

    Kinefin::InterfaceRestart restart;
    bool attached = false;

  private:
    Ui *m_ui;
};

// The file holds the layout of the Ui and a scale of 100%, as the start of this run read them
bool storeRunInterface(Ui &ui)
{
    const QString layout = ui.tv() ? QStringLiteral("tv") : QStringLiteral("desktop");
    return ui.settings.setValue(QStringLiteral("main"), QStringLiteral("layout"), layout)
           && ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 100);
}

// The Restart Now button of the box once its action bar is built and the page takes input, null before
QQuickItem *restartNowButton(const Ui &ui)
{
    for (QQuickItem *item : allItems(ui.item(QStringLiteral("interfaceRestartBox")))) {
        const auto *action = item->property("action").value<QObject *>();
        if (action && action->objectName() == QLatin1String("interfaceRestartNow")
            && item->isVisible() && item->isEnabled() && item->width() > 0
            && item->activeFocusOnTab())
            return item;
    }
    return nullptr;
}

bool restartBoxShown(const Ui &ui)
{
    const QQuickItem *box = ui.item(QStringLiteral("interfaceRestartBox"));
    return box && box->isVisible() && restartNowButton(ui) != nullptr;
}

// The box sits right under the card of Interface Scale and Interface Layout, before the next group
bool restartBoxUnderTheApplicationCard(const Ui &ui)
{
    const QQuickItem *box = ui.item(QStringLiteral("interfaceRestartBox"));
    const QQuickItem *application = ui.item(QStringLiteral("settingsGroupCard_1"));
    const QQuickItem *next = ui.item(QStringLiteral("settingsGroupCard_2"));
    return box && application && next && box->height() > 0
           && sceneRect(box).top() >= sceneRect(application).bottom()
           && sceneRect(box).bottom() <= sceneRect(next).top();
}
} // namespace

class TestUiSettings : public UiTestCase {
    Q_OBJECT

  private Q_SLOTS:
    // Color Scheme recolours the open window at once, through the palette that Kirigami follows, and Auto gives the platform's colors back
    void theColorSchemeSettingRecoloursTheWindowAtOnce()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        Kinefin::followColorScheme(ui.settings);
        // The palette is the process's: a failure half way must not leave the next tests of the area dark
        const auto restore = qScopeGuard([&ui] {
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("colorScheme"),
                                 QStringLiteral("auto"));
        });
        const QColor before = ui.window->color();
        QVERIFY(before.lightness() > 128);
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("colorScheme"),
                                     QStringLiteral("dark")));
        QTRY_VERIFY(ui.window->color().lightness() < 128);
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("colorScheme"),
                                     QStringLiteral("light")));
        QTRY_VERIFY(ui.window->color().lightness() > 128);
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("colorScheme"),
                                     QStringLiteral("auto")));
        QTRY_COMPARE(ui.window->color(), before);
    }

    // Signed out, the window has no bar and its main menu button floats in the top corner, which the panes of Settings reach: the button goes while Settings shows, at every width and with an entry open in a narrow window, and is back once Settings is left; the list stays at the top
    void theSignedOutSettingsHideTheCornerMenu()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QQuickItem *button = ui.item(QStringLiteral("mainMenuButton"));
        QVERIFY(button);
        for (const int width : {1000, 520}) {
            QVERIFY(ui.opensWindowOfWidth(width, 640));
            QVERIFY(buildState(ui, QStringLiteral("settings")));
            QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
            QQuickItem *heading = ui.item(QStringLiteral("settingsListHeader"));
            QVERIFY(page && heading);
            QTRY_VERIFY2(!button->isVisible(), qPrintable(QString::number(width)));
            QVERIFY(ui.item(QStringLiteral("settingsBackButton"))->isVisible());
            QVERIFY2(heading->mapToItem(page, QPointF(0, 0)).y() < 18,
                     qPrintable(QString::number(heading->mapToItem(page, QPointF(0, 0)).y())));
        }
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("settingsPage")), "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("main"))));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QVERIFY(!button->isVisible());
        // The entry closes with Alt+Left, and the back button before the heading leaves Settings: on the Servers page the menu button is there again
        QTest::keyClick(ui.window, Qt::Key_Left, Qt::AltModifier);
        QQuickItem *back = ui.item(QStringLiteral("settingsBackButton"));
        QTRY_VERIFY(back && back->isVisible());
        ui.clickCenter(back);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QTRY_VERIFY(button->isVisible());
        QCOMPARE(button->parentItem(), ui.item(QStringLiteral("cornerMenuSlot")));
        // Signed in at a wide width, where the rail holds the menu, the list heading is at the top too
        QVERIFY(ui.opensWindowOfWidth(1000, 640));
        QVERIFY(ui.signIn());
        QMetaObject::invokeMethod(ui.shellAction(QStringLiteral("settingsAction")), "trigger");
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) != nullptr);
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QQuickItem *heading = ui.item(QStringLiteral("settingsListHeader"));
        QVERIFY(heading);
        QVERIFY(!ui.item(QStringLiteral("settingsBackButton"))->isVisible());
        QTRY_VERIFY2(heading->mapToItem(page, QPointF(0, 0)).y() < 1,
                     qPrintable(QString::number(heading->mapToItem(page, QPointF(0, 0)).y())));
    }

    void theGeneralSettingsWarnWhileCertificateErrorsAreIgnored()
    {
        Ui ui(m_home->path());
        QVERIFY(
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), false));
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        auto *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        QCOMPARE(page->property("activeSection").toString(), QStringLiteral("main"));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Ignore Certificate Errors")));
        QQuickItem *warning = ui.item(QStringLiteral("certificateErrorsWarning"));
        QVERIFY(warning);
        QVERIFY(!warning->isVisible());

        QVERIFY(
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), true));
        QTRY_VERIFY(warning->isVisible());
        QCOMPARE(warning->property("text").toString(),
                 QStringLiteral("Certificate errors are ignored: anyone on the network could read "
                                "the password and the session"));

        QVERIFY(
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), false));
        QTRY_VERIFY(!warning->isVisible());
    }

    // Forced by --ignore-certificate-errors: the box says so even with the switch off, which cannot undo it
    void theGeneralSettingsSayWhenTheCommandLineIgnoresCertificateErrors()
    {
        Ui ui(m_home->path());
        QVERIFY(
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors"), false));
        ui.settings.setCertificateErrorsIgnoredByCommandLine(true);
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QQuickItem *warning = ui.item(QStringLiteral("certificateErrorsWarning"));
        QVERIFY(warning);
        QTRY_VERIFY(warning->isVisible());
        QVERIFY(warning->property("text").toString().contains(
            QStringLiteral("for this run (--ignore-certificate-errors)")));
        // The switch says it too: on, and out of reach for the run
        QQuickItem *toggle = nullptr;
        for (QQuickItem *candidate : allItems(ui.item(QStringLiteral("settingsPage")))) {
            if (QString::fromLatin1(candidate->metaObject()->className())
                    .contains(QLatin1String("FormSwitchDelegate"))
                && candidate->property("text").toString()
                       == QStringLiteral("Ignore Certificate Errors"))
                toggle = candidate;
        }
        QVERIFY(toggle);
        QVERIFY(toggle->property("checked").toBool());
        QVERIFY(!toggle->isEnabled());
        QVERIFY(
            !ui.settings.value(QStringLiteral("main"), QStringLiteral("ignoreSSLErrors")).toBool());
    }

    // The interface scale is a choice row that says it applies at the next start and follows the stored value
    void theGeneralSettingsOfferTheInterfaceScaleForTheNextStart()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 100));
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Interface Scale")));
        QQuickItem *choice = nullptr;
        for (QQuickItem *candidate : allItems(ui.item(QStringLiteral("settingsPage")))) {
            if (QString::fromLatin1(candidate->metaObject()->className())
                    .contains(QLatin1String("FormComboBoxDelegate"))
                && candidate->property("text").toString() == QStringLiteral("Interface Scale"))
                choice = candidate;
        }
        QVERIFY(choice);
        QCOMPARE(choice->property("description").toString(),
                 QStringLiteral("Takes effect the next time Kinefin starts"));
        QCOMPARE(choice->property("currentIndex").toInt(), 0);
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 150));
        QTRY_COMPARE(choice->property("currentIndex").toInt(), 3);
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 100));
    }

    // A stored Interface Scale or Interface Layout that differs from the one of this run shows the box that offers the restart, also after Settings is left and opened again, until the value is changed back
    void changingTheInterfaceOffersARestartUntilItIsChangedBack()
    {
        Ui ui(m_home->path());
        QVERIFY(storeRunInterface(ui));
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        ShellRestart shell(ui);
        QVERIFY(shell.attached);
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Interface Scale")));
        QVERIFY(ui.item(QStringLiteral("interfaceRestartBox")));
        QVERIFY(!restartBoxShown(ui));

        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 125));
        QTRY_VERIFY(restartBoxShown(ui));
        QCOMPARE(ui.item(QStringLiteral("interfaceRestartBox"))->property("text").toString(),
                 QStringLiteral("Restart Kinefin to apply the interface changes"));
        QCOMPARE(restartNowButton(ui)->property("text").toString(), QStringLiteral("Restart Now"));
        QTRY_VERIFY(restartBoxUnderTheApplicationCard(ui));

        // The state belongs to the application, not to the page
        QQuickItem *back = ui.item(QStringLiteral("settingsBackButton"));
        QVERIFY(back);
        ui.clickCenter(back);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QTRY_VERIFY(restartBoxShown(ui));

        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 100));
        QTRY_VERIFY(!restartBoxShown(ui));
        const QString runLayout = ui.tv() ? QStringLiteral("tv") : QStringLiteral("desktop");
        const QString otherLayout = ui.tv() ? QStringLiteral("desktop") : QStringLiteral("tv");
        QVERIFY(
            ui.settings.setValue(QStringLiteral("main"), QStringLiteral("layout"), otherLayout));
        QTRY_VERIFY(restartBoxShown(ui));
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("layout"), runLayout));
        QTRY_VERIFY(!restartBoxShown(ui));
        QVERIFY(!shell.restart.requested());
    }

    // Restart Now closes the window as Ctrl+Q does and leaves the new start to the application, once it has quit
    void restartNowClosesTheWindowAndRecordsTheRestart()
    {
        Ui ui(m_home->path());
        QVERIFY(storeRunInterface(ui));
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        ShellRestart shell(ui);
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 125));
        QTRY_VERIFY(restartBoxShown(ui));
        QVERIFY(!shell.restart.requested());
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto quitAgain =
            qScopeGuard([] { QGuiApplication::setQuitOnLastWindowClosed(true); });
        QVERIFY(QMetaObject::invokeMethod(restartNowButton(ui), "click"));
        QTRY_VERIFY(!ui.window->isVisible());
        QVERIFY(shell.restart.requested());
    }

    // Unsaved User preferences ask first, and Cancel keeps the window and drops the restart: a later close only quits
    void keepEditingCancelsTheRestart()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        ShellRestart shell(ui);
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto quitAgain =
            qScopeGuard([] { QGuiApplication::setQuitOnLastWindowClosed(true); });
        QVERIFY(QMetaObject::invokeMethod(ui.engine.rootObjects().constFirst(), "restartNow"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Cancel")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(ui.window->isVisible());
        QVERIFY(prefs->dirty());
        QVERIFY(!shell.restart.requested());
        ui.window->close();
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Discard")));
        QTRY_VERIFY(!ui.window->isVisible());
        QVERIFY(!shell.restart.requested());
    }

    // Discard answers the question and the restart goes on with the close
    void discardingTheDraftGoesOnWithTheRestart()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        ShellRestart shell(ui);
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto quitAgain =
            qScopeGuard([] { QGuiApplication::setQuitOnLastWindowClosed(true); });
        QVERIFY(QMetaObject::invokeMethod(ui.engine.rootObjects().constFirst(), "restartNow"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(!shell.restart.requested());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Discard")));
        QTRY_VERIFY(!ui.window->isVisible());
        QVERIFY(shell.restart.requested());
        QVERIFY(remote.posts.isEmpty());
    }

    // A program that cannot be run (the build was moved or deleted since it started) keeps Kinefin open, and a notification says what to do
    void aProgramThatCannotRunKeepsKinefinOpen()
    {
        Ui ui(m_home->path());
        QVERIFY(storeRunInterface(ui));
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        const QString program = m_home->filePath(QStringLiteral("missing/kinefin"));
        ShellRestart shell(ui, program);
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 125));
        QTRY_VERIFY(restartBoxShown(ui));
        // A close that went through would end the test run
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto quitAgain =
            qScopeGuard([] { QGuiApplication::setQuitOnLastWindowClosed(true); });
        QVERIFY(QMetaObject::invokeMethod(restartNowButton(ui), "click"));
        QTRY_VERIFY(
            ui.showsText(QStringLiteral("Kinefin could not restart: close it and open it again")));
        QVERIFY(ui.window->isVisible());
        QVERIFY(!shell.restart.requested());
        QVERIFY(!ui.window->property("restartOnClose").toBool());
        QVERIFY(restartBoxShown(ui));
        // The log names the program that could not run: that warning is the case itself
        QMutexLocker locker(&gWarningsMutex);
        const QStringList logged = gWarnings.filter(program);
        QCOMPARE(logged.size(), qsizetype(1));
        gWarnings.removeAll(logged.constFirst());
    }

    void theRedesignedSettingsAreResponsive()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QVERIFY(ui.opensWindowOfWidth(1000));
        auto *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        QTRY_VERIFY(!page->property("narrow").toBool());
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        // The list names itself, as System Settings does
        QQuickItem *listHeader = ui.item(QStringLiteral("settingsListHeader"));
        QVERIFY(listHeader && listHeader->isVisible());
        QCOMPARE(listHeader->property("text").toString(), QStringLiteral("Settings"));
        auto *audio = ui.item(QStringLiteral("settingsCategory_audio"));
        QVERIFY(audio);
        ui.clickCenter(audio);
        QTRY_COMPARE(page->property("activeSection").toString(), QStringLiteral("audio"));
        QCOMPARE(ui.stackDepth(), 2);
        // The groups of the category are cards of their own, each under its heading
        QTRY_VERIFY(ui.item(QStringLiteral("settingsGroupCard_1")) != nullptr);
        QVERIFY(ui.showsText(QStringLiteral("Output")));
        QVERIFY(ui.showsText(QStringLiteral("Passthrough")));
        // Narrow: the entry that was open stays open in place of the list, and Back brings the list back
        QVERIFY(ui.opensWindowOfWidth(440));
        QTRY_VERIFY(page->property("narrow").toBool());
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QTRY_VERIFY(!ui.item(QStringLiteral("settingsCategory_main"))->isVisible());
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_main"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
        // An entry of the list opens in place, and the stack stays as deep
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_video")));
        QTRY_COMPARE(page->property("activeSection").toString(), QStringLiteral("video"));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
    }

    void theSettingsFormIsCenteredAtEveryWidth_data()
    {
        QTest::addColumn<int>("width");
        for (const int width : {440, 560, 800, 1000, 1600, 2560})
            QTest::addRow("%d", width) << width;
    }

    void theSettingsFormIsCenteredAtEveryWidth()
    {
        QFETCH(int, width);
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QVERIFY(ui.opensWindowOfWidth(width));
        QStringList problems;
        QTRY_VERIFY2((problems = settingsFormProblems(ui, width)).isEmpty(),
                     qPrintable(problems.join(QLatin1Char('\n'))));
        QTRY_VERIFY2((problems = ui.layoutProblems()).isEmpty(),
                     qPrintable(problems.join(QLatin1Char('\n'))));
    }

    // The mpv Configuration entry says whether the profile's mpv.conf is there, how much of it applies and what is wrong with the rest
    void theMpvConfigurationEntryReportsTheProfilesMpvConf()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("library")));
        QFile::remove(ui.settings.mpvConfPath());
        QVERIFY(
            QMetaObject::invokeMethod(ui.shellAction(QStringLiteral("settingsAction")), "trigger"));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) != nullptr);
        QQuickItem *settings = ui.item(QStringLiteral("settingsPage"));
        // Only the mpv Configuration entry has the card
        QVERIFY(!ui.item(QStringLiteral("settingsMpvConfCard"))
                || !ui.item(QStringLiteral("settingsMpvConfCard"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(settings, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("other"))));
        QQuickItem *card = nullptr;
        QTRY_VERIFY((card = ui.item(QStringLiteral("settingsMpvConfCard"))) != nullptr);
        QTRY_VERIFY(card->isVisible());
        QTRY_VERIFY(ui.showsText(QStringLiteral("There is no mpv.conf in the profile folder")));
        QVERIFY(!ui.item(QStringLiteral("settingsMpvConfProblems"))->isVisible());

        QFile file(ui.settings.mpvConfPath());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("deband=yes\nscripts=/tmp/x.lua\nBad Name=1\n");
        file.close();
        QQuickItem *check = ui.item(QStringLiteral("settingsMpvConfCheck"));
        QVERIFY(check);
        ui.clickCenter(check);
        QTRY_VERIFY(ui.showsText(QStringLiteral("1 line of mpv.conf is valid")));
        QQuickItem *problems = ui.item(QStringLiteral("settingsMpvConfProblems"));
        QVERIFY(problems);
        QTRY_VERIFY(problems->isVisible());
        QTRY_VERIFY(problems->property("text").toString().contains(
            QStringLiteral("Line 2: the option scripts is not allowed")));
        QVERIFY(problems->property("text").toString().contains(
            QStringLiteral("Line 3: this is not an option line")));
        QFile::remove(ui.settings.mpvConfPath());
    }

    // Offscreen there is no compositor to describe an HDR output: the row stays, disabled, and says why
    void hdrSettingDisabledWithReason()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("library")));
        QQuickItem *settings = openSettings(ui);
        QVERIFY(settings);
        QVERIFY(QMetaObject::invokeMethod(settings, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("video"))));
        const auto findRow = [&] {
            for (QQuickItem *candidate : allItems(settings)) {
                if (candidate->inherits("QQuickLoader")
                    && candidate->property("key").toString() == QLatin1String("hdr_output"))
                    return candidate;
            }
            return static_cast<QQuickItem *>(nullptr);
        };
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = findRow()) != nullptr);
        QVERIFY(row->isVisible());
        QTRY_VERIFY(row->property("item").value<QQuickItem *>() != nullptr);
        const auto *delegate = row->property("item").value<QQuickItem *>();
        QVERIFY(!delegate->isEnabled());
        // Either reason holds here (the build has no HDR output, or the desktop does not offer it): the row shows the shell's own text for it
        Kinefin::HdrOutput *hdr = hdrOutputOf(ui);
        QVERIFY(hdr);
        QVERIFY(!hdr->available());
        QVERIFY(!hdr->unavailableReason().isEmpty());
        QCOMPARE(delegate->property("description").toString(), hdr->unavailableReason());
    }

    // The speed spin box counts hundredths and writes from valueChanged: a stored value it rounds stays as it is until the user steps it
    void theSpeedSpinBoxWritesOnlyAStepOfTheUser()
    {
        const QString section = QStringLiteral("video");
        const QString key = QStringLiteral("default_playback_speed");
        Ui ui(m_home->path());
        QVERIFY(ui.settings.setValue(section, key, 1.003));
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection", Q_ARG(QVariant, section)));
        const auto findRow = [&] {
            for (QQuickItem *candidate : allItems(page)) {
                if (candidate->inherits("QQuickLoader")
                    && candidate->property("key").toString() == key)
                    return candidate;
            }
            return static_cast<QQuickItem *>(nullptr);
        };
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = findRow()) != nullptr);
        QQuickItem *spinBox = nullptr;
        QTRY_VERIFY((spinBox = row->property("item").value<QQuickItem *>()) != nullptr);
        QTRY_COMPARE(spinBox->property("value").toInt(), 100);
        QCOMPARE(ui.settings.value(section, key), QVariant(1.003));

        QVERIFY(QMetaObject::invokeMethod(spinBox, "increase"));
        QTRY_COMPARE(spinBox->property("value").toInt(), 105);
        QCOMPARE(ui.settings.value(section, key), QVariant(1.05));
    }

    void aClickedSettingsEntryTakesTheFocusFrameAlong()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QVERIFY(openSettings(ui) != nullptr);
        // The page gives the active entry the keys when it opens
        QQuickItem *main = ui.item(QStringLiteral("settingsCategory_main"));
        QTRY_VERIFY(main && main->hasActiveFocus());
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_user")) != nullptr);
        QQuickItem *user = ui.item(QStringLiteral("settingsCategory_user"));
        QQuickItem *audio = ui.item(QStringLiteral("settingsCategory_audio"));
        QVERIFY(user && audio);
        // A click moves the keys along without a focus frame: no other entry keeps one and looks chosen
        ui.clickCenter(user);
        QTRY_VERIFY(user->hasActiveFocus());
        QVERIFY(!main->property("visualFocus").toBool());
        QVERIFY(!user->property("visualFocus").toBool());
        // The form comes a moment after the click, the spinner in its place meanwhile
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QTRY_VERIFY(!ui.item(QStringLiteral("userPreferencesBuilding"))->isVisible());
        ui.clickCenter(audio);
        QTRY_VERIFY(audio->hasActiveFocus());
        QVERIFY(!user->property("checked").toBool());
        QVERIFY(!user->property("visualFocus").toBool());
        QVERIFY(audio->property("checked").toBool());
    }

    void theNewBadgeSettingExplainsItself()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("library"))));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Show New Badge on Recently Added Items")));
        QTRY_VERIFY(ui.showsText(QStringLiteral("marked New until they are played"), false));
    }

    // Cinema Mode is a switch of the Video category, on by default, that says what it needs
    void theCinemaModeSettingExplainsItself()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("video"))));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Cinema Mode")));
        QTRY_VERIFY(ui.showsText(QStringLiteral("The server needs an intros plugin"), false));
        QQuickItem *toggle = nullptr;
        for (QQuickItem *candidate : allItems(page)) {
            if (QString::fromLatin1(candidate->metaObject()->className())
                    .contains(QLatin1String("FormSwitchDelegate"))
                && candidate->property("text").toString() == QStringLiteral("Cinema Mode"))
                toggle = candidate;
        }
        QVERIFY(toggle);
        QVERIFY(toggle->property("checked").toBool());
    }

    // Theme Songs and Theme Videos are switches of the Library category, off by default, in a Details Pages card of their own
    void theThemeSettingsAreOffAndSayWhatTheyPlay()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("library"))));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Details Pages")));
        QTRY_VERIFY(
            ui.showsText(QStringLiteral("theme songs while its details page is open"), false));
        QVERIFY(ui.showsText(QStringLiteral("theme video in place of its backdrop"), false));
        for (const QString &label :
             {QStringLiteral("Theme Songs"), QStringLiteral("Theme Videos")}) {
            QQuickItem *toggle = nullptr;
            for (QQuickItem *candidate : allItems(page)) {
                if (QString::fromLatin1(candidate->metaObject()->className())
                        .contains(QLatin1String("FormSwitchDelegate"))
                    && candidate->property("text").toString() == label)
                    toggle = candidate;
            }
            QVERIFY2(toggle, qPrintable(label));
            QVERIFY(!toggle->property("checked").toBool());
        }
    }

    // The slow-connection switch says it also measures the connection before a stream from outside the server's network
    void theSlowConnectionSettingSaysItMeasures()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("video"))));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Lower Quality on Slow Connections")));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Measures the connection before playing"), false));
    }

    void theUserFormComesOnceAfterQuickSectionChanges()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        // In and out and in again faster than the form starts: one form, for the entry chosen last
        for (const QString &section :
             {QStringLiteral("user"), QStringLiteral("audio"), QStringLiteral("user")})
            QVERIFY(QMetaObject::invokeMethod(page, "selectSection", Q_ARG(QVariant, section)));
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QCOMPARE(page->property("activeSection").toString(), QStringLiteral("user"));
        QCOMPARE(ui.itemsStartingWith(QStringLiteral("userPreferencesForm")).size(), 1);
        // Out again before it starts: no form comes
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("video"))));
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("user"))));
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("video"))));
        QTest::qWait(300);
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QVERIFY(!ui.item(QStringLiteral("userPreferencesBuilding"))->isVisible());
    }

    void aSecondVisitToUserShowsItsValuesAtOnce()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("audio"))));
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        // Another device changes a value meanwhile
        auto *prefs = ui.controller.userConfiguration();
        const bool played = prefs->playDefaultAudioTrack();
        remote.configuration[QStringLiteral("PlayDefaultAudioTrack")] = !played;
        // Back on User: the values loaded before show while the server is read again, no Loading on the way
        PropertyRecorder states(prefs, "state");
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("user"))));
        QQuickItem *check = nullptr;
        QTRY_VERIFY((check = ui.item(QStringLiteral("prefPlayDefaultAudioTrack"))) != nullptr);
        QVERIFY(prefs->loaded());
        // The user is already in the form when the answer comes: the new value lands and the keys stay where they are
        check->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(check->hasActiveFocus());
        QTRY_COMPARE(prefs->playDefaultAudioTrack(), !played);
        QTest::qWait(100);
        QVERIFY(check->hasActiveFocus());
        QVERIFY(!states.values.contains(qreal(Kinefin::UserConfigurationModel::Loading)));
    }

    void aNarrowUserEntryGivesItsFormTheKeys()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(440));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QTRY_VERIFY(page->property("narrow").toBool());
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_user")) != nullptr);
        // The entry opens in place of the list while its form is still to come: the form takes the keys once it is there
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_user")));
        const QQuickItem *form = nullptr;
        QTRY_VERIFY((form = ui.item(QStringLiteral("userPreferencesForm"))) != nullptr);
        QTRY_VERIFY([&] {
            for (QQuickItem *item = ui.window->activeFocusItem(); item; item = item->parentItem()) {
                if (item == form)
                    return true;
            }
            return false;
        }());
    }

    void settingsShowsTheUserEntryOnlyWithASession()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        // A wide window leaves Settings through the tabs: no Back button in the header
        QVERIFY(!ui.item(QStringLiteral("headerBackButton"))->isVisible());
        // Signed out: the entries of this device only, and no link to the server preferences
        QVERIFY(ui.item(QStringLiteral("settingsCategory_main"))->isVisible());
        QVERIFY(ui.item(QStringLiteral("settingsCategory_user")) == nullptr);
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("audio"))));
        QTRY_COMPARE(page->property("activeSection").toString(), QStringLiteral("audio"));
        QVERIFY(!ui.item(QStringLiteral("settingsTwinCard"))->isVisible());
        // Signed in: the entry comes after the entries of this device, in the same list
        QVERIFY(ui.signIn());
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QVERIFY(
            QMetaObject::invokeMethod(ui.shellAction(QStringLiteral("settingsAction")), "trigger"));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_user")) != nullptr);
        QQuickItem *user = ui.item(QStringLiteral("settingsCategory_user"));
        QVERIFY(user->isVisible());
        QCOMPARE(user->property("text").toString(), QStringLiteral("User"));
        QCOMPARE(user->parentItem(),
                 ui.item(QStringLiteral("settingsCategory_other"))->parentItem());
        QVERIFY(ui.item(QStringLiteral("settingsCategory_other"))->mapToScene(QPointF(0, 0)).y()
                < user->mapToScene(QPointF(0, 0)).y());
        QCOMPARE(ui.item(QStringLiteral("settingsCategory_other"))->property("text").toString(),
                 QStringLiteral("mpv Configuration"));
        // Quick Connect and the profile are no entries of Settings, though the server has the first on and lets the user change the second: the main menu and the users page have them
        QTRY_VERIFY(ui.controller.quickConnectAvailable());
        QVERIFY(ui.controller.currentUserCanEditProfile());
        QVERIFY(ui.item(QStringLiteral("settingsCategory_quickconnect")) == nullptr);
        QVERIFY(ui.item(QStringLiteral("settingsCategory_profile")) == nullptr);
        // The form is not alive until the entry is chosen
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        ui.clickCenter(user);
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QCOMPARE(ui.item(QStringLiteral("settingsContentHeading"))->property("text").toString(),
                 QStringLiteral("User"));
        QCOMPARE(ui.stackDepth(), 2);
    }

    // Allow Volume Above 100% raises the limit of the player, and the Audio section warns for as long as the setting is on: as soon as it changes while the section shows, and only in that section
    void theAudioSettingsWarnWhileTheVolumeLimitIsRaised()
    {
        Ui ui(m_home->path());
        QVERIFY(
            ui.settings.setValue(QStringLiteral("audio"), QStringLiteral("volume_boost"), false));
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settingsSection")));
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        // The box lives in the card of its group, which the section builds again when it shows: it is looked up each time
        const auto warning = [&ui] { return ui.item(QStringLiteral("volumeBoostWarning")); };
        const auto warningShown = [&warning] {
            const QQuickItem *box = warning();
            return box && box->isVisible();
        };
        QVERIFY(page && warning());
        QTRY_VERIFY(ui.showsText(QStringLiteral("Allow Volume Above 100%")));
        QVERIFY(!warningShown());
        QQuickItem *toggle = nullptr;
        for (QQuickItem *candidate : allItems(page)) {
            if (QString::fromLatin1(candidate->metaObject()->className())
                    .contains(QLatin1String("FormSwitchDelegate"))
                && candidate->property("text").toString()
                       == QStringLiteral("Allow Volume Above 100%"))
                toggle = candidate;
        }
        QVERIFY(toggle);
        QCOMPARE(toggle->property("description").toString(),
                 QStringLiteral("Raises the volume limit of the player to 200%"));
        QVERIFY(!toggle->property("checked").toBool());

        QVERIFY(
            ui.settings.setValue(QStringLiteral("audio"), QStringLiteral("volume_boost"), true));
        QTRY_VERIFY(warningShown());
        QCOMPARE(warning()->property("text").toString(),
                 QStringLiteral("A volume above 100% amplifies the sound beyond the source: it can "
                                "distort, and it can be loud enough to harm your hearing or your "
                                "speakers"));
        // The box belongs to the Audio section: another one has none, and Audio has it again on return
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("main"))));
        QTRY_COMPARE(page->property("activeSection").toString(), QStringLiteral("main"));
        QTRY_VERIFY(!warningShown());
        QVERIFY(QMetaObject::invokeMethod(page, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("audio"))));
        QTRY_COMPARE(page->property("activeSection").toString(), QStringLiteral("audio"));
        QTRY_VERIFY(warningShown());

        QVERIFY(
            ui.settings.setValue(QStringLiteral("audio"), QStringLiteral("volume_boost"), false));
        QTRY_VERIFY(!warningShown());
    }

    // A setting that is already on when Settings opens shows the box with the section, with no change to wait for
    void theVolumeWarningShowsFromTheStartWhenTheSettingIsOn()
    {
        Ui ui(m_home->path());
        QVERIFY(
            ui.settings.setValue(QStringLiteral("audio"), QStringLiteral("volume_boost"), true));
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("settingsSection")));
        // Looked up each time: the card of the group that holds it is built again with the section
        QTRY_VERIFY([&ui] {
            const QQuickItem *box = ui.item(QStringLiteral("volumeBoostWarning"));
            return box && box->isVisible();
        }());
        QTRY_VERIFY(ui.showsText(QStringLiteral("Allow Volume Above 100%")));
    }

    void theMainMenuOffersNoUserPreferences()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(ui.shellAction(QStringLiteral("userPreferencesAction")) == nullptr);
        QObject *menu = ui.openMainMenuByClick();
        QVERIFY(menu);
        QStringList names;
        for (const QQuickItem *entry : ui.menuItems(QStringLiteral("mainMenu")))
            names << entry->objectName();
        // No entry is about preferences: those live in Settings
        QVERIFY(names.contains(QLatin1String("menuSettingsItem")));
        for (const QString &name : std::as_const(names))
            QVERIFY2(!name.contains(QLatin1String("Preferences"), Qt::CaseInsensitive),
                     qPrintable(name));
        QVERIFY(QMetaObject::invokeMethod(menu, "close"));
        QTRY_VERIFY(!menu->property("visible").toBool());
    }

    void userPreferencesOpenFromSettingsAndShowTheStoredValues()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        // Settings marks the menu button, no tab is marked, and the form is a page of its own no more
        QCOMPARE(ui.window->property("currentSection").toString(), QStringLiteral("settings"));
        QTRY_VERIFY(ui.item(QStringLiteral("sidebarMenuButton"))->property("marked").toBool());
        QCOMPARE(ui.stackDepth(), 2);
        // The stored values: the language names come from the catalog
        QQuickItem *audio = ui.item(QStringLiteral("prefAudioLanguage"));
        QQuickItem *subtitles = ui.item(QStringLiteral("prefSubtitleLanguage"));
        QVERIFY(audio && subtitles);
        QTRY_COMPARE(comboBoxIn(audio)->property("displayText").toString(),
                     QStringLiteral("Italian"));
        QTRY_COMPARE(comboBoxIn(subtitles)->property("displayText").toString(),
                     QStringLiteral("English"));
        QCOMPARE(comboBoxIn(ui.item(QStringLiteral("prefSubtitleMode")))
                     ->property("displayText")
                     .toString(),
                 QStringLiteral("Smart"));
        QVERIFY(ui.item(QStringLiteral("prefPlayDefaultAudioTrack"))->property("checked").toBool());
        QVERIFY(!ui.item(QStringLiteral("prefRememberSubtitleSelections"))
                     ->property("checked")
                     .toBool());
        // The libraries in the stored order, the id of the one the user cannot see kept out of sight
        QTRY_VERIFY(ui.item(QStringLiteral("prefOrderRow_2")) != nullptr);
        QCOMPARE(ui.item(QStringLiteral("prefOrderRow_0"))->property("text").toString(),
                 QStringLiteral("Movies"));
        QCOMPARE(ui.item(QStringLiteral("prefOrderRow_1"))->property("text").toString(),
                 QStringLiteral("Series"));
        QCOMPARE(ui.item(QStringLiteral("prefOrderRow_2"))->property("text").toString(),
                 QStringLiteral("Music"));
        QVERIFY(ui.item(QStringLiteral("prefOrderRow_3")) == nullptr);
        QTRY_VERIFY(ui.showsText(
            QStringLiteral("The preferences of 1 library that is not available are kept")));
        // The Home sections of Jellyfin are only listed
        QTRY_VERIFY(ui.item(QStringLiteral("prefHomeSection_1")) != nullptr);
        QCOMPARE(ui.item(QStringLiteral("prefHomeSection_0"))->property("text").toString(),
                 QStringLiteral("Libraries"));
        QCOMPARE(ui.item(QStringLiteral("prefHomeSection_1"))->property("text").toString(),
                 QStringLiteral("Continue Watching"));
        // Nothing to save yet
        QVERIFY(!ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        QVERIFY(!ui.item(QStringLiteral("prefsDiscardButton"))->isEnabled());
        // Discard wears the icon KDE gives it (KStandardGuiItem::discard), not Undo
        QCOMPARE(
            QQmlProperty(ui.item(QStringLiteral("prefsDiscardButton")), QStringLiteral("icon.name"))
                .read()
                .toString(),
            QStringLiteral("edit-delete"));
        QVERIFY(remote.posts.isEmpty());
    }

    void savingPostsTheWholeConfigurationAndKeepsWhatThePageDoesNotEdit()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *page = openPreferences(ui);
        QVERIFY(page != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QTRY_VERIFY(ui.item(QStringLiteral("prefMyMediaExclude_") + kMovies) != nullptr);
        // Real clicks: click() on a form delegate does not toggle it the way a press and release do
        QVERIFY(ui.revealAndClickUntil(page,
                                       ui.item(QStringLiteral("prefRememberSubtitleSelections")),
                                       [&] { return prefs->rememberSubtitleSelections(); }));
        QVERIFY(ui.revealAndClickUntil(
            page, ui.item(QStringLiteral("prefMyMediaExclude_") + kMovies),
            [&] { return prefs->myMediaExcludes() == QStringList{kMovies}; }));
        QVERIFY(prefs->dirty());
        QVERIFY(ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("prefsSaveButton")), "click"));
        QTRY_COMPARE(remote.posts.size(), 1);
        QTRY_VERIFY(!prefs->dirty());
        QTRY_VERIFY(!ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        // The whole object goes: the two edits, and everything else as the server had it
        const QJsonObject posted = remote.posts.constFirst();
        const QJsonObject before = preferencesConfiguration();
        QCOMPARE(posted.keys(), before.keys());
        QVERIFY(posted.value(QStringLiteral("RememberSubtitleSelections")).toBool());
        QCOMPARE(posted.value(QStringLiteral("MyMediaExcludes")).toArray(), QJsonArray{kMovies});
        QCOMPARE(posted.value(QStringLiteral("GroupedFolders")),
                 before.value(QStringLiteral("GroupedFolders")));
        QCOMPARE(posted.value(QStringLiteral("FutureField")),
                 before.value(QStringLiteral("FutureField")));
        QCOMPARE(posted.value(QStringLiteral("LatestItemsExcludes")),
                 before.value(QStringLiteral("LatestItemsExcludes")));
        QCOMPARE(posted.value(QStringLiteral("OrderedViews")),
                 before.value(QStringLiteral("OrderedViews")));
        QCOMPARE(posted.value(QStringLiteral("AudioLanguagePreference")).toString(),
                 QStringLiteral("ita"));
    }

    void aConflictShowsTheBannerAndPostsNothing()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        // Another device changes the same field first
        remote.configuration.insert(QStringLiteral("SubtitleMode"), QStringLiteral("None"));
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("prefsSaveButton")), "click"));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Conflict);
        QTRY_VERIFY(ui.showsText(QStringLiteral("Some preferences were changed on another "
                                                "system, so nothing was saved: keep editing to "
                                                "review your changes, or discard them")));
        QVERIFY(remote.posts.isEmpty());
        QVERIFY(!ui.item(QStringLiteral("prefRememberAudioSelections"))->isEnabled());
        // Keep Editing gives the draft back; a change on the server since then is a new conflict, and Discard drops the draft
        QVERIFY(ui.clickButton(QStringLiteral("Keep Editing")));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Ready);
        QVERIFY(prefs->dirty());
        QVERIFY(ui.item(QStringLiteral("prefRememberAudioSelections"))->isEnabled());
        remote.configuration.insert(QStringLiteral("SubtitleMode"), QStringLiteral("OnlyForced"));
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("prefsSaveButton")), "click"));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Conflict);
        QVERIFY(ui.clickButton(QStringLiteral("Discard")));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Ready);
        QVERIFY(!prefs->dirty());
        // Discard shows what the server holds now
        QTRY_COMPARE(prefs->subtitleMode(), QStringLiteral("OnlyForced"));
        QVERIFY(remote.posts.isEmpty());
    }

    void leavingWithUnsavedChangesAsksFirst()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        // Without a draft Escape just leaves Settings
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QVERIFY(openPreferences(ui) != nullptr);
        dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // With one it asks before Settings is popped, and Cancel stays
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(ui.stackDepth(), 2);
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Cancel")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(ui.stackDepth(), 2);
        QVERIFY(prefs->dirty());
        QCOMPARE(prefs->subtitleMode(), QStringLiteral("Always"));
        // Another entry asks the same, and Discard opens it
        QQuickItem *settingsPage = ui.item(QStringLiteral("settingsPage"));
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_audio")));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(settingsPage->property("activeSection").toString(), QStringLiteral("user"));
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Discard")));
        QTRY_COMPARE(settingsPage->property("activeSection").toString(), QStringLiteral("audio"));
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QVERIFY(!prefs->dirty());
        QVERIFY(remote.posts.isEmpty());
        // A tab asks too, and Save writes the draft and then leaves
        QVERIFY(openPreferences(ui) != nullptr);
        dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setRememberSubtitleSelections(true);
        QTRY_VERIFY(prefs->dirty());
        QTest::keyClick(ui.window, Qt::Key_1, Qt::ControlModifier);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Save")));
        QTRY_COMPARE(remote.posts.size(), 1);
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("homePage")) != nullptr);
        QCOMPARE(ui.stackDepth(), 1);
        QVERIFY(!prefs->dirty());
    }

    // The account actions live on the users page: the avatar that opens it asks about unsaved preferences first, as every section does
    void theUsersPageAsksBeforeDroppingUnsavedPreferences()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QQuickItem *user = ui.item(QStringLiteral("sidebarUserButton"));
        QVERIFY(dialog && user);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // The unsaved changes are asked about first: the draft is untouched, and Cancel keeps it
        ui.clickCenter(user);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(ui.item(QStringLiteral("userPickerPage")) == nullptr);
        QVERIFY(prefs->dirty());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Cancel")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(prefs->dirty());
        QCOMPARE(prefs->subtitleMode(), QStringLiteral("Always"));
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        // Discard settles the draft, then the users page opens in place of the Settings page and the session goes on
        ui.clickCenter(user);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Discard")));
        QVERIFY(!prefs->dirty());
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("userPickerPage"));
        QTRY_COMPARE(ui.stackDepth(), 1);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QCOMPARE(ui.controller.state(), ConnectionController::Authenticated);
        QVERIFY(remote.posts.isEmpty());
    }

    void theMouseBackButtonAndClosingAskBeforeLosingUnsavedPreferences()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        const QPoint middle(ui.window->width() / 2, ui.window->height() / 2);
        QTest::mouseClick(ui.window, Qt::BackButton, Qt::NoModifier, middle);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(ui.stackDepth(), 2);
        // The page is brought back to the front under the dialog
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("settingsPage"));
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Cancel")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(prefs->dirty());
        // Closing the window asks too, and Cancel keeps it open
        ui.window->close();
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(ui.window->isVisible());
        QVERIFY(
            clickInDialog(ui, QStringLiteral("unsavedChangesDialog"), QStringLiteral("Cancel")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(ui.window->isVisible());
        QVERIFY(prefs->dirty());
    }

    void theSearchPopupIsGlobalOnTheSettingsPage()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        ui.controller.movies()->setSearchDebounceInterval(30);
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("library")));
        QTRY_VERIFY(ui.tabButtons().value(1)->property("checked").toBool());
        QVERIFY(openPreferences(ui) != nullptr);
        // The Movies tab stays at the root of the stack but is not marked
        QCOMPARE(ui.rootTab(), QStringLiteral("movies"));
        QCOMPARE(ui.window->property("currentSection").toString(), QStringLiteral("settings"));
        // The type tabs come with the libraries: all six must be there before one is read by its place
        QTRY_COMPARE(ui.tabButtons().size(), 6);
        for (int index = 0; index < 6; ++index)
            QTRY_VERIFY(!ui.tabButtons().value(index)->property("checked").toBool());
        // Ctrl+F opens the popup over Settings, which stays the marked section, and it searches the server, not the tab
        QVERIFY(ui.openSearchPopup() != nullptr);
        QCOMPARE(ui.window->property("currentSection").toString(), QStringLiteral("settings"));
        ui.type(QStringLiteral("ab"));
        QTRY_COMPARE(ui.controller.search()->term(), QStringLiteral("ab"));
        QCOMPARE(ui.controller.movies()->searchTerm(), QString());
        QCOMPARE(ui.stackDepth(), 2);
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QVERIFY(ui.closeSearchPopup());
        QTRY_COMPARE(ui.window->property("currentSection").toString(), QStringLiteral("settings"));
    }

    void aFailedLoadOffersRetryAndAMissingCatalogKeepsTheStoredLanguage()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        // The catalog and the configuration are down from the start: the read the sign-in starts for Home fails, so the page has no values to show and loads
        ui.server.culturesStatus = 500;
        ui.server.usersMeStatus = 500;
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        auto *prefs = ui.controller.userConfiguration();
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Failed);
        QVERIFY(!prefs->loaded());
        QVERIFY(
            QMetaObject::invokeMethod(ui.shellAction(QStringLiteral("settingsAction")), "trigger"));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("settingsPage")), "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("user"))));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Failed);
        QTRY_VERIFY(ui.showsText(QStringLiteral(
            "Could not load the preferences: check the connection to the server and try again")));
        QVERIFY(!ui.item(QStringLiteral("prefAudioLanguage"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("prefsSaveButton"))->isVisible());
        ui.server.usersMeStatus = 0;
        QVERIFY(ui.clickButton(QStringLiteral("Retry")));
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Ready);
        // The catalog is still missing: the stored code stays selected, and the list says so
        QTRY_COMPARE(comboBoxIn(ui.item(QStringLiteral("prefAudioLanguage")))
                         ->property("displayText")
                         .toString(),
                     QStringLiteral("ita (not in the catalog)"));
        QTRY_VERIFY(ui.showsText(QStringLiteral("The language list is not available: only "
                                                "Automatic and the current choice can be "
                                                "selected")));
        QVERIFY(!prefs->dirty());
    }

    void userPreferencesKeepServerTextPlain()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        const QString library =
            QStringLiteral("<b>Films</b><img src=\"http://evil.invalid/x.png\">");
        const QString language =
            QStringLiteral("<i>Italiano</i><img src=\"http://evil.invalid/y.png\">");
        ui.serveViews({{kMovies, library, QStringLiteral("movies")},
                       {kSeries, QStringLiteral("Series"), QStringLiteral("tvshows")}});
        ui.server.culturesRawBody =
            QJsonDocument(
                QJsonArray{QJsonObject{{QStringLiteral("DisplayName"), language},
                                       {QStringLiteral("ThreeLetterISOLanguageName"),
                                        QStringLiteral("ita")}},
                           QJsonObject{{QStringLiteral("DisplayName"), QStringLiteral("English")},
                                       {QStringLiteral("ThreeLetterISOLanguageName"),
                                        QStringLiteral("eng")}}})
                .toJson(QJsonDocument::Compact);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        QQuickItem *box = comboBoxIn(ui.item(QStringLiteral("prefAudioLanguage")));
        QVERIFY(box);
        QVERIFY(isChoiceBox(box));
        QTRY_COMPARE(box->property("shownText").toString(), language);
        // The box draws the name, cut with an ellipsis before its arrow when too long
        const QString shown = box->property("displayText").toString();
        QVERIFY2(shown == language
                     || (shown.endsWith(QChar(0x2026)) && language.startsWith(shown.chopped(1))),
                 qPrintable(shown));
        // The name of the library shows in the order list and in the two lists of check boxes
        int found = 0;
        QTRY_VERIFY((ui.notPlainText(library, &found), found >= 3));
        const QStringList problems = ui.notPlainText(library);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        // The popup of the box builds its entries
        auto *popup = box->property("popup").value<QObject *>();
        QVERIFY(popup);
        QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_VERIFY(ui.itemsWithText(language).size()
                        + (shown == language ? 0 : ui.itemsWithText(shown).size())
                    >= 2);
        for (const QString &text : {language, shown}) {
            for (QQuickItem *label : ui.itemsWithText(text)) {
                if (label->inherits("QQuickAbstractButton"))
                    continue;
                QVERIFY2(showsPlainText(label), qPrintable(Ui::describe(label)));
            }
        }
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTest::qWait(300);
        QVERIFY(gWarnings.filter(QStringLiteral("evil.invalid")).isEmpty());
    }

    void aSessionSwitchDropsTheDraft()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // The session ends without asking: nothing of the draft can reach the next one
        ui.controller.switchUser();
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Idle);
        QVERIFY(!prefs->dirty());
        QVERIFY(!prefs->loaded());
        QVERIFY(prefs->libraries().isEmpty());
        QVERIFY(remote.posts.isEmpty());
    }

    void theKeyboardReordersTheLibraries()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QTRY_VERIFY(ui.item(QStringLiteral("prefOrderRow_2")) != nullptr);
        QQuickItem *row = ui.item(QStringLiteral("prefOrderRow_1"));
        row->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(row->hasActiveFocus());
        QTest::keyClick(ui.window, Qt::Key_Up, Qt::ControlModifier);
        QTRY_COMPARE(prefs->orderedViews(), QStringList({kSeries, kMovies, kMusicLibrary}));
        // The rows are rebuilt: the keyboard follows the one that moved
        QTRY_VERIFY(ui.item(QStringLiteral("prefOrderRow_0")) != nullptr
                    && ui.item(QStringLiteral("prefOrderRow_0"))->hasActiveFocus());
        QCOMPARE(ui.item(QStringLiteral("prefOrderRow_0"))->property("text").toString(),
                 QStringLiteral("Series"));
        QVERIFY(QMetaObject::invokeMethod(ui.item(QStringLiteral("prefsSaveButton")), "click"));
        QTRY_COMPARE(remote.posts.size(), 1);
        // The id the user cannot see keeps its slot
        QCOMPARE(remote.posts.constFirst().value(QStringLiteral("OrderedViews")).toArray(),
                 QJsonArray({kHiddenId, kSeries, kMovies, kMusicLibrary}));
    }

    void leavingTheUserEntryAsksAboutTheDraft_data()
    {
        QTest::addColumn<QString>("exit");
        QTest::addColumn<QString>("outcome");
        for (const QString &exit :
             {QStringLiteral("another entry"), QStringLiteral("escape"), QStringLiteral("bar back"),
              QStringLiteral("mouse back"), QStringLiteral("tab shortcut"),
              QStringLiteral("narrow back")}) {
            for (const QString &outcome :
                 {QStringLiteral("cancel"), QStringLiteral("discard"), QStringLiteral("save")})
                QTest::addRow("%s, %s", qPrintable(exit), qPrintable(outcome)) << exit << outcome;
        }
        // Closing ends the process of the test window: only the answer that keeps it open is run
        QTest::addRow("close window, cancel")
            << QStringLiteral("close window") << QStringLiteral("cancel");
    }

    void leavingTheUserEntryAsksAboutTheDraft()
    {
        QFETCH(QString, exit);
        QFETCH(QString, outcome);
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        // The Back button of the page's bar is there only while a narrow window shows an entry instead of the list
        if (exit == QLatin1String("narrow back") || exit == QLatin1String("bar back"))
            QVERIFY(ui.opensWindowOfWidth(440));
        const QQuickItem *page = openPreferences(ui);
        QVERIFY(page != nullptr);
        QQuickItem *settingsPage = ui.item(QStringLiteral("settingsPage"));
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // The ways out, each as the user would take it
        if (exit == QLatin1String("another entry")) {
            ui.clickCenter(ui.item(QStringLiteral("settingsCategory_audio")));
        } else if (exit == QLatin1String("escape") || exit == QLatin1String("narrow back")) {
            QTest::keyClick(ui.window, Qt::Key_Escape);
        } else if (exit == QLatin1String("bar back")) {
            ui.clickCenter(Ui::itemIn(settingsPage, QStringLiteral("pageBackButton")));
        } else if (exit == QLatin1String("mouse back")) {
            QTest::mouseClick(ui.window, Qt::BackButton, Qt::NoModifier,
                              QPoint(ui.window->width() / 2, ui.window->height() / 2));
        } else if (exit == QLatin1String("tab shortcut")) {
            QTest::keyClick(ui.window, Qt::Key_1, Qt::ControlModifier);
        } else {
            ui.window->close();
        }
        QTRY_VERIFY(dialog->property("opened").toBool());
        // Nothing has moved under the question
        QVERIFY(ui.window->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
        QCOMPARE(settingsPage->property("activeSection").toString(), QStringLiteral("user"));
        QVERIFY(ui.item(QStringLiteral("userPreferencesForm")) != nullptr);
        QVERIFY(prefs->dirty());
        QVERIFY(remote.posts.isEmpty());
        if (outcome == QLatin1String("cancel")) {
            QVERIFY(clickInDialog(ui, QStringLiteral("unsavedChangesDialog"),
                                  QStringLiteral("Cancel")));
            QTRY_VERIFY(!dialog->property("visible").toBool());
            QVERIFY(prefs->dirty());
            QCOMPARE(prefs->subtitleMode(), QStringLiteral("Always"));
            QCOMPARE(ui.stackDepth(), 2);
            QCOMPARE(settingsPage->property("activeSection").toString(), QStringLiteral("user"));
            QVERIFY(ui.window->isVisible());
            QVERIFY(remote.posts.isEmpty());
            return;
        }
        QVERIFY(clickInDialog(ui, QStringLiteral("unsavedChangesDialog"),
                              outcome == QLatin1String("save") ? QStringLiteral("Save")
                                                               : QStringLiteral("Discard")));
        if (outcome == QLatin1String("save"))
            QTRY_COMPARE(remote.posts.size(), 1);
        // The way out goes on, after the draft was saved once or dropped without a request
        const auto left = [&]() -> bool {
            const bool gone = ui.item(QStringLiteral("settingsPage")) == nullptr;
            if (exit == QLatin1String("another entry"))
                return settingsPage->property("activeSection").toString() == QLatin1String("audio")
                       && ui.item(QStringLiteral("userPreferencesForm")) == nullptr;
            if (exit == QLatin1String("narrow back") || exit == QLatin1String("bar back"))
                return !gone && !settingsPage->property("entryOpen").toBool();
            if (exit == QLatin1String("tab shortcut"))
                return gone && ui.item(QStringLiteral("homePage")) != nullptr;
            return gone;
        };
        QVERIFY(qWaitForScaled(left, 10000));
        QVERIFY(!prefs->dirty());
        QCOMPARE(remote.posts.size(), outcome == QLatin1String("save") ? 1 : 0);
    }

    void theUserFormSurvivesAWidthChange()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        const QQuickItem *form = openPreferences(ui);
        QVERIFY(form != nullptr);
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // A form created again would read the server and drop the draft
        for (const int width : {440, 1000, 560, 1600}) {
            QVERIFY(ui.opensWindowOfWidth(width));
            QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
            QCOMPARE(ui.item(QStringLiteral("userPreferencesForm")), form);
            QCOMPARE(ui.itemsStartingWith(QStringLiteral("userPreferencesForm")).size(), 1);
            QVERIFY(prefs->dirty());
            QCOMPARE(prefs->subtitleMode(), QStringLiteral("Always"));
            QVERIFY(remote.posts.isEmpty());
        }
        QVERIFY(!dialog->property("visible").toBool());
    }

    void narrowSettingsOpenEntriesInPlace()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(440));
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page != nullptr);
        QTRY_VERIFY(page->property("narrow").toBool());
        // The list shows alone, the account entry in it
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_user")) != nullptr);
        QVERIFY(ui.item(QStringLiteral("settingsCategory_user"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
        QVERIFY(!ui.item(QStringLiteral("headerBackButton"))->isVisible());
        QVERIFY(!Ui::itemIn(page, QStringLiteral("pageBackButton"))->isVisible());
        // An entry opens in place of the list and the stack stays as deep; the Back button of the page's bar (the window has no bar of its own) leads back to the list
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_audio")));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("headerBackButton"))->isVisible());
        QTRY_VERIFY(Ui::itemIn(page, QStringLiteral("pageBackButton"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("settingsCategory_audio"))->isVisible());
        QCOMPARE(ui.item(QStringLiteral("settingsContentHeading"))->property("text").toString(),
                 QStringLiteral("Audio"));
        QCOMPARE(ui.stackDepth(), 2);
        QTRY_VERIFY(ui.layoutProblems().isEmpty());
        // The first Escape closes the entry, the second leaves Settings
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsCategory_audio"))->isVisible());
        QVERIFY(!ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsPage")) == nullptr);
        QCOMPARE(ui.stackDepth(), 1);
        // The Back button of the bar and the mouse back button do the same
        page = openSettings(ui);
        QVERIFY(page != nullptr);
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_video")));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        ui.clickCenter(Ui::itemIn(page, QStringLiteral("pageBackButton")));
        QTRY_VERIFY(!ui.item(QStringLiteral("settingsContentView"))->isVisible());
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_subtitles")));
        QTRY_VERIFY(ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QTest::mouseClick(ui.window, Qt::BackButton, Qt::NoModifier,
                          QPoint(ui.window->width() / 2, ui.window->height() / 2));
        QTRY_VERIFY(!ui.item(QStringLiteral("settingsContentView"))->isVisible());
        QCOMPARE(ui.stackDepth(), 2);
    }

    void reopeningSettingsKeepsTheDraft()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        const QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        const QQuickItem *form = ui.item(QStringLiteral("userPreferencesForm"));
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        // The menu entry of the page that is open brings it back as it is: nothing is asked and nothing is read again
        QVERIFY(
            QMetaObject::invokeMethod(ui.shellAction(QStringLiteral("settingsAction")), "trigger"));
        QVERIFY(!dialog->property("visible").toBool());
        QCOMPARE(ui.item(QStringLiteral("settingsPage")), page);
        QCOMPARE(ui.item(QStringLiteral("userPreferencesForm")), form);
        QCOMPARE(ui.stackDepth(), 2);
        QVERIFY(prefs->dirty());
        QCOMPARE(prefs->subtitleMode(), QStringLiteral("Always"));
        QVERIFY(remote.posts.isEmpty());
    }

    void theSearchPopupOverSettingsKeepsTheDraft()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        const QQuickItem *form = ui.item(QStringLiteral("userPreferencesForm"));
        auto *prefs = ui.controller.userConfiguration();
        QObject *dialog = ui.popup(QStringLiteral("unsavedChangesDialog"));
        QVERIFY(dialog);
        prefs->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(prefs->dirty());
        QVERIFY(ui.openSearchPopup() != nullptr);
        ui.type(QStringLiteral("ab"));
        // The results come over Settings: the page below keeps its form and its draft, and nothing asks
        QCOMPARE(ui.controller.search()->term(), QStringLiteral("ab"));
        QCOMPARE(ui.stackDepth(), 2);
        QCOMPARE(ui.item(QStringLiteral("userPreferencesForm")), form);
        QVERIFY(prefs->dirty());
        QVERIFY(!dialog->property("visible").toBool());
        QTRY_VERIFY(ui.item(QStringLiteral("searchField"))->hasActiveFocus());
        QVERIFY(ui.closeSearchPopup());
        QCOMPARE(ui.item(QStringLiteral("userPreferencesForm")), form);
        QVERIFY(prefs->dirty());
        QVERIFY(remote.posts.isEmpty());
    }

    void settingsTabOrderIsListThenFormThenSaveBar()
    {
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        // A draft turns the buttons of the bar on, so they are tab stops
        ui.controller.userConfiguration()->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        QQuickItem *first = ui.item(QStringLiteral("settingsCategory_main"));
        first->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(first->hasActiveFocus());
        // 0 the list, 1 the form, 2 the Save bar, -1 the rest of the window
        const auto areaOf = [](const QQuickItem *item) {
            for (const QQuickItem *parent = item; parent; parent = parent->parentItem()) {
                const QString name = parent->objectName();
                if (name == QLatin1String("settingsEntryList"))
                    return 0;
                if (name == QLatin1String("userPreferencesForm"))
                    return 1;
                if (name == QLatin1String("settingsSaveBar"))
                    return 2;
            }
            return -1;
        };
        QStringList trail;
        int area = 0;
        bool sawForm = false;
        bool sawBar = false;
        for (int step = 0; step < 100; ++step) {
            QTest::keyClick(ui.window, Qt::Key_Tab);
            const QQuickItem *focused = ui.window->activeFocusItem();
            QVERIFY(focused);
            const int now = areaOf(focused);
            trail << QStringLiteral("%1: %2").arg(now).arg(Ui::describe(focused));
            // A stop outside the three areas (a scroll view) is neutral; once the bar is behind, the Tab goes on to the shell
            if (now < 0) {
                if (sawBar)
                    break;
                continue;
            }
            QVERIFY2(now >= area, qPrintable(trail.join(QLatin1Char('\n'))));
            sawForm = sawForm || now == 1;
            sawBar = sawBar || now == 2;
            area = now;
        }
        QVERIFY2(sawForm && sawBar, qPrintable(trail.join(QLatin1Char('\n'))));
    }

    void twinEntriesLinkToEachOther_data()
    {
        QTest::addColumn<QString>("section");
        for (const QString &section :
             {QStringLiteral("audio"), QStringLiteral("subtitles"), QStringLiteral("library")})
            QTest::newRow(qPrintable(section)) << section;
    }

    void twinEntriesLinkToEachOther()
    {
        QFETCH(QString, section);
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *page = openSettings(ui);
        QVERIFY(page != nullptr);
        // No twin on an entry that has none
        QVERIFY(!ui.item(QStringLiteral("settingsTwinCard"))->isVisible());
        ui.clickCenter(ui.item(QStringLiteral("settingsCategory_") + section));
        QTRY_COMPARE(page->property("activeSection").toString(), section);
        QQuickItem *link = ui.item(QStringLiteral("settingsLinkToUser_") + section);
        QVERIFY(link);
        QTRY_VERIFY(ui.item(QStringLiteral("settingsTwinCard"))->isVisible());
        // To the User entry, and back to the entry the link came from
        QVERIFY(ui.revealAndClickUntil(page, link, [&] {
            return page->property("activeSection").toString() == QLatin1String("user");
        }));
        QTRY_VERIFY(ui.item(QStringLiteral("userLinkToDevice_") + section) != nullptr);
        QQuickItem *back = ui.item(QStringLiteral("userLinkToDevice_") + section);
        QTRY_VERIFY(ui.controller.userConfiguration()->state()
                        == Kinefin::UserConfigurationModel::Ready
                    && ui.controller.userConfiguration()->loaded());
        QVERIFY(ui.revealAndClickUntil(
            page, back, [&] { return page->property("activeSection").toString() == section; }));
        QTRY_VERIFY(ui.item(QStringLiteral("userPreferencesForm")) == nullptr);
        QVERIFY(remote.posts.isEmpty());
    }

    void preferencesTabStaysInThePage()
    {
        Ui ui(m_home->path());
        QVERIFY(ui.load());
        QVERIFY(buildState(ui, QStringLiteral("preferences")));
        QTRY_VERIFY(ui.layoutProblems().isEmpty());
        ui.controller.userConfiguration()->setSubtitleMode(QStringLiteral("Always"));
        QTRY_VERIFY(ui.item(QStringLiteral("prefsSaveButton"))->isEnabled());
        const QList<QQuickItem *> visited = ui.tabCycle();
        QVERIFY(visited.size() >= 2);
        QStringList seen;
        bool save = false;
        bool rows = false;
        for (QQuickItem *item : visited) {
            seen << Ui::describe(item);
            QVERIFY2(item->isVisible(), qPrintable(Ui::describe(item)));
            QVERIFY2(!ui.inAnotherPage(item), qPrintable(Ui::describe(item)));
            QVERIFY2(ui.insideWindow(item), qPrintable(Ui::describe(item)));
            save = save || item->objectName() == QStringLiteral("prefsSaveButton");
            rows = rows || item->objectName().startsWith(QStringLiteral("prefOrderRow_"));
        }
        QVERIFY2(save && rows, qPrintable(seen.join(QLatin1Char('\n'))));
    }

    void settingsContentKeepsItsPlaceWhenTheScrollBarShows_data()
    {
        QTest::addColumn<bool>("rightToLeft");
        QTest::newRow("left to right") << false;
        QTest::newRow("right to left") << true;
    }

    void settingsContentKeepsItsPlaceWhenTheScrollBarShows()
    {
        QFETCH(bool, rightToLeft);
        const Qt::LayoutDirection direction = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
        const auto restoreDirection =
            qScopeGuard([direction] { QGuiApplication::setLayoutDirection(direction); });
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Desktop);
        QVERIFY(ui.load());
        ui.window->resize(1000, 800);
        QTRY_COMPARE(ui.window->height(), 800);
        QQuickItem *page = openSettings(ui);
        QVERIFY(page);
        QQuickItem *view = ui.item(QStringLiteral("settingsContentView"));
        QVERIFY(view);
        auto *flickable = view->property("contentItem").value<QQuickItem *>();
        QVERIFY(flickable);
        const auto scrolls = [flickable] {
            return flickable->property("contentHeight").toReal() > flickable->height() + 1;
        };
        const auto cardEdges = [&ui] {
            QQuickItem *card = ui.item(QStringLiteral("settingsGroupCard_0"));
            return card ? card->mapRectToScene(QRectF(0, 0, card->width(), card->height()))
                        : QRectF();
        };
        const auto select = [page](const QString &section) {
            return QMetaObject::invokeMethod(page, "selectSection", Q_ARG(QVariant, section));
        };
        QVERIFY(select(QStringLiteral("audio")));
        QTRY_VERIFY(cardEdges().width() > 0);
        QTest::qWait(300);
        QVERIFY(!scrolls());
        const QRectF without = cardEdges();
        QVERIFY(select(QStringLiteral("video")));
        QTRY_VERIFY(scrolls());
        // The bar shows a frame after the content grows; the card keeps its edges all the same
        QTest::qWait(300);
        QTRY_COMPARE(qRound(cardEdges().left()), qRound(without.left()));
        QCOMPARE(qRound(cardEdges().right()), qRound(without.right()));
    }

    // The Manual MPV Configuration area keeps every arrow of a remote for its cursor, and its Back (a synthesised Escape) must not leave Settings: it leaves the field for the control below it, from where the pad reaches the rest of the page
    void tvBackLeavesTheManualMpvConfigurationField()
    {
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(buildState(ui, QStringLiteral("library")));
        RealKeys keys(ui);
        QQuickItem *settings = openSettings(ui);
        QVERIFY(settings);
        QVERIFY(QMetaObject::invokeMethod(settings, "selectSection",
                                          Q_ARG(QVariant, QStringLiteral("other"))));
        QQuickItem *row = nullptr;
        QTRY_VERIFY([&] {
            for (QQuickItem *candidate : allItems(settings)) {
                if (candidate->inherits("QQuickLoader")
                    && candidate->property("key").toString() == QLatin1String("other_conf")
                    && candidate->property("item").value<QQuickItem *>())
                    row = candidate->property("item").value<QQuickItem *>();
            }
            return row != nullptr && row->isVisible();
        }());
        // The page slides in disabled: a control takes the focus once the push is over
        QTRY_VERIFY(row->isEnabled());
        row->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY2(ui.window->activeFocusItem()
                         && ui.window->activeFocusItem()->inherits("QQuickTextEdit"),
                     qPrintable(settingsFocusText(ui)));
        QVERIFY(keys.remote.dispatchKeycode(QStringLiteral("back")));
        QTRY_VERIFY2(ui.window->activeFocusItem()
                         && !ui.window->activeFocusItem()->inherits("QQuickTextEdit"),
                     qPrintable(settingsFocusText(ui)));
        QTest::qWait(100);
        QVERIFY(ui.item(QStringLiteral("settingsPage")) == settings);
        QVERIFY(settings->isAncestorOf(ui.window->activeFocusItem()));
        const QStringList names = namesOf(padReach(ui, keys.remote));
        QVERIFY2(names.contains(QStringLiteral("settingsMpvConfCheck")),
                 qPrintable(names.join(QLatin1Char(' '))));
        QVERIFY2(names.contains(QStringLiteral("settingsCategory_other")),
                 qPrintable(names.join(QLatin1Char(' '))));
    }

    // The order of the libraries is changed with Ctrl+Up and Ctrl+Down, which a pad cannot send: Right from a row reaches its Move Up and Move Down buttons, and the focus follows the moved row
    void tvLibraryOrderIsReachableAndChangeableWithAPad()
    {
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(ui.signIn());
        RealKeys keys(ui);
        QQuickItem *page = openPreferences(ui);
        QVERIFY(page);
        auto *prefs = ui.controller.userConfiguration();
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = ui.item(QStringLiteral("prefOrderRow_0"))) != nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("prefOrderRow_2")) != nullptr);
        const QStringList before = prefs->orderedViews();
        QVERIFY(before.size() >= 3);
        row->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(row->hasActiveFocus());
        const QStringList names = namesOf(padReach(ui, keys.remote, 120));
        QVERIFY2(names.contains(QStringLiteral("prefMoveDown_0")),
                 qPrintable(names.join(QLatin1Char(' '))));
        QQuickItem *down = ui.item(QStringLiteral("prefMoveDown_0"));
        QVERIFY(down);
        down->forceActiveFocus(Qt::TabFocusReason);
        QVERIFY(keys.remote.dispatchKeycode(QStringLiteral("select")));
        QTRY_COMPARE(prefs->orderedViews().value(0), before.value(1));
        QCOMPARE(prefs->orderedViews().value(1), before.value(0));
        QTRY_VERIFY2(ui.item(QStringLiteral("prefOrderRow_1"))
                         && ui.item(QStringLiteral("prefOrderRow_1"))->hasActiveFocus(),
                     qPrintable(settingsFocusText(ui)));
    }

    // The Move buttons end a library row, on its left in right-to-left: the arrow of the pad toward them reaches them and the tooltip names the one reached, the other arrow takes the focus back to the row
    void theArrowTowardTheMoveButtonsOfALibraryFollowsTheLayoutDirection_data()
    {
        QTest::addColumn<bool>("rightToLeft");
        QTest::newRow("left to right") << false;
        QTest::newRow("right to left") << true;
    }

    void theArrowTowardTheMoveButtonsOfALibraryFollowsTheLayoutDirection()
    {
        QFETCH(bool, rightToLeft);
        const Qt::LayoutDirection direction = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
        const auto restoreDirection =
            qScopeGuard([direction] { QGuiApplication::setLayoutDirection(direction); });
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(ui.signIn());
        RealKeys keys(ui);
        QVERIFY(openPreferences(ui));
        QQuickItem *row = nullptr;
        QTRY_VERIFY((row = ui.item(QStringLiteral("prefOrderRow_1"))) != nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("prefOrderRow_2")) != nullptr);
        QQuickItem *up = ui.item(QStringLiteral("prefMoveUp_1"));
        QVERIFY(up);
        QTRY_VERIFY(up->isEnabled());
        const QString toButtons = rightToLeft ? QStringLiteral("left") : QStringLiteral("right");
        const QString toRow = rightToLeft ? QStringLiteral("right") : QStringLiteral("left");
        row->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(row->hasActiveFocus());
        QVERIFY(keys.remote.dispatchKeycode(toButtons));
        QTRY_VERIFY2(up->hasActiveFocus(), qPrintable(settingsFocusText(ui)));
        QTRY_VERIFY(QQmlProperty(up, QStringLiteral("Controls.ToolTip.visible"), qmlContext(up))
                        .read()
                        .toBool());
        QVERIFY(keys.remote.dispatchKeycode(toRow));
        QTRY_VERIFY2(row->hasActiveFocus(), qPrintable(settingsFocusText(ui)));
    }

    // Signed out, the list of Settings starts at the window edge: a TV that crops it must still show the way back and the entries
    void tvSignedOutSettingsListStaysInsideTheSafeArea()
    {
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        QQuickItem *back = nullptr;
        QQuickItem *entry = nullptr;
        QTRY_VERIFY((back = ui.item(QStringLiteral("settingsBackButton"))) != nullptr
                    && back->isVisible());
        QTRY_VERIFY((entry = ui.item(QStringLiteral("settingsCategory_main"))) != nullptr
                    && entry->isVisible());
        const QObject *metrics = pageMetricsOf(&ui.engine);
        QVERIFY(metrics);
        QTRY_VERIFY(metrics->property("safeInsetX").toInt() > 0);
        const qreal inset = metrics->property("safeInsetX").toReal();
        QTRY_VERIFY2(sceneRect(back).left() >= inset - 0.5, qPrintable(Ui::describe(back)));
        QTRY_VERIFY2(sceneRect(entry).left() >= inset - 0.5, qPrintable(Ui::describe(entry)));
    }

    // Save and Discard turn disabled once they did their work and take the focus along: it is on a control of the page again afterwards
    void tvSaveAndDiscardLeaveTheFocusOnTheForm()
    {
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(ui.signIn());
        RealKeys keys(ui);
        QVERIFY(openPreferences(ui));
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        auto *prefs = ui.controller.userConfiguration();
        QQuickItem *toggle = ui.item(QStringLiteral("prefPlayDefaultAudioTrack"));
        QQuickItem *save = ui.item(QStringLiteral("prefsSaveButton"));
        QQuickItem *discard = ui.item(QStringLiteral("prefsDiscardButton"));
        QVERIFY(toggle && save && discard);
        const auto onAUsableControl = [&](const QQuickItem *except) {
            const QQuickItem *focus = ui.window->activeFocusItem();
            return focus && focus != except && focus->isEnabled() && focus->isVisible()
                   && page->isAncestorOf(focus);
        };
        for (QQuickItem *button : {save, discard}) {
            toggle->forceActiveFocus(Qt::TabFocusReason);
            QVERIFY(keys.remote.dispatchKeycode(QStringLiteral("select")));
            QTRY_VERIFY(prefs->dirty());
            QTRY_VERIFY(button->isEnabled());
            button->forceActiveFocus(Qt::TabFocusReason);
            QTRY_VERIFY(button->hasActiveFocus());
            QVERIFY(keys.remote.dispatchKeycode(QStringLiteral("select")));
            QTRY_VERIFY(!prefs->dirty());
            QTRY_COMPARE(prefs->state(), Kinefin::UserConfigurationModel::Ready);
            QTRY_VERIFY(!button->isEnabled());
            QTRY_VERIFY2(onAUsableControl(button), qPrintable(settingsFocusText(ui)));
        }
        QCOMPARE(remote.posts.size(), 1);
    }

    // The arrows of a remote reach Restart Now from the rows of the form, and its Select restarts
    void tvTheRestartActionIsReachableWithTheArrows()
    {
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        QVERIFY(storeRunInterface(ui));
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        ShellRestart shell(ui);
        QVERIFY(buildState(ui, QStringLiteral("settings")));
        RealKeys keys(ui);
        QQuickItem *page = ui.item(QStringLiteral("settingsPage"));
        QVERIFY(page);
        QVERIFY(settingsPageSettled(ui, page));
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("uiScale"), 125));
        QTRY_VERIFY(restartBoxShown(ui));
        QQuickItem *scale = nullptr;
        for (QQuickItem *candidate : allItems(page)) {
            if (QString::fromLatin1(candidate->metaObject()->className())
                    .contains(QLatin1String("FormComboBoxDelegate"))
                && candidate->property("text").toString() == QStringLiteral("Interface Scale"))
                scale = candidate;
        }
        QVERIFY(scale);
        scale->forceActiveFocus(Qt::TabFocusReason);
        const auto focusOnScale = [&] {
            const QQuickItem *focus = ui.window->activeFocusItem();
            return focus && (focus == scale || scale->isAncestorOf(focus));
        };
        QTRY_VERIFY2(focusOnScale(), qPrintable(settingsFocusText(ui)));
        const QList<QQuickItem *> reached = padReach(ui, keys.remote, 80);
        QVERIFY2(reached.contains(restartNowButton(ui)),
                 qPrintable(namesOf(reached).join(QLatin1Char(' '))));
        QQuickItem *button = restartNowButton(ui);
        QVERIFY(button);
        button->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY2(button->hasActiveFocus(), qPrintable(settingsFocusText(ui)));
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto quitAgain =
            qScopeGuard([] { QGuiApplication::setQuitOnLastWindowClosed(true); });
        QVERIFY(keys.remote.dispatchKeycode(QStringLiteral("select")));
        QTRY_VERIFY(!ui.window->isVisible());
        QVERIFY(shell.restart.requested());
    }
};

int main(int argc, char *argv[])
{
    return runUiTests<TestUiSettings>(argc, argv);
}
#include "moc_UiHarness.cpp"
#include "test_ui_settings.moc"
