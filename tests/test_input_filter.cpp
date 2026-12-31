// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// The application-wide input filter: mouse input on the full player and in the picture-in-picture window, keyboard autorepeat while a setting is off (a text field keeps its own), and the real keys of a remote that become the keycodes of a pad
#include "app/InputFilter.h"

#include "integration/RemoteInputServer.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWindow>
#include <QtTest/QtTest>

using Kinefin::InputFilter;
using Kinefin::RemoteInputServer;

namespace {
class TestWindow : public QWindow {
    Q_OBJECT
    Q_PROPERTY(QString playbackMode MEMBER playbackMode)
  public:
    QString playbackMode;
};

// Records the keys that reach it, with the flags that tell a key of the window system from one Kinefin synthesizes; a Qt Quick window, as Kinefin's own are, the only kind whose keys the filter routes
class RecordingWindow : public QQuickWindow {
  public:
    struct Press {
        int key = 0;
        bool spontaneous = false;
        bool autoRepeat = false;
        Qt::KeyboardModifiers modifiers;
    };
    QList<Press> presses;
    int releases = 0;
    bool acceptEscape = true;

    QList<Press> pressesOf(int key) const
    {
        QList<Press> result;
        for (const Press &press : presses) {
            if (press.key == key)
                result.append(press);
        }
        return result;
    }

  protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        presses.append(
            {event->key(), event->spontaneous(), event->isAutoRepeat(), event->modifiers()});
        event->setAccepted(event->key() != Qt::Key_Escape || acceptEscape);
    }
    void keyReleaseEvent(QKeyEvent *) override { ++releases; }
};

// A window that is none of Kinefin's, like the one of a widget-based file dialog
class PlainWindow : public QWindow {
  public:
    QList<int> keys;

  protected:
    void keyPressEvent(QKeyEvent *event) override { keys.append(event->key()); }
};

class Target : public QObject {
  public:
    int presses = 0;
    int moves = 0;
    int keys = 0;

  protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress)
            ++presses;
        else if (event->type() == QEvent::MouseMove)
            ++moves;
        else if (event->type() == QEvent::KeyPress)
            ++keys;
        return false;
    }
};

void sendPress(Target &target)
{
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(1, 1), QPointF(1, 1), QPointF(1, 1),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &press);
}

void sendMove(Target &target)
{
    QMouseEvent move(QEvent::MouseMove, QPointF(2, 2), QPointF(2, 2), QPointF(2, 2), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &move);
}

// A press of a held key as the window system sends it, delivered before the call returns (QTest's own key calls process events the same way)
void sendRepeat(QWindow *window, Qt::Key key)
{
    qt_handleKeyEvent(window, QEvent::KeyPress, key, Qt::NoModifier, QString(), true);
    QCoreApplication::processEvents();
}

// The filter, a window that records its keys and the server that turns keycodes into keys and commands, in one place
struct Routing {
    explicit Routing(bool tv = false) : remote(QString(), QStringLiteral("test"))
    {
        window.show();
        remote.setWindow(&window);
        QObject::connect(&remote, &RemoteInputServer::actionRequested, &window,
                         [this](const QString &action) { actions.append(action); });
        filter.setRemoteInput(&remote);
        filter.setTvLayout(tv);
        QCoreApplication::instance()->installEventFilter(&filter);
    }
    ~Routing() { QCoreApplication::instance()->removeEventFilter(&filter); }
    bool ready() { return QTest::qWaitForWindowExposed(&window); }

    QStringList actions;
    RecordingWindow window;
    RemoteInputServer remote;
    InputFilter filter;
};
} // namespace

class TestInputFilter : public QObject {
    Q_OBJECT
  private Q_SLOTS:
    void mouseIsBlockedOnTheFullPlayerOnly()
    {
        InputFilter filter;
        QCoreApplication::instance()->installEventFilter(&filter);
        TestWindow window;
        Target target;
        target.setParent(&window);
        // Off: every event reaches the item
        sendPress(target);
        sendMove(target);
        QCOMPARE(target.presses, 1);
        QCOMPARE(target.moves, 1);
        // On with the full player: presses and moves are dropped
        window.playbackMode = QStringLiteral("full");
        filter.setMouseBlocked(true);
        sendPress(target);
        sendMove(target);
        QCOMPARE(target.presses, 1);
        QCOMPARE(target.moves, 1);
        // The mini player and browsing are not the full player
        window.playbackMode = QStringLiteral("mini");
        sendPress(target);
        QCOMPARE(target.presses, 2);
        // The picture-in-picture window is its own window
        TestWindow pip;
        pip.setObjectName(QStringLiteral("pictureInPictureWindow"));
        Target pipTarget;
        pipTarget.setParent(&pip);
        sendPress(pipTarget);
        QCOMPARE(pipTarget.presses, 0);
        // Off again
        filter.setMouseBlocked(false);
        sendPress(target);
        QCOMPARE(target.presses, 3);
    }

