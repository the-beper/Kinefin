// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// The backdrop screensaver controller against the fake server, with no QML: its idle clock and the input that restarts it, the request it makes, the slides, and the input that ends it, which the windows never see
#include "FakeJellyfin.h"

#include "api/JellyfinClient.h"
#include "app/BackdropScreensaver.h"
#include "integration/RemoteInputServer.h"
#include "settings/ClientSettings.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTimer>
#include <QTouchEvent>
#include <QUrlQuery>
#include <QWheelEvent>
#include <QWindow>
#include <QtTest/QtTest>

using Kinefin::BackdropScreensaver;

namespace {
const QString kFirstId = QStringLiteral("1111111122222222333333334444444a");
const QString kSecondId = QStringLiteral("1111111122222222333333334444444b");
const QString kNoBackdropId = QStringLiteral("1111111122222222333333334444444c");

QJsonObject item(const QString &id, const QString &name, const QJsonValue &backdrops)
{
    return QJsonObject{{QStringLiteral("Id"), id},
                       {QStringLiteral("Name"), name},
                       {QStringLiteral("Type"), QStringLiteral("Movie")},
                       {QStringLiteral("BackdropImageTags"), backdrops}};
}

QByteArray envelope(const QJsonArray &items)
{
    return QJsonDocument(QJsonObject{{QStringLiteral("Items"), items},
                                     {QStringLiteral("TotalRecordCount"), items.size()}})
        .toJson(QJsonDocument::Compact);
}

// Two items with a backdrop and one without
QByteArray pageWithBackdrops()
{
    return envelope(
        {item(kFirstId, QStringLiteral("First"), QJsonArray{QStringLiteral("tagA")}),
         item(kNoBackdropId, QStringLiteral("No backdrop"), QJsonArray{}),
         item(kSecondId, QStringLiteral("Second"), QJsonArray{QStringLiteral("tagB")})});
}

// A window that counts what reaches it
class CountingWindow : public QWindow {
  public:
    int keys = 0;
    int mouse = 0;
    int overrides = 0;
    int wheels = 0;
    int touches = 0;

  protected:
    bool event(QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            ++keys;
            break;
        case QEvent::ShortcutOverride:
            ++overrides;
            break;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
            ++mouse;
            break;
        case QEvent::Wheel:
            ++wheels;
            break;
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel:
            ++touches;
            break;
        default:
            break;
        }
        return QWindow::event(event);
    }
};

struct Fixture {
    Fixture()
        : settings(dir.filePath(QStringLiteral("kinefin.conf"))), screensaver(client, settings)
    {
        ok = dir.isValid() && server.listen() && login(client, server);
        server.listingRawBody.insert(QStringLiteral("Items"), pageWithBackdrops());
        qApp->installEventFilter(&screensaver);
        // The checks are made by tick(): the idle clock is the only one that runs by itself
        timer()->setInterval(3600 * 1000);
    }

    QTimer *timer() const
    {
        return screensaver.findChild<QTimer *>(QStringLiteral("backdropScreensaverCheckTimer"));
    }
    void tick() const { QMetaObject::invokeMethod(timer(), "timeout"); }
    void turnOn()
    {
        QVERIFY(settings.setValue(QStringLiteral("main"), QStringLiteral("screensaver"),
                                  QStringLiteral("backdropscreensaver")));
    }
    // The screensaver requests this far
    int requests() const
    {
        int count = 0;
        for (const QByteArray &route : server.listingRoutes.value(QStringLiteral("Items"))) {
            if (route.contains("imageTypes=Backdrop"))
                ++count;
        }
        return count;
    }
    // Ticks until it shows, the way the 5 s timer would
    bool showsSoon()
    {
        return QTest::qWaitFor(
            [this] {
                tick();
                return screensaver.showing();
            },
            5000);
    }
    // Shows it, and leaves the idle time long so that it does not come back by itself
    bool show()
    {
        screensaver.setIdleLimitForTesting(50);
        const bool shown = showsSoon();
        screensaver.setIdleLimitForTesting(600000);
        return shown;
    }
    // Lets the event loop deliver what a request or a request's answer would bring, before an assertion that something did not happen
    static void settle() { QTest::qWait(150); }

