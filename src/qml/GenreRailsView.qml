// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.ki18n
import org.kde.kirigami as Kirigami

// The genre rails of the library open in `connection.genreRails`, as a list that scrolls by itself (its scroll bar comes from the ScrollablePage or ScrollView around it): the page of its own and the Genres sub-tab show the same view. The page that shows it opens the grid of a genre on `showAllRequested`
ListView {
    id: view
    // What scrolls under the page row fades into it instead of being cut by its edge
    TopShadow {
        parent: view
        z: 1
        atStart: view.atYBeginning
    }
    objectName: "genreRailsList"
    // Null in a window that is not Main
    readonly property var shell: Window.window

    required property ConnectionController connection
    // The page the view sits in: opening an item from a card gives way the pages above it
    required property Item ownerPage
    required property string accessibleName

    readonly property var rails: connection.genreRails

    signal showAllRequested(string genreId)

    // The first button of a message box that takes the focus with Tab: the box builds its action bar asynchronously, so there may be none yet
    function firstTabStop(item) {
        for (const child of item?.children ?? []) {
            if (child.visible && child.enabled && child.activeFocusOnTab && child.width > 0)
                return child;
            const found = view.firstTabStop(child);
            if (found)
                return found;
        }
        return null;
    }

    // Moves the focus to the nearest rail with cards or a failure box above or below `from`, on the cards or, with `header`, on the rail's Show All: the rails around it may not exist yet, so the view scrolls to each one before it looks. True when the focus moved or is about to (a rail still loading), false when nothing lies that way
    function focusNeighbour(from, step, header) {
        for (let i = from + step; i >= 0 && i < view.count; i += step) {
            view.currentIndex = i;
            view.positionViewAtIndex(i, ListView.Contain);
            const rail = view.itemAtIndex(i) as Rail;
            // A rail still loading is where the focus goes next: stop and let a second key press move on
            if (rail?.shown && (rail.railStatus === GenreRailsModel.RailIdle || rail.railStatus === GenreRailsModel.RailLoading))
                return true;
            if (rail?.hasCards) {
                if (header)
                    rail.focusShowAll();
                else
                    rail.focusRow();
                return true;
            }
            if (rail?.shown && rail.railStatus === GenreRailsModel.RailFailed && rail.focusRetry())
                return true;
        }
        if (step > 0) {
            if (view.rails.status === GenreRailsModel.Failed) {
                view.positionViewAtEnd();
                if ((view.footerItem as Footer)?.focusRetry())
                    return true;
            }
            loadMoreWhenAtEnd();
        }
        return false;
    }

    // The view is what Down from the bar above, the arrows from the rail beside it (the geometry move never looks inside its rows) and Tab from before it enter: the focus goes on to the first control of the first rail, its Show All before its cards as in the order of Tab. No stop while the focus is inside, so Shift+Tab out of the first rail passes it by; a focus that comes from inside (a rail made current) stays, or it would bounce back in
    activeFocusOnTab: !view.activeFocus
    property Item previousFocus: null

    function holds(item) {
        for (; item; item = item.parent) {
            if (item === view)
                return true;
        }
        return false;
    }

    // The view itself, or a rail it handed the focus to: a list gives its focus to the current delegate when none of its rails has a card to take it
    function isEntry(item) {
        return item === view || (!!item && item.parent === view.contentItem);
    }

    function enterFromOutside() {
        if (view.isEntry(view.shell?.activeFocusItem))
            view.focusNeighbour(-1, 1, true);
    }

    Connections {
        target: view.shell
        ignoreUnknownSignals: true
        function onActiveFocusItemChanged() {
            const focus = view.shell.activeFocusItem;
            if (view.isEntry(focus) && !view.holds(view.previousFocus))
                Qt.callLater(view.enterFromOutside);
            view.previousFocus = focus;
        }
    }

    // Up and Down from a control of rail `from`: the next rail that way, and above the first rail whatever lies over the list (the bar of the page, the controls of a library)
    function moveFrom(from, step) {
        if (view.focusNeighbour(from, step) || step > 0)
            return;
        const focus = view.shell?.activeFocusItem;
        if (focus)
            Spatial.move(focus, Qt.Key_Up);
    }

    function loadMoreWhenAtEnd() {
        if (view.atYEnd && rails.canLoadMore)
            rails.loadMore();
    }

    // The end of a short list is reached without a scroll, so a new page or a state change asks again
    Connections {
        target: view.rails
        function onStatusChanged() {
            Qt.callLater(view.loadMoreWhenAtEnd);
        }
    }

    model: view.rails
    spacing: PageMetrics.sectionSpacing
    // The page margin under the bar, as at its sides: the rails scroll up to its line, but open clear of it
    topMargin: PageMetrics.margin
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    currentIndex: 0
    Accessible.role: Accessible.List
    Accessible.name: view.accessibleName

    onAtYEndChanged: view.loadMoreWhenAtEnd()
    onContentHeightChanged: Qt.callLater(view.loadMoreWhenAtEnd)

    Kirigami.LoadingPlaceholder {
        FadeInOnShow {}
        anchors.centerIn: parent
        visible: view.rails.status === GenreRailsModel.Loading && view.count === 0
        text: KI18n.i18n("Loading…")
    }

    // A failed page of genres sits after the rails already loaded, where the user reached the end
    component Footer: Item {
        objectName: "genreRailsFooter"

        function focusRetry() {
            const button = view.firstTabStop(failure);
            if (!button)
                return false;
            button.forceActiveFocus(Qt.TabFocusReason);
            Spatial.reveal(button);
            return true;
        }

        width: view.width
        height: failure.visible ? failure.implicitHeight + PageMetrics.margin * 2 : 0
        Keys.onUpPressed: event => {
            if (!event.isAutoRepeat)
                view.moveFrom(view.count, -1);
            event.accepted = true;
        }

        MessageBox {
            id: failure
            x: PageMetrics.margin
            y: PageMetrics.margin
            width: parent.width - PageMetrics.margin * 2
            visible: view.rails.status === GenreRailsModel.Failed
            type: Kirigami.MessageType.Error
            text: KI18n.i18n("Could not load the genres: check the connection to the server and try again")
            actions: [
                Kirigami.Action {
                    text: KI18n.i18n("Retry")
                    icon.name: "view-refresh"
                    onTriggered: view.rails.retryList()
                }
            ]
        }
    }
    footer: Footer {}

    Kirigami.PlaceholderMessage {
        FadeInOnShow {}
        anchors.centerIn: parent
        width: view.width - Kirigami.Units.gridUnit * 4
        visible: view.rails.status === GenreRailsModel.Ready && view.count === 0
        icon.name: "view-list-details"
        text: KI18n.i18n("No genres")
        explanation: KI18n.i18n("This library has no genres")
    }

    component Rail: ColumnLayout {
        id: row
        objectName: "genreRail_" + index

        required property int index
        required property string genreId
        required property string name
        required property int railStatus
        required property var items
        required property bool shown

        // The poster ratios match MediaCard: the height is the poster plus the two text lines
        readonly property bool landscape: items.landscape
        readonly property real cardWidth: Kirigami.Units.gridUnit * (landscape ? 14 : 8)
        readonly property real cardHeight: Math.round((cardWidth - Kirigami.Units.smallSpacing * 2) * (landscape ? 9 / 16 : 3 / 2)) + Kirigami.Units.gridUnit * 3.5
        readonly property bool hasCards: shown && railStatus === GenreRailsModel.RailReady && items.count > 0

        function focusRow() {
            cardRow.focusList(Qt.TabFocusReason);
        }

        function focusShowAll() {
            seeAll.forceActiveFocus(Qt.TabFocusReason);
            Spatial.reveal(seeAll);
        }

        // The Retry of the failure box takes the focus: the box is not a row of the view, which the geometry move never enters
        function focusRetry() {
            const button = view.firstTabStop(failureLoader.item);
            if (!button)
                return false;
            button.forceActiveFocus(Qt.TabFocusReason);
            Spatial.reveal(button);
            return true;
        }

        // A hidden rail takes no room in the list
        width: ListView.view ? ListView.view.width : implicitWidth
        height: shown ? implicitHeight : 0
        visible: shown
        spacing: Kirigami.Units.smallSpacing

        Component.onCompleted: view.rails.want(genreId)
        Component.onDestruction: view.rails.unwant(genreId)

        RowLayout {
            Layout.fillWidth: true

            Kirigami.Heading {
                Layout.fillWidth: true
                Layout.leftMargin: PageMetrics.margin
                level: 2
                // Genre names come from the server: plain text only
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
                text: row.name
            }

            Controls.Button {
                id: seeAll
                objectName: "genreRailSeeAll_" + row.index
                Layout.rightMargin: PageMetrics.margin
                visible: row.hasCards
                text: KI18n.i18n("Show All")
                icon.name: "go-next"
                // The name is server text: only the accessible name carries it, never the control text
                Accessible.name: KI18n.i18nc("accessible name of the button that opens the grid of one genre, %1 is the genre", "Show All in %1", row.name)
                onClicked: view.showAllRequested(row.genreId)
                Keys.onUpPressed: event => {
                    if (!event.isAutoRepeat)
                        view.moveFrom(row.index, -1);
                    event.accepted = true;
                }
                Keys.onDownPressed: event => {
                    cardRow.focusList(Qt.TabFocusReason);
                    event.accepted = true;
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 4
            visible: row.railStatus === GenreRailsModel.RailIdle || row.railStatus === GenreRailsModel.RailLoading

            Controls.BusyIndicator {
                FadeInOnShow {}
                anchors.centerIn: parent
                running: parent.visible
                Accessible.name: KI18n.i18n("Loading…")
            }
        }

        // Created only on failure: a message box builds its action bar asynchronously, and the delegates of a long list come and go while the view scrolls
        Loader {
            id: failureLoader
            objectName: "genreRailFailure_" + row.index
            Layout.fillWidth: true
            Layout.leftMargin: PageMetrics.margin
            Layout.rightMargin: PageMetrics.margin
            active: row.railStatus === GenreRailsModel.RailFailed
            visible: active
            // The Retry button is the focus here: its arrows go to the rails around, a held one stays
            Keys.onUpPressed: event => {
                if (!event.isAutoRepeat)
                    view.moveFrom(row.index, -1);
                event.accepted = true;
            }
            Keys.onDownPressed: event => {
                if (!event.isAutoRepeat)
                    view.moveFrom(row.index, 1);
                event.accepted = true;
            }
            sourceComponent: MessageBox {
                type: Kirigami.MessageType.Error
                text: KI18n.i18n("Could not load this genre: check the connection to the server and try again")
                actions: [
                    Kirigami.Action {
                        text: KI18n.i18n("Retry")
                        icon.name: "view-refresh"
                        onTriggered: view.rails.retry(row.index)
                    }
                ]
            }
        }

        CardRow {
            id: cardRow
            visible: row.railStatus === GenreRailsModel.RailReady
            listObjectName: "genreRailRow_" + row.index
            model: row.items
            cardHeight: row.cardHeight
            edgeMargin: PageMetrics.margin
            accessibleName: row.name
            pageFlickable: view
            headerButton: seeAll
            externalVerticalNavigation: true
            onUpRequested: view.moveFrom(row.index, -1)
            onDownRequested: view.moveFrom(row.index, 1)

            delegate: MediaCard {
                required property int seasonNumber
                required property int episodeNumber
                required property string episodeTitle

                width: row.cardWidth
                height: row.cardHeight
                // The list is the one tab stop of its row
                focusPolicy: Qt.NoFocus
                landscape: row.landscape
                loaded: true
                highlighted: ListView.isCurrentItem && ListView.view.activeFocus
                onClicked: view.shell.openItem(itemId, view.ownerPage)
                subtitle: {
                    if (episodeNumber >= 0) {
                        const label = EpisodeLabel.label(seasonNumber, episodeNumber);
                        return episodeTitle.length > 0 ? KI18n.i18nc("episode label and episode title", "%1 — %2", label, episodeTitle) : label;
                    }
                    return year > 0 ? String(year) : "";
                }
                spokenSubtitle: {
                    if (episodeNumber >= 0) {
                        const label = EpisodeLabel.spoken(seasonNumber, episodeNumber);
                        return episodeTitle.length > 0 ? KI18n.i18nc("episode label and episode title", "%1 — %2", label, episodeTitle) : label;
                    }
                    return year > 0 ? String(year) : "";
                }
            }
        }
    }

    delegate: Rail {}
}
