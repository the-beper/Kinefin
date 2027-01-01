// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

// The menu of a library tile on Home, in jellyfin-web's order: what the library's page offers, for the library it was opened for. It shows no server text
Controls.Menu {
    id: libraryMenu
    objectName: "libraryMenu"

    // A menu at the pointer stays out of the strips of the window a TV may crop; the desktop keeps the style's (0), which keeps the menu inside the window
    leftMargin: PageMetrics.tv ? PageMetrics.safeInsetX : 0
    rightMargin: PageMetrics.tv ? PageMetrics.safeInsetX : 0
    topMargin: PageMetrics.tv ? PageMetrics.safeInsetY : 0
    bottomMargin: PageMetrics.tv ? PageMetrics.safeInsetY : 0

    required property ConnectionController connection
    property var shell: null
    // One entry of `ConnectionController::libraries`
    property var library: null
    // The page of the tile: the pages the menu opens go above it
    property Item fromPage: null

    readonly property LibraryActions libraryActions: LibraryActions {
        connection: libraryMenu.connection
        shell: libraryMenu.shell
        library: libraryMenu.library
        fromPage: libraryMenu.fromPage
    }

    // From the keys: below the tile, above it when there is no room below, never over it (the menu at the pointer opens with `popup` at its point)
    function openFor(tile: Item): void {
        placement.openFor(tile);
    }
    PopupPlacement { id: placement; popup: libraryMenu }

    Controls.MenuItem {
        objectName: "libraryMenuShuffle"
        text: KI18n.i18nc("@action:inmenu", "Shuffle")
        icon.name: "media-playlist-shuffle"
        visible: libraryMenu.libraryActions.canShuffle
        height: visible ? implicitHeight : 0
        enabled: libraryMenu.libraryActions.shuffleEnabled
        onTriggered: libraryMenu.libraryActions.shuffle()
    }
    Controls.MenuSeparator {
        visible: libraryMenu.libraryActions.canShuffle && (libraryMenu.libraryActions.canSelect || libraryMenu.libraryActions.canAddToPlaylist)
        height: visible ? implicitHeight : 0
    }
    Controls.MenuItem {
        objectName: "libraryMenuSelect"
        text: KI18n.i18nc("@action:inmenu", "Select Items")
        icon.name: "edit-select"
        visible: libraryMenu.libraryActions.canSelect
        height: visible ? implicitHeight : 0
        onTriggered: libraryMenu.libraryActions.select()
    }
    Controls.MenuItem {
        objectName: "libraryMenuAddToPlaylist"
        text: KI18n.i18nc("@action:inmenu", "Add to Playlist…")
        icon.name: "media-playlist-append"
        visible: libraryMenu.libraryActions.canAddToPlaylist
        height: visible ? implicitHeight : 0
        onTriggered: libraryMenu.libraryActions.addToPlaylist()
    }
    Controls.MenuSeparator {
        visible: (libraryMenu.libraryActions.canShuffle || libraryMenu.libraryActions.canSelect || libraryMenu.libraryActions.canAddToPlaylist) && libraryMenu.libraryActions.canEditImages
        height: visible ? implicitHeight : 0
    }
    Controls.MenuItem {
        objectName: "libraryMenuEditMetadata"
        text: KI18n.i18n("Edit Metadata…")
        icon.name: "document-properties"
        visible: libraryMenu.libraryActions.canEditMetadata
        height: visible ? implicitHeight : 0
        onTriggered: libraryMenu.libraryActions.editMetadata()
    }
    Controls.MenuItem {
        objectName: "libraryMenuEditImages"
        text: KI18n.i18n("Edit Images…")
        icon.name: "edit-image"
        visible: libraryMenu.libraryActions.canEditImages
        height: visible ? implicitHeight : 0
        onTriggered: libraryMenu.libraryActions.editImages()
    }
    Controls.MenuItem {
        objectName: "libraryMenuRefresh"
        text: KI18n.i18n("Refresh Metadata…")
        icon.name: "view-refresh"
        visible: libraryMenu.libraryActions.canRefresh
        height: visible ? implicitHeight : 0
        onTriggered: libraryMenu.libraryActions.refresh()
    }
}