    QTemporaryDir dir;
    FakeJellyfin server;
    Kinefin::JellyfinClient client;
    Kinefin::ClientSettings settings;
    BackdropScreensaver screensaver;
    bool ok = false;
};

void sendKey(QWindow &window, QEvent::Type type, int key, bool autoRepeat = false)
{
    QKeyEvent event(type, key, Qt::ControlModifier, QString(), autoRepeat);
    QCoreApplication::sendEvent(&window, &event);
}

void sendMouse(QWindow &window, QEvent::Type type, Qt::MouseButton button,
               QPointF at = QPointF(5, 5))
{
    QMouseEvent event(type, at, at, at, button,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : button, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &event);
}

void sendWheel(QWindow &window, Qt::ScrollPhase phase)
{
    QWheelEvent event(QPointF(5, 5), QPointF(5, 5), QPoint(), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, phase, false);
    QCoreApplication::sendEvent(&window, &event);
}

void sendTouch(QWindow &window, const QPointingDevice *device, QEvent::Type type,
               QPointF at = QPointF(5, 5))
{
    const QEventPoint::State state = type == QEvent::TouchBegin ? QEventPoint::State::Pressed
                                     : type == QEvent::TouchEnd ? QEventPoint::State::Released
                                                                : QEventPoint::State::Updated;
    QTouchEvent event(type, device, Qt::NoModifier, {QEventPoint(0, state, at, at)});
    QCoreApplication::sendEvent(&window, &event);
}

int doubleClickInterval()
{
    return QGuiApplication::styleHints()->mouseDoubleClickInterval();
}
} // namespace

