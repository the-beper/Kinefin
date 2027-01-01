// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// UI tests of the mini player and picture in picture
#include "UiHarness.h"

class TestUiMiniPlayer : public UiTestCase {
    Q_OBJECT

  private Q_SLOTS:
    void playerShowMiniPlayerEntryDocksTheVideo_data()
    {
        QTest::addColumn<QString>("menuName");
        QTest::addColumn<QString>("entryName");
        QTest::newRow("context menu")
            << QStringLiteral("playerContextMenu") << QStringLiteral("playerContextMiniItem");
        QTest::newRow("more actions")
            << QStringLiteral("playerMoreMenu") << QStringLiteral("playerMoreMiniItem");
    }

    // The right click menu offers Show Mini Player as More Actions does: the same label and the same way out, the playback going on
    void playerShowMiniPlayerEntryDocksTheVideo()
    {
        QFETCH(QString, menuName);
        QFETCH(QString, entryName);
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPlayer(ui, stub));
        QObject *menu = ui.popup(menuName);
        QVERIFY(menu);
        QVERIFY(QMetaObject::invokeMethod(menu, "open"));
        QTRY_VERIFY(menu->property("opened").toBool());
        auto *entry = menu->findChild<QQuickItem *>(entryName);
        QVERIFY(entry);
        QCOMPARE(entry->property("text").toString(), QStringLiteral("Show Mini Player"));
        QVERIFY(entry->isVisible() && entry->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(entry, "click"));
        QTRY_VERIFY(shownMiniPlayer(ui));
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("mini"));
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("homePage"));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    // The full screen command from the mini player or picture in picture opens the player in full screen, also when Full Screen When Playing already entered it as the player opened
    void fullScreenCommandFromTheMiniPlayerEndsInFullScreenWithTheSettingOn_data()
    {
        QTest::addColumn<bool>("setting");
        QTest::newRow("setting off") << false;
        QTest::newRow("setting on") << true;
    }

    void fullScreenCommandFromTheMiniPlayerEndsInFullScreenWithTheSettingOn()
    {
        QFETCH(bool, setting);
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(ui.settings.setValue(QStringLiteral("main"), QStringLiteral("fullscreenOnPlayback"),
                                     setting));
        QVERIFY(openPlayer(ui, stub));
        // Escape leaves the full screen of the player first, then the player
        if (setting) {
            QTRY_COMPARE(ui.window->visibility(), QWindow::FullScreen);
            QTest::keyClick(ui.window, Qt::Key_Escape);
            QTRY_COMPARE(ui.window->visibility(), QWindow::Windowed);
        }
        QTest::keyClick(ui.window, Qt::Key_Escape);
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("mini"));
        QTRY_COMPARE(ui.window->visibility(), QWindow::Windowed);
        QVERIFY(QMetaObject::invokeMethod(ui.window, "playerAction",
                                          Q_ARG(QVariant, QStringLiteral("togglefullscreen"))));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QTRY_COMPARE(ui.window->visibility(), QWindow::FullScreen);
        QTest::qWait(200);
        QCOMPARE(ui.window->visibility(), QWindow::FullScreen);
    }

    void playerLeavesToTheMiniPlayerByEveryRoute_data()
    {
        QTest::addColumn<QString>("route");
        for (const char *route :
             {"osd back", "escape", "alt-left", "more actions entry", "tab", "find", "remote home"})
            QTest::newRow(route) << QString::fromLatin1(route);
    }

    void playerLeavesToTheMiniPlayerByEveryRoute()
    {
        QFETCH(QString, route);
        PlayerStub stub;
        RemoteStub remote;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(attach(ui, "remoteInput", &remote));
        QQuickItem *page = openPlayer(ui, stub);
        QVERIFY(page);
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QQuickItem *mini = ui.item(QStringLiteral("miniPlayer"));
        QVERIFY(video && mini);
        QVERIFY(page->isAncestorOf(video));
        QVERIFY(!mini->isVisible());
        // The video item never leaves its window on the way: not while the page goes, not afterwards
        QSignalSpy windowChanged(video, &QQuickItem::windowChanged);
        QVERIFY(windowChanged.isValid());
        QPointer<QQuickItem> leavingPage(page);
        if (route == QLatin1String("osd back"))
            ui.clickCenter(ui.item(QStringLiteral("playerBackButton")));
        else if (route == QLatin1String("escape"))
            QTest::keyClick(ui.window, Qt::Key_Escape);
        else if (route == QLatin1String("alt-left"))
            QTest::keyClick(ui.window, Qt::Key_Left, Qt::AltModifier);
        else if (route == QLatin1String("more actions entry"))
            QVERIFY(chooseShowMiniPlayer(ui));
        else if (route == QLatin1String("tab")) {
            // The rail and the bar are hidden in the full player: a tab opened by the shell (a link, a remote) clears the stack under it, once the Movies tab exists
            const auto hasMovies = [&ui] {
                QVariant has;
                QMetaObject::invokeMethod(ui.window, "hasTypeTab", Q_RETURN_ARG(QVariant, has),
                                          Q_ARG(QVariant, QStringLiteral("movies")));
                return has.toBool();
            };
            QTRY_VERIFY(hasMovies());
            QVERIFY(QMetaObject::invokeMethod(ui.window, "openTab",
                                              Q_ARG(QVariant, QStringLiteral("movies")),
                                              Q_ARG(QVariant, QVariant())));
        } else if (route == QLatin1String("find"))
            QTest::keySequence(ui.window, QKeySequence::Find);
        else
            Q_EMIT remote.actionRequested(QStringLiteral("home"));
        // The mini player shows, holding the very item the page held, and nothing was stopped
        QTRY_VERIFY(mini->isVisible());
        QTRY_VERIFY(mini->isAncestorOf(video));
        QCOMPARE(ui.item(QStringLiteral("videoRenderer")), video);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("mini"));
        QTRY_VERIFY(ui.currentDetails()->objectName() != QLatin1String("playerPage"));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        QVERIFY(stub.active);
        if (route == QLatin1String("tab"))
            QTRY_COMPARE(ui.rootTab(), QStringLiteral("movies"));
        else if (route == QLatin1String("find")) {
            // The search opens as a popup over the page the player left for
            QTRY_VERIFY(ui.searchPopupOpen());
            QVERIFY(ui.closeSearchPopup());
        }
        // The page is deleted by now or soon: the item stays in the mini player, in the window
        QTRY_VERIFY(leavingPage.isNull());
        QCOMPARE(ui.item(QStringLiteral("videoRenderer")), video);
        QVERIFY(mini->isAncestorOf(video));
        QCOMPARE(video->window(), ui.window);
        QCOMPARE(windowChanged.count(), 0);
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    void miniPlayerExpandsBackToTheFullPlayer_data()
    {
        QTest::addColumn<QString>("way");
        for (const char *way : {"click", "expand button", "shortcut", "new play"})
            QTest::newRow(way) << QString::fromLatin1(way);
    }

    void miniPlayerExpandsBackToTheFullPlayer()
    {
        QFETCH(QString, way);
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QVERIFY(video && mini->isAncestorOf(video));
        stub.calls.clear();
        if (way == QLatin1String("click")) {
            hoverMiniPlayer(ui, mini);
            QTest::mouseClick(
                ui.window, Qt::LeftButton, Qt::NoModifier,
                mini->mapToScene(QPointF(mini->width() / 2, mini->height() / 2)).toPoint());
        } else if (way == QLatin1String("expand button")) {
            hoverMiniPlayer(ui, mini);
            QQuickItem *expand = ui.item(QStringLiteral("miniPlayerExpandButton"));
            QVERIFY(expand);
            ui.clickCenter(expand);
        } else if (way == QLatin1String("shortcut")) {
            QTest::keyClick(ui.window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        } else {
            QVERIFY(QMetaObject::invokeMethod(ui.engine.rootObjects().constFirst(), "playItem",
                                              Q_ARG(QVariant, kMovieId), Q_ARG(QVariant, 0)));
        }
        // The same item is inside the new page, and the mini player is gone
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        QTRY_VERIFY(!mini->isVisible());
        QTRY_VERIFY(ui.currentDetails()->isAncestorOf(video));
        QCOMPARE(ui.item(QStringLiteral("videoRenderer")), video);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        QCOMPARE(stub.calls.contains(QStringLiteral("playItem %1").arg(kMovieId)),
                 way == QLatin1String("new play"));
    }

    void miniPlayerCloseStopsAndDestroysTheVideo()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QVERIFY(ui.item(QStringLiteral("videoRenderer")));
        hoverMiniPlayer(ui, mini);
        QQuickItem *close = ui.item(QStringLiteral("miniPlayerCloseButton"));
        QVERIFY(close);
        QCOMPARE(close->property("text").toString(), QStringLiteral("Close Mini Player"));
        ui.clickCenter(close);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("stop")));
        QTRY_VERIFY(!mini->isVisible());
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        // A new play builds a new item inside the full player
        QQuickItem *page = openPlayer(ui, stub);
        QVERIFY(page);
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QVERIFY(video && page->isAncestorOf(video));
    }

    void miniPlayerButtonsShowNoTooltip()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        hoverMiniPlayer(ui, mini);
        // The pointer rests on each button past the tooltip delay: no popup names it (the button's text stays its accessible name)
        for (const QString &name :
             {QStringLiteral("miniPlayerCloseButton"), QStringLiteral("miniPlayerExpandButton"),
              QStringLiteral("miniPlayerPauseButton")}) {
            QQuickItem *button = ui.item(name);
            QVERIFY2(button, qPrintable(name));
            QTRY_VERIFY(button->isVisible() && mini->property("controlsShown").toBool());
            const QPoint centre =
                button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
            QTest::mouseMove(ui.window, centre + QPoint(1, 1));
            QTest::mouseMove(ui.window, centre);
            QTRY_VERIFY(button->property("hovered").toBool());
            QTest::qWait(1200);
            const QString text = button->property("text").toString();
            QVERIFY(!text.isEmpty());
            for (QQuickItem *label : ui.itemsWithText(text)) {
                QVERIFY2(!(label->inherits("QQuickText") && label->isVisible()), qPrintable(name));
            }
        }
    }

    void miniPlayerGoesWhenPlaybackEnds()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        stub.active = false;
        Q_EMIT stub.changed();
        Q_EMIT stub.finished();
        QTRY_VERIFY(!mini->isVisible());
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        // The end in the full player leaves its page the same way
        QVERIFY(openPlayer(ui, stub));
        stub.active = false;
        Q_EMIT stub.changed();
        Q_EMIT stub.finished();
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("homePage"));
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QVERIFY(!shownMiniPlayer(ui));
    }

    void miniPlayerStaysForTheNextEpisode()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QQuickItem *title = ui.item(QStringLiteral("miniPlayerTitle"));
        QVERIFY(video && title);
        QVERIFY(showsPlainText(title));
        QCOMPARE(title->property("text").toString(), stub.title);
        // The player moves on to the next item: it is still active when the end of the last one is announced
        stub.title = QStringLiteral("The Silent Sea");
        Q_EMIT stub.changed();
        Q_EMIT stub.finished();
        QTRY_COMPARE(title->property("text").toString(), QStringLiteral("The Silent Sea"));
        QTest::qWait(100);
        QVERIFY(mini->isVisible());
        QCOMPARE(ui.item(QStringLiteral("videoRenderer")), video);
        QVERIFY(mini->isAncestorOf(video));
    }

    void miniPlayerGoesOnSignOut()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        ui.controller.signOut();
        QTRY_VERIFY(ui.item(QStringLiteral("serversPage")) != nullptr);
        QTRY_VERIFY(!mini->isVisible());
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
    }

    void miniPlayerKeepsThePageFocus()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("homePage"));
        // The page takes the keyboard a turn after it comes to the front
        QQuickItem *home = ui.currentDetails();
        QTRY_VERIFY(ui.window->activeFocusItem()
                    && (ui.window->activeFocusItem() == home
                        || home->isAncestorOf(ui.window->activeFocusItem())));
        QQuickItem *before = focusAtRest(ui);
        QVERIFY(before);
        // Hovering shows the controls, and a click on one acts without taking the keyboard
        QQuickItem *scrim = ui.item(QStringLiteral("miniPlayerScrim"));
        QVERIFY(scrim);
        hoverMiniPlayer(ui, mini);
        QTRY_COMPARE(scrim->opacity(), 1.0);
        QQuickItem *pause = ui.item(QStringLiteral("miniPlayerPauseButton"));
        QVERIFY(pause);
        stub.calls.clear();
        ui.clickCenter(pause);
        QTRY_COMPARE(stub.calls.count(QStringLiteral("togglePause")), 1);
        QCOMPARE(focusAtRest(ui), before);
        // The click acted on the control: it did not expand the player
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("mini"));
        QCOMPARE(ui.currentDetails(), home);
    }

    void miniPlayerTouchShowsTheControlsBeforeActing()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *scrim = ui.item(QStringLiteral("miniPlayerScrim"));
        QQuickItem *pause = ui.item(QStringLiteral("miniPlayerPauseButton"));
        QObject *timer = mini->findChild<QObject *>(QStringLiteral("miniPlayerRevealTimer"));
        QVERIFY(scrim && pause && timer);
        // The pointer rests away from the dock, so only the touch can show the controls
        const QPoint away(ui.window->width() / 4, ui.window->height() / 2);
        QTest::mouseMove(ui.window, away + QPoint(1, 1));
        QTest::mouseMove(ui.window, away);
        QTRY_COMPARE(scrim->opacity(), 0.0);
        QPointingDevice *touch = QTest::createTouchDevice();
        const auto tap = [&](const QQuickItem *item) {
            const QPoint at =
                item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
            QTest::touchEvent(ui.window, touch).press(0, at);
            QTest::touchEvent(ui.window, touch).release(0, at);
        };
        const auto mode = [&ui] { return ui.window->property("playbackMode").toString(); };
        stub.calls.clear();
        // A tap on the video shows the controls and does nothing else
        timer->setProperty("interval", 60000);
        tap(mini);
        QTRY_COMPARE(scrim->opacity(), 1.0);
        QCOMPARE(mode(), QStringLiteral("mini"));
        QVERIFY(stub.calls.isEmpty());
        // They hide again after a few seconds
        timer->setProperty("interval", 50);
        QTRY_COMPARE(scrim->opacity(), 0.0);
        timer->setProperty("interval", 60000);
        // A tap on a control that is hidden shows the controls and does not press it
        tap(pause);
        QTRY_COMPARE(scrim->opacity(), 1.0);
        QVERIFY(stub.calls.isEmpty());
        // Shown, the same tap presses it, and the player stays a mini player
        tap(pause);
        QTRY_COMPARE(stub.calls.count(QStringLiteral("togglePause")), 1);
        QCOMPARE(mode(), QStringLiteral("mini"));
        // A finger held on it presses it as well: it has no tooltip to show instead
        const QPoint onPause =
            pause->mapToScene(QPointF(pause->width() / 2, pause->height() / 2)).toPoint();
        QTest::touchEvent(ui.window, touch).press(0, onPause);
        QTest::qWait(QGuiApplication::styleHints()->mousePressAndHoldInterval() + 300);
        QTest::touchEvent(ui.window, touch).release(0, onPause);
        QTRY_COMPARE(stub.calls.count(QStringLiteral("togglePause")), 2);
        // A second tap on the video expands the player
        tap(mini);
        QTRY_COMPARE(mode(), QStringLiteral("full"));
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    void miniPlayerGivesWayToAPlaybackThatFails()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *page = openPlayer(ui, stub);
        QVERIFY(page);
        // The item is still opening when the player is left
        stub.loading = true;
        Q_EMIT stub.changed();
        QVERIFY(chooseShowMiniPlayer(ui));
        QTRY_VERIFY(shownMiniPlayer(ui));
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("mini"));
        // It fails: the full player comes back with the error and the way to close it
        stub.loading = false;
        stub.active = false;
        stub.errorText = QStringLiteral("The video could not be opened. Try again.");
        Q_EMIT stub.changed();
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        QTRY_VERIFY(!shownMiniPlayer(ui));
        QTRY_VERIFY(ui.showsText(stub.errorText));
        QTRY_VERIFY(ui.showsText(QStringLiteral("Close Player")));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    void miniPlayerDocksAboveTheSettingsSaveBar()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        RemotePreferences remote(ui);
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(openPreferences(ui) != nullptr);
        QQuickItem *bar = nullptr;
        QTRY_VERIFY((bar = ui.item(QStringLiteral("settingsSaveBar"))) != nullptr
                    && bar->isVisible());
        QQuickItem *page = openPlayer(ui, stub);
        QVERIFY(page);
        QVERIFY(chooseShowMiniPlayer(ui));
        const QQuickItem *mini = nullptr;
        QTRY_VERIFY((mini = shownMiniPlayer(ui)) != nullptr);
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("settingsPage"));
        // The dock lies above the bar, not over its Discard and Save buttons
        QTRY_VERIFY(sceneRect(mini).bottom() <= sceneRect(bar).top() + 1);
    }

    void miniPlayerDocksInTheTrailingCorner_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<bool>("rightToLeft");
        QTest::newRow("wide") << 1000 << false;
        QTest::newRow("compact") << 400 << false;
        QTest::newRow("right to left") << 1000 << true;
    }

    void miniPlayerDocksInTheTrailingCorner()
    {
        QFETCH(int, width);
        QFETCH(bool, rightToLeft);
        const Qt::LayoutDirection direction = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
        const auto restoreDirection =
            qScopeGuard([direction] { QGuiApplication::setLayoutDirection(direction); });
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(width));
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        const qreal unit = gridUnitOf(ui);
        const qreal margin = mini->property("margin").toReal();
        QVERIFY(margin > 0);
        // 35 % of the window width, between 12 and 20 grid units, 16:9
        const qreal wanted = std::round(std::min(std::max(width * 0.35, unit * 12), unit * 20));
        // The corner of the safe area in the TV layout, of the window on the desktop
        const QObject *metrics = pageMetricsOf(&ui.engine);
        QVERIFY(metrics);
        const auto docked = [&] {
            const qreal insetX = metrics->property("safeInsetX").toReal();
            const qreal insetY = metrics->property("safeInsetY").toReal();
            if (ui.tv() && (insetX <= 0 || insetY <= 0))
                return false;
            const QRectF rect = sceneRect(mini);
            const bool corner = rightToLeft ? qAbs(rect.left() - (insetX + margin)) <= 1
                                            : qAbs(rect.right() - (width - insetX - margin)) <= 1;
            return corner && qAbs(rect.width() - wanted) <= 1
                   && qAbs(rect.height() - wanted * 9 / 16) <= 1
                   && qAbs(rect.bottom() - (ui.window->height() - insetY - margin)) <= 1;
        };
        QTRY_VERIFY2(docked(), qPrintable(QStringLiteral("%1 %2 %3 %4")
                                              .arg(sceneRect(mini).x())
                                              .arg(sceneRect(mini).y())
                                              .arg(sceneRect(mini).width())
                                              .arg(sceneRect(mini).height())));
        // It floats above the page stack and below the startup cover, outside the row the tab motion moves, and clear of the header and the rail
        const auto *stack =
            qobject_cast<QQuickItem *>(ui.window->property("pageStack").value<QObject *>());
        QVERIFY(stack);
        QVERIFY(!stack->isAncestorOf(mini));
        QVERIFY(mini->z() > stack->z());
        QVERIFY(mini->z() < ui.item(QStringLiteral("startupCover"))->z());
        QVERIFY(sceneRect(mini).top() >= ui.headerHeight());
        // The rail stands on the start edge: the mini player keeps clear of it
        QVERIFY(rightToLeft ? sceneRect(mini).right() <= ui.window->width() - ui.sidebarWidth()
                            : sceneRect(mini).left() >= ui.sidebarWidth());
    }

    void miniPlayerBoxesStandInTheCornersAndAlongTheBottom_data()
    {
        QTest::addColumn<bool>("rightToLeft");
        QTest::newRow("left to right") << false;
        QTest::newRow("right to left") << true;
    }

    // The controls are boxes over the picture: Expand in the leading top corner, Close in the trailing one, each a rounded square, and one low panel along the bottom with Pause, the thin bar of how much is played and the title in one row
    void miniPlayerBoxesStandInTheCornersAndAlongTheBottom()
    {
        QFETCH(bool, rightToLeft);
        const Qt::LayoutDirection direction = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
        const auto restoreDirection =
            qScopeGuard([direction] { QGuiApplication::setLayoutDirection(direction); });
        PlayerStub stub;
        stub.positionTicks = stub.durationTicks / 4;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1000));
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *expand = Ui::itemIn(mini, QStringLiteral("miniPlayerExpandButton"));
        QQuickItem *close = Ui::itemIn(mini, QStringLiteral("miniPlayerCloseButton"));
        QQuickItem *panel = Ui::itemIn(mini, QStringLiteral("miniPlayerBottomPanel"));
        QQuickItem *pause = Ui::itemIn(mini, QStringLiteral("miniPlayerPauseButton"));
        QQuickItem *title = Ui::itemIn(mini, QStringLiteral("miniPlayerTitle"));
        QQuickItem *titleBox = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QQuickItem *progress = Ui::itemIn(mini, QStringLiteral("miniPlayerProgress"));
        QVERIFY(expand && close && panel && pause && title && titleBox && progress);
        // The boxes show with the pointer on the player
        hoverMiniPlayer(ui, mini);
        QTRY_VERIFY(mini->property("controlsShown").toBool());
        QTRY_COMPARE(Ui::itemIn(mini, QStringLiteral("miniPlayerScrim"))->opacity(), 1.0);
        const QRectF dock = sceneRect(mini);
        const qreal unit = gridUnitOf(ui);
        // The sizes are the picture-in-picture window's: a corner box is a panel of the window's button and padding, and the margin from the edges is the margin of its boxes
        const qreal buttonSide = std::round(unit * 1.75);
        const qreal side = mini->property("panelSize").toReal();
        QCOMPARE(mini->property("buttonSize").toReal(), buttonSide);
        QCOMPARE(side, buttonSide + 2 * mini->property("panelPadding").toReal());
        const QRectF expandRect = sceneRect(expand);
        const QRectF closeRect = sceneRect(close);
        const QRectF panelRect = sceneRect(panel);
        // Two squares of the same side, each the same small distance from its corner, the leading one for Expand
        for (const QRectF &rect : {expandRect, closeRect})
            QVERIFY(qAbs(rect.width() - side) <= 0.5 && qAbs(rect.height() - side) <= 0.5);
        const qreal margin = mini->property("margin").toReal();
        const qreal leadingInset =
            rightToLeft ? dock.right() - expandRect.right() : expandRect.left() - dock.left();
        const qreal trailingInset =
            rightToLeft ? closeRect.left() - dock.left() : dock.right() - closeRect.right();
        const QString insets = QStringLiteral("margin %1, leading %2, trailing %3, close top %4")
                                   .arg(margin)
                                   .arg(leadingInset)
                                   .arg(trailingInset)
                                   .arg(closeRect.top() - dock.top());
        QVERIFY2(margin > 0 && margin < unit && qAbs(expandRect.top() - dock.top() - margin) <= 0.5
                     && qAbs(leadingInset - margin) <= 0.5 && qAbs(trailingInset - margin) <= 0.5
                     && qAbs(closeRect.top() - dock.top() - margin) <= 0.5,
                 qPrintable(insets));
        // The panel keeps the same margin from the left, the right and the bottom edge, and the corner boxes from the top one
        const QString panelInsets = QStringLiteral("margin %1, left %2, right %3, bottom %4")
                                        .arg(margin)
                                        .arg(panelRect.left() - dock.left())
                                        .arg(dock.right() - panelRect.right())
                                        .arg(dock.bottom() - panelRect.bottom());
        QVERIFY2(qAbs(panelRect.left() - dock.left() - margin) <= 0.5
                     && qAbs(dock.right() - panelRect.right() - margin) <= 0.5
                     && qAbs(dock.bottom() - panelRect.bottom() - margin) <= 0.5,
                 qPrintable(panelInsets));
        // The corner buttons are drawn as the boxes, and so is the panel
        for (QQuickItem *button : {expand, close}) {
            const QByteArray name = button->objectName().toUtf8();
            QQuickItem *box = backgroundOf(button);
            QVERIFY2(box && button->isAncestorOf(box), name.constData());
            QVERIFY2(osdBoxProblem(box).isEmpty(),
                     qPrintable(button->objectName() + QStringLiteral(": ") + osdBoxProblem(box)));
            QVERIFY2(qAbs(sceneRect(box).width() - sceneRect(button).width()) <= 0.5
                         && qAbs(sceneRect(box).height() - sceneRect(button).height()) <= 0.5,
                     name.constData());
        }
        QVERIFY2(osdBoxProblem(panel).isEmpty(), qPrintable(osdBoxProblem(panel)));
        // The panel is low, along the bottom with the same margin as the corners, and below the corner boxes
        QVERIFY(panelRect.height() < 3 * unit);
        QVERIFY(qAbs(dock.bottom() - panelRect.bottom() - margin) <= 0.5);
        QVERIFY(qAbs(panelRect.left() - dock.left() - margin) <= 0.5
                && qAbs(dock.right() - panelRect.right() - margin) <= 0.5);
        QVERIFY(expandRect.bottom() <= panelRect.top() && closeRect.bottom() <= panelRect.top());
        // Pause, the title and the bar are on the panel
        const QRectF pauseRect = sceneRect(pause);
        // The title's own area, which holds the label while it is cut and while it slides
        const QRectF titleRect = sceneRect(titleBox);
        const QRectF progressRect = sceneRect(progress);
        const QRectF inner = panelRect.adjusted(-0.5, -0.5, 0.5, 0.5);
        for (const QQuickItem *part : {pause, titleBox, progress})
            QVERIFY2(inner.contains(sceneRect(part)), qPrintable(part->objectName()));
        // Pause is a square at the leading end of the row, the title after it in the rest of the row, on the same line
        const qreal playSize = mini->property("buttonSize").toReal();
        const qreal padding = mini->property("panelPadding").toReal();
        QVERIFY(qAbs(pauseRect.width() - playSize) <= 0.5
                && qAbs(pauseRect.height() - playSize) <= 0.5);
        const qreal nearGap = rightToLeft ? panelRect.right() - pauseRect.right()
                                          : pauseRect.left() - panelRect.left();
        const qreal betweenGap = rightToLeft ? pauseRect.left() - titleRect.right()
                                             : titleRect.left() - pauseRect.right();
        const qreal farGap = rightToLeft ? titleRect.left() - panelRect.left()
                                         : panelRect.right() - titleRect.right();
        // The padding inside the panel is the picture-in-picture window's: at the play button's side and above it; the title's end keeps a little more room
        const qreal titleEndGap = mini->property("titleEndGap").toReal();
        // The title is as far from the bar's end as from its top
        QVERIFY2(qAbs(farGap - (titleRect.top() - panelRect.top())) <= 1,
                 qPrintable(QStringLiteral("title %1 from the end, %2 from the top")
                                .arg(farGap)
                                .arg(titleRect.top() - panelRect.top())));
        QVERIFY2(qAbs(nearGap - padding) <= 0.5 && qAbs(farGap - padding - titleEndGap) <= 0.5
                     && qAbs(pauseRect.top() - panelRect.top() - padding) <= 0.5,
                 qPrintable(QStringLiteral("padding %1, pause at %2, title %3 short of the end")
                                .arg(padding)
                                .arg(nearGap)
                                .arg(farGap)));
        QVERIFY2(nearGap >= 0 && nearGap < unit && betweenGap >= 0 && farGap >= 0 && farGap < unit,
                 qPrintable(QStringLiteral("pause at %1, title %2 after it, %3 short of the end")
                                .arg(nearGap)
                                .arg(betweenGap)
                                .arg(farGap)));
        QVERIFY(qAbs(titleRect.center().y() - pauseRect.center().y()) <= 1.5);
        // The title is the player's, plain text, bold and elided at its end
        QCOMPARE(title->property("text").toString(), stub.title);
        QVERIFY(showsPlainText(title));
        QVERIFY(title->property("font").value<QFont>().bold());
        // Pause stays at the leading end and the title is aligned to the trailing end, cut at its end when it does not fit so its start stays readable
        QCOMPARE(title->property("horizontalAlignment").toInt(), int(Qt::AlignRight));
        // Cut at its end at rest; a title wider than its area slides a second after the pointer comes, whole then
        QVERIFY(title->property("elide").toInt() == int(Qt::ElideRight)
                || titleBox->property("offset").toReal() > 0);
        if (!rightToLeft)
            QTRY_COMPARE(title->property("effectiveHorizontalAlignment").toInt(),
                         int(Qt::AlignRight));
        // The bar is thin, on the row's line between pause and the title, in the room the title leaves; the title takes at most two fifths of the row
        QVERIFY(progressRect.height() < unit / 2);
        QVERIFY(qAbs(progressRect.center().y() - pauseRect.center().y()) <= 1.5);
        if (rightToLeft)
            QVERIFY(progressRect.right() <= pauseRect.left() + 0.5
                    && progressRect.left() >= titleRect.right() - 0.5);
        else
            QVERIFY(progressRect.left() >= pauseRect.right() - 0.5
                    && progressRect.right() <= titleRect.left() + 0.5);
        QVERIFY(progressRect.width() > unit);
        QVERIFY(titleRect.width() <= panelRect.width() * 0.4 + 1);
        QTRY_VERIFY(qAbs(progress->property("value").toReal() - 0.25) < 1e-6);
        // A title too long for the row is cut inside its own area: the panel neither grows nor lets it out. The pointer is on the player, so after a second the label slides inside the area, which clips it: the area is what stays in the panel, not the label
        QVERIFY(titleBox->clip());
        const qreal height = panelRect.height();
        stub.title = QStringLiteral("The Long Way Down to Abyss Station and Home, Part Two of the "
                                    "Second Season of the Anthology");
        Q_EMIT stub.changed();
        QTRY_VERIFY(titleBox->property("overflow").toReal() > 1);
        QCOMPARE(sceneRect(panel).height(), height);
        QVERIFY(sceneRect(panel).adjusted(-0.5, -0.5, 0.5, 0.5).contains(sceneRect(titleBox)));
        QVERIFY(sceneRect(titleBox).width() <= sceneRect(panel).width() * 0.4 + 1);
        // No gradient under the player: none among the objects of an item that is no control (a control draws itself with the style)
        const auto insideControl = [mini](const QQuickItem *item) {
            for (; item && item != mini; item = item->parentItem()) {
                if (item->inherits("QQuickControl"))
                    return true;
            }
            return false;
        };
        for (const QQuickItem *item : allItems(mini)) {
            if (insideControl(item))
                continue;
            for (const QObject *object : item->findChildren<QObject *>(Qt::FindDirectChildrenOnly))
                QVERIFY2(!object->inherits("QQuickGradient"), qPrintable(item->objectName()));
        }
    }

    void miniPlayerTitleSlidesOnceToItsEndAndBack_data()
    {
        QTest::addColumn<bool>("rightToLeft");
        QTest::addColumn<bool>("rightToLeftText");
        QTest::newRow("left to right") << false << false;
        QTest::newRow("Latin title, right to left layout") << true << false;
        QTest::newRow("Hebrew title, right to left layout") << true << true;
        QTest::newRow("Hebrew title, left to right layout") << false << true;
    }

    // A title wider than its area waits a second under the pointer, slides once to its end and stays there, and slides back to be cut at its end again when the pointer goes
    void miniPlayerTitleSlidesOnceToItsEndAndBack()
    {
        QFETCH(bool, rightToLeft);
        const Qt::LayoutDirection direction = QGuiApplication::layoutDirection();
        QGuiApplication::setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
        const auto restoreDirection =
            qScopeGuard([direction] { QGuiApplication::setLayoutDirection(direction); });
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *title = Ui::itemIn(mini, QStringLiteral("miniPlayerTitle"));
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QVERIFY(title && box);
        // The test home has no desktop setting that turns the animations off
        QVERIFY(box->property("animated").toBool());
        leaveMiniPlayer(ui);
        QTRY_VERIFY(!mini->property("controlsShown").toBool());
        // The title slides by its own direction, whatever the layout's
        QFETCH(bool, rightToLeftText);
        QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, 60, rightToLeftText));
        QCOMPARE(box->property("rightToLeftText").toBool(), rightToLeftText);
        const QString whole = stub.title;
        const qreal overflow = box->property("overflow").toReal();
        QVERIFY2(overflow > 10 && overflow < 200, qPrintable(QString::number(overflow)));
        // At rest the label is as big as its area and cut at its end, and its text is the whole title
        const auto restProblem = [&]() -> QString {
            const QRectF area = sceneRect(box);
            const QRectF label = sceneRect(title);
            if (title->property("text").toString() != whole)
                return QStringLiteral("the text is not the whole title");
            if (box->property("offset").toReal() != 0 || box->property("scrolling").toBool())
                return QStringLiteral("the title moves");
            if (title->property("elide").toInt() != int(Qt::ElideRight)
                || !title->property("truncated").toBool())
                return QStringLiteral("the title is not cut at its end");
            if (qAbs(label.left() - area.left()) > 0.5 || qAbs(label.right() - area.right()) > 0.5)
                return QStringLiteral("the label is not the size of its area");
            return {};
        };
        QVERIFY2(restProblem().isEmpty(), qPrintable(restProblem()));
        // Under the pointer the start stays for a second first, cut as it was; the timer starts before the pointer comes, so that it never reads less than the wait
        QElapsedTimer pause;
        pause.start();
        hoverMiniPlayer(ui, mini);
        QTRY_VERIFY(box->property("scrolling").toBool());
        bool cutWhileWaiting = true;
        QVERIFY(qWaitForScaled([&] {
            if (box->property("offset").toReal() == 0
                && title->property("elide").toInt() != int(Qt::ElideRight))
                cutWhileWaiting = false;
            return box->property("offset").toReal() >= 3;
        }));
        QVERIFY2(pause.elapsed() >= 900, qPrintable(QString::number(pause.elapsed())));
        QVERIFY(cutWhileWaiting);
        // Moving, the label is as wide as the whole title and elides nothing: the start leaves at the leading side and the end comes in from the trailing one
        const auto movingProblem = [&]() -> QString {
            const QRectF area = sceneRect(box);
            const QRectF label = sceneRect(title);
            const QString where = QStringLiteral("label %1 to %2, area %3 to %4")
                                      .arg(label.left())
                                      .arg(label.right())
                                      .arg(area.left())
                                      .arg(area.right());
            if (title->property("elide").toInt() != int(Qt::ElideNone)
                || title->property("truncated").toBool())
                return QStringLiteral("the title is still cut: ") + where;
            if (qAbs(label.width() - area.width() - box->property("overflow").toReal()) > 1)
                return QStringLiteral("the label is not as wide as the whole title: ") + where;
            if (rightToLeftText
                    ? (label.right() < area.right() + 1 || label.left() > area.left() + 1)
                    : (label.left() > area.left() - 1 || label.right() < area.right() - 1))
                return QStringLiteral("the label does not slide toward its end: ") + where;
            return {};
        };
        QVERIFY2(movingProblem().isEmpty(), qPrintable(movingProblem()));
        // It ends with the end of the title against the trailing edge of the area
        QTRY_VERIFY(qAbs(box->property("offset").toReal() - box->property("overflow").toReal())
                    < 0.01);
        QVERIFY2(movingProblem().isEmpty(), qPrintable(movingProblem()));
        const QRectF area = sceneRect(box);
        const QRectF label = sceneRect(title);
        QVERIFY2(rightToLeftText ? qAbs(label.left() - area.left()) <= 1
                                 : qAbs(label.right() - area.right()) <= 1,
                 qPrintable(Ui::describe(title)));
        QCOMPARE(title->property("text").toString(), whole);
        // It stays there while the pointer does: no loop, no way back
        QTest::qWait(300);
        QVERIFY(box->property("scrolling").toBool());
        QVERIFY(qAbs(box->property("offset").toReal() - box->property("overflow").toReal()) < 0.01);
        QVERIFY2(movingProblem().isEmpty(), qPrintable(movingProblem()));
        // The pointer goes: the title slides back and is cut at its end again
        leaveMiniPlayer(ui);
        QTRY_VERIFY(box->property("offset").toReal() == 0);
        QTRY_VERIFY2(restProblem().isEmpty(), qPrintable(restProblem()));
    }

    // A title that fits its area never moves, however long the pointer stays
    void miniPlayerTitleThatFitsNeverMoves()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *title = Ui::itemIn(mini, QStringLiteral("miniPlayerTitle"));
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QVERIFY(title && box);
        QVERIFY(box->property("animated").toBool());
        stub.title = QStringLiteral("Up");
        Q_EMIT stub.changed();
        QTRY_COMPARE(title->property("text").toString(), QStringLiteral("Up"));
        QTRY_VERIFY(box->property("overflow").toReal() < 1);
        hoverMiniPlayer(ui, mini);
        QTRY_VERIFY(mini->property("controlsShown").toBool());
        // Past the second that a longer title would wait before it moved
        QTest::qWait(1300);
        QVERIFY(mini->property("controlsShown").toBool());
        QVERIFY(!box->property("scrolling").toBool());
        QCOMPARE(box->property("offset").toReal(), 0.0);
        QCOMPARE(title->property("elide").toInt(), int(Qt::ElideRight));
        QVERIFY(!title->property("truncated").toBool());
        QVERIFY(qAbs(sceneRect(title).width() - sceneRect(box).width()) <= 0.5);
    }

    // The title slides at the same speed, the one of the box, whether it overflows its area by a little or by a lot
    void miniPlayerTitleSlidesAtTheSameSpeedWhateverItsLength()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QVERIFY(box);
        QVERIFY(box->property("animated").toBool());
        const qreal speed = box->property("speed").toReal();
        QVERIFY(speed > 0);
        QList<qreal> rates;
        QList<qreal> overflows;
        for (const qreal extra : {150.0, 300.0}) {
            leaveMiniPlayer(ui);
            QTRY_VERIFY(!mini->property("controlsShown").toBool());
            QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, extra));
            overflows << box->property("overflow").toReal();
            hoverMiniPlayer(ui, mini);
            QTRY_VERIFY(box->property("offset").toReal() >= 3);
            // Two readings of the place, a while apart and on the wall clock: a slow frame in between does not change the rate
            const qreal from = box->property("offset").toReal();
            QElapsedTimer clock;
            clock.start();
            QTest::qWait(400);
            const qreal rate =
                (box->property("offset").toReal() - from) / (clock.elapsed() / 1000.0);
            QVERIFY2(rate > speed * 0.5 && rate < speed * 1.6,
                     qPrintable(QStringLiteral("%1 px/s, %2 px/s wanted").arg(rate).arg(speed)));
            rates << rate;
        }
        QVERIFY2(
            overflows.at(1) > overflows.at(0) * 1.5,
            qPrintable(QStringLiteral("%1 and %2 px").arg(overflows.at(0)).arg(overflows.at(1))));
        QVERIFY2(qAbs(rates.at(0) - rates.at(1)) < speed * 0.5,
                 qPrintable(QStringLiteral("%1 and %2 px/s").arg(rates.at(0)).arg(rates.at(1))));
    }

    // The title slides whenever the controls show: with the keyboard on one of them and after a touch tap as under the pointer, and it slides back when they hide
    void miniPlayerTitleSlidesForTheKeyboardAndForATouchReveal()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QQuickItem *pause = Ui::itemIn(mini, QStringLiteral("miniPlayerPauseButton"));
        QObject *timer = mini->findChild<QObject *>(QStringLiteral("miniPlayerRevealTimer"));
        QVERIFY(box && pause && timer);
        QVERIFY(box->property("animated").toBool());
        leaveMiniPlayer(ui);
        QTRY_VERIFY(!mini->property("controlsShown").toBool());
        QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, 60));
        QVERIFY(!box->property("scrolling").toBool());
        // The keyboard on the pause button shows the controls and the title moves, as it goes back when the keyboard leaves
        QVERIFY(pause->isEnabled());
        pause->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(mini->property("controlsShown").toBool());
        QTRY_VERIFY(box->property("scrolling").toBool());
        QTRY_VERIFY(box->property("offset").toReal() >= 3);
        pause->setFocus(false, Qt::OtherFocusReason);
        QTRY_VERIFY(!mini->property("controlsShown").toBool());
        QTRY_VERIFY(!box->property("scrolling").toBool());
        QTRY_VERIFY(box->property("offset").toReal() == 0);
        // A touch tap shows the controls for a few seconds: the title moves while they show and goes back when they hide
        timer->setProperty("interval", 60000);
        QVERIFY(QMetaObject::invokeMethod(mini, "reveal"));
        QTRY_VERIFY(box->property("scrolling").toBool());
        QTRY_VERIFY(box->property("offset").toReal() >= 3);
        timer->setProperty("interval", 50);
        QTRY_VERIFY(!mini->property("controlsShown").toBool());
        QTRY_VERIFY(!box->property("scrolling").toBool());
        QTRY_VERIFY(box->property("offset").toReal() == 0);
    }

    // A new title starts the wait and the slide again from the start, and a title that fits does not slide
    void miniPlayerTitleStartsAgainWhenTheTitleChanges()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *title = Ui::itemIn(mini, QStringLiteral("miniPlayerTitle"));
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QVERIFY(title && box);
        QVERIFY(box->property("animated").toBool());
        QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, 60));
        hoverMiniPlayer(ui, mini);
        QTRY_VERIFY(box->property("offset").toReal() >= 10);
        // Another title that overflows: it is cut again for its second of wait, then it slides to its own end
        QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, 90));
        const QString second = stub.title;
        QTRY_VERIFY(box->property("offset").toReal() == 0
                    && title->property("elide").toInt() == int(Qt::ElideRight));
        QTRY_VERIFY(box->property("offset").toReal() >= 3);
        QTRY_VERIFY(qAbs(box->property("offset").toReal() - box->property("overflow").toReal())
                    < 0.01);
        QCOMPARE(title->property("text").toString(), second);
        // A title that fits has nothing to slide to, and what was moving is back at rest
        stub.title = QStringLiteral("Up");
        Q_EMIT stub.changed();
        QTRY_COMPARE(title->property("text").toString(), QStringLiteral("Up"));
        QTRY_VERIFY(box->property("overflow").toReal() < 1);
        QTRY_VERIFY(!box->property("scrolling").toBool());
        QCOMPARE(box->property("offset").toReal(), 0.0);
        QCOMPARE(title->property("elide").toInt(), int(Qt::ElideRight));
        QVERIFY(qAbs(sceneRect(title).width() - sceneRect(box).width()) <= 0.5);
    }

    // With the animations on, a title the pointer rests on slides and has no tooltip: the popup that gave the whole of it before would stand over the small player
    void miniPlayerTitleShowsNoTooltipWhileItCanSlide()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        const QQuickItem *title = Ui::itemIn(mini, QStringLiteral("miniPlayerTitle"));
        QQuickItem *box = Ui::itemIn(mini, QStringLiteral("miniPlayerTitleBox"));
        QVERIFY(title && box);
        QVERIFY(box->property("animated").toBool());
        QVERIFY(giveMiniPlayerOverflowingTitle(stub, mini, 60));
        QObject *titleHover = nullptr;
        for (QObject *child : box->children()) {
            if (child->inherits("QQuickHoverHandler"))
                titleHover = child;
        }
        QVERIFY(titleHover);
        const QPoint onTitle =
            box->mapToScene(QPointF(box->width() / 2, box->height() / 2)).toPoint();
        QTest::mouseMove(ui.window, onTitle + QPoint(1, 1));
        QTest::mouseMove(ui.window, onTitle);
        QTRY_VERIFY(titleHover->property("hovered").toBool());
        // The pointer rests on the title past the tooltip delay
        QTest::qWait(1200);
        QVERIFY(titleHover->property("hovered").toBool());
        QVERIFY(box->property("scrolling").toBool());
        for (QQuickItem *label : ui.itemsWithText(stub.title)) {
            if (label != title)
                QVERIFY2(!(label->inherits("QQuickText") && label->isVisible()),
                         qPrintable(Ui::describe(label)));
        }
    }

    void miniPlayerCornerBoxesActOverTheWholeBox_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("expands");
        QTest::newRow("expand") << QStringLiteral("miniPlayerExpandButton") << true;
        QTest::newRow("close") << QStringLiteral("miniPlayerCloseButton") << false;
    }

    // A click near the edge of a corner box acts as one on its centre does: Expand docks the full player, Close stops the playback
    void miniPlayerCornerBoxesActOverTheWholeBox()
    {
        QFETCH(QString, name);
        QFETCH(bool, expands);
        PlayerStub stub;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        QQuickItem *box = ui.item(name);
        QVERIFY(box);
        hoverMiniPlayer(ui, mini);
        QTRY_VERIFY(mini->property("controlsShown").toBool());
        QTRY_COMPARE(ui.item(QStringLiteral("miniPlayerScrim"))->opacity(), 1.0);
        stub.calls.clear();
        // Three pixels inside the middle of its bottom edge, away from the rounded corners
        const QRectF rect = sceneRect(box);
        QTest::mouseClick(ui.window, Qt::LeftButton, Qt::NoModifier,
                          QPointF(rect.center().x(), rect.bottom() - 3).toPoint());
        if (expands) {
            QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
            QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
            QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        } else {
            QTRY_VERIFY(stub.calls.contains(QStringLiteral("stop")));
            QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
            QTRY_VERIFY(!mini->isVisible());
        }
    }

    void remotePlayerCommandsWorkInEveryMode()
    {
        PlayerStub stub;
        RemoteStub remote;
        Ui ui(m_home->path());
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QVERIFY(attach(ui, "remoteInput", &remote));
        QVERIFY(openPlayer(ui, stub));
        const QStringList sequence =
            QStringLiteral("playpause pause pause play play next previous fastforward rewind "
                           "volumedown volumeup togglemute bogus")
                .split(QLatin1Char(' '));
        // Pause and play act only on the state they change; the stub starts at full volume
        const QStringList calls({QStringLiteral("togglePause"), QStringLiteral("resume"),
                                 QStringLiteral("next"), QStringLiteral("previous"),
                                 QStringLiteral("seekRelative 30"),
                                 QStringLiteral("seekRelative -10"), QStringLiteral("setVolume 95"),
                                 QStringLiteral("setVolume 100"), QStringLiteral("toggleMute")});
        stub.calls.clear();
        for (const QString &command : sequence)
            Q_EMIT remote.actionRequested(command);
        QCOMPARE(stub.calls, calls);

        // The same commands reach the player under another page
        QVERIFY(chooseShowMiniPlayer(ui));
        QTRY_VERIFY(shownMiniPlayer(ui));
        stub.calls.clear();
        for (const QString &command : sequence)
            Q_EMIT remote.actionRequested(command);
        QCOMPARE(stub.calls, calls);

        // Full screen needs the full player: the command brings it back
        Q_EMIT remote.actionRequested(QStringLiteral("togglefullscreen"));
        QTRY_COMPARE(ui.window->visibility(), QWindow::FullScreen);
        QCOMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        Q_EMIT remote.actionRequested(QStringLiteral("togglefullscreen"));
        QTRY_COMPARE(ui.window->visibility(), QWindow::Windowed);

        // Stop ends the playback from the mini player
        QVERIFY(chooseShowMiniPlayer(ui));
        QTRY_VERIFY(shownMiniPlayer(ui));
        stub.calls.clear();
        Q_EMIT remote.actionRequested(QStringLiteral("stop"));
        QCOMPARE(stub.calls, QStringList({QStringLiteral("stop")}));
        QTRY_VERIFY(!shownMiniPlayer(ui));
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
    }

    void pictureInPictureMovesTheVideoToItsWindow()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickItem *page = openPlayer(ui, stub);
        QVERIFY(page);
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QVERIFY(video && page->isAncestorOf(video));
        QVERIFY(pictureInPictureWindow(ui) == nullptr);
        QPointer<QQuickItem> leavingPage(page);
        ui.clickCenter(ui.item(QStringLiteral("playerPictureInPictureButton")));
        QQuickWindow *pip = nullptr;
        QTRY_VERIFY((pip = pictureInPictureWindow(ui)) != nullptr);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
        // The video is the one item, now in the window of its own, which is not transient
        QTRY_COMPARE(video->window(), pip);
        QQuickItem *slot = pictureInPictureItem(pip, QStringLiteral("pictureInPictureVideoSlot"));
        QVERIFY(slot && slot->isAncestorOf(video));
        QVERIFY(pip != ui.window);
        QVERIFY(pip->transientParent() == nullptr);
        QVERIFY(pip->flags().testFlag(Qt::WindowStaysOnTopHint));
        // No frame: the window has its own X and moves and resizes by itself
        QVERIFY(pip->flags().testFlag(Qt::FramelessWindowHint));
        QTRY_VERIFY(leavingPage.isNull());
        QVERIFY(ui.currentDetails()->objectName() != QLatin1String("playerPage"));
        QVERIFY(ui.item(QStringLiteral("playerPage")) == nullptr);
        QVERIFY(stub.active);
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        // A click on the video does not pause, as on the mini player
        stub.calls.clear();
        QTest::mouseClick(pip, Qt::LeftButton, Qt::NoModifier,
                          QPoint(pip->width() / 2, pip->height() / 2));
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
        QVERIFY(!stub.calls.contains(QStringLiteral("togglePause")));
        // Space pauses
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Space);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("togglePause")));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    void pictureInPictureReturnsToTheFullPlayer_data()
    {
        QTest::addColumn<QString>("way");
        for (const char *way : {"back button", "double click", "shortcut"})
            QTest::newRow(way) << QString::fromLatin1(way);
    }

    // The button at the leading corner, a double click and the shortcut give the video back to the full player: the playback goes on
    void pictureInPictureReturnsToTheFullPlayer()
    {
        QFETCH(QString, way);
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        stub.calls.clear();
        QCOMPARE(pictureInPictureItem(pip, QStringLiteral("pictureInPictureBackButton"))
                     ->property("text")
                     .toString(),
                 QStringLiteral("Back to Player"));
        if (way == QLatin1String("back button")) {
            QVERIFY(
                clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureBackButton")));
        } else if (way == QLatin1String("double click")) {
            QTest::mouseDClick(pip, Qt::LeftButton, Qt::NoModifier,
                               QPoint(pip->width() / 2, pip->height() / 4));
        } else {
            pip->requestActivate();
            QTRY_VERIFY(pip->isActive());
            // The press is enough, and the window it returns from may be gone before a release could reach it
            QTest::keyPress(pip, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        }
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        // The item is back inside the page of the main window, and the picture-in-picture window is gone
        QQuickItem *video = ui.item(QStringLiteral("videoRenderer"));
        QVERIFY(video);
        QTRY_VERIFY(ui.currentDetails()->isAncestorOf(video));
        QCOMPARE(video->window(), ui.window);
        QTRY_VERIFY(pipGuard.isNull());
        QVERIFY(pictureInPictureWindow(ui) == nullptr);
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        QVERIFY(stub.active);
        // A single click on the video does not return: the double click is the only way
        if (way == QLatin1String("double click"))
            QVERIFY(!stub.calls.contains(QStringLiteral("togglePause")));
    }

    void pictureInPictureStops_data()
    {
        QTest::addColumn<QString>("way");
        for (const char *way : {"close button", "window close"})
            QTest::newRow(way) << QString::fromLatin1(way);
    }

    // The X and a close by the window manager end the playback and take the window away
    void pictureInPictureStops()
    {
        QFETCH(QString, way);
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        stub.calls.clear();
        // The X says what it does: the tooltip and the accessible name are the same text
        QQuickItem *close =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureCloseButton"));
        QVERIFY(close);
        QCOMPARE(close->property("text").toString(), QStringLiteral("Stop Playback and Close"));
        QCOMPARE(QQmlProperty(close, QStringLiteral("Controls.ToolTip.text"), qmlContext(close))
                     .read()
                     .toString(),
                 QStringLiteral("Stop Playback and Close"));
        QCOMPARE(accessibleNameOf(close), QStringLiteral("Stop Playback and Close"));
        if (way == QLatin1String("close button"))
            QVERIFY(
                clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureCloseButton")));
        else
            pip->close();
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("stop")));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        QTRY_VERIFY(pipGuard.isNull());
        QVERIFY(pictureInPictureWindow(ui) == nullptr);
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QVERIFY(!stub.active);
    }

    // The mute button does what the speaker of the full player does, and shows the state
    void pictureInPictureHasAMuteButton()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QQuickItem *mute = pictureInPictureItem(pip, QStringLiteral("pictureInPictureMuteButton"));
        QVERIFY(mute);
        const auto icon = [&] {
            return QQmlProperty(mute, QStringLiteral("icon.name")).read().toString();
        };
        QCOMPARE(mute->property("text").toString(), QStringLiteral("Mute"));
        QCOMPARE(icon(), QStringLiteral("audio-volume-high"));
        stub.calls.clear();
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureMuteButton")));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("toggleMute")));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
        // Muted, it offers to unmute, and a click toggles again
        stub.muted = true;
        Q_EMIT stub.changed();
        QTRY_COMPARE(mute->property("text").toString(), QStringLiteral("Unmute"));
        QCOMPARE(icon(), QStringLiteral("audio-volume-muted"));
        stub.calls.clear();
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureMuteButton")));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("toggleMute")));
        // The icon has the levels of the full player's speaker: low below 34, medium below 67, high from there
        stub.muted = false;
        const QList<std::pair<int, QString>> levels{
            {100, QStringLiteral("audio-volume-high")},
            {67, QStringLiteral("audio-volume-high")},
            {66, QStringLiteral("audio-volume-medium")},
            {34, QStringLiteral("audio-volume-medium")},
            {33, QStringLiteral("audio-volume-low")},
            {1, QStringLiteral("audio-volume-low")},
        };
        for (const auto &[volume, name] : levels) {
            stub.volume = volume;
            Q_EMIT stub.changed();
            QTRY_COMPARE(icon(), name);
        }
        // A volume turned down to nothing shows the muted icon too
        stub.volume = 0;
        Q_EMIT stub.changed();
        QTRY_COMPARE(icon(), QStringLiteral("audio-volume-muted"));
        QCOMPARE(mute->property("text").toString(), QStringLiteral("Mute"));
    }

    // The time is as large as the window's text, bold and light on the dark bottom panel, whatever picture is behind; the total joins the elapsed time from twenty grid units of width, below that the time is the elapsed one alone, and in each form the time and the timeline keep their widths while the numbers change
    void pictureInPictureTimeIsEasyToRead()
    {
        PlayerStub stub;
        stub.durationTicks = 600 * 10000000LL;
        stub.positionTicks = 60 * 10000000LL;
        stub.canSeek = true;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize wide(unit * 20, qRound(unit * 20 * 9.0 / 16));
        pip->resize(wide);
        QTRY_COMPARE(pip->size(), wide);
        QQuickItem *time = pictureInPictureItem(pip, QStringLiteral("pictureInPictureTime"));
        QQuickItem *timeline =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureTimeline"));
        QQuickItem *backing =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureBottomPanel"));
        QVERIFY(time && timeline && backing);
        QTRY_COMPARE(time->property("text").toString(), QStringLiteral("60 / 600"));
        const QFont base = pip->property("font").value<QFont>();
        const QFont font = time->property("font").value<QFont>();
        QVERIFY(font.pointSizeF() >= base.pointSizeF());
        QVERIFY(font.weight() >= QFont::DemiBold);
        const QRectF backingRect = sceneRect(backing);
        const QRectF timeRect = sceneRect(time);
        QVERIFY(backingRect.contains(timeRect));
        QVERIFY(backingRect.width() > timeRect.width() && backingRect.height() > timeRect.height());
        QVERIFY(backing->property("radius").toReal() > 0);
        // The contrast of the text with its backing over a white picture, the worst case, is the 4.5 that WCAG asks of normal text
        const QColor text = time->property("color").value<QColor>();
        const QColor back = backing->property("color").value<QColor>();
        QVERIFY(back.alphaF() >= 0.85);
        QVERIFY(contrastRatio(text, shownOver(back, Qt::white)) >= 4.5);
        // A shorter text does not move the timeline
        const qreal timelineWidth = timeline->width();
        const qreal timeWidth = time->width();
        stub.positionTicks = 5 * 10000000LL;
        Q_EMIT stub.changed();
        QTRY_COMPARE(time->property("text").toString(), QStringLiteral("5 / 600"));
        QCOMPARE(timeline->width(), timelineWidth);
        QCOMPARE(time->width(), timeWidth);
        // Narrower, only the elapsed time shows, the label is as wide as the widest of that form, and the accessible name still has both times
        const QSize narrow(unit * 16, qRound(unit * 16 * 9.0 / 16));
        pip->resize(narrow);
        QTRY_COMPARE(pip->size(), narrow);
        QTRY_COMPARE(time->property("text").toString(), QStringLiteral("5"));
        QCOMPARE(accessibleNameOf(time), QStringLiteral("5 of 600"));
        QTRY_VERIFY(time->width() < timeWidth);
        const qreal narrowTimeWidth = time->width();
        const qreal narrowTimelineWidth = timeline->width();
        stub.positionTicks = 600 * 10000000LL;
        Q_EMIT stub.changed();
        QTRY_COMPARE(time->property("text").toString(), QStringLiteral("600"));
        QCOMPARE(time->width(), narrowTimeWidth);
        QCOMPARE(timeline->width(), narrowTimelineWidth);
    }

    void pictureInPictureControlsFitTheSmallestWindow_data()
    {
        QTest::addColumn<double>("aspect");
        QTest::newRow("16:9") << 16.0 / 9;
        QTest::newRow("2.39:1") << 2.39;
        QTest::newRow("3:1") << 3.0;
        QTest::newRow("3:4") << 0.75;
    }

    // In the common shape, a film's, the widest and the tallest, from the least width up through the widths where controls join, and at free sizes on each side of the height of two rows, with the times of a film of an hour or more: the two corner boxes, which are the buttons themselves, and the bottom panel keep clear of each other and stand the box margin from the edges; the panel is one row high below 13 grid units, with the timeline and the time in it, and two rows from there, the timeline above the buttons; each control shows from its width in that layout on (the skips of one row also from buttons of 1.5 grid units, the chapter steps for an item with chapters), is on the panel and touches no other, the time is not cut, and the timeline keeps at least four grid units in one row and five in two
    void pictureInPictureControlsFitTheSmallestWindow()
    {
        QFETCH(double, aspect);
        PlayerStub stub;
        stub.spelledTimes = true;
        stub.videoAspect = aspect;
        stub.durationTicks = (3600 + 60 + 40) * 10000000LL;
        stub.positionTicks = 60 * 10000000LL;
        stub.canSeek = true;
        stub.chapters = {playerChapter(QStringLiteral("Opening"), 0, QStringLiteral("00:00:00")),
                         playerChapter(QStringLiteral("Ending"), 1800, QStringLiteral("00:30:00"))};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QTRY_VERIFY(qAbs(pip->property("aspect").toDouble() - aspect) < 1e-9);
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const int edge = pip->property("edgeWidth").toInt();
        // The boxes: the two buttons of the corners are the boxes themselves, the bottom panel holds the other controls
        const QStringList panels{
            QStringLiteral("pictureInPictureBackButton"),
            QStringLiteral("pictureInPictureCloseButton"),
            QStringLiteral("pictureInPictureBottomPanel"),
        };
        const QString timelineName = QStringLiteral("pictureInPictureTimeline");
        const QString timeName = QStringLiteral("pictureInPictureTime");
        // Each control of the bottom panel, with the least width in grid units it shows at in one row and in two; never is past any width, and the menu buttons also need 13 grid units of height
        constexpr int never = 1000;
        struct Control {
            QString name;
            int oneRow = 0;
            int twoRows = 0;
        };
        const QList<Control> controls{
            {QStringLiteral("pictureInPicturePreviousChapterButton"), never, 24},
            {QStringLiteral("pictureInPictureSkipBackButton"), 22, 0},
            {QStringLiteral("pictureInPicturePauseButton"), 0, 0},
            {QStringLiteral("pictureInPictureSkipForwardButton"), 22, 0},
            {QStringLiteral("pictureInPictureNextChapterButton"), never, 24},
            {QStringLiteral("pictureInPictureMuteButton"), 0, 0},
            {QStringLiteral("pictureInPictureVolumeSlider"), never, 20},
            {QStringLiteral("pictureInPictureAudioButton"), never, 0},
            {QStringLiteral("pictureInPictureSubtitlesButton"), never, 0},
            {QStringLiteral("pictureInPictureSpeedButton"), never, 0},
            {timelineName, 0, 0},
            {timeName, 0, 0},
        };
        // What is wrong with the layout at this size, or nothing
        const auto problem = [&](const QSize &size) -> QString {
            // The boxes shrink with a low window, from the mini player's 32 px buttons down to 24 px
            const qreal side = pip->property("panelSize").toReal();
            const qreal button = pip->property("buttonSize").toReal();
            if (button < 24 || button > qRound(unit * 1.75) || side < button)
                return QStringLiteral("a button of %1 px in %2x%3")
                    .arg(button)
                    .arg(size.width())
                    .arg(size.height());
            const auto where = [&](const QString &name, const QQuickItem *item) {
                const QRectF rect = sceneRect(item);
                return QStringLiteral("%1 at %2,%3 %4x%5 in %6x%7")
                    .arg(name)
                    .arg(rect.x())
                    .arg(rect.y())
                    .arg(rect.width())
                    .arg(rect.height())
                    .arg(size.width())
                    .arg(size.height());
            };
            const QRectF clear =
                QRectF(edge, edge, size.width() - 2 * edge, size.height() - 2 * edge)
                    .adjusted(-0.1, -0.1, 0.1, 0.1);
            QList<QRectF> placed;
            for (const QString &name : panels) {
                const QQuickItem *panel = pictureInPictureItem(pip, name);
                if (!panel)
                    return name + QStringLiteral(" is missing");
                const QRectF rect = sceneRect(panel);
                if (rect.width() <= 0 || rect.height() <= 0 || !clear.contains(rect))
                    return where(name, panel);
                // A corner box is a square of the side of a panel; the bottom panel is as high in one row, higher in two
                const bool bottom = name == panels.at(2);
                const bool twoRows = size.height() >= 13 * unit;
                if ((!bottom || !twoRows) && qAbs(rect.height() - side) > 0.5)
                    return QStringLiteral("not of the side %1: ").arg(side) + where(name, panel);
                if (bottom && twoRows && rect.height() <= side)
                    return QStringLiteral("not two rows high: ") + where(name, panel);
                if (!bottom && qAbs(rect.width() - side) > 0.5)
                    return QStringLiteral("not of the side %1: ").arg(side) + where(name, panel);
                for (const QRectF &other : std::as_const(placed)) {
                    if (rect.adjusted(0.1, 0.1, -0.1, -0.1).intersects(other))
                        return where(name, panel);
                }
                placed.append(rect);
            }
            QList<QRectF> taken;
            const QQuickItem *panel = pictureInPictureItem(pip, panels.at(2));
            const bool twoRows = size.height() >= 13 * unit;
            for (const auto &[name, oneRow, twoRow] : controls) {
                const QQuickItem *item = pictureInPictureItem(pip, name);
                if (!item)
                    return name + QStringLiteral(" is missing");
                bool expected = size.width() >= (twoRows ? twoRow : oneRow) * unit;
                // The 10 of the skips' icons needs their larger size, which a low row of one has not
                if (!twoRows && name.contains(QLatin1String("Skip")) && button < 1.5 * unit)
                    expected = false;
                if (item->isVisible() != expected)
                    return QStringLiteral("shown %1: ").arg(item->isVisible()) + where(name, item);
                if (!item->isVisible())
                    continue;
                const QRectF rect = sceneRect(item);
                if (rect.width() <= 0 || rect.height() <= 0
                    || !sceneRect(panel).adjusted(-0.1, -0.1, 0.1, 0.1).contains(rect))
                    return where(name, item);
                for (const QRectF &other : std::as_const(taken)) {
                    if (rect.adjusted(0.1, 0.1, -0.1, -0.1).intersects(other))
                        return where(name, item);
                }
                taken.append(rect);
            }
            const QQuickItem *shownTime = pictureInPictureItem(pip, timeName);
            if (shownTime->isVisible()
                && shownTime->property("contentWidth").toReal() > shownTime->width() + 0.5)
                return QStringLiteral("the time is cut: ") + where(timeName, shownTime);
            const QQuickItem *timeline = pictureInPictureItem(pip, timelineName);
            if (timeline->width() < (twoRows ? 5 : 4) * unit)
                return QStringLiteral("the timeline is too short: ")
                       + where(timelineName, timeline);
            // Two rows put the timeline and the time above the buttons, one row beside them
            const QRectF buttons =
                sceneRect(pictureInPictureItem(pip, QStringLiteral("pictureInPictureControlRow")));
            const QRectF line = sceneRect(timeline);
            if (twoRows ? line.bottom() > buttons.top() + 0.5
                        : qAbs(line.center().y() - buttons.center().y()) > 0.5)
                return QStringLiteral("the timeline is not where its row is: ")
                       + where(timelineName, timeline);
            return {};
        };
        QQuickItem *time = pictureInPictureItem(pip, timeName);
        QVERIFY(time);
        // The window in the video's shape at the widths where controls join, then free sizes, as off KWin, on each side of the height of two rows
        QList<QSize> sizes;
        for (const int width : {16, 19, 20, 22, 28, 34})
            sizes.append(QSize(unit * width, qRound(unit * width / aspect)));
        sizes.append({QSize(unit * 16, unit * 13), QSize(unit * 20, unit * 13 - 1),
                      QSize(unit * 20, unit * 13), QSize(unit * 28, unit * 13 - 1),
                      QSize(unit * 20, unit * 13 - 1), QSize(unit * 20, unit * 13),
                      QSize(unit * 22, unit * 10), QSize(unit * 24 - 1, unit * 14),
                      QSize(unit * 24, unit * 14)});
        for (const QSize &size : std::as_const(sizes)) {
            pip->resize(size);
            QTRY_COMPARE(pip->size(), size);
            // Elapsed time alone in one row below twenty grid units, with the total from there and in two rows
            const bool total = size.height() >= unit * 13 || size.width() >= unit * 20;
            QTRY_COMPARE(time->property("text").toString(),
                         total ? QStringLiteral("00:01:00 / 01:01:40")
                               : QStringLiteral("00:01:00"));
            QTRY_VERIFY2(problem(size).isEmpty(), qPrintable(problem(size)));
        }
    }

    // The corner buttons are drawn as boxes themselves and the bottom panel is a box too: solid, rounded, a little see-through and outlined like the full player's, with no gradient in the window
    void pictureInPictureControlsAreOnSolidPanelsWithoutAGradient()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        for (const QString &name : {QStringLiteral("pictureInPictureBackButton"),
                                    QStringLiteral("pictureInPictureCloseButton")}) {
            QQuickItem *button = pictureInPictureItem(pip, name);
            QVERIFY2(button, qPrintable(name));
            QQuickItem *box = backgroundOf(button);
            QVERIFY2(box && button->isAncestorOf(box), qPrintable(name));
            QVERIFY2(osdBoxProblem(box).isEmpty(),
                     qPrintable(name + QStringLiteral(": ") + osdBoxProblem(box)));
            // The box is the whole of the button, which is highlighted as a whole
            QVERIFY2(qAbs(sceneRect(box).width() - sceneRect(button).width()) <= 0.5
                         && qAbs(sceneRect(box).height() - sceneRect(button).height()) <= 0.5,
                     qPrintable(name));
        }
        QQuickItem *bottom =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureBottomPanel"));
        QVERIFY(bottom);
        QVERIFY2(osdBoxProblem(bottom).isEmpty(), qPrintable(osdBoxProblem(bottom)));
        // No gradient among the objects of an item that is no control (a control draws itself with the style)
        QQuickItem *root = pip->contentItem();
        for (QQuickItem *item : allItems(root)) {
            bool insideControl = false;
            for (const QQuickItem *parent = item; parent && parent != root;
                 parent = parent->parentItem())
                insideControl = insideControl || parent->inherits("QQuickControl");
            if (insideControl)
                continue;
            for (const QObject *object : item->findChildren<QObject *>(Qt::FindDirectChildrenOnly))
                QVERIFY2(!object->inherits("QQuickGradient"), qPrintable(item->objectName()));
        }
    }

    // On a touch screen the first tap only shows the controls, on the video and on a hidden control alike, as on the mini player
    void pictureInPictureTouchShowsTheControlsFirst()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QQuickItem *osd = pictureInPictureItem(pip, QStringLiteral("pictureInPictureOsd"));
        QQuickItem *close =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureCloseButton"));
        QObject *timer = pip->findChild<QObject *>(QStringLiteral("pictureInPictureRevealTimer"));
        QVERIFY(osd && close && timer);
        QTRY_COMPARE(osd->opacity(), 0.0);
        QPointingDevice *touch = QTest::createTouchDevice();
        const auto tap = [&](const QPoint &at) {
            QTest::touchEvent(pip, touch).press(0, at);
            QTest::touchEvent(pip, touch).release(0, at);
        };
        const QPoint onVideo(pip->width() / 2, pip->height() / 4);
        const QPoint onClose =
            close->mapToScene(QPointF(close->width() / 2, close->height() / 2)).toPoint();
        stub.calls.clear();
        timer->setProperty("interval", 60000);
        // A tap on the video shows the controls and neither pauses nor returns
        tap(onVideo);
        QTRY_COMPARE(osd->opacity(), 1.0);
        QTest::qWait(400);
        QVERIFY(stub.calls.isEmpty());
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
        // Hidden again, a tap on the X only shows the controls: the window stays
        timer->setProperty("interval", 50);
        QTRY_COMPARE(osd->opacity(), 0.0);
        timer->setProperty("interval", 60000);
        tap(onClose);
        QTRY_COMPARE(osd->opacity(), 1.0);
        QTest::qWait(100);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
        // Shown, the same tap stops the playback and takes the window away
        tap(onClose);
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        QVERIFY(stub.calls.contains(QStringLiteral("stop")));
    }

    void thePictureInPictureWindowTakesTheShapeOfTheVideo()
    {
        PlayerStub stub;
        stub.videoAspect = 2.39;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        // Without a compositor to size it, the window opens in the video's shape
        QTRY_VERIFY(qAbs(pip->width() / double(pip->height()) - 2.39) < 0.03);
        QCOMPARE(pip->property("aspect").toDouble(), 2.39);
        QCOMPARE(pip->minimumHeight(), qRound(pip->minimumWidth() / 2.39));
        // The file ends before the next one has a size: the window keeps its shape, it does not fall back to 16:9
        stub.videoAspect = 0;
        Q_EMIT stub.changed();
        QTest::qWait(200);
        QCOMPARE(pip->property("aspect").toDouble(), 2.39);
        // The next video has another shape: the window's aspect and its minimum follow
        stub.videoAspect = 4.0 / 3.0;
        Q_EMIT stub.changed();
        QTRY_COMPARE(pip->property("aspect").toDouble(), 4.0 / 3.0);
        QCOMPARE(pip->minimumHeight(), qRound(pip->minimumWidth() * 3.0 / 4.0));
        // A video wider than the controls have room for gets the widest shape that does
        stub.videoAspect = 5.0;
        Q_EMIT stub.changed();
        QTRY_COMPARE(pip->property("aspect").toDouble(), 3.0);
        // And a video taller than the window can be gets the tallest
        stub.videoAspect = 0.4;
        Q_EMIT stub.changed();
        QTRY_COMPARE(pip->property("aspect").toDouble(), 0.75);
    }

    // The timeline seeks where a drag lets go, and the time shows where the video is
    void pictureInPictureHasATimeline()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        stub.durationTicks = 600 * 10000000LL;
        stub.positionTicks = 60 * 10000000LL;
        stub.canSeek = true;
        Q_EMIT stub.changed();
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        // Wide enough for the total time beside the elapsed one
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize wide(unit * 20, qRound(unit * 20 * 9.0 / 16));
        pip->resize(wide);
        QTRY_COMPARE(pip->size(), wide);
        QQuickItem *timeline =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureTimeline"));
        QQuickItem *time = pictureInPictureItem(pip, QStringLiteral("pictureInPictureTime"));
        QVERIFY(timeline && time);
        QVERIFY(timeline->isEnabled());
        QCOMPARE(timeline->property("value").toDouble(), 60.0);
        QTRY_COMPARE(time->property("text").toString(), QStringLiteral("60 / 600"));
        stub.calls.clear();
        // Over the window, so the controls show, then a click at three quarters of the groove
        QTest::mouseMove(pip, QPoint(pip->width() / 2, pip->height() / 2));
        QQuickItem *osd = pictureInPictureItem(pip, QStringLiteral("pictureInPictureOsd"));
        QTRY_COMPARE(osd->opacity(), 1.0);
        const QPoint at =
            timeline->mapToScene(QPointF(timeline->width() * 0.75, timeline->height() / 2))
                .toPoint();
        QTest::mouseClick(pip, Qt::LeftButton, Qt::NoModifier, at);
        QTRY_VERIFY(std::any_of(stub.calls.cbegin(), stub.calls.cend(), [](const QString &call) {
            return call.startsWith(QLatin1String("seek "));
        }));
        // Until the player gets there the timeline and the time show the clicked point, not the old position
        const double clicked = timeline->property("value").toDouble();
        QVERIFY2(qAbs(clicked - 60.0) > 100.0, qPrintable(QString::number(clicked)));
        QTRY_VERIFY(qAbs(time->property("text").toString().section(u' ', 0, 0).toDouble() - clicked)
                    <= 1.0);
        stub.positionTicks = qRound64(clicked * 10'000'000) + 4'000'000;
        Q_EMIT stub.changed();
        QTRY_VERIFY(qAbs(timeline->property("value").toDouble() - (clicked + 0.4)) < 0.001);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
    }

    // A window wide enough has the skips beside Pause and the volume slider beside the speaker; the timeline has no chapter marks, which the full player's has
    void pictureInPictureHasSkipsAndAVolumeSlider()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        stub.durationTicks = 600 * 10000000LL;
        stub.positionTicks = 60 * 10000000LL;
        stub.canSeek = true;
        stub.volume = 50;
        stub.chapters = {playerChapter(QStringLiteral("Opening"), 0, QStringLiteral("00:00")),
                         playerChapter(QStringLiteral("Heist"), 300, QStringLiteral("05:00")),
                         playerChapter(QStringLiteral("Ending"), 450, QStringLiteral("07:30"))};
        Q_EMIT stub.changed();
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize wide(unit * 28, qRound(unit * 28 * 9.0 / 16));
        pip->resize(wide);
        QTRY_COMPARE(pip->size(), wide);
        QQuickItem *back =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSkipBackButton"));
        QQuickItem *forward =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSkipForwardButton"));
        QQuickItem *volume =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureVolumeSlider"));
        QVERIFY(back && forward && volume);
        QTRY_VERIFY(back->isVisible() && forward->isVisible() && volume->isVisible());
        QCOMPARE(back->property("text").toString(), QStringLiteral("Skip Back 10 Seconds"));
        // The app's own icons of a step in time, not Breeze's previous and next
        QCOMPARE(QQmlProperty(back, QStringLiteral("icon.name")).read().toString(),
                 QStringLiteral("kinefin-skip-back-10"));
        QCOMPARE(QQmlProperty(forward, QStringLiteral("icon.name")).read().toString(),
                 QStringLiteral("kinefin-skip-forward-30"));
        QCOMPARE(forward->property("text").toString(), QStringLiteral("Skip Forward 30 Seconds"));
        QCOMPARE(volume->property("value").toDouble(), 50.0);
        QCOMPARE(volume->property("to").toDouble(), 100.0);
        // Allow Volume Above 100% widens it
        stub.maxVolume = 200;
        Q_EMIT stub.changed();
        QTRY_COMPARE(volume->property("to").toDouble(), 200.0);
        // With the focus on the slider, Up steps the volume and seeks nothing
        stub.calls.clear();
        volume->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(volume->hasActiveFocus());
        const int before = stub.volume;
        QTest::keyClick(pip, Qt::Key_Up);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume %1").arg(before + 5)));
        QVERIFY(!stub.calls.contains(QStringLiteral("seekRelative 60")));
        stub.calls.clear();
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSkipBackButton")));
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSkipForwardButton")));
        QTRY_COMPARE(stub.calls, QStringList({QStringLiteral("seekRelative -10"),
                                              QStringLiteral("seekRelative 30")}));
        // A click near the slider's end sets the volume there
        stub.calls.clear();
        const QPoint high =
            volume->mapToScene(QPointF(volume->width() - 2, volume->height() / 2)).toPoint();
        QTest::mouseClick(pip, Qt::LeftButton, Qt::NoModifier, high);
        QTRY_VERIFY(std::any_of(stub.calls.cbegin(), stub.calls.cend(), [](const QString &call) {
            return call.startsWith(QLatin1String("setVolume "))
                   && call.section(u' ', 1).toInt() > 80;
        }));
        // Where nothing can seek, the skips are off
        stub.canSeek = false;
        Q_EMIT stub.changed();
        QTRY_VERIFY(!back->isEnabled() && !forward->isEnabled());
        QQuickItem *timeline =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureTimeline"));
        QVERIFY(timeline);
        const QList<QQuickItem *> items = allItems(timeline);
        QVERIFY(std::none_of(items.cbegin(), items.cend(), [](const QQuickItem *item) {
            return item->objectName().endsWith(QLatin1String("ChapterMark"));
        }));
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
    }

    // A picture-in-picture window of `width` by `height` grid units over the stub's playback, or null
    static QQuickWindow *pipOfSize(Ui &ui, PlayerStub &stub, int width, int height)
    {
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        if (!pip)
            return nullptr;
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize size(unit * width, unit * height);
        pip->resize(size);
        if (!qWaitForScaled([&] { return pip->size() == size; }))
            return nullptr;
        // The size reads at once, the bindings follow once the window system delivers the new geometry
        QCoreApplication::processEvents();
        return pip;
    }
    static QVariantMap subtitleTrack(int id, const QString &name, bool selected)
    {
        return {{QStringLiteral("id"), id},
                {QStringLiteral("name"), name},
                {QStringLiteral("selected"), selected}};
    }

    // The controls go 3 s after the pointer last moved, as the full player's bars: a pointer resting on the picture lets them go, one resting on a box keeps them, a move brings them back, and a pause holds them
    void pictureInPictureControlsGoWhenThePointerRests()
    {
        PlayerStub stub;
        stub.paused = false;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 12);
        QVERIFY(pip);
        QObject *idle = pip->findChild<QObject *>(QStringLiteral("pictureInPictureIdleTimer"));
        QVERIFY(idle);
        idle->setProperty("interval", 300);
        const auto shown = [pip] { return pip->property("controlsShown").toBool(); };
        const QPoint picture(pip->width() / 2, pip->height() / 3);
        QTest::mouseMove(pip, picture);
        QTRY_VERIFY(shown());
        QTRY_VERIFY(!shown());
        QTest::mouseMove(pip, picture + QPoint(5, 0));
        QTRY_VERIFY(shown());
        // At rest on the bottom panel, past the wait
        const QQuickItem *panel =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureBottomPanel"));
        QVERIFY(panel);
        QTest::mouseMove(pip, sceneRect(panel).center().toPoint());
        QTest::qWait(700);
        QVERIFY(shown());
        // Back on the picture it goes again, and a pause brings it back without a move
        QTest::mouseMove(pip, picture);
        QTRY_VERIFY(!shown());
        stub.paused = true;
        Q_EMIT stub.changed();
        QTRY_VERIFY(shown());
    }

    // At every size the wheel over the window, the timeline included, steps the volume and never seeks, and M, plus and minus work as in the full player
    void pictureInPictureWheelAndKeysSetTheVolume()
    {
        PlayerStub stub;
        stub.volume = 50;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        // The least window, which has no volume slider
        QQuickWindow *pip = pipOfSize(ui, stub, 16, 9);
        QVERIFY(pip);
        QVERIFY(!pictureInPictureItem(pip, QStringLiteral("pictureInPictureVolumeSlider"))
                     ->isVisible());
        const auto wheel = [pip](const QPoint &at, int delta) {
            QWheelEvent event(at, pip->mapToGlobal(at), QPoint(), QPoint(0, delta), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(pip, &event);
        };
        const auto seeked = [&stub] {
            return std::any_of(stub.calls.cbegin(), stub.calls.cend(), [](const QString &call) {
                return call.startsWith(QLatin1String("seek"));
            });
        };
        stub.calls.clear();
        wheel(QPoint(pip->width() / 2, pip->height() / 3), 120);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume 55")));
        // Over the timeline, which the style would move by a tenth of the film
        QQuickItem *timeline =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureTimeline"));
        QVERIFY(timeline);
        QTest::mouseMove(pip, QPoint(pip->width() / 2, pip->height() / 4));
        QTRY_COMPARE(pictureInPictureItem(pip, QStringLiteral("pictureInPictureOsd"))->opacity(),
                     1.0);
        stub.calls.clear();
        wheel(
            timeline->mapToScene(QPointF(timeline->width() / 2, timeline->height() / 2)).toPoint(),
            -120);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume 50")));
        QVERIFY2(!seeked(), qPrintable(stub.calls.join(u' ')));
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_M);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("toggleMute")));
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Minus);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume 45")));
        QTest::keyClick(pip, Qt::Key_Plus);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume 50")));
        QVERIFY(!seeked());
    }

    // A volume step from the wheel or a key wakes hidden controls as a move of the pointer does and, with the volume slider out of sight, a short percentage says the new level; a seek and M wake them without it, with the slider in sight there is none, and a combination with Ctrl or Alt does nothing
    void pictureInPictureVolumeStepShowsItself()
    {
        PlayerStub stub;
        stub.volume = 50;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 16, 9);
        QVERIFY(pip);
        QObject *idle = pip->findChild<QObject *>(QStringLiteral("pictureInPictureIdleTimer"));
        const QQuickItem *notice =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureVolumeNotice"));
        QVERIFY(idle && notice);
        idle->setProperty("interval", 300);
        const auto shown = [pip] { return pip->property("controlsShown").toBool(); };
        // The pointer at rest on the picture, wherever the last test left it
        const QPoint picture(pip->width() / 2, pip->height() / 3);
        QTest::mouseMove(pip, picture);
        QTRY_VERIFY(shown());
        QTRY_VERIFY(!shown());
        QTest::keyClick(pip, Qt::Key_Minus);
        QTRY_VERIFY(shown());
        QTRY_VERIFY(notice->isVisible());
        QCOMPARE(notice->property("text").toString(), QStringLiteral("Volume 45%"));
        QTRY_VERIFY(!notice->isVisible());
        QTRY_VERIFY(!shown());
        QWheelEvent up(picture, pip->mapToGlobal(picture), QPoint(), QPoint(0, 120), Qt::NoButton,
                       Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(pip, &up);
        QTRY_VERIFY(shown());
        QTRY_VERIFY(notice->isVisible());
        QCOMPARE(notice->property("text").toString(), QStringLiteral("Volume 50%"));
        // The seeks and M wake them too
        for (const Qt::Key key : {Qt::Key_Right, Qt::Key_M}) {
            QTRY_VERIFY(!notice->isVisible());
            QTRY_VERIFY(!shown());
            QTest::keyClick(pip, key);
            QTRY_VERIFY2(shown(), qPrintable(QString::number(key, 16)));
            QVERIFY(!notice->isVisible());
        }
        // A combination with Ctrl or Alt neither steps the volume nor seeks
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Minus, Qt::ControlModifier);
        QTest::keyClick(pip, Qt::Key_Left, Qt::AltModifier);
        QTest::qWait(100);
        QVERIFY2(stub.calls.isEmpty(), qPrintable(stub.calls.join(u' ')));
        // High enough for the second row, and wide enough for its slider, which says the level itself
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize wide(unit * 22, unit * 14);
        pip->resize(wide);
        // The size reads at once, the bindings follow once the window has its new geometry
        QTRY_VERIFY(
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureVolumeSlider"))->isVisible());
        QVERIFY(!notice->isVisible());
        QTest::keyClick(pip, Qt::Key_Plus);
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setVolume 55")));
        QTest::qWait(100);
        QVERIFY(!notice->isVisible());
    }

    // The window's skips go by the web client's playback settings too: its buttons say and draw the length, and its buttons and keys skip by it
    void pictureInPictureSkipsFollowTheWebClientSettings()
    {
        PlayerStub stub;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        ui.server.displayPreferencesRawBody = QByteArrayLiteral(
            "{\"Id\":\"usersettings\",\"CustomPrefs\":{\"skipBackLength\":\"5000\","
            "\"skipForwardLength\":\"20000\"}}");
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QTRY_COMPARE(ui.controller.skipBackSeconds(), 5);
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        QQuickItem *back =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSkipBackButton"));
        QQuickItem *forward =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSkipForwardButton"));
        QVERIFY(back && forward);
        QTRY_VERIFY(back->isVisible() && forward->isVisible());
        QCOMPARE(back->property("text").toString(), QStringLiteral("Skip Back 5 Seconds"));
        QCOMPARE(QQmlProperty(back, QStringLiteral("icon.name")).read().toString(),
                 QStringLiteral("kinefin-skip-back-5"));
        QCOMPARE(forward->property("text").toString(), QStringLiteral("Skip Forward 20 Seconds"));
        QCOMPARE(QQmlProperty(forward, QStringLiteral("icon.name")).read().toString(),
                 QStringLiteral("kinefin-skip-forward-20"));
        stub.calls.clear();
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSkipBackButton")));
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSkipForwardButton")));
        QTRY_COMPARE(stub.calls, QStringList({QStringLiteral("seekRelative -5"),
                                              QStringLiteral("seekRelative 20")}));
        for (const auto &[key, call] :
             {std::pair{Qt::Key_Left, "seekRelative -5"}, std::pair{Qt::Key_J, "seekRelative -5"},
              std::pair{Qt::Key_Right, "seekRelative 20"},
              std::pair{Qt::Key_L, "seekRelative 20"}}) {
            stub.calls.clear();
            QTest::keyClick(pip, key);
            QCOMPARE(stub.calls, QStringList{QString::fromLatin1(call)});
        }
    }

    // The window has the full player's seek and volume keys: Up and Down step the volume, Left and J skip back 10 seconds, Right and L forward 30, Shift with an arrow a minute, K plays or pauses as Space does, the Pause key only pauses, and Home and the digits go to a tenth of the item; with the focus on the timeline its arrows do the same
    void pictureInPictureKeysFollowTheFullPlayer()
    {
        PlayerStub stub;
        stub.volume = 50;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        const auto press = [&](Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
            stub.calls.clear();
            QTest::keyClick(pip, key, modifiers);
            return stub.calls;
        };
        QCOMPARE(press(Qt::Key_Up), QStringList{QStringLiteral("setVolume 55")});
        QCOMPARE(press(Qt::Key_Down), QStringList{QStringLiteral("setVolume 50")});
        QCOMPARE(press(Qt::Key_Left), QStringList{QStringLiteral("seekRelative -10")});
        QCOMPARE(press(Qt::Key_Right), QStringList{QStringLiteral("seekRelative 30")});
        QCOMPARE(press(Qt::Key_J), QStringList{QStringLiteral("seekRelative -10")});
        QCOMPARE(press(Qt::Key_L), QStringList{QStringLiteral("seekRelative 30")});
        QCOMPARE(press(Qt::Key_Left, Qt::ShiftModifier),
                 QStringList{QStringLiteral("seekRelative -60")});
        QCOMPARE(press(Qt::Key_Right, Qt::ShiftModifier),
                 QStringList{QStringLiteral("seekRelative 60")});
        QCOMPARE(press(Qt::Key_K), QStringList{QStringLiteral("togglePause")});
        QCOMPARE(press(Qt::Key_K), QStringList{QStringLiteral("togglePause")});
        QCOMPARE(press(Qt::Key_Home), QStringList{QStringLiteral("seek 0")});
        QCOMPARE(press(Qt::Key_3), QStringList{QStringLiteral("seek 1800000000")});
        QCOMPARE(press(Qt::Key_3, Qt::KeypadModifier),
                 QStringList{QStringLiteral("seek 1800000000")});
        QCOMPARE(press(Qt::Key_Pause), QStringList{QStringLiteral("pause")});
        QVERIFY(press(Qt::Key_Pause).isEmpty());
        // Held, Space and K do not toggle again at each repeat
        stub.calls.clear();
        for (const int key : {int(Qt::Key_Space), int(Qt::Key_K)}) {
            QKeyEvent held(QEvent::KeyPress, key, Qt::NoModifier, QString(), true);
            QCoreApplication::sendEvent(pip, &held);
            QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, QString(), true);
            QCoreApplication::sendEvent(pip, &release);
        }
        QVERIFY2(stub.calls.isEmpty(), qPrintable(stub.calls.join(QLatin1Char(','))));
        QQuickItem *timeline =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureTimeline"));
        QVERIFY(timeline);
        QTRY_VERIFY(timeline->isVisible());
        timeline->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(timeline->hasActiveFocus());
        QCOMPARE(press(Qt::Key_Right), QStringList{QStringLiteral("seekRelative 30")});
        QCOMPARE(press(Qt::Key_Left, Qt::ShiftModifier),
                 QStringList{QStringLiteral("seekRelative -60")});
        QCOMPARE(press(Qt::Key_Right, Qt::ShiftModifier),
                 QStringList{QStringLiteral("seekRelative 60")});
        QCOMPARE(press(Qt::Key_Up), QStringList{QStringLiteral("setVolume 55")});
        QCOMPARE(press(Qt::Key_Down), QStringList{QStringLiteral("setVolume 50")});
    }

    // A control that gives way to a smaller window hands the keyboard focus to Pause, so the keys never press a button that is out of sight
    void pictureInPictureFocusLeavesAControlThatGoes()
    {
        PlayerStub stub;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true)};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        const QQuickItem *pause =
            pictureInPictureItem(pip, QStringLiteral("pictureInPicturePauseButton"));
        QVERIFY(pause);
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        // Each control, shown at 22 by 14 grid units, with a size it goes at: one row, two rows too narrow for the slider, one row too low for the skips' icons
        const QList<std::pair<QString, QSize>> cases{
            {QStringLiteral("pictureInPictureSubtitlesButton"), QSize(22, 12)},
            {QStringLiteral("pictureInPictureVolumeSlider"), QSize(19, 14)},
            {QStringLiteral("pictureInPictureSkipForwardButton"), QSize(22, 9)},
        };
        for (const auto &[name, size] : cases) {
            const QSize full(unit * 22, unit * 14);
            pip->resize(full);
            QTRY_COMPARE(pip->size(), full);
            QQuickItem *control = pictureInPictureItem(pip, name);
            QVERIFY(control);
            QTRY_VERIFY(control->isVisible());
            control->forceActiveFocus(Qt::TabFocusReason);
            QTRY_VERIFY(control->hasActiveFocus());
            const QSize smaller(unit * size.width(), unit * size.height());
            pip->resize(smaller);
            QTRY_COMPARE(pip->size(), smaller);
            QTRY_VERIFY(!control->isVisible());
            QTRY_VERIFY2(pause->hasActiveFocus(), qPrintable(name));
        }
    }

    // In a window of two rows wide enough, an item with chapters has the full player's chapter steps around the skips, the next one off in the last chapter, and Page Up and Page Down as theirs; and Audio opens above its button with the tracks only, the current one checked, without the full player's Night Mode
    void pictureInPictureStepsTheChaptersAndPicksAnAudioTrack()
    {
        PlayerStub stub;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        stub.positionTicks = 60 * 10000000LL;
        stub.chapters = {playerChapter(QStringLiteral("Opening"), 0, QStringLiteral("00:00")),
                         playerChapter(QStringLiteral("Heist"), 300, QStringLiteral("05:00")),
                         playerChapter(QStringLiteral("Ending"), 450, QStringLiteral("07:30"))};
        stub.audioTracks = {subtitleTrack(1, QStringLiteral("English"), true),
                            subtitleTrack(2, QStringLiteral("Italian"), false)};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 24, 14);
        QVERIFY(pip);
        QQuickItem *previous =
            pictureInPictureItem(pip, QStringLiteral("pictureInPicturePreviousChapterButton"));
        QQuickItem *next =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureNextChapterButton"));
        QVERIFY(previous && next);
        QTRY_VERIFY(previous->isVisible() && next->isVisible());
        QCOMPARE(previous->property("text").toString(), QStringLiteral("Previous Chapter"));
        QCOMPARE(next->property("text").toString(), QStringLiteral("Next Chapter"));
        stub.calls.clear();
        QVERIFY(clickPictureInPictureControl(
            pip, QStringLiteral("pictureInPicturePreviousChapterButton")));
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureNextChapterButton")));
        QTRY_COMPARE(stub.calls, QStringList({QStringLiteral("stepChapter -1"),
                                              QStringLiteral("stepChapter 1")}));
        // Page Up and Page Down, as in the full player
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_PageUp);
        QTest::keyClick(pip, Qt::Key_PageDown);
        QTRY_COMPARE(stub.calls, QStringList({QStringLiteral("stepChapter 1"),
                                              QStringLiteral("stepChapter -1")}));
        stub.positionTicks = 460 * 10000000LL;
        Q_EMIT stub.changed();
        QTRY_VERIFY(!next->isEnabled());
        QVERIFY(previous->isEnabled());
        // An item without chapters has none
        stub.chapters.clear();
        Q_EMIT stub.chaptersChanged();
        QTRY_VERIFY(!previous->isVisible() && !next->isVisible());

        QObject *menu = pip->findChild<QObject *>(QStringLiteral("pictureInPictureAudioMenu"));
        QQuickItem *button =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureAudioButton"));
        QVERIFY(menu && button);
        QCOMPARE(button->property("text").toString(), QStringLiteral("Audio"));
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureAudioButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        const QList<QQuickItem *> entries = Ui::entriesOf(menu);
        QCOMPARE(entries.size(), 2);
        QCOMPARE(entries.at(0)->property("plainText").toString(), QStringLiteral("English"));
        QVERIFY(entries.at(0)->property("checked").toBool());
        QCOMPARE(entries.at(1)->property("plainText").toString(), QStringLiteral("Italian"));
        QTRY_VERIFY2(popupProblem(menu, button, pip, true).isEmpty(),
                     qPrintable(popupProblem(menu, button, pip, true)));
        stub.calls.clear();
        QVERIFY(QMetaObject::invokeMethod(entries.at(1), "click"));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("selectAudioTrack 2")));
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        stub.audioTracks.clear();
        Q_EMIT stub.changed();
        QTRY_VERIFY(!button->isEnabled());
    }

    // In a window of two rows, Subtitles opens above its button and inside the window, with Off and the tracks only, the current one checked; a pick goes to the player, and without tracks there is nothing to open
    void pictureInPictureSubtitlesMenuPicksATrack()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        const QString longName = QStringLiteral(
            "English - Commentary by the director and the director of photography - SUBRIP");
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true),
                               subtitleTrack(4, longName, false)};
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        QObject *menu = pip->findChild<QObject *>(QStringLiteral("pictureInPictureSubtitlesMenu"));
        QQuickItem *button =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSubtitlesButton"));
        QVERIFY(menu && button);
        QCOMPARE(button->property("text").toString(), QStringLiteral("Subtitles"));
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSubtitlesButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        const QList<QQuickItem *> entries = Ui::entriesOf(menu);
        QCOMPARE(entries.size(), 3);
        QCOMPARE(entries.at(0)->objectName(), QStringLiteral("pictureInPictureSubtitlesOff"));
        QVERIFY(!entries.at(0)->property("checked").toBool());
        QCOMPARE(entries.at(1)->property("plainText").toString(), QStringLiteral("English"));
        QVERIFY(entries.at(1)->property("checked").toBool());
        QCOMPARE(entries.at(2)->property("plainText").toString(), longName);
        // The full player's other choices stay there
        for (const QString &name : {QStringLiteral("pictureInPictureSecondarySubtitlesMenu"),
                                    QStringLiteral("pictureInPictureAddFile"),
                                    QStringLiteral("pictureInPictureSearchOnline")})
            QVERIFY2(!pip->findChild<QObject *>(name), qPrintable(name));
        // Above its button and inside the window, the long name cut to it
        QTRY_VERIFY2(popupProblem(menu, button, pip, true).isEmpty(),
                     qPrintable(popupProblem(menu, button, pip, true)));
        stub.calls.clear();
        QVERIFY(QMetaObject::invokeMethod(entries.at(2), "click"));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("selectSubtitleTrack 4")));
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSubtitlesButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(Ui::entriesOf(menu).at(0), "click"));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("selectSubtitleTrack 0")));
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        stub.subtitleTracks.clear();
        Q_EMIT stub.changed();
        QTRY_VERIFY(!button->isEnabled());
    }

    // Playback Speed offers the full player's speeds, with the player's own one among them when it is no step, and sets the one picked; a SyncPlay group plays at its own pace
    void pictureInPictureSpeedMenuOffersThePlayerSpeeds()
    {
        PlayerStub stub;
        stub.rate = 1.1;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        QObject *menu = pip->findChild<QObject *>(QStringLiteral("pictureInPictureSpeedMenu"));
        QQuickItem *button =
            pictureInPictureItem(pip, QStringLiteral("pictureInPictureSpeedButton"));
        QVERIFY(menu && button);
        QCOMPARE(button->property("text").toString(), QStringLiteral("Playback Speed"));
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSpeedButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        QTRY_VERIFY2(popupProblem(menu, button, pip, true).isEmpty(),
                     qPrintable(popupProblem(menu, button, pip, true)));
        QStringList texts;
        QString checked;
        for (const QQuickItem *entry : Ui::entriesOf(menu)) {
            texts << entry->property("text").toString();
            if (entry->property("checked").toBool())
                checked = texts.constLast();
        }
        QCOMPARE(
            texts,
            QStringList({QStringLiteral("0.5×"), QStringLiteral("0.75×"), QStringLiteral("1×"),
                         QStringLiteral("1.1×"), QStringLiteral("1.25×"), QStringLiteral("1.5×"),
                         QStringLiteral("2×"), QStringLiteral("3×"), QStringLiteral("4×")}));
        QCOMPARE(checked, QStringLiteral("1.1×"));
        stub.calls.clear();
        QVERIFY(QMetaObject::invokeMethod(Ui::entriesOf(menu).at(5), "click"));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("setRate 1.5")));
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        // In the lowest window with the menu, a checked speed past the room above the button is scrolled to
        stub.rate = 4;
        Q_EMIT stub.changed();
        const QSize low(unit * 22, unit * 13);
        pip->resize(low);
        QTRY_COMPARE(pip->size(), low);
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSpeedButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        const QQuickItem *fastest = Ui::entriesOf(menu).constLast();
        QVERIFY(fastest->property("checked").toBool());
        QTRY_VERIFY2(
            popupRect(menu).contains(sceneRect(fastest).center()),
            qPrintable(
                QStringLiteral("%1 in %2").arg(sceneRect(fastest).y()).arg(popupRect(menu).y())));
        QTest::keyClick(pip, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(syncPlayJoined(ui));
        QTRY_VERIFY(!button->isEnabled());
        ui.syncPlay.leaveGroup();
        QTRY_VERIFY(button->isEnabled());
    }

    // An open menu keeps the controls up; closed, the window has the keys again, so Space pauses; a window that gets too low for two rows closes it with its button
    void pictureInPictureMenusKeepTheControlsUpAndGoWithTheSecondRow()
    {
        PlayerStub stub;
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true)};
        stub.audioTracks = {subtitleTrack(1, QStringLiteral("English"), true)};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        QObject *menu = pip->findChild<QObject *>(QStringLiteral("pictureInPictureSubtitlesMenu"));
        QVERIFY(menu);
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSubtitlesButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(pip->property("menuOpen").toBool());
        QVERIFY(pip->property("controlsShown").toBool());
        QTest::keyClick(pip, Qt::Key_Escape);
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Space);
        QTRY_COMPARE(stub.calls.count(QStringLiteral("togglePause")), 1);
        QVERIFY(
            clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSubtitlesButton")));
        QTRY_VERIFY(menu->property("opened").toBool());
        const int unit = pip->property("minimumShapeWidth").toInt() / 16;
        const QSize low(unit * 22, unit * 12);
        pip->resize(low);
        QTRY_COMPARE(pip->size(), low);
        // Gone only once its exit is over: until then it takes the next press
        QTRY_VERIFY(!menu->property("visible").toBool());
        QVERIFY(!pictureInPictureItem(pip, QStringLiteral("pictureInPictureSubtitlesButton"))
                     ->isVisible());
        // Speed goes the same way
        const QSize high(unit * 22, unit * 14);
        pip->resize(high);
        QTRY_COMPARE(pip->size(), high);
        QObject *speed = pip->findChild<QObject *>(QStringLiteral("pictureInPictureSpeedMenu"));
        QVERIFY(speed);
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureSpeedButton")));
        QTRY_VERIFY(speed->property("opened").toBool());
        pip->resize(low);
        QTRY_COMPARE(pip->size(), low);
        QTRY_VERIFY(!speed->property("visible").toBool());
        // Audio goes the same way, and keeps the controls up while open
        pip->resize(high);
        QTRY_COMPARE(pip->size(), high);
        QObject *audio = pip->findChild<QObject *>(QStringLiteral("pictureInPictureAudioMenu"));
        QVERIFY(audio);
        QVERIFY(clickPictureInPictureControl(pip, QStringLiteral("pictureInPictureAudioButton")));
        QTRY_VERIFY(audio->property("opened").toBool());
        QVERIFY(pip->property("menuOpen").toBool());
        pip->resize(low);
        QTRY_COMPARE(pip->size(), low);
        QTRY_VERIFY(!audio->property("visible").toBool());
    }

    void pictureInPictureMenuClosesFromItsButton_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("audio") << QStringLiteral("Audio");
        QTest::newRow("subtitles") << QStringLiteral("Subtitles");
        QTest::newRow("speed") << QStringLiteral("Speed");
    }

    // A second click on the button closes its menu, which a press would close for the click to open it again; the window has the keys again
    void pictureInPictureMenuClosesFromItsButton()
    {
        QFETCH(QString, name);
        PlayerStub stub;
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true)};
        stub.audioTracks = {subtitleTrack(1, QStringLiteral("English"), true)};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        QObject *menu =
            pip->findChild<QObject *>(QStringLiteral("pictureInPicture%1Menu").arg(name));
        const QString button = QStringLiteral("pictureInPicture%1Button").arg(name);
        QVERIFY(menu);
        QVERIFY(clickPictureInPictureControl(pip, button));
        QTRY_VERIFY(menu->property("opened").toBool());
        const QQuickItem *control = pictureInPictureItem(pip, button);
        QVERIFY(control);
        clickHeldPastPopup(pip, control, menu);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTest::qWait(400);
        QVERIFY(!menu->property("visible").toBool());
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Space);
        QTRY_COMPARE(stub.calls.count(QStringLiteral("togglePause")), 1);
        QVERIFY(clickPictureInPictureControl(pip, button));
        QTRY_VERIFY(menu->property("opened").toBool());
    }

    void pictureInPictureMenuOpenedFromTheOtherKeepsTheKeys_data()
    {
        QTest::addColumn<QString>("first");
        QTest::addColumn<QString>("second");
        QTest::newRow("subtitles, then speed")
            << QStringLiteral("Subtitles") << QStringLiteral("Speed");
        QTest::newRow("audio, then subtitles")
            << QStringLiteral("Audio") << QStringLiteral("Subtitles");
        QTest::newRow("speed, then audio") << QStringLiteral("Speed") << QStringLiteral("Audio");
    }

    // One menu opened while another closes keeps the keys: Down moves in it and changes neither the position nor the volume
    void pictureInPictureMenuOpenedFromTheOtherKeepsTheKeys()
    {
        QFETCH(QString, first);
        QFETCH(QString, second);
        PlayerStub stub;
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true)};
        stub.audioTracks = {subtitleTrack(1, QStringLiteral("English"), true)};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 22, 14);
        QVERIFY(pip);
        QObject *opened =
            pip->findChild<QObject *>(QStringLiteral("pictureInPicture%1Menu").arg(first));
        QObject *next =
            pip->findChild<QObject *>(QStringLiteral("pictureInPicture%1Menu").arg(second));
        QQuickItem *button =
            pictureInPictureItem(pip, QStringLiteral("pictureInPicture%1Button").arg(second));
        QVERIFY(opened && next && button);
        QVERIFY(clickPictureInPictureControl(
            pip, QStringLiteral("pictureInPicture%1Button").arg(first)));
        QTRY_VERIFY(opened->property("opened").toBool());
        // Straight from one menu to the other, without waiting for the first to go
        QVERIFY(QMetaObject::invokeMethod(opened, "close"));
        QVERIFY(QMetaObject::invokeMethod(button, "click"));
        QTRY_VERIFY(next->property("opened").toBool());
        QTRY_VERIFY(!opened->property("visible").toBool());
        // Past the first one's closing, the keys are still the open menu's
        QTest::qWait(100);
        stub.calls.clear();
        QTest::keyClick(pip, Qt::Key_Down);
        QTest::qWait(100);
        QVERIFY2(stub.calls.filter(QStringLiteral("seekRelative")).isEmpty()
                     && stub.calls.filter(QStringLiteral("setVolume")).isEmpty(),
                 qPrintable(stub.calls.join(u' ')));
        QVERIFY(next->property("opened").toBool());
    }

    void pictureInPictureTabFollowsTheShownOrder_data()
    {
        QTest::addColumn<int>("height");
        QTest::addColumn<QStringList>("order");
        QTest::newRow("one row") << 11
                                 << QStringList{QStringLiteral("pictureInPictureBackButton"),
                                                QStringLiteral("pictureInPictureCloseButton"),
                                                QStringLiteral("pictureInPictureSkipBackButton"),
                                                QStringLiteral("pictureInPicturePauseButton"),
                                                QStringLiteral("pictureInPictureSkipForwardButton"),
                                                QStringLiteral("pictureInPictureMuteButton"),
                                                QStringLiteral("pictureInPictureTimeline")};
        QTest::newRow("two rows") << 14
                                  << QStringList{
                                         QStringLiteral("pictureInPictureBackButton"),
                                         QStringLiteral("pictureInPictureCloseButton"),
                                         QStringLiteral("pictureInPictureTimeline"),
                                         QStringLiteral("pictureInPicturePreviousChapterButton"),
                                         QStringLiteral("pictureInPictureSkipBackButton"),
                                         QStringLiteral("pictureInPicturePauseButton"),
                                         QStringLiteral("pictureInPictureSkipForwardButton"),
                                         QStringLiteral("pictureInPictureNextChapterButton"),
                                         QStringLiteral("pictureInPictureMuteButton"),
                                         QStringLiteral("pictureInPictureVolumeSlider"),
                                         QStringLiteral("pictureInPictureAudioButton"),
                                         QStringLiteral("pictureInPictureSubtitlesButton"),
                                         QStringLiteral("pictureInPictureSpeedButton")};
    }

    // Tab goes through the controls in the order they show: in one row the timeline comes after the buttons, in two rows, with the chapter steps of an item with chapters, before them
    void pictureInPictureTabFollowsTheShownOrder()
    {
        QFETCH(int, height);
        QFETCH(QStringList, order);
        PlayerStub stub;
        stub.canSeek = true;
        stub.durationTicks = 600 * 10000000LL;
        stub.subtitleTracks = {subtitleTrack(3, QStringLiteral("English"), true)};
        stub.audioTracks = {subtitleTrack(1, QStringLiteral("English"), true)};
        stub.chapters = {playerChapter(QStringLiteral("Opening"), 0, QStringLiteral("00:00")),
                         playerChapter(QStringLiteral("Ending"), 300, QStringLiteral("05:00"))};
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = pipOfSize(ui, stub, 24, height);
        QVERIFY(pip);
        QStringList reached;
        for (int i = 0; i < 2 * order.size() + 2; ++i) {
            QTest::keyClick(pip, Qt::Key_Tab);
            const QQuickItem *focused = pip->activeFocusItem();
            const QString name = focused ? focused->objectName() : QString();
            if (name.isEmpty() || reached.contains(name)) {
                if (reached.size() >= order.size())
                    break;
                continue;
            }
            reached << name;
        }
        // The chain loops: start it where the window starts it
        const qsizetype first = reached.indexOf(order.constFirst());
        QVERIFY2(first >= 0, qPrintable(reached.join(u' ')));
        QStringList fromBack = reached.mid(first) + reached.mid(0, first);
        QCOMPARE(fromBack.join(u' '), order.join(u' '));
    }

    // A playback that fails in its own window comes back to the full player with its error, as from the mini player
    void pictureInPictureFailureReturnsToTheFullPlayer()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        stub.active = false;
        stub.errorText = QStringLiteral("The video could not be opened. Try again.");
        Q_EMIT stub.changed();
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QTRY_COMPARE(ui.currentDetails()->objectName(), QStringLiteral("playerPage"));
        QTRY_VERIFY(ui.showsText(stub.errorText));
        QTRY_VERIFY(pipGuard.isNull());
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    // The window that could not create a render context gives the video back to the full player, playing on
    void pictureInPictureRendererFailureReturnsToTheFullPlayer()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QQuickItem *video = pictureInPictureItem(pip, QStringLiteral("videoRenderer"));
        QVERIFY(video);
        QVERIFY(QMetaObject::invokeMethod(video, "rendererFailed"));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("full"));
        QTRY_COMPARE(video->window(), ui.window);
        QVERIFY(stub.active);
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    void pictureInPictureGoesOnSignOut()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        ui.controller.signOut();
        QTRY_VERIFY(ui.item(QStringLiteral("serversPage")) != nullptr);
        QTRY_VERIFY(pipGuard.isNull());
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
        QCOMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
    }

    // Back to the full player and straight into picture in picture again, before the window of the first visit is gone: the video ends in a window that stays
    void pictureInPictureCanBeEnteredAgainAtOnce()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QVERIFY(QMetaObject::invokeMethod(ui.window, "expandPlayer"));
        QVERIFY(QMetaObject::invokeMethod(ui.window, "enterPictureInPicture"));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("pip"));
        // A few turns later the window is still there and holds the video
        QTest::qWait(200);
        QQuickWindow *now = pictureInPictureWindow(ui);
        QVERIFY(now && now->isVisible());
        QVERIFY(pictureInPictureItem(now, QStringLiteral("videoRenderer")));
        QVERIFY(!stub.calls.contains(QStringLiteral("stop")));
    }

    // Offscreen there is no Wayland compositor: the picture-in-picture surface is not offered and the window stays an ordinary frameless one
    void thePictureInPictureSurfaceIsUnavailableOffscreen()
    {
        Kinefin::PipSurface surface;
        QVERIFY(!surface.available());
        QVERIFY(!surface.assign(nullptr));
        QWindow window;
        QVERIFY(!surface.assign(&window));
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip && pip->isVisible());
        QVERIFY(pip->width() >= pip->minimumWidth());
        QCOMPARE(pip->height(), qRound(pip->width() * 9.0 / 16.0));
    }

    // A stop from elsewhere (the remote, MPRIS) ends the playback and takes the window away
    void pictureInPictureGoesWithARemoteStop()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        QVERIFY(QMetaObject::invokeMethod(ui.window, "playerAction",
                                          Q_ARG(QVariant, QStringLiteral("stop"))));
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("stop")));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        QTRY_VERIFY(pipGuard.isNull());
        QTRY_VERIFY(ui.item(QStringLiteral("videoRenderer")) == nullptr);
    }

    void closingTheMainWindowClosesPictureInPicture()
    {
        PlayerStub stub;
        Ui ui(m_home->path());
        SKIP_IN_TV_LAYOUT(ui, "picture-in-picture is not offered in the TV layout");
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.signIn());
        QQuickWindow *pip = openPictureInPicture(ui, stub);
        QVERIFY(pip);
        QPointer<QQuickWindow> pipGuard(pip);
        ui.window->close();
        QTRY_VERIFY(stub.calls.contains(QStringLiteral("stop")));
        QTRY_VERIFY(pipGuard.isNull());
    }

    // Close Mini Player, pressed with the pad's Select, disables the dock with the mode: the focus goes to the page behind, so the next arrow has a target
    void tvClosingTheMiniPlayerKeepsPadFocus()
    {
        PlayerStub stub;
        Ui ui(m_home->path(), Kinefin::InterfaceLayout::Tv);
        ui.serveMovie();
        QVERIFY(ui.load());
        QVERIFY(ui.opensWindowOfWidth(1280, 720));
        QVERIFY(ui.signIn());
        QQuickItem *mini = openMiniPlayer(ui, stub);
        QVERIFY(mini);
        Kinefin::RemoteInputServer input(QString(), QStringLiteral("test"));
        input.setWindow(ui.window);
        QQuickItem *close = ui.item(QStringLiteral("miniPlayerCloseButton"));
        QVERIFY(close);
        close->forceActiveFocus(Qt::TabFocusReason);
        QVERIFY(close->hasActiveFocus());
        QVERIFY(input.dispatchKeycode(QStringLiteral("select")));
        QTRY_COMPARE(ui.window->property("playbackMode").toString(), QStringLiteral("none"));
        QTRY_VERIFY(!mini->isVisible());
        QQuickItem *page = ui.currentDetails();
        QVERIFY(page);
        QTRY_VERIFY(ui.window->activeFocusItem()
                    && (ui.window->activeFocusItem() == page
                        || page->isAncestorOf(ui.window->activeFocusItem())));
        // The arrows still move the focus
        QVERIFY(padFocus(ui.window));
        QVERIFY(input.dispatchKeycode(QStringLiteral("down")));
        QVERIFY(padFocus(ui.window));
    }
};

int main(int argc, char *argv[])
{
    return runUiTests<TestUiMiniPlayer>(argc, argv);
}
#include "moc_UiHarness.cpp"
#include "test_ui_mini_player.moc"
