// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// The player in a small frameless window of its own, over the other windows: the shell's video item sits in its slot while the mode is picture in picture. Closing it stops the playback, and a button at its leading corner gives the video back to the full player, as a browser's picture in picture does. An ApplicationWindow rather than a Window because the tooltips of the buttons need a popup overlay
Controls.ApplicationWindow {
    id: pip
    objectName: "pictureInPictureWindow"

    // The shell window: the mode, the player and the actions the controls call
    required property var shell
    readonly property var player: shell.player
    readonly property int skipBackSeconds: shell.connection.skipBackSeconds
    readonly property int skipForwardSeconds: shell.connection.skipForwardSeconds
    // The video item of the shell sits here while the window shows
    readonly property Item videoSlot: slot
    // The shape of the window: the video's, kept from the last one known since mpv has no size between two files, 16:9 until one is known; never wider than 3:1 nor taller than 3:4, which the controls need room for
    property real aspect: 16 / 9
    readonly property real videoAspect: player?.videoAspect ?? 0
    // The item's chapters, read from the player once per change rather than by each binding that needs them
    readonly property var chapters: player?.chapters ?? []
    function shapeOf(ratio) {
        return Math.max(3 / 4, Math.min(3, ratio));
    }
    onVideoAspectChanged: if (videoAspect > 0) aspect = shapeOf(videoAspect)
    readonly property bool mirrored: Application.layoutDirection === Qt.RightToLeft
    // The room between the boxes and the window's edges
    readonly property int edgeWidth: OsdMetrics.edge
    // The strips along the edges that resize the window: wider than that room, so they also take the outer rim of the boxes, as a window frame would
    readonly property int gripWidth: Kirigami.Units.mediumSpacing
    // The side of a button: the mini player's in a window of 12 grid units high and more, smaller in a lower one, as Firefox's picture in picture scales its own, down to 24 px with a 16 px icon (still a large enough target); the room around it on its panel is the mini player's
    readonly property int buttonSize: Math.max(Math.round(Kirigami.Units.gridUnit * 4 / 3), Math.min(OsdMetrics.buttonSize, Math.round(height * 0.15)))
    readonly property bool smallIcons: buttonSize < Kirigami.Units.gridUnit * 1.5
    readonly property int iconSize: smallIcons ? Kirigami.Units.iconSizes.small : Kirigami.Units.iconSizes.smallMedium
    readonly property int panelPadding: OsdMetrics.panelPadding
    readonly property int panelSize: buttonSize + panelPadding * 2
    readonly property string volumeIcon: {
        const volume = player?.volume ?? 100;
        return player?.muted || volume === 0 ? "audio-volume-muted" : volume < 34 ? "audio-volume-low" : volume < 67 ? "audio-volume-medium" : "audio-volume-high";
    }
    // The controls follow the window's size, as in Firefox's picture in picture; the rules read the window, which no control sizes, so they never loop. From 13 grid units high the timeline and the time take a thin row of their own above the buttons, which then have the full player's controls without its extras and the height for six speeds above their button; lower, one row covers less of the picture
    readonly property bool twoRows: height >= Kirigami.Units.gridUnit * 13
    // The row of the timeline: its groove and handle need no button's height
    readonly property int timelineRowHeight: Math.round(Kirigami.Units.gridUnit * 1.1)
    // The total time next to the elapsed one only where the timeline keeps room beside them: in a narrower window of one row the time is the elapsed one alone
    readonly property bool totalTimeShown: twoRows || width >= Kirigami.Units.gridUnit * 20
    // In one row, from these widths the skips beside Pause, with the buttons large enough for the number of their icons to read; the arrow keys and the speaker stay
    readonly property bool skipsShown: twoRows || (!smallIcons && width >= Kirigami.Units.gridUnit * 22)
    // In the second row only: beside the timeline of one row a second slider reads as part of it
    readonly property bool volumeShown: twoRows && width >= Kirigami.Units.gridUnit * 20
    // The chapter steps around the skips, as in the full player, where the second row has room for them beside the volume slider
    readonly property bool chapterButtonsShown: twoRows && chapters.length > 0 && width >= Kirigami.Units.gridUnit * 24
    readonly property bool menuOpen: audioMenu.opened || subtitlesMenu.opened || speedMenu.opened
    // The menus go with their buttons
    onTwoRowsChanged: {
        if (!twoRows) {
            audioMenu.close();
            subtitlesMenu.close();
            speedMenu.close();
        }
        Qt.callLater(pip.keepFocusShown);
    }
    onSkipsShownChanged: Qt.callLater(pip.keepFocusShown)
    onVolumeShownChanged: Qt.callLater(pip.keepFocusShown)
    onChapterButtonsShownChanged: Qt.callLater(pip.keepFocusShown)
    // A control that gives way keeps the keyboard focus it had, where the keys would press it unseen: the focus goes to Pause, which every size shows
    function keepFocusShown() {
        const item = pip.activeFocusItem;
        if (item && item !== keys && !item.visible)
            playButton.forceActiveFocus(Qt.TabFocusReason);
    }
    // A menu cut to the room above its button shows its checked entry, which may be past the cut
    function showChecked(menu) {
        for (let index = 0; index < menu.count; ++index) {
            if (menu.itemAt(index)?.checked) {
                menu.contentItem?.positionViewAtIndex?.(index, ListView.Contain);
                return;
            }
        }
    }
    // Set by a touch tap that found the controls hidden: they show for a while, as on the mini player
    property bool touchRevealed: false
    // Set while the pointer moves over the window and for 3 s after its last move, a key or the wheel, as the full player's bars: a pointer parked on the picture lets the controls go
    property bool awake: false
    // The pointer on a box of the shown controls keeps them, moving or not; parked there while they are hidden, it does not bring them back
    readonly property bool pointerOnBox: hover.hovered && (backButton.hovered || closeButton.hovered || bottomHover.hovered)
    // The controls show while the pointer moves, after a touch tap, while the keyboard is on one of them, while the timeline is dragged, while a menu is open and while the playback is paused, as in the full player
    readonly property bool controlsShown: touchRevealed || awake || menuOpen || (player?.paused ?? false) || timeline.pressed || volumeSlider.pressed || backButton.visualFocus || closeButton.visualFocus || previousChapterButton.visualFocus || skipBackButton.visualFocus || playButton.visualFocus || skipForwardButton.visualFocus || nextChapterButton.visualFocus || muteButton.visualFocus || volumeSlider.visualFocus || audioButton.visualFocus || subtitlesButton.visualFocus || speedButton.visualFocus || timeline.visualFocus
    function reveal() {
        touchRevealed = true;
        revealTimer.restart();
    }
    // A control, a key or the wheel used wakes the controls as a move of the pointer does, so what it changed shows; while the touch reveal is up it keeps it up for its full time again
    function touched() {
        awake = true;
        idleTimer.restart();
        if (touchRevealed)
            revealTimer.restart();
    }
    // With the slider out of sight, a short percentage in the middle of the picture says where the volume stands, as in the full player
    function stepVolume(steps) {
        touched();
        shell.stepVolume(steps);
        if (!volumeShown)
            volumeNoticeTimer.restart();
    }
    // A closed menu gives the keys back to the window, so Space pauses again instead of pressing the button that opened it; to another menu when that one opened while this one was closing, which left it without them
    function menuClosed() {
        touched();
        const open = [audioMenu, subtitlesMenu, speedMenu].find(menu => menu.visible);
        if (open)
            open.forceActiveFocus(Qt.PopupFocusReason);
        else
            keys.forceActiveFocus(Qt.PopupFocusReason);
    }
    function stepChapter(step) {
        touched();
        player?.stepChapter(step);
    }
    // Back to the full player, which takes the video and plays on; when it cannot (no session left to show it in) the playback ends with the window
    function returnToPlayer() {
        shell.expandPlayer();
        if (shell.playbackMode === "pip")
            shell.stopPlayback();
    }
    function seekRelative(seconds) {
        touched();
        if (player?.canSeek)
            player.seekRelative(seconds);
    }
    // Home and the digits, as in the full player: that many tenths of the item, 0 being its start
    function seekToTenths(tenths) {
        touched();
        if (player?.canSeek && (tenths === 0 || player.durationTicks > 0))
            timeline.seekTo(player.durationTicks / 10000000 * tenths / 10);
    }

    // Not transient, or minimising the main window would take this one with it
    transientParent: null
    // No frame: the window moves by a drag on the video and resizes from its edges. Staying on top is a no-op on Wayland, honoured on X11
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    // Shown once the picture-in-picture role is settled
    visible: false
    color: "black"
    readonly property int minimumShapeWidth: Kirigami.Units.gridUnit * 16
    // With the compositor's surface the least width is the surface's own: a minimum of the window itself would be kept even where it is past the compositor's bounds
    minimumWidth: pipSurface.available ? 0 : pip.minimumShapeWidth
    minimumHeight: pipSurface.available ? 0 : Math.round(pip.minimumShapeWidth / pip.aspect)
    title: pip.player?.title || KI18n.i18n("Now Playing")

    // Closing the window, from its own X or the window manager, stops the playback, which takes the window with it. A window the shell already gave up closes
    onClosing: close => {
        if (shell.playbackMode !== "pip")
            return;
        close.accepted = false;
        shell.stopPlayback();
    }

    // KWin's picture-in-picture surface, where the compositor offers it: it keeps the window above the others and places, moves and resizes it. The role is given before the window first shows; elsewhere the window stays an ordinary frameless one
    PipSurface {
        id: pipSurface
        aspectRatio: pip.aspect
        minimumWidth: pip.minimumShapeWidth
        // The mini player's shadow has the same values (MiniPlayer.qml)
        shadowSize: Kirigami.Units.gridUnit
        shadowYOffset: Kirigami.Units.smallSpacing
        shadowOpacity: 0.45
    }
    // The size is set once, not bound: after the first configure only the compositor sizes the window, and a size the window set itself past its bounds would end the connection
    Component.onCompleted: {
        if (pip.videoAspect > 0)
            pip.aspect = pip.shapeOf(pip.videoAspect);
        pip.width = Math.round(Math.max(Screen.width * 0.3, pip.minimumShapeWidth));
        pip.height = Math.round(pip.width / pip.aspect);
        pipSurface.assign(pip);
        pip.visible = true;
    }

    Shortcut {
        sequences: ["Ctrl+Shift+P"]
        onActivated: pip.returnToPlayer()
    }
    // Quit works from here as from the main window, which stops the playback on its way
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: pip.shell.close()
    }
    Timer {
        id: revealTimer
        objectName: "pictureInPictureRevealTimer"
        interval: 4000
        onTriggered: pip.touchRevealed = false
    }
    Timer {
        id: idleTimer
        objectName: "pictureInPictureIdleTimer"
        interval: 3000
        onTriggered: {
            if (pip.pointerOnBox)
                restart();
            else
                pip.awake = false;
        }
    }

    // A strip along an edge or a corner that starts the window manager's resize, as the frame would
    component ResizeArea: MouseArea {
        id: area
        required property int edges
        readonly property bool diagonal: (area.edges & (Qt.LeftEdge | Qt.RightEdge)) && (area.edges & (Qt.TopEdge | Qt.BottomEdge))
        width: pip.gripWidth
        height: pip.gripWidth
        hoverEnabled: true
        cursorShape: !area.diagonal ? ((area.edges & (Qt.LeftEdge | Qt.RightEdge)) ? Qt.SizeHorCursor : Qt.SizeVerCursor)
                     : (area.edges === (Qt.TopEdge | Qt.LeftEdge) || area.edges === (Qt.BottomEdge | Qt.RightEdge)) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
        onPressed: pip.startSystemResize(area.edges)
    }

    // A click on a panel of the controls is not a click on the video
    component PipPanel: OsdBox {
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }
    }
    component PipButton: OsdButton {
        implicitWidth: pip.buttonSize
        implicitHeight: pip.buttonSize
        icon.width: pip.iconSize
        icon.height: pip.iconSize
    }

    Item {
        id: keys
        anchors.fill: parent
        focus: true
        // The full player's transport keys: Space and K play or pause, the Pause key only pauses, Left, Right, J and L skip by the lengths of the web client's playback settings and Shift with Left or Right a minute, Home and the digits jump, Page Up and Page Down step the chapters, M mutes, Up, Down, plus and minus step the volume
        Keys.onSpacePressed: event => {
            if (!event.isAutoRepeat)
                pip.shell.playerAction("playpause");
        }
        Keys.onPressed: event => {
            // A combination with Ctrl, Alt or Meta does nothing here, as in the full player, where those belong to the window's shortcuts
            if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                return;
            const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
            // As in the full player, a held key repeats the seeks and the volume steps only
            switch (event.key) {
            case Qt.Key_K:
                if (!event.isAutoRepeat)
                    pip.shell.playerAction("playpause");
                break;
            case Qt.Key_Pause:
                if (!event.isAutoRepeat)
                    pip.shell.playerAction("pause");
                break;
            case Qt.Key_M:
                if (event.isAutoRepeat)
                    break;
                pip.touched();
                pip.shell.playerAction("togglemute");
                break;
            case Qt.Key_Plus:
            case Qt.Key_Equal:
            case Qt.Key_Up: pip.stepVolume(1); break;
            case Qt.Key_Minus:
            case Qt.Key_Down: pip.stepVolume(-1); break;
            case Qt.Key_Left: pip.seekRelative(shift ? -60 : -pip.skipBackSeconds); break;
            case Qt.Key_Right: pip.seekRelative(shift ? 60 : pip.skipForwardSeconds); break;
            case Qt.Key_J: pip.seekRelative(-pip.skipBackSeconds); break;
            // Shift+L loops the marked part in the full player, which keeps the clip keys
            case Qt.Key_L:
                if (shift)
                    return;
                pip.seekRelative(pip.skipForwardSeconds);
                break;
            case Qt.Key_Home:
                if (!event.isAutoRepeat)
                    pip.seekToTenths(0);
                break;
            // As mpv's own keys: Page Up goes on to the next chapter
            case Qt.Key_PageUp: pip.stepChapter(1); break;
            case Qt.Key_PageDown: pip.stepChapter(-1); break;
            // The digits of the top row and of the keypad
            default:
                if (event.key < Qt.Key_0 || event.key > Qt.Key_9)
                    return;
                if (!event.isAutoRepeat)
                    pip.seekToTenths(event.key - Qt.Key_0);
                break;
            }
            event.accepted = true;
        }

        Item {
            id: slot
            objectName: "pictureInPictureVideoSlot"
            anchors.fill: parent
            // A click never pauses, as on the mini player: the button of the panel and Space do; a double click returns to the full player, and a touch tap only shows the controls
            TapHandler {
                id: videoTap
                objectName: "pictureInPictureTap"
                onTapped: (eventPoint, button) => {
                    if (eventPoint.device.type === PointerDevice.TouchScreen)
                        pip.reveal();
                }
                onDoubleTapped: (eventPoint, button) => {
                    if (eventPoint.device.type !== PointerDevice.TouchScreen)
                        pip.returnToPlayer();
                }
            }
            // A drag on the video moves the window; a click stays a click
            DragHandler {
                objectName: "pictureInPictureMove"
                target: null
                onActiveChanged: {
                    if (active)
                        pip.startSystemMove();
                }
            }
        }
        HoverHandler {
            id: hover
            objectName: "pictureInPicturePointer"
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            property point lastPosition: Qt.point(-1, -1)
            // Only a move wakes the controls: the handler also reports a pointer that did not move
            onPointChanged: {
                if (point.scenePosition.x === lastPosition.x && point.scenePosition.y === lastPosition.y)
                    return;
                lastPosition = point.scenePosition;
                pip.awake = true;
                idleTimer.restart();
            }
            onHoveredChanged: if (!hovered) {
                pip.awake = false;
                lastPosition = Qt.point(-1, -1);
            }
        }
        // The wheel anywhere over the window steps the volume, as in the full player
        VolumeWheel {
            objectName: "pictureInPictureWheel"
            anchors.fill: parent
            onStepped: steps => pip.stepVolume(steps)
        }

        // The controls stay in the focus chain while hidden, so Tab reaches them and shows them
        Item {
            id: osd
            objectName: "pictureInPictureOsd"
            anchors.fill: parent
            opacity: pip.controlsShown ? 1 : 0
            Kirigami.Theme.colorSet: Kirigami.Theme.Window
            Kirigami.Theme.inherit: false
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }

            // The way back to the full player at the leading corner and the X at the trailing one, mirrored in right-to-left, each a box that is the button itself
            RowLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: pip.edgeWidth
                layoutDirection: pip.mirrored ? Qt.RightToLeft : Qt.LeftToRight
                PipButton {
                    id: backButton
                    objectName: "pictureInPictureBackButton"
                    Layout.preferredWidth: pip.panelSize
                    Layout.preferredHeight: pip.panelSize
                    icon.name: "window-restore-pip"
                    text: KI18n.i18nc("@action:button gives the video back to the full player, which plays on", "Back to Player")
                    background: OsdBox { control: backButton }
                    onClicked: pip.returnToPlayer()
                }
                Item { Layout.fillWidth: true }
                PipButton {
                    id: closeButton
                    objectName: "pictureInPictureCloseButton"
                    Layout.preferredWidth: pip.panelSize
                    Layout.preferredHeight: pip.panelSize
                    icon.name: "window-close"
                    text: KI18n.i18nc("@action:button stops the playback and closes the picture-in-picture window", "Stop Playback and Close")
                    Accessible.name: text
                    background: OsdBox { control: closeButton }
                    onClicked: pip.close()
                }
            }

            PipPanel {
                id: bottomPanel
                objectName: "pictureInPictureBottomPanel"
                HoverHandler {
                    id: bottomHover
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                }
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: pip.edgeWidth
                height: pip.twoRows ? pip.buttonSize + pip.timelineRowHeight + Kirigami.Units.smallSpacing + pip.panelPadding * 2 : pip.panelSize
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: pip.panelPadding
                    spacing: Kirigami.Units.smallSpacing
                    // The timeline and the time above the buttons, in a window high enough for two rows
                    RowLayout {
                        id: timelineRow
                        visible: pip.twoRows
                        Layout.fillWidth: true
                        Layout.preferredHeight: pip.timelineRowHeight
                        Layout.maximumHeight: pip.timelineRowHeight
                        spacing: Kirigami.Units.smallSpacing
                    }
                    RowLayout {
                        id: controls
                        objectName: "pictureInPictureControlRow"
                        Layout.fillWidth: true
                        Layout.preferredHeight: pip.buttonSize
                        spacing: Kirigami.Units.smallSpacing
                        PipButton {
                            id: previousChapterButton
                            objectName: "pictureInPicturePreviousChapterButton"
                            visible: pip.chapterButtonsShown
                            // As the full player's: a step is a seek, and the icon is not media-seek-backward, which is Rewind in the remote sessions
                            enabled: !!pip.player?.canSeek
                            icon.name: "go-previous-skip"
                            text: KI18n.i18nc("@action:button", "Previous Chapter")
                            onClicked: pip.stepChapter(-1)
                        }
                        PipButton {
                            id: skipBackButton
                            objectName: "pictureInPictureSkipBackButton"
                            visible: pip.skipsShown
                            text: PlaybackText.skipBackText(pip.skipBackSeconds)
                            // Breeze has no icon for a step in time: its media-seek pair reads as the previous and next item
                            icon.name: PlaybackText.skipBackIcon(pip.skipBackSeconds)
                            enabled: !!pip.player?.canSeek
                            onClicked: pip.seekRelative(-pip.skipBackSeconds)
                        }
                        PipButton {
                            id: playButton
                            objectName: "pictureInPicturePauseButton"
                            text: pip.player?.paused ? KI18n.i18n("Resume") : KI18n.i18n("Pause")
                            icon.name: pip.player?.paused ? "media-playback-start" : "media-playback-pause"
                            enabled: !!pip.player?.active && !pip.player.loading
                            onClicked: {
                                pip.touched();
                                pip.shell.playerAction("playpause");
                            }
                        }
                        PipButton {
                            id: skipForwardButton
                            objectName: "pictureInPictureSkipForwardButton"
                            visible: pip.skipsShown
                            text: PlaybackText.skipForwardText(pip.skipForwardSeconds)
                            icon.name: PlaybackText.skipForwardIcon(pip.skipForwardSeconds)
                            enabled: !!pip.player?.canSeek
                            onClicked: pip.seekRelative(pip.skipForwardSeconds)
                        }
                        PipButton {
                            id: nextChapterButton
                            objectName: "pictureInPictureNextChapterButton"
                            visible: pip.chapterButtonsShown
                            // The last chapter has none after it, one second early as in the full player's button
                            enabled: !!pip.player?.canSeek && pip.chapters.length > 0 && pip.player.positionTicks + 10000000 < pip.chapters[pip.chapters.length - 1].startTicks
                            icon.name: "go-next-skip"
                            text: KI18n.i18nc("@action:button", "Next Chapter")
                            onClicked: pip.stepChapter(1)
                        }
                        PipButton {
                            id: muteButton
                            objectName: "pictureInPictureMuteButton"
                            // In the second row the speaker and its slider stand apart from Pause and the skips
                            Layout.leftMargin: pip.twoRows ? Kirigami.Units.largeSpacing : 0
                            text: pip.player?.muted ? KI18n.i18n("Unmute") : KI18n.i18n("Mute")
                            icon.name: pip.volumeIcon
                            enabled: !!pip.player?.active
                            onClicked: {
                                pip.touched();
                                pip.shell.playerAction("togglemute");
                            }
                        }
                        // The full player's volume slider, on the panel rather than in a popup, which the small window has no room for
                        Controls.Slider {
                            id: volumeSlider
                            objectName: "pictureInPictureVolumeSlider"
                            visible: pip.volumeShown
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 4
                            focusPolicy: Qt.TabFocus
                            enabled: !!pip.player?.active
                            from: 0
                            to: pip.player?.maxVolume ?? 100
                            // The level moves by five; the style would draw a tick mark at every step
                            stepSize: 5
                            Kirigami.StyleHints.tickMarkStepSize: -1
                            value: pip.player?.volume ?? 0
                            onMoved: {
                                pip.touched();
                                pip.player?.setVolume(Math.round(value));
                            }
                            // The level while it is dragged, as the full player's popup shows it
                            Controls.ToolTip.visible: pressed
                            Controls.ToolTip.text: KI18n.i18nc("@label volume level", "%1%", Math.round(value))
                            // Left and Right move the slider; Up and Down, which a horizontal slider leaves alone, step the volume as anywhere in the window
                            Accessible.name: KI18n.i18n("Volume")
                            // Five per notch, as everywhere else in the window
                            VolumeWheel {
                                anchors.fill: parent
                                onStepped: steps => pip.stepVolume(steps)
                            }
                        }
                        // The room between the transport and the menu buttons at the right end of the second row
                        Item {
                            visible: pip.twoRows
                            Layout.fillWidth: true
                        }
                        PipButton {
                            id: audioButton
                            objectName: "pictureInPictureAudioButton"
                            visible: pip.twoRows
                            Accessible.role: Accessible.ButtonMenu
                            icon.name: "audio-headphones"
                            text: KI18n.i18nc("@action:button audio tracks", "Audio")
                            Controls.ToolTip.visible: (hovered || visualFocus || held) && !audioMenu.visible
                            enabled: (pip.player?.audioTracks?.length ?? 0) > 0 && !(pip.player?.casting ?? false)
                            onClicked: {
                                pip.touched();
                                if (audioMenu.visible)
                                    audioMenu.close();
                                else
                                    audioMenu.open();
                            }
                        }
                        PipButton {
                            id: subtitlesButton
                            objectName: "pictureInPictureSubtitlesButton"
                            visible: pip.twoRows
                            Accessible.role: Accessible.ButtonMenu
                            icon.name: "media-view-subtitles-symbolic"
                            text: KI18n.i18nc("@action:button subtitle tracks", "Subtitles")
                            // The tooltip gives way to the menu it opens
                            Controls.ToolTip.visible: (hovered || visualFocus || held) && !subtitlesMenu.visible
                            // Off and the tracks are all its menu holds: the other choices are the full player's
                            enabled: (pip.player?.subtitleTracks?.length ?? 0) > 0 && !(pip.player?.casting ?? false)
                            onClicked: {
                                pip.touched();
                                if (subtitlesMenu.visible)
                                    subtitlesMenu.close();
                                else
                                    subtitlesMenu.open();
                            }
                        }
                        PipButton {
                            id: speedButton
                            objectName: "pictureInPictureSpeedButton"
                            visible: pip.twoRows
                            Accessible.role: Accessible.ButtonMenu
                            icon.name: "speedometer-symbolic"
                            text: speedMenu.title
                            Controls.ToolTip.visible: (hovered || visualFocus || held) && !speedMenu.visible
                            enabled: speedMenu.available
                            onClicked: {
                                pip.touched();
                                if (speedMenu.visible)
                                    speedMenu.close();
                                else
                                    speedMenu.open();
                            }
                        }
                        // The timeline and the time at the end of the one row
                        RowLayout {
                            id: lineSlot
                            visible: !pip.twoRows
                            Layout.fillWidth: true
                            spacing: 0
                        }
                    }
                }
                // The timeline and the time: the last of the one row of a low window, a row of their own above the buttons in a higher one; moved as one block, so the timeline stays before the time and Tab reaches them where they show
                RowLayout {
                    id: timelineGroup
                    parent: pip.twoRows ? timelineRow : lineSlot
                    Layout.fillWidth: true
                    // Above the buttons, the groove starts under the first icon
                    Layout.leftMargin: pip.twoRows ? Kirigami.Units.largeSpacing : 0
                    spacing: Kirigami.Units.smallSpacing
                    // The full player's timeline without its previews and chapter marks: a drag seeks where it is let go, Left and Right seek as the full player's do, and Up and Down go on to the window's volume steps
                    Controls.Slider {
                        id: timeline
                        objectName: "pictureInPictureTimeline"
                        Layout.fillWidth: true
                        Layout.minimumWidth: Kirigami.Units.gridUnit * 5
                        focusPolicy: Qt.TabFocus
                        enabled: !!pip.player?.canSeek && pip.player.durationTicks > 0
                        from: 0
                        to: Math.max(1, (pip.player?.durationTicks ?? 0) / 10000000)
                        property real dragSeconds: 0
                        // Where the user asked to go, from the first move of a drag until the player reports a position near it (or the timeout), -1 for none: the handle shows it instead of the old position, which stays until the seek lands
                        property real targetSeconds: -1
                        readonly property real playerSeconds: (pip.player?.positionTicks ?? 0) / 10000000
                        value: pressed ? dragSeconds : (targetSeconds >= 0 ? targetSeconds : playerSeconds)
                        // The press switches the value to dragSeconds, which must already be what is shown for the handle not to jump
                        onValueChanged: if (!pressed)
                            dragSeconds = value
                        onPlayerSecondsChanged: if (!pressed && targetSeconds >= 0 && Math.abs(playerSeconds - targetSeconds) <= 1)
                            targetSeconds = -1
                        // A new item has another length, and its position is not the target of the old one
                        onToChanged: targetSeconds = -1
                        function seekTo(seconds) {
                            if (!pip.player)
                                return;
                            pip.player.seek(Math.round(seconds * 10000000));
                            targetSeconds = Math.abs(seconds - playerSeconds) > 1 ? seconds : -1;
                            targetTimeout.restart();
                        }
                        Keys.onLeftPressed: event => pip.seekRelative(event.modifiers & Qt.ShiftModifier ? -60 : -pip.skipBackSeconds)
                        Keys.onRightPressed: event => pip.seekRelative(event.modifiers & Qt.ShiftModifier ? 60 : pip.skipForwardSeconds)
                        onMoved: {
                            pip.touched();
                            if (!pip.player)
                                return;
                            if (!timeline.pressed) {
                                timeline.seekTo(timeline.value);
                                return;
                            }
                            timeline.dragSeconds = timeline.value;
                            timeline.targetSeconds = timeline.value;
                        }
                        onPressedChanged: {
                            if (timeline.pressed)
                                targetTimeout.stop();
                            else
                                timeline.seekTo(timeline.dragSeconds);
                        }
                        // A seek the player never lands on (the server restarted its stream elsewhere, the player refused it) stops being shown after a few seconds
                        Timer {
                            id: targetTimeout
                            interval: 5000
                            onTriggered: timeline.targetSeconds = -1
                        }
                        Accessible.name: KI18n.i18n("Playback position")
                        // The style would seek a tenth of the film per notch: the wheel is the volume's here as anywhere in the window
                        VolumeWheel {
                            objectName: "pictureInPictureTimelineWheel"
                            anchors.fill: parent
                            onStepped: steps => pip.stepVolume(steps)
                        }
                    }
                    // The time in the full player's text size, bold on the panel so it reads on any picture
                    Controls.Label {
                        id: timeLabel
                        objectName: "pictureInPictureTime"
                        // As wide as its widest text and never otherwise, so the timeline does not move while the numbers change
                        Layout.preferredWidth: widestTime.implicitWidth
                        Layout.rightMargin: Kirigami.Units.smallSpacing * 2
                        horizontalAlignment: Text.AlignRight
                        textFormat: Text.PlainText
                        color: Kirigami.Theme.textColor
                        font.weight: Font.DemiBold
                        font.features: { "tnum": 1 }
                        readonly property real shownTicks: timeline.pressed ? timeline.dragSeconds * 10000000 : (timeline.targetSeconds >= 0 ? timeline.targetSeconds * 10000000 : (pip.player?.positionTicks ?? 0))
                        function spelled(elapsed, total) {
                            return pip.totalTimeShown ? KI18n.i18nc("@info:status elapsed and total time of the video", "%1 / %2", elapsed, total) : elapsed;
                        }
                        text: pip.player ? spelled(pip.player.timeText(timeLabel.shownTicks), pip.player.timeText(pip.player.durationTicks)) : ""
                        Accessible.name: pip.player ? KI18n.i18nc("@info accessible name of the elapsed and total time", "%1 of %2", pip.player.timeText(timeLabel.shownTicks), pip.player.timeText(pip.player.durationTicks)) : ""
                    }
                    // The time label with its widest text in the shown form, never shown: the total stands for every time, and with tabular digits every digit is as wide as 0
                    Controls.Label {
                        id: widestTime
                        visible: false
                        font: timeLabel.font
                        text: pip.player ? timeLabel.spelled(pip.player.timeText(pip.player.durationTicks), pip.player.timeText(pip.player.durationTicks)).replace(/[0-9]/g, "0") : ""
                    }
                }
            }
        }

        // Inside the window, never windows of their own: the picture-in-picture surface is Kinefin's own role, which a popup window could not hang from. Above their buttons, cut to the room there, where they scroll. Each hangs from its button, so a press on the button leaves the menu to the button's click, which closes it; closed by the press, the click would open it again
        AudioTracksMenu {
            id: audioMenu
            objectName: "pictureInPictureAudioMenu"
            parent: audioButton
            closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent
            player: pip.player
            popupType: Controls.Popup.Item
            width: Math.min(implicitWidth, pip.width - 2 * pip.edgeWidth)
            onOpened: pip.showChecked(audioMenu)
            onClosed: pip.menuClosed()
        }
        PopupPlacement { popup: audioMenu; anchor: audioButton; preferAbove: true }
        SubtitleTracksMenu {
            id: subtitlesMenu
            objectName: "pictureInPictureSubtitlesMenu"
            parent: subtitlesButton
            closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent
            namePrefix: "pictureInPicture"
            player: pip.player
            popupType: Controls.Popup.Item
            width: Math.min(implicitWidth, pip.width - 2 * pip.edgeWidth)
            onOpened: pip.showChecked(subtitlesMenu)
            onClosed: pip.menuClosed()
        }
        PopupPlacement { popup: subtitlesMenu; anchor: subtitlesButton; preferAbove: true }
        SpeedMenu {
            id: speedMenu
            objectName: "pictureInPictureSpeedMenu"
            parent: speedButton
            closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutsideParent
            player: pip.player
            groupFollowing: pip.shell.groupRouting
            popupType: Controls.Popup.Item
            width: Math.min(implicitWidth, pip.width - 2 * pip.edgeWidth)
            onOpened: pip.showChecked(speedMenu)
            onClosed: pip.menuClosed()
        }
        PopupPlacement { popup: speedMenu; anchor: speedButton; preferAbove: true }

        // The full player's volume notice, in the middle of the picture above the bottom panel
        Controls.Label {
            objectName: "pictureInPictureVolumeNotice"
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -(bottomPanel.height + pip.edgeWidth) / 2
            visible: volumeNoticeTimer.running
            color: "white"
            text: KI18n.i18nc("@info volume level", "Volume %1%", pip.player?.volume ?? 0)
            textFormat: Text.PlainText
            background: Rectangle {
                color: Qt.alpha("black", 0.6)
                radius: Kirigami.Units.cornerRadius
            }
            padding: Kirigami.Units.largeSpacing
            // The slider that would say it is out of sight: a screen reader is told
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
            Timer {
                id: volumeNoticeTimer
                interval: 900
            }
        }

        // While the controls are hidden, a touch only shows them: nothing under it acts unseen (a touch drag moves the window once they show)
        Item {
            objectName: "pictureInPictureTouchGuard"
            anchors.fill: parent
            visible: !pip.controlsShown
            TapHandler {
                acceptedDevices: PointerDevice.TouchScreen
                gesturePolicy: TapHandler.WithinBounds
                onTapped: pip.reveal()
            }
        }

        ResizeArea { edges: Qt.LeftEdge; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom }
        ResizeArea { edges: Qt.RightEdge; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom }
        ResizeArea { edges: Qt.TopEdge; anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right }
        ResizeArea { edges: Qt.BottomEdge; anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right }
        ResizeArea { edges: Qt.TopEdge | Qt.LeftEdge; anchors.top: parent.top; anchors.left: parent.left }
        ResizeArea { edges: Qt.TopEdge | Qt.RightEdge; anchors.top: parent.top; anchors.right: parent.right }
        ResizeArea { edges: Qt.BottomEdge | Qt.LeftEdge; anchors.bottom: parent.bottom; anchors.left: parent.left }
        ResizeArea { edges: Qt.BottomEdge | Qt.RightEdge; anchors.bottom: parent.bottom; anchors.right: parent.right }
    }
}