class TestBackdropScreensaver : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // The request is the one jellyfin-web makes, in Kinefin's media scope and page size, and the slides are the first backdrops of the items that have one
    void showsTheBackdropsOfARandomPageAfterTheIdleTime()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        f.screensaver.setIdleLimitForTesting(100);
        QSignalSpy showing(&f.screensaver, &BackdropScreensaver::showingChanged);
        QVERIFY(!f.screensaver.showing());
        QVERIFY(f.screensaver.source().isEmpty());
        QVERIFY(f.showsSoon());
        QCOMPARE(showing.size(), 1);
        QCOMPARE(f.requests(), 1);
        const QUrlQuery query = FakeJellyfin::capturedListingQuery(
            f.server.lastListingRoute.value(QStringLiteral("Items")));
        QCOMPARE(query.queryItemValue(QStringLiteral("includeItemTypes")),
                 QStringLiteral("Movie,Series"));
        QCOMPARE(query.queryItemValue(QStringLiteral("imageTypes")), QStringLiteral("Backdrop"));
        QCOMPARE(query.queryItemValue(QStringLiteral("sortBy")), QStringLiteral("Random"));
        QCOMPARE(query.queryItemValue(QStringLiteral("recursive")), QStringLiteral("true"));
        QCOMPARE(query.queryItemValue(QStringLiteral("limit")), QStringLiteral("100"));
        QCOMPARE(f.screensaver.title(), QStringLiteral("First"));
        const QString url = f.screensaver.source().toString();
        QVERIFY(url.contains(QStringLiteral("/Items/%1/Images/Backdrop").arg(kFirstId)));
        QVERIFY(url.contains(QStringLiteral("tag=tagA")));
        QVERIFY(url.contains(QStringLiteral("imageIndex=0")));
        // The item without a backdrop is skipped
        QStringList titles;
        connect(&f.screensaver, &BackdropScreensaver::slideChanged, &f.screensaver,
                [&] { titles.append(f.screensaver.title()); });
        f.screensaver.findChild<QTimer *>(QStringLiteral("backdropScreensaverSlideTimer"))
            ->setInterval(20);
        QTRY_VERIFY(titles.size() >= 3);
        QCOMPARE(titles.mid(0, 3), (QStringList{QStringLiteral("Second"), QStringLiteral("First"),
                                                QStringLiteral("Second")}));
        // The width steps as the details pages' backdrop does
        f.screensaver.setPixelWidth(500);
        QVERIFY(f.screensaver.source().toString().contains(QStringLiteral("maxWidth=640")));
        f.screensaver.setPixelWidth(3840);
        QVERIFY(f.screensaver.source().toString().contains(QStringLiteral("maxWidth=1920")));
        f.screensaver.setBlocked(true);
        QVERIFY(!f.screensaver.showing());
        QVERIFY(f.screensaver.source().isEmpty());
        QVERIFY(f.screensaver.title().isEmpty());
    }

    // Any input restarts the idle time, a key or a button of the mouse: a check made right after it asks for nothing, though the time has long passed since the input before
    void inputKeepsItAway()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        f.screensaver.setIdleLimitForTesting(300);
        CountingWindow window;
        QTest::qWait(400);
        sendKey(window, QEvent::KeyPress, Qt::Key_Shift);
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 0);
        QVERIFY(!f.screensaver.showing());
        QTest::qWait(400);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 0);
        QVERIFY(!f.screensaver.showing());
        // Left alone it shows
        QVERIFY(f.showsSoon());
        QCOMPARE(f.requests(), 1);
    }

    // The input that ends it reaches nobody: the shortcut override, the press, the repeats and the release of a key, a click and a move, and the next press is a new one
    void theInputThatEndsItActsOnNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        QVERIFY(f.show());
        sendKey(window, QEvent::ShortcutOverride, Qt::Key_F);
        QVERIFY(!f.screensaver.showing());
        sendKey(window, QEvent::KeyPress, Qt::Key_F);
        // A held key arrives as a release and a press for each repeat, both marked as repeats, with the override before the press: none of them ends the swallow
        for (int i = 0; i < 3; ++i) {
            sendKey(window, QEvent::KeyRelease, Qt::Key_F, true);
            sendKey(window, QEvent::ShortcutOverride, Qt::Key_F, true);
            sendKey(window, QEvent::KeyPress, Qt::Key_F, true);
        }
        QCOMPARE(window.overrides, 0);
        QCOMPARE(window.keys, 0);
        sendKey(window, QEvent::KeyRelease, Qt::Key_F);
        QCOMPARE(window.keys, 0);
        // The next press of the same key is a new one
        sendKey(window, QEvent::ShortcutOverride, Qt::Key_F);
        sendKey(window, QEvent::KeyPress, Qt::Key_F);
        sendKey(window, QEvent::KeyRelease, Qt::Key_F);
        QCOMPARE(window.overrides, 1);
        QCOMPARE(window.keys, 2);

        // A key pressed with no override first (a remote's) ends it as well
        window.keys = 0;
        QVERIFY(f.show());
        sendKey(window, QEvent::KeyPress, Qt::Key_Escape);
        QVERIFY(!f.screensaver.showing());
        sendKey(window, QEvent::KeyRelease, Qt::Key_Escape);
        QCOMPARE(window.keys, 0);

        // A click: press and release; a wheel turn
        QVERIFY(f.show());
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        QVERIFY(!f.screensaver.showing());
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QCOMPARE(window.mouse, 0);
        QVERIFY(f.show());
        sendWheel(window, Qt::NoScrollPhase);
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(window.wheels, 0);
        // Closed, the next press and release are the page's
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QCOMPARE(window.mouse, 2);
    }

    // Qt takes the second press of a double click for one by its own timing, though the first was consumed, and sends the double click event after it: the whole second click acts on nothing, while a click elsewhere, with another button or after the interval is the page's
    void theSecondClickOfADoubleClickThatEndedItActsOnNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        QVERIFY(f.show());
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        QVERIFY(!f.screensaver.showing());
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonDblClick, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QCOMPARE(window.mouse, 0);
        // The click after the double click is a new one
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QCOMPARE(window.mouse, 2);

        // Elsewhere: Qt would not take it for a double click
        window.mouse = 0;
        QVERIFY(f.show());
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton, QPointF(300, 300));
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton, QPointF(300, 300));
        QCOMPARE(window.mouse, 2);

        // Another button
        window.mouse = 0;
        QVERIFY(f.show());
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonPress, Qt::RightButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::RightButton);
        QCOMPARE(window.mouse, 2);

        // After the interval
        window.mouse = 0;
        QVERIFY(f.show());
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QTest::qWait(doubleClickInterval() + 100);
        sendMouse(window, QEvent::MouseButtonPress, Qt::LeftButton);
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QCOMPARE(window.mouse, 2);
    }

    // The second tap of a double tap goes with its sequence, as the second click of a double click does
    void theSecondTapOfADoubleTapThatEndedItActsOnNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        const QPointingDevice *touch = QTest::createTouchDevice();
        QVERIFY(f.show());
        sendTouch(window, touch, QEvent::TouchBegin);
        QVERIFY(!f.screensaver.showing());
        sendTouch(window, touch, QEvent::TouchUpdate);
        sendTouch(window, touch, QEvent::TouchEnd);
        sendTouch(window, touch, QEvent::TouchBegin);
        sendTouch(window, touch, QEvent::TouchUpdate);
        sendTouch(window, touch, QEvent::TouchEnd);
        QCOMPARE(window.touches, 0);
        // The tap after the double tap is a new one
        sendTouch(window, touch, QEvent::TouchBegin);
        sendTouch(window, touch, QEvent::TouchEnd);
        QCOMPARE(window.touches, 2);

        // Elsewhere
        window.touches = 0;
        QVERIFY(f.show());
        sendTouch(window, touch, QEvent::TouchBegin);
        sendTouch(window, touch, QEvent::TouchEnd);
        sendTouch(window, touch, QEvent::TouchBegin, QPointF(300, 300));
        sendTouch(window, touch, QEvent::TouchEnd, QPointF(300, 300));
        QCOMPARE(window.touches, 2);

        // After the interval
        window.touches = 0;
        QVERIFY(f.show());
        sendTouch(window, touch, QEvent::TouchBegin);
        sendTouch(window, touch, QEvent::TouchEnd);
        QTest::qWait(doubleClickInterval() + 100);
        sendTouch(window, touch, QEvent::TouchBegin);
        sendTouch(window, touch, QEvent::TouchEnd);
        QCOMPARE(window.touches, 2);
    }

    // The rest of the wheel turn that ended it acts on nothing: the notches of a mouse until a pause, the updates of a touchpad up to the end of its momentum; a new gesture and a focus change start over
    void theRestOfAWheelTurnThatEndedItActsOnNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        QVERIFY(f.show());
        sendWheel(window, Qt::NoScrollPhase);
        QVERIFY(!f.screensaver.showing());
        sendWheel(window, Qt::NoScrollPhase);
        sendWheel(window, Qt::NoScrollPhase);
        QCOMPARE(window.wheels, 0);
        QTest::qWait(BackdropScreensaver::WheelRestMs + 100);
        sendWheel(window, Qt::NoScrollPhase);
        QCOMPARE(window.wheels, 1);

        // A focus change ends the rest
        window.wheels = 0;
        QVERIFY(f.show());
        sendWheel(window, Qt::NoScrollPhase);
        QEvent deactivate(QEvent::WindowDeactivate);
        QCoreApplication::sendEvent(&window, &deactivate);
        sendWheel(window, Qt::NoScrollPhase);
        QCOMPARE(window.wheels, 1);

        // A touchpad, which the turn ends in the middle of
        window.wheels = 0;
        QVERIFY(f.show());
        sendWheel(window, Qt::ScrollUpdate);
        QVERIFY(!f.screensaver.showing());
        for (const Qt::ScrollPhase phase :
             {Qt::ScrollUpdate, Qt::ScrollEnd, Qt::ScrollMomentum, Qt::ScrollMomentum})
            sendWheel(window, phase);
        QCOMPARE(window.wheels, 0);
        // The next gesture is a new one
        sendWheel(window, Qt::ScrollBegin);
        sendWheel(window, Qt::ScrollUpdate);
        QCOMPARE(window.wheels, 2);

        // A touchpad that goes on with momentum and no end event
        window.wheels = 0;
        QVERIFY(f.show());
        sendWheel(window, Qt::ScrollBegin);
        sendWheel(window, Qt::ScrollMomentum);
        QCOMPARE(window.wheels, 0);
        sendWheel(window, Qt::NoScrollPhase);
        QCOMPARE(window.wheels, 1);
    }

    // A focus change can lose the release of the key that ended it: the next press and release of that key are the page's
    void aFocusChangeEndsTheRestOfAKey()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        QVERIFY(f.show());
        sendKey(window, QEvent::KeyPress, Qt::Key_F);
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(window.keys, 0);
        QEvent deactivate(QEvent::WindowDeactivate);
        QCoreApplication::sendEvent(&window, &deactivate);
        sendKey(window, QEvent::KeyPress, Qt::Key_F);
        sendKey(window, QEvent::KeyRelease, Qt::Key_F);
        QCOMPARE(window.keys, 2);

        // The same for the repeats of a keycode of the remote socket
        QVERIFY(f.show());
        QVERIFY(f.screensaver.consumesKeycode(QStringLiteral("down"), false));
        QVERIFY(!f.screensaver.showing());
        QVERIFY(f.screensaver.consumesKeycode(QStringLiteral("down"), true));
        QCoreApplication::sendEvent(&window, &deactivate);
        QVERIFY(!f.screensaver.consumesKeycode(QStringLiteral("down"), true));
    }

    // A backdrop that fails to load goes to the next slide at once with a whole interval for it, and when every slide has failed the screensaver ends as an empty answer does
    void aSlideThatFailsIsSkipped()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        QVERIFY(f.show());
        QCOMPARE(f.screensaver.title(), QStringLiteral("First"));
        QSignalSpy slides(&f.screensaver, &BackdropScreensaver::slideChanged);
        f.screensaver.skipSlide();
        QCOMPARE(slides.size(), 1);
        QCOMPARE(f.screensaver.title(), QStringLiteral("Second"));
        QVERIFY(f.screensaver.showing());
        // The last one fails too
        QSignalSpy showing(&f.screensaver, &BackdropScreensaver::showingChanged);
        f.screensaver.skipSlide();
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(showing.size(), 1);
        QVERIFY(f.screensaver.source().isEmpty());
        // Nothing more is asked before another idle time
        const int asked = f.requests();
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), asked);
        // With nothing on screen a skip does nothing
        f.screensaver.skipSlide();
        QCOMPARE(showing.size(), 1);
    }

    // The keycodes of the remote socket, a gamepad and other sessions can move the focus with no key event: the gate of RemoteInputServer::dispatchKeycode ends the screensaver with the keycode, which does nothing else, and counts the keycodes it lets through as activity
    void aGatedKeycodeEndsItAndDoesNothingElse()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        CountingWindow window;
        Kinefin::RemoteInputServer remote(QString(), QStringLiteral("test"));
        remote.setWindow(&window);
        remote.setInputGate([&f](const QString &keycode, bool autoRepeat) {
            return f.screensaver.consumesKeycode(keycode, autoRepeat);
        });
        QStringList actions;
        connect(&remote, &Kinefin::RemoteInputServer::actionRequested, &remote,
                [&actions](const QString &action) { actions.append(action); });

        // A navigation key, and its repeats
        QVERIFY(f.show());
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down")));
        QVERIFY(!f.screensaver.showing());
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down"), true));
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down"), true));
        QCOMPARE(window.keys, 0);
        // A fresh press is the page's, and so are the repeats after it
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down")));
        QCOMPARE(window.keys, 2);
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down"), true));
        QCOMPARE(window.keys, 4);

        // A command, which no key event carries; the repeats of another keycode are not its own
        QVERIFY(f.show());
        QVERIFY(remote.dispatchKeycode(QStringLiteral("playpause")));
        QVERIFY(!f.screensaver.showing());
        QVERIFY(actions.isEmpty());
        QVERIFY(remote.dispatchKeycode(QStringLiteral("playpause"), true));
        QVERIFY(actions.isEmpty());
        QVERIFY(remote.dispatchKeycode(QStringLiteral("down"), true));
        QCOMPARE(window.keys, 6);
        QVERIFY(remote.dispatchKeycode(QStringLiteral("playpause")));
        QCOMPARE(actions, QStringList{QStringLiteral("playpause")});

        // Not showing, a keycode is activity: a check right after it asks for nothing
        const int asked = f.requests();
        f.screensaver.setIdleLimitForTesting(300);
        QTest::qWait(400);
        QVERIFY(remote.dispatchKeycode(QStringLiteral("playpause")));
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), asked);
        QVERIFY(!f.screensaver.showing());
        QVERIFY(f.showsSoon());
        QCOMPARE(f.requests(), asked + 1);
    }

    // No session or a playback that runs (QML sets `blocked`): it neither shows nor asks, comes back after an idle time of its own, and ends at once when a block starts
    void aBlockNeitherShowsNorAsks()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        f.screensaver.setIdleLimitForTesting(50);
        f.screensaver.setBlocked(true);
        QTest::qWait(100);
        f.tick();
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 0);
        QVERIFY(!f.screensaver.showing());
        f.screensaver.setBlocked(false);
        QVERIFY(f.showsSoon());
        QSignalSpy showing(&f.screensaver, &BackdropScreensaver::showingChanged);
        f.screensaver.setBlocked(true);
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(showing.size(), 1);
    }

    // With the setting off nothing is asked; turning it on lets the next check show it, and turning it off ends it
    void theSettingDecides()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.screensaver.setIdleLimitForTesting(20);
        QTest::qWait(80);
        for (int i = 0; i < 3; ++i)
            f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 0);
        QVERIFY(!f.screensaver.showing());
        f.turnOn();
        QVERIFY(f.showsSoon());
        QCOMPARE(f.requests(), 1);
        QVERIFY(f.settings.setValue(QStringLiteral("main"), QStringLiteral("screensaver"),
                                    QStringLiteral("none")));
        QVERIFY(!f.screensaver.showing());
        // The times are the settings' seconds when no test overrides them
        f.screensaver.setIdleLimitForTesting(0);
        QTest::qWait(80);
        f.turnOn();
        f.tick();
        Fixture::settle();
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(f.requests(), 1);
    }

    // An answer that reaches the client after input is dropped: nothing shows, and nothing more is asked
    void aStaleAnswerShowsNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        f.screensaver.setIdleLimitForTesting(50);
        CountingWindow window;
        QSignalSpy answered(&f.client, &Kinefin::JellyfinClient::itemsReady);
        QTest::qWait(80);
        // The request is out, and the input comes before the event loop delivers the answer
        f.tick();
        sendMouse(window, QEvent::MouseButtonRelease, Qt::LeftButton);
        QTRY_COMPARE(answered.size(), 1);
        QCOMPARE(answered.constFirst().at(2).toInt(), int(BackdropScreensaver::Channel));
        QVERIFY(!f.screensaver.showing());
        Fixture::settle();
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(f.requests(), 1);
        // After another idle time the next request shows it
        QVERIFY(f.showsSoon());
        QCOMPARE(f.requests(), 2);
    }

    // An answer with no item that has a backdrop, and a failure, show nothing and ask again only after another idle time
    void emptyAndFailedAnswersShowNothing()
    {
        Fixture f;
        QVERIFY(f.ok);
        f.turnOn();
        f.screensaver.setIdleLimitForTesting(50);
        f.server.listingRawBody.insert(
            QStringLiteral("Items"),
            envelope({item(kNoBackdropId, QStringLiteral("None"), QJsonArray{}),
                      item(QStringLiteral("not an id"), QStringLiteral("Bad"),
                           QJsonArray{QStringLiteral("tag")})}));
        QSignalSpy answered(&f.client, &Kinefin::JellyfinClient::itemsReady);
        QTest::qWait(80);
        f.tick();
        QTRY_COMPARE(answered.size(), 1);
        QVERIFY(!f.screensaver.showing());
        QCOMPARE(f.requests(), 1);
        // The idle time starts again with the answer: a long one asks for nothing
        f.screensaver.setIdleLimitForTesting(600000);
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 1);
        f.screensaver.setIdleLimitForTesting(50);
        QTest::qWait(80);
        f.tick();
        QTRY_COMPARE(answered.size(), 2);
        QCOMPARE(f.requests(), 2);
        QVERIFY(!f.screensaver.showing());

        // The failure waits for another idle time as well
        f.server.listingStatus.insert(QStringLiteral("Items"), 500);
        QSignalSpy failed(&f.client, &Kinefin::JellyfinClient::listingFailed);
        QTest::qWait(80);
        f.tick();
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(f.requests(), 3);
        QVERIFY(!f.screensaver.showing());
        f.screensaver.setIdleLimitForTesting(600000);
        f.tick();
        Fixture::settle();
        QCOMPARE(f.requests(), 3);
        QVERIFY(!f.screensaver.showing());

        // The server answers again: the next idle time shows it
        f.server.listingStatus.remove(QStringLiteral("Items"));
        f.server.listingRawBody.insert(QStringLiteral("Items"), pageWithBackdrops());
        f.screensaver.setIdleLimitForTesting(50);
        QTest::qWait(80);
        QVERIFY(f.showsSoon());
        QCOMPARE(f.requests(), 4);
    }
};

QTEST_MAIN(TestBackdropScreensaver)
#include "test_backdrop_screensaver.moc"