    void keyboardRepeatFollowsTheSetting()
    {
        InputFilter filter;
        QCoreApplication::instance()->installEventFilter(&filter);
        TestWindow window;
        Target target;
        target.setParent(&window);
        filter.setRepeatEnabled(false);
        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), true);
        QCoreApplication::sendEvent(&target, &repeat);
        QCOMPARE(target.keys, 0);
        QKeyEvent first(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier, QString(), false);
        QCoreApplication::sendEvent(&target, &first);
        QCOMPARE(target.keys, 1);
        filter.setRepeatEnabled(true);
        QCoreApplication::sendEvent(&target, &repeat);
        QCOMPARE(target.keys, 2);
    }

    void theMediaKeysOfARemoteAreCommands()
    {
        Routing routing;
        QVERIFY(routing.ready());
        for (const auto &[key, action] :
             {std::pair{Qt::Key_MediaPlay, "playpause"}, std::pair{Qt::Key_MediaPause, "pause"},
              std::pair{Qt::Key_AudioRewind, "rewind"},
              std::pair{Qt::Key_AudioForward, "fastforward"}}) {
            routing.actions.clear();
            QTest::sendKeyEvent(QTest::Click, &routing.window, key, QString(), Qt::NoModifier);
            QCOMPARE(routing.actions, QStringList{QString::fromLatin1(action)});
        }
        // The window itself saw none of them, and a held key acts once, with its first press
        QVERIFY(routing.window.presses.isEmpty());
        QCOMPARE(routing.window.releases, 0);
        routing.actions.clear();
        sendRepeat(&routing.window, Qt::Key_MediaPlay);
        sendRepeat(&routing.window, Qt::Key_AudioForward);
        QVERIFY(routing.actions.isEmpty());
        QVERIFY(routing.window.presses.isEmpty());
    }

    void backIsEscapeFirstThenTheShellsOwnBack()
    {
        Routing routing;
        QVERIFY(routing.ready());
        QTest::keyClick(&routing.window, Qt::Key_Back);
        // Whoever takes the Escape closes itself: no action, and the window never saw Back
        QCOMPARE(routing.window.presses.size(), 1);
        QCOMPARE(routing.window.presses.constFirst().key, int(Qt::Key_Escape));
        QVERIFY(!routing.window.presses.constFirst().spontaneous);
        QVERIFY(routing.actions.isEmpty());
        routing.window.acceptEscape = false;
        QTest::keyClick(&routing.window, Qt::Key_Back);
        QCOMPARE(routing.actions, QStringList{QStringLiteral("back")});
    }

    void menuButtonIsTheMenuKeyAndCancelIsDropped()
    {
        Routing routing;
        QVERIFY(routing.ready());
        QTest::sendKeyEvent(QTest::Click, &routing.window, Qt::Key_MenuKB, QString(),
                            Qt::NoModifier);
        QCOMPARE(routing.window.presses.size(), 1);
        QCOMPARE(routing.window.presses.constFirst().key, int(Qt::Key_Menu));
        routing.window.presses.clear();
        QTest::sendKeyEvent(QTest::Click, &routing.window, Qt::Key_Cancel, QString(),
                            Qt::NoModifier);
        QVERIFY(routing.window.presses.isEmpty());
        QCOMPARE(routing.window.releases, 1);
        QVERIFY(routing.actions.isEmpty());
    }

    // The shortcut map must not see Back and Cancel: the override is accepted, so Kirigami's Back and a popup's Cancel never fire
    void theOverrideOfBackAndCancelIsAccepted()
    {
        Routing routing;
        QVERIFY(routing.ready());
        const auto accepted = [&routing](Qt::Key key) {
            QKeyEvent probe(QEvent::ShortcutOverride, key, Qt::NoModifier);
            probe.ignore();
            QCoreApplication::sendEvent(&routing.window, &probe);
            return probe.isAccepted();
        };
        QVERIFY(accepted(Qt::Key_Back));
        QVERIFY(accepted(Qt::Key_Cancel));
        QVERIFY(!accepted(Qt::Key_Escape));
        QVERIFY(!accepted(Qt::Key_Left));
        QVERIFY(!accepted(Qt::Key_MediaPlay));
        // Without a server the keys are the window's own
        routing.filter.setRemoteInput(nullptr);
        QVERIFY(!accepted(Qt::Key_Back));
    }

    // Qt sends the override to the focus object, which in a Qt Quick window is its active focus item
    void theOverrideAtAFocusedItemIsAccepted()
    {
        Routing routing;
        QVERIFY(routing.ready());
        QQuickItem item(routing.window.contentItem());
        item.forceActiveFocus();
        QTRY_VERIFY(item.hasActiveFocus());
        const auto accepted = [&item](Qt::Key key) {
            QKeyEvent probe(QEvent::ShortcutOverride, key, Qt::NoModifier);
            probe.ignore();
            QCoreApplication::sendEvent(&item, &probe);
            return probe.isAccepted();
        };
        QVERIFY(accepted(Qt::Key_Back));
        QVERIFY(accepted(Qt::Key_Cancel));
        QVERIFY(!accepted(Qt::Key_Escape));
        QVERIFY(!accepted(Qt::Key_Left));
    }

    void keysNothingMapsAreLeftAlone()
    {
        Routing routing;
        QVERIFY(routing.ready());
        // Subtitle belongs to the player's own handler, as Pause does
        for (const Qt::Key key : {Qt::Key_Subtitle, Qt::Key_Pause, Qt::Key_Space, Qt::Key_Escape})
            QTest::keyClick(&routing.window, key);
        QCOMPARE(routing.window.presses.size(), 4);
        QCOMPARE(routing.window.releases, 4);
        QVERIFY(routing.window.presses.constFirst().spontaneous);
        QVERIFY(routing.actions.isEmpty());
        // A key Kinefin sends itself is never routed again
        routing.window.presses.clear();
        QKeyEvent synthesized(QEvent::KeyPress, Qt::Key_MediaPlay, Qt::NoModifier);
        QCoreApplication::sendEvent(&routing.window, &synthesized);
        QCOMPARE(routing.window.presses.size(), 1);
        QVERIFY(routing.actions.isEmpty());
    }

    void arrowsGoThroughTheKeycodesOnlyInTheTvLayout()
    {
        Routing routing;
        QVERIFY(routing.ready());
        QTest::keyClick(&routing.window, Qt::Key_Down);
        QCOMPARE(routing.window.presses.size(), 1);
        QVERIFY(routing.window.presses.constFirst().spontaneous);

        routing.window.presses.clear();
        routing.filter.setTvLayout(true);
        QTest::keyClick(&routing.window, Qt::Key_Down);
        // The press the pad's keycode makes, not the window system's
        QCOMPARE(routing.window.presses.size(), 1);
        QCOMPARE(routing.window.presses.constFirst().key, int(Qt::Key_Down));
        QVERIFY(!routing.window.presses.constFirst().spontaneous);
        QVERIFY(!routing.window.presses.constFirst().autoRepeat);

        // A held arrow keeps its repeat flag
        routing.window.presses.clear();
        sendRepeat(&routing.window, Qt::Key_Right);
        QCOMPARE(routing.window.presses.size(), 1);
        QVERIFY(routing.window.presses.constFirst().autoRepeat);

        // A combination keeps its meaning (Shift+Left seeks a minute in the player): QTest presses the Shift key first, which is not the arrow
        routing.window.presses.clear();
        QTest::keyClick(&routing.window, Qt::Key_Left, Qt::ShiftModifier);
        const auto shiftLeft = routing.window.pressesOf(Qt::Key_Left);
        QCOMPARE(shiftLeft.size(), 1);
        QVERIFY(shiftLeft.constFirst().spontaneous);
        QVERIFY(shiftLeft.constFirst().modifiers == Qt::ShiftModifier);
        // The keypad's arrows are the arrows of a remote as well
        routing.window.presses.clear();
        QTest::keyClick(&routing.window, Qt::Key_Up, Qt::KeypadModifier);
        QCOMPARE(routing.window.presses.size(), 1);
        QVERIFY(!routing.window.presses.constFirst().spontaneous);
    }

    // A window that is not one of Kinefin's (a widget-based file dialog) keeps its keys and its own Back and Cancel shortcuts, in the TV layout too
    void otherWindowsKeepTheirKeys()
    {
        Routing routing(true);
        QVERIFY(routing.ready());
        PlainWindow other;
        other.show();
        QVERIFY(QTest::qWaitForWindowExposed(&other));
        const QList<Qt::Key> keys{Qt::Key_Back, Qt::Key_MenuKB, Qt::Key_MediaPlay, Qt::Key_Down};
        for (const Qt::Key key : keys)
            QTest::sendKeyEvent(QTest::Click, &other, key, QString(), Qt::NoModifier);
        QCOMPARE(other.keys.size(), keys.size());
        for (qsizetype i = 0; i < keys.size(); ++i)
            QCOMPARE(other.keys.at(i), int(keys.at(i)));
        QVERIFY(routing.actions.isEmpty());
        QVERIFY(routing.window.presses.isEmpty());
        for (const Qt::Key key : {Qt::Key_Back, Qt::Key_Cancel}) {
            QKeyEvent probe(QEvent::ShortcutOverride, key, Qt::NoModifier);
            probe.ignore();
            QCoreApplication::sendEvent(&other, &probe);
            QVERIFY(!probe.isAccepted());
        }
    }

    // The setting that turns key repeat off drops a held arrow before it is routed, the first press still goes
    void aHeldArrowFollowsTheRepeatSetting()
    {
        Routing routing(true);
        QVERIFY(routing.ready());
        routing.filter.setRepeatEnabled(false);
        QTest::keyClick(&routing.window, Qt::Key_Down);
        sendRepeat(&routing.window, Qt::Key_Down);
        QCOMPARE(routing.window.presses.size(), 1);
        routing.filter.setRepeatEnabled(true);
        sendRepeat(&routing.window, Qt::Key_Down);
        QCOMPARE(routing.window.presses.size(), 2);
        QVERIFY(routing.window.presses.constLast().autoRepeat);
    }
};

QTEST_MAIN(TestInputFilter)
#include "test_input_filter.moc"
