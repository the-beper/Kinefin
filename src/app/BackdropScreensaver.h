// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QJsonArray>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QUrl>

namespace Kinefin {
class ClientSettings;
class JellyfinClient;

// The backdrop screensaver (`main.screensaver`, `main.screensaverTime` and `main.backdropScreensaverInterval`, jellyfin-web's per-device settings): once Kinefin has had no input for `screensaverTime`, it asks the server for random movies and series with a backdrop and shows one backdrop at a time with the title, a new one every `backdropScreensaverInterval`. It is installed as an event filter of the application, so any input event of any Kinefin window counts as activity, and the input that ends the screensaver is consumed: it acts on nothing else, nor does the rest of its gesture (a key's repeats and release, a double click or tap, the rest of a wheel turn). The keycodes of the remote socket, a gamepad and other Jellyfin sessions reach it through `consumesKeycode`. The QML layer (BackdropScreensaver.qml) shows what `showing`, `source` and `title` say. Blocked (QML: no session, or a playback that is not paused and not cast) it neither shows nor counts the time. It never inhibits the system's own screen saver: Kinefin's time has to be shorter than the system's
class BackdropScreensaver final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool showing READ showing NOTIFY showingChanged)
    // The backdrop on screen: the token-free image URL of the item, empty while nothing shows
    Q_PROPERTY(QUrl source READ source NOTIFY slideChanged)
    // The item's name, server text to be shown as plain text only
    Q_PROPERTY(QString title READ title NOTIFY slideChanged)
    Q_PROPERTY(bool blocked READ blocked WRITE setBlocked NOTIFY blockedChanged)
    // The width of the screen in device pixels: the image is asked for at the smallest step that covers it, as the details pages do
    Q_PROPERTY(qreal pixelWidth READ pixelWidth WRITE setPixelWidth NOTIFY slideChanged)

  public:
    // The listing channel of its /Items request (docs/architecture.md, Listing channels)
    static constexpr int Channel = 4099;
    // How often the idle time is looked at
    static constexpr int CheckIntervalMs = 5000;
    // A wheel without scroll phases (a mouse's notches) is one gesture until this long passes with none
    static constexpr int WheelRestMs = 300;

    BackdropScreensaver(JellyfinClient &client, ClientSettings &settings,
                        QObject *parent = nullptr);
    ~BackdropScreensaver() override;

    bool showing() const { return m_showing; }
    QUrl source() const;
    QString title() const;
    bool blocked() const { return m_blocked; }
    void setBlocked(bool blocked);
    qreal pixelWidth() const { return m_pixelWidth; }
    void setPixelWidth(qreal pixelWidth);

    // The backdrop on screen failed to load: the next slide at once, and the screensaver ends when every slide has failed
    Q_INVOKABLE void skipSlide();
    // The input gate of RemoteInputServer::dispatchKeycode: the keycode counts as activity, and true says it is consumed, which it is when it ends the screensaver and for the repeats of that keycode until the next fresh press
    bool consumesKeycode(const QString &keycode, bool autoRepeat);

    // The idle time that shows the screensaver, in milliseconds, in place of the setting's seconds; 0 follows the setting
    void setIdleLimitForTesting(int milliseconds);

  Q_SIGNALS:
    void showingChanged();
    void slideChanged();
    void blockedChanged();

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

  private:
    struct Slide {
        QString id;
        QString tag;
        QString title;
    };

    bool enabled() const;
    int idleLimitMs() const;
    int intervalMs() const;
    void check();
    void request();
    void onItemsReady(const QJsonArray &items, int channel);
    void advance();
    // Input that is no event: the idle time starts again
    void noteActivity();
    // Ends the screensaver, or a request for its items, without a trace
    void dismiss();
    // The input that ends it starts the memory of its own gesture and drops that of the others
    void forgetGestures();
    void startWheelRest(Qt::ScrollPhase phase);
    // True for a wheel event that is the rest of the gesture that ended it
    bool inWheelRest(Qt::ScrollPhase phase);

    JellyfinClient &m_client;
    ClientSettings &m_settings;
    // Children, so that a test finds them by their object names
    QTimer *m_checkTimer;
    QTimer *m_slideTimer;
    QElapsedTimer m_idle;
    int m_idleLimitForTesting = 0;
    bool m_blocked = false;
    bool m_pending = false;
    bool m_showing = false;
    // Counts the inputs: a reply to a request made before the last one is dropped
    quint64 m_generation = 0;
    quint64 m_requestGeneration = 0;
    QList<Slide> m_slides;
    qsizetype m_index = 0;
    // The slides whose backdrop failed to load
    QSet<qsizetype> m_failed;
    qreal m_pixelWidth = 1920;
    // What the input that ended the screensaver still has to send (its key's repeats and release, its button's release, the rest of its touch), consumed as well
    QSet<int> m_swallowedKeys;
    Qt::MouseButtons m_swallowedButtons;
    bool m_swallowedTouch = false;
    QPointF m_lastPointer;
    // The click and the tap that ended it, with their place and time: Qt takes the next one of the same button and place within the double click interval for a double one by its own timing, whatever this filter consumed of the first
    Qt::MouseButton m_dismissingButton = Qt::NoButton;
    QPointF m_dismissingPoint;
    QElapsedTimer m_dismissingClock;
    QPointF m_dismissingTouchPoint;
    QElapsedTimer m_dismissingTouchClock;
    // What is left of the wheel gesture that ended it: a touchpad's updates, its momentum after the end, or a mouse's notches
    enum class WheelRest { None, Gesture, Momentum, Notches };
    WheelRest m_wheelRest = WheelRest::None;
    QElapsedTimer m_wheelClock;
    // The keycode that ended it, whose repeats are consumed until a fresh press of any keycode
    QString m_dismissingKeycode;
};
} // namespace Kinefin
