// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

// The menu of a card, shared by every page: it acts on the item it was opened for and shows no server text
Controls.Menu {
    id: cardMenu
    objectName: "cardMenu"

    // A menu at the pointer or under a card stays out of the strips of the window a TV may crop; the desktop keeps the style's (0), which keeps the menu inside the window
    leftMargin: PageMetrics.tv ? PageMetrics.safeInsetX : 0
    rightMargin: PageMetrics.tv ? PageMetrics.safeInsetX : 0
    topMargin: PageMetrics.tv ? PageMetrics.safeInsetY : 0
    bottomMargin: PageMetrics.tv ? PageMetrics.safeInsetY : 0

    required property ConnectionController connection

    property string itemId: ""
    property string itemType: ""
    // The series of an episode or season; empty for anything else
    property string seriesId: ""
    // The collection whose page lists the card, for Remove from Collection…; empty anywhere else
    property string collectionId: ""
    readonly property bool removableFromCollection: collectionId.length > 0 && connection.currentUserCanManageCollections

    // The saved position of a card with a quick play (0: none), -1 for a card without one: then the menu has no Resume or Play entry
    property real resumeTicks: -1
    readonly property bool quickPlay: resumeTicks >= 0 && playable

    readonly property bool playable: ["Movie", "Episode", "Video"].indexOf(itemType) >= 0

    // The kinds the play queue takes, as on the details page: keep the two lists in step
    readonly property bool queueable: ["Movie", "Episode", "Video", "Season", "Series", "BoxSet", "Playlist"].indexOf(itemType) >= 0

    // The favorite state of the item the menu was opened for
    property bool favorite: false
    // The watched state of the item the menu was opened for, and its saved position: the Undo of Mark as Watched puts it back
    property bool played: false
    // A rewatch stopped halfway is in progress, not watched: the server keeps Played on it, and Mark as Watched is what finishes it
    readonly property bool watched: played && positionTicks <= 0
    property real positionTicks: 0
    // The kinds the details page can mark as favorite
    readonly property bool favoritable: ["Movie", "Series", "Season", "Episode", "BoxSet", "Video"].indexOf(itemType) >= 0

    // What the download engine says of this item for the signed-in user: empty when there is no record
    readonly property bool downloadable: connection.downloads.canDownload && playable
    readonly property int downloadsRevision: connection.downloads.revision
    readonly property string downloadState: {
        void downloadsRevision; // the binding follows every queue change
        return downloadable ? connection.downloads.downloadState(itemId) : "";
    }
    readonly property bool downloadCancellable: ["queued", "fetching", "waiting"].indexOf(downloadState) >= 0
    readonly property bool downloadRemovable: ["paused", "error", "completed", "exported"].indexOf(downloadState) >= 0

    // The page that opened the item gives way, as for a click on the card
    signal openRequested(string targetId)
    // A popup is not an Item, so the window that plays is passed in by the owner
    property bool playAvailable: false
    // False while following a SyncPlay group: the group decides what plays, so no device can take an item of its own
    property bool playOnAvailable: true
    signal playRequested(string targetId)
    // Cast…: the target picker, then the same item at its resume point
    signal playOnRequested(string targetId, real ticks)
    signal resumeRequested(string targetId, real ticks)
    signal favoriteRequested(string targetId, bool favorite)
    signal playedRequested(string targetId, bool played)
    signal downloadRequested(string targetId)
    signal cancelDownloadRequested(string targetId)
    signal removeDownloadRequested(string targetId)
    signal addToPlaylistRequested(string targetId)
    // Play Next (`next`) or Add to Queue: the shell decides which queue, the user's or a SyncPlay group's
    signal queueRequested(string targetId, bool next)
    // Whether Play Next and Add to Queue can be taken now: the user's queue is not busy, or a SyncPlay group takes them
    property bool queueAvailable: !connection.queue.busy
    signal renamePlaylistRequested(string targetId)
    signal deletePlaylistRequested(string targetId)
    signal removeFromCollectionRequested(string targetId, string collectionId)

    // From the More Actions button of a card: below the button, above it when there is no room below, never over it (the menu at the pointer or from the keyboard opens with `popup` at its point)
    function openFor(button: Item): void {
        placement.openFor(button);
    }
    PopupPlacement { id: placement; popup: cardMenu }

    Controls.MenuItem {
        objectName: "cardMenuResume"
        text: cardMenu.resumeTicks > 0 ? KI18n.i18n("Resume") : KI18n.i18n("Play")
        icon.name: "media-playback-start"
        visible: cardMenu.quickPlay
        height: visible ? implicitHeight : 0
        enabled: cardMenu.playAvailable
        onTriggered: cardMenu.resumeRequested(cardMenu.itemId, cardMenu.resumeTicks)
    }

    Controls.MenuItem {
        objectName: "cardMenuOpen"
        text: KI18n.i18n("Open")
        icon.name: "document-open"
        onTriggered: cardMenu.openRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuGoToSeries"
        text: KI18n.i18n("Go to Series")
        icon.name: "go-next"
        visible: cardMenu.seriesId.length > 0
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.openRequested(cardMenu.seriesId)
    }
    Controls.MenuItem {
        objectName: "cardMenuPlayNow"
        // Beside Resume it starts over, so it says so and takes another icon
        readonly property bool besideResume: cardMenu.quickPlay && cardMenu.resumeTicks > 0
        text: besideResume ? KI18n.i18n("Play from Beginning") : KI18n.i18n("Play Now")
        icon.name: besideResume ? "media-skip-backward" : "media-playback-start"
        visible: cardMenu.playable && !(cardMenu.quickPlay && cardMenu.resumeTicks <= 0)
        height: visible ? implicitHeight : 0
        enabled: cardMenu.playAvailable
        onTriggered: cardMenu.playRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuPlayOn"
        text: KI18n.i18nc("@action:inmenu", "Cast…")
        icon.name: "kinefin-cast"
        visible: cardMenu.playable
        height: visible ? implicitHeight : 0
        enabled: cardMenu.playAvailable && cardMenu.playOnAvailable
        Controls.ToolTip.visible: hovered && !cardMenu.playOnAvailable
        Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Not available while following a SyncPlay group")
        onTriggered: cardMenu.playOnRequested(cardMenu.itemId, cardMenu.resumeTicks > 0 ? cardMenu.resumeTicks : 0)
    }
    Controls.MenuItem {
        objectName: "cardMenuPlayNext"
        text: KI18n.i18n("Play Next")
        icon.name: "media-skip-forward"
        visible: cardMenu.queueable
        height: visible ? implicitHeight : 0
        enabled: cardMenu.queueAvailable
        onTriggered: cardMenu.queueRequested(cardMenu.itemId, true)
    }
    Controls.MenuItem {
        objectName: "cardMenuAddToQueue"
        text: KI18n.i18n("Add to Queue")
        icon.name: "list-add"
        visible: cardMenu.queueable
        height: visible ? implicitHeight : 0
        enabled: cardMenu.queueAvailable
        onTriggered: cardMenu.queueRequested(cardMenu.itemId, false)
    }
    Controls.MenuItem {
        objectName: "cardMenuAddToPlaylist"
        text: KI18n.i18nc("@action:inmenu", "Add to Playlist…")
        icon.name: "media-playlist-append"
        visible: cardMenu.playable
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.addToPlaylistRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuDownload"
        text: KI18n.i18n("Download")
        icon.name: "download-symbolic"
        visible: cardMenu.downloadable && cardMenu.downloadState.length === 0
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.downloadRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuCancelDownload"
        text: KI18n.i18n("Cancel Download")
        icon.name: "process-stop"
        visible: cardMenu.downloadCancellable
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.cancelDownloadRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuRemoveDownload"
        text: KI18n.i18n("Delete Download…")
        icon.name: "edit-delete"
        visible: cardMenu.downloadRemovable
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.removeDownloadRequested(cardMenu.itemId)
    }
    Controls.MenuSeparator {
        visible: cardMenu.favoritable || cardMenu.downloadable || cardMenu.playable
        height: visible ? implicitHeight : 0
    }
    Controls.MenuItem {
        objectName: "cardMenuFavorite"
        text: cardMenu.favorite ? KI18n.i18n("Remove from Favorites") : KI18n.i18n("Add to Favorites")
        icon.name: cardMenu.favorite ? "starred-symbolic" : "non-starred-symbolic"
        visible: cardMenu.favoritable
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.favoriteRequested(cardMenu.itemId, !cardMenu.favorite)
    }
    // A video only, as on its details page: a series or season has the state of its episodes
    Controls.MenuItem {
        objectName: "cardMenuPlayed"
        text: cardMenu.watched ? KI18n.i18n("Mark as Unwatched") : KI18n.i18n("Mark as Watched")
        icon.name: cardMenu.watched ? "view-hidden" : "checkmark-symbolic"
        visible: cardMenu.playable
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.playedRequested(cardMenu.itemId, !cardMenu.watched)
    }
    Controls.MenuSeparator {
        visible: cardMenu.removableFromCollection
        height: visible ? implicitHeight : 0
    }
    Controls.MenuItem {
        objectName: "cardMenuRemoveFromCollection"
        text: KI18n.i18nc("@action:inmenu", "Remove from Collection…")
        icon.name: "edit-delete-remove"
        visible: cardMenu.removableFromCollection
        height: visible ? implicitHeight : 0
        onTriggered: cardMenu.removeFromCollectionRequested(cardMenu.itemId, cardMenu.collectionId)
    }
    Controls.MenuSeparator {
        visible: cardMenu.itemType === "Playlist"
        height: visible ? implicitHeight : 0
    }
    Controls.MenuItem {
        objectName: "cardMenuRenamePlaylist"
        text: KI18n.i18nc("@action:inmenu", "Rename…")
        icon.name: "edit-rename"
        visible: cardMenu.itemType === "Playlist"
        height: visible ? implicitHeight : 0
        enabled: !cardMenu.connection.playlists.writing
        onTriggered: cardMenu.renamePlaylistRequested(cardMenu.itemId)
    }
    Controls.MenuItem {
        objectName: "cardMenuDeletePlaylist"
        text: KI18n.i18nc("@action:inmenu", "Delete…")
        icon.name: "edit-delete"
        visible: cardMenu.itemType === "Playlist"
        height: visible ? implicitHeight : 0
        enabled: !cardMenu.connection.playlists.writing
        onTriggered: cardMenu.deletePlaylistRequested(cardMenu.itemId)
    }
}
