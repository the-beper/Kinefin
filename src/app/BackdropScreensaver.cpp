// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "BackdropScreensaver.h"

#include <QEvent>
#include <QGuiApplication>
#include <QJsonObject>
#include <QJsonValue>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItem>
#include <QStyleHints>
#include <QTouchEvent>
#include <QWheelEvent>

#include <utility>

#include "api/JellyfinClient.h"
#include "models/ItemSummary.h"
#include "settings/ClientSettings.h"

namespace Kinefin {

namespace {
// The widest step of the details pages' backdrop, and the smaller ones they pick by the width of the view
constexpr int kBackdropWidth = 1920;

int backdropWidth(qreal pixelWidth)
{
    if (!(pixelWidth > 0))
        return kBackdropWidth;
    for (const int step : {640, 960, 1280}) {
        if (pixelWidth <= step)
            return step;
    }
    return kBackdropWidth;
}

bool isInput(QEvent::Type type)
{
    switch (type) {
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::ShortcutOverride:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
        return true;
    default:
        return false;
    }
}

// The event goes no further: a shortcut override is told it is taken, so the shortcut map does not fire either
bool consume(QEvent *event)
{
    event->accept();
    return true;
}

// A click or tap that Qt takes for the second of a double one: the same place within the double click interval of the first, the way it decides by its own timing
bool isSecondOf(const QElapsedTimer &first, const QPointF &firstPoint, const QPointF &point,
                int distance)
{
    return first.isValid()
           && !first.hasExpired(QGuiApplication::styleHints()->mouseDoubleClickInterval())
           && qAbs(point.x() - firstPoint.x()) <= distance
           && qAbs(point.y() - firstPoint.y()) <= distance;
}
} // namespace

BackdropScreensaver::BackdropScreensaver(JellyfinClient &client, ClientSettings &settings,
                                         QObject *parent)
    : QObject(parent), m_client(client), m_settings(settings), m_checkTimer(new QTimer(this)),
      m_slideTimer(new QTimer(this))
{
    m_idle.start();
    m_checkTimer->setObjectName(QStringLiteral("backdropScreensaverCheckTimer"));
    m_checkTimer->setInterval(CheckIntervalMs);
    connect(m_checkTimer, &QTimer::timeout, this, &BackdropScreensaver::check);
    m_checkTimer->start();
    m_slideTimer->setObjectName(QStringLiteral("backdropScreensaverSlideTimer"));
    connect(m_slideTimer, &QTimer::timeout, this, &BackdropScreensaver::advance);
    connect(&m_client, &JellyfinClient::itemsReady, this,
            [this](const QJsonArray &items, int, int channel) { onItemsReady(items, channel); });
    connect(&m_client, &JellyfinClient::listingFailed, this,
            [this](const QString &family, int, const QString &, int channel) {
                if (channel != Channel || family != QLatin1String("Items") || !m_pending)
                    return;
                m_pending = false;
                m_idle.restart();
            });
    connect(&m_settings, &ClientSettings::valueChanged, this,
            [this](const QString &section, const QString &key) {
                if (section != QLatin1String("main"))
                    return;
                if (key == QLatin1String("screensaver") && !enabled())
                    dismiss();
                else if (key == QLatin1String("backdropScreensaverInterval") && m_showing)
                    m_slideTimer->start(intervalMs());
            });
}

BackdropScreensaver::~BackdropScreensaver() = default;

bool BackdropScreensaver::enabled() const
{
    return m_settings.value(QStringLiteral("main"), QStringLiteral("screensaver")).toString()
           == QLatin1String("backdropscreensaver");
}

int BackdropScreensaver::idleLimitMs() const
{
    if (m_idleLimitForTesting > 0)
        return m_idleLimitForTesting;
    return m_settings.value(QStringLiteral("main"), QStringLiteral("screensaverTime")).toInt()
           * 1000;
}

int BackdropScreensaver::intervalMs() const
{
    return m_settings.value(QStringLiteral("main"), QStringLiteral("backdropScreensaverInterval"))
               .toInt()
           * 1000;
}

void BackdropScreensaver::setIdleLimitForTesting(int milliseconds)
{
    m_idleLimitForTesting = milliseconds;
}

QUrl BackdropScreensaver::source() const
{
    if (!m_showing || m_slides.isEmpty())
        return {};
    const Slide &slide = m_slides.at(m_index);
    return m_client.imageUrl(slide.id, QStringLiteral("Backdrop"), backdropWidth(m_pixelWidth),
                             slide.tag, 90, {}, 0);
}

QString BackdropScreensaver::title() const
{
    return m_showing && !m_slides.isEmpty() ? m_slides.at(m_index).title : QString();
}

void BackdropScreensaver::setBlocked(bool blocked)
{
    if (blocked == m_blocked)
        return;
    m_blocked = blocked;
    if (blocked)
        dismiss();
    else
        noteActivity();
    Q_EMIT blockedChanged();
}

void BackdropScreensaver::setPixelWidth(qreal pixelWidth)
{
    if (pixelWidth == m_pixelWidth)
        return;
    const QUrl before = source();
    m_pixelWidth = pixelWidth;
    if (source() != before)
        Q_EMIT slideChanged();
}

void BackdropScreensaver::noteActivity()
{
    m_idle.restart();
    ++m_generation;
}

void BackdropScreensaver::dismiss()
{
    noteActivity();
    if (m_pending) {
        m_pending = false;
        m_client.releaseListingChannel(Channel);
    }
    if (!m_showing)
        return;
    m_showing = false;
    m_slideTimer->stop();
    m_client.releaseListingChannel(Channel);
    Q_EMIT showingChanged();
    m_slides.clear();
    m_failed.clear();
    m_index = 0;
    Q_EMIT slideChanged();
}

void BackdropScreensaver::check()
{
    if (m_showing || m_pending || m_blocked || !enabled() || m_idle.elapsed() < idleLimitMs())
        return;
    request();
}

void BackdropScreensaver::request()
{
    ItemQuery query;
    query.includeItemTypes = QStringLiteral("Movie,Series");
    query.imageTypes = QStringLiteral("Backdrop");
    query.sortBy = QStringLiteral("Random");
    query.recursive = true;
    query.cardImages = true;
    query.limit = RandomPageSize;
    if (!m_client.fetchItems(query, Channel)) {
        // Asked again after another idle time, not at every check
        m_idle.restart();
        return;
    }
    m_pending = true;
    m_requestGeneration = m_generation;
}

void BackdropScreensaver::onItemsReady(const QJsonArray &items, int channel)
{
    if (channel != Channel || !m_pending)
        return;
    m_pending = false;
    // Input, a block or a switch that went off since the request: the answer is of no use
    if (m_requestGeneration != m_generation || m_blocked || !enabled())
        return;
    QList<Slide> slides;
    for (const QJsonValue &value : items) {
        const ItemSummary item = parseItemSummary(value.toObject());
        if (!item.valid || item.backdropTag.isEmpty() || item.name.isEmpty())
            continue;
        // An id or a tag the URL builder refuses has no image to show
        if (m_client
                .imageUrl(item.id, QStringLiteral("Backdrop"), kBackdropWidth, item.backdropTag, 90,
                          {}, 0)
                .isEmpty())
            continue;
        slides.append({item.id, item.backdropTag, item.name});
    }
    if (slides.isEmpty()) {
        m_client.releaseListingChannel(Channel);
        m_idle.restart();
        return;
    }
    m_slides = std::move(slides);
    m_failed.clear();
    m_index = 0;
    m_showing = true;
    m_slideTimer->start(intervalMs());
    Q_EMIT slideChanged();
    Q_EMIT showingChanged();
}

void BackdropScreensaver::advance()
{
    if (m_slides.size() < 2)
        return;
    m_index = (m_index + 1) % m_slides.size();
    Q_EMIT slideChanged();
}

void BackdropScreensaver::skipSlide()
{
    if (!m_showing)
        return;
    m_failed.insert(m_index);
    if (m_failed.size() >= m_slides.size()) {
        dismiss();
        return;
    }
    // The next one gets its whole interval
    m_slideTimer->start(intervalMs());
    advance();
}

bool BackdropScreensaver::consumesKeycode(const QString &keycode, bool autoRepeat)
{
    noteActivity();
    if (m_showing) {
        dismiss();
        forgetGestures();
        m_dismissingKeycode = keycode;
        return true;
    }
    if (!autoRepeat) {
        m_dismissingKeycode.clear();
        return false;
    }
    return !m_dismissingKeycode.isEmpty() && keycode == m_dismissingKeycode;
}

void BackdropScreensaver::forgetGestures()
{
    m_dismissingButton = Qt::NoButton;
    m_dismissingClock.invalidate();
    m_dismissingTouchClock.invalidate();
    m_wheelRest = WheelRest::None;
    m_dismissingKeycode.clear();
}

void BackdropScreensaver::startWheelRest(Qt::ScrollPhase phase)
{
    m_wheelClock.start();
    switch (phase) {
    case Qt::NoScrollPhase:
        m_wheelRest = WheelRest::Notches;
        break;
    case Qt::ScrollBegin:
    case Qt::ScrollUpdate:
        m_wheelRest = WheelRest::Gesture;
        break;
    case Qt::ScrollEnd:
    case Qt::ScrollMomentum:
        m_wheelRest = WheelRest::Momentum;
        break;
    }
}

bool BackdropScreensaver::inWheelRest(Qt::ScrollPhase phase)
{
    switch (std::exchange(m_wheelRest, WheelRest::None)) {
    case WheelRest::None:
        return false;
    case WheelRest::Notches:
        // A pause ends the burst, and so does an event of a touchpad
        if (phase != Qt::NoScrollPhase || m_wheelClock.hasExpired(WheelRestMs))
            return false;
        m_wheelRest = WheelRest::Notches;
        m_wheelClock.restart();
        return true;
    case WheelRest::Gesture:
        // A new begin or an event with no phase is a gesture of its own
        if (phase == Qt::ScrollUpdate)
            m_wheelRest = WheelRest::Gesture;
        else if (phase == Qt::ScrollEnd || phase == Qt::ScrollMomentum)
            m_wheelRest = WheelRest::Momentum;
        return m_wheelRest != WheelRest::None;
    case WheelRest::Momentum:
        if (phase == Qt::ScrollMomentum) {
            m_wheelRest = WheelRest::Momentum;
            return true;
        }
        return phase == Qt::ScrollEnd;
    }
    return false;
}

bool BackdropScreensaver::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();
    // A focus change can lose the release of a swallowed key: the next press starts over
    if (type == QEvent::WindowDeactivate) {
        m_swallowedKeys.clear();
        m_swallowedButtons = {};
        m_swallowedTouch = false;
        forgetGestures();
        return false;
    }
    if (!isInput(type) || !(watched->isWindowType() || qobject_cast<QQuickItem *>(watched)))
        return false;
    switch (type) {
    case QEvent::KeyPress:
    case QEvent::ShortcutOverride: {
        const auto *key = static_cast<QKeyEvent *>(event);
        // A new press: what was left of an earlier one is stale. The override comes first, then the press of the same key
        if (type == QEvent::ShortcutOverride && !m_showing && !key->isAutoRepeat())
            m_swallowedKeys.remove(key->key());
        noteActivity();
        if (m_showing) {
            dismiss();
            forgetGestures();
            m_swallowedKeys.insert(key->key());
            return consume(event);
        }
        return m_swallowedKeys.contains(key->key()) ? consume(event) : false;
    }
    case QEvent::KeyRelease: {
        const auto *key = static_cast<QKeyEvent *>(event);
        noteActivity();
        if (m_showing)
            return consume(event);
        if (!m_swallowedKeys.contains(key->key()))
            return false;
        // The window system sends each repeat of a held key as a release and a press, both marked as repeats: only the real release ends the swallow
        if (!key->isAutoRepeat())
            m_swallowedKeys.remove(key->key());
        return consume(event);
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        const Qt::MouseButton button = mouse->button();
        const QPointF at = mouse->globalPosition();
        noteActivity();
        if (m_showing) {
            dismiss();
            forgetGestures();
            m_swallowedButtons |= button;
            m_dismissingButton = button;
            m_dismissingPoint = at;
            m_dismissingClock.start();
            return consume(event);
        }
        if (button == m_dismissingButton
            && isSecondOf(m_dismissingClock, m_dismissingPoint, at,
                          QGuiApplication::styleHints()->mouseDoubleClickDistance())) {
            // The second click of a double click: its press, its double click event and its release act on nothing, and the next click is a new one
            m_swallowedButtons |= button;
            if (type == QEvent::MouseButtonDblClick)
                m_dismissingButton = Qt::NoButton;
            return consume(event);
        }
        m_dismissingButton = Qt::NoButton;
        m_swallowedButtons &= ~Qt::MouseButtons(button);
        return false;
    }
    case QEvent::MouseButtonRelease: {
        const Qt::MouseButton button = static_cast<QMouseEvent *>(event)->button();
        noteActivity();
        if (m_showing || m_swallowedButtons.testFlag(button)) {
            m_swallowedButtons &= ~Qt::MouseButtons(button);
            return consume(event);
        }
        return false;
    }
    case QEvent::MouseMove: {
        // A move the window system reports and that changed the position; the position Qt Quick re-sends for its hover handling is neither
        const auto *mouse = static_cast<QMouseEvent *>(event);
        const bool moved = mouse->spontaneous() && mouse->globalPosition() != m_lastPointer;
        m_lastPointer = mouse->globalPosition();
        if (!moved)
            return false;
        noteActivity();
        if (!m_showing)
            return false;
        dismiss();
        forgetGestures();
        return consume(event);
    }
    case QEvent::Wheel: {
        const Qt::ScrollPhase phase = static_cast<QWheelEvent *>(event)->phase();
        noteActivity();
        if (m_showing) {
            dismiss();
            forgetGestures();
            startWheelRest(phase);
            return consume(event);
        }
        return inWheelRest(phase) ? consume(event) : false;
    }
    case QEvent::TouchBegin: {
        const QList<QEventPoint> &points = static_cast<QTouchEvent *>(event)->points();
        const QPointF at = points.isEmpty() ? QPointF() : points.constFirst().globalPosition();
        noteActivity();
        if (m_showing) {
            dismiss();
            forgetGestures();
            m_swallowedTouch = true;
            m_dismissingTouchPoint = at;
            m_dismissingTouchClock.start();
            return consume(event);
        }
        // The second tap of a double tap goes with its sequence; the next tap is a new one
        m_swallowedTouch = isSecondOf(m_dismissingTouchClock, m_dismissingTouchPoint, at,
                                      QGuiApplication::styleHints()->touchDoubleTapDistance());
        m_dismissingTouchClock.invalidate();
        return m_swallowedTouch ? consume(event) : false;
    }
    default:
        // The rest of a touch: update, end and cancel
        noteActivity();
        if (!m_showing && !m_swallowedTouch)
            return false;
        if (type != QEvent::TouchUpdate)
            m_swallowedTouch = false;
        return consume(event);
    }
}
} // namespace Kinefin
