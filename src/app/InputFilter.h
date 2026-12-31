// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>

class QKeyEvent;

namespace Kinefin {
class RemoteInputServer;

// The application-wide input rules of the settings: keyboard autorepeat follows main.enableInputRepeat, except in a field that takes text (there the arrows and the key must repeat); main.disablemouse drops mouse input on the full player and in the picture-in-picture window. Real keys of a remote or a pad that Qt has no meaning for (Back, Menu, the media keys, and in the TV layout the arrows) go through the remote-control server's keycodes, as a pad's buttons do, when they arrive at one of Kinefin's Qt Quick windows: any other window of the process keeps its keys
class InputFilter final : public QObject {
    Q_OBJECT
  public:
    explicit InputFilter(QObject *parent = nullptr);
    void setRepeatEnabled(bool enabled) { m_repeatEnabled = enabled; }
    void setMouseBlocked(bool blocked) { m_mouseBlocked = blocked; }
    // Where the real keys go; without it they reach the window as they are
    void setRemoteInput(RemoteInputServer *remote) { m_remote = remote; }
    // In the TV layout the arrows move the focus by screen position
    void setTvLayout(bool tv) { m_tvLayout = tv; }

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    bool blocksMouse(QObject *object) const;
    // The real key goes through the remote-control server (or is dropped); false when it is left alone
    bool routeKey(const QKeyEvent *key) const;

    bool m_repeatEnabled = true;
    bool m_mouseBlocked = false;
    bool m_tvLayout = false;
    // Not owned: the server outlives the filter
    RemoteInputServer *m_remote = nullptr;
};
} // namespace Kinefin
