// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/InputFilter.h"

#include "integration/RemoteInputServer.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QInputMethodQueryEvent>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWindow>

namespace Kinefin {
using namespace Qt::StringLiterals;

namespace {
struct RealKey {
    Qt::Key key;
    QLatin1StringView keycode;
};

// The keys of a remote or a pad that Qt has no action for, in every layout; Key_MediaPlay is the play and pause key of a remote and must toggle
constexpr RealKey kCommandKeys[] = {
    {Qt::Key_Back, "back"_L1},           {Qt::Key_MenuKB, "menu"_L1},
    {Qt::Key_MediaPlay, "playpause"_L1}, {Qt::Key_MediaPause, "pause"_L1},
    {Qt::Key_AudioRewind, "rewind"_L1},  {Qt::Key_AudioForward, "fastforward"_L1},
};

constexpr RealKey kArrowKeys[] = {
    {Qt::Key_Up, "up"_L1},
    {Qt::Key_Down, "down"_L1},
    {Qt::Key_Left, "left"_L1},
    {Qt::Key_Right, "right"_L1},
};

// Back and Cancel are shortcuts of Qt and Kirigami (Back would leave the page under a dialog, Cancel would close a popup before the Escape that comes with it acts on the page): the override is taken so that no shortcut fires, and the key itself is routed or dropped
bool isShortcutKey(int key)
{
    return key == Qt::Key_Back || key == Qt::Key_Cancel;
}

// A text field keeps its repeats: its cursor and its keys are the field's, not the shell's
bool textFieldFocused()
{
    QWindow *window = QGuiApplication::focusWindow();
    QObject *focus = window ? window->focusObject() : nullptr;
    if (!focus)
        return false;
    QInputMethodQueryEvent query(Qt::ImEnabled);
    QCoreApplication::sendEvent(focus, &query);
    return query.value(Qt::ImEnabled).toBool();
}
} // namespace

InputFilter::InputFilter(QObject *parent) : QObject(parent) {}

bool InputFilter::eventFilter(QObject *object, QEvent *event)
{
    if (m_mouseBlocked && blocksMouse(object)) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::Wheel:
            return true;
        default:
            break;
        }
    }
    switch (event->type()) {
    case QEvent::ShortcutOverride:
        // Not required to be spontaneous: the shortcut map may hand the override on with sendEvent, which clears the flag; it goes to the focus object, which in a Qt Quick window is its active focus item, so the window is resolved from the item; only Kinefin's windows count, so a widget-based dialog keeps its own Back and Cancel
        if (m_remote && isShortcutKey(static_cast<QKeyEvent *>(event)->key())) {
            const auto *item = qobject_cast<QQuickItem *>(object);
            if (item ? item->window() : qobject_cast<QQuickWindow *>(object)) {
                event->accept();
                return true;
            }
        }
        return false;
    case QEvent::KeyPress:
    case QEvent::KeyRelease: {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (event->type() == QEvent::KeyPress && key->isAutoRepeat() && !m_repeatEnabled
            && !textFieldFocused())
            return true;
        // Only the key the window system sent, at one of Kinefin's windows: the copies a window forwards to its items, the keys Kinefin synthesizes and the keys of any other window of the process (a widget-based file dialog) are left alone
        return m_remote && key->spontaneous() && qobject_cast<QQuickWindow *>(object)
               && routeKey(key);
    }
    default:
        return false;
    }
}

bool InputFilter::routeKey(const QKeyEvent *key) const
{
    if (key->key() == Qt::Key_Cancel)
        return true;
    QLatin1StringView keycode;
    bool arrow = false;
    for (const RealKey &entry : kCommandKeys) {
        if (entry.key == key->key())
            keycode = entry.keycode;
    }
    // An arrow with a modifier keeps its own meaning (Shift+Left seeks a minute in the player, Alt+Left goes back)
    if (keycode.isEmpty() && m_tvLayout && !(key->modifiers() & ~Qt::KeypadModifier)) {
        for (const RealKey &entry : kArrowKeys) {
            if (entry.key == key->key()) {
                keycode = entry.keycode;
                arrow = true;
            }
        }
    }
    if (keycode.isEmpty())
        return false;
    // A command acts once per press: only a held arrow repeats
    if (key->type() == QEvent::KeyPress && (!key->isAutoRepeat() || arrow))
        m_remote->dispatchKeycode(QString(keycode), key->isAutoRepeat());
    return true;
}

bool InputFilter::blocksMouse(QObject *object) const
{
    // The receiving item's window: its QObject parent chain ends at a QWindow
    QWindow *window = nullptr;
    for (QObject *current = object; current; current = current->parent()) {
        if (auto *candidate = qobject_cast<QWindow *>(current)) {
            window = candidate;
            break;
        }
    }
    if (!window)
        window = QGuiApplication::focusWindow();
    if (!window)
        return false;
    if (window->objectName() == QLatin1String("pictureInPictureWindow"))
        return true;
    return window->property("playbackMode").toString() == QLatin1String("full");
}
} // namespace Kinefin
