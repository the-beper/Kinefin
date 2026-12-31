// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.ki18n
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page
    objectName: "genreRailsPage"
    // Null in a window that is not Main
    readonly property var shell: Window.window

    // The darker View background on every page: a page without a list (a plain flickable) would get the lighter Window one, and the sections would not match
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    required property ConnectionController connection

    readonly property var rails: connection.genreRails

    title: KI18n.i18n("Genres")
    // The row of the page carries the way back and the name, as on the Movies and Shows tabs
    globalToolBarStyle: Kirigami.ApplicationHeaderStyle.None
    // Without Kirigami's title row the page names itself to a screen reader
    Accessible.role: Accessible.Pane
    Accessible.name: title

    header: PageToolbar {
        backShown: true
        title: page.title
    }

    // The library page that opened this one: its grid shows the genre chosen with Show All
    function libraryPageBelow() {
        const stack = page.shell.pageStack;
        for (let i = 0; i < stack.depth; ++i) {
            if (stack.get(i)?.objectName === "libraryPage")
                return stack.get(i);
        }
        return null;
    }

    // The first card of the first rail takes the keys, as the first card of a list does on the other pages
    function focusPrimary() {
        if (railsView.count > 0)
            railsView.focusNeighbour(-1, 1);
        // No rail with cards yet: the page holds the keys until one arrives
        let held = false;
        for (let item = page.shell?.activeFocusItem ?? null; item && !held; item = item.parent)
            held = item === page;
        if (!held)
            page.forceActiveFocus();
    }

    // The rails load one after the other: a first rail that arrives after the page opened takes the keys unless the user moved meanwhile (the page or the list itself still holds them); a window that is not active has no focus item, so it is no sign that the user has not moved
    function focusWhenLoaded() {
        if (!page.shell?.active)
            return;
        const focused = page.shell.activeFocusItem;
        if (page.isCurrentPage && (!focused || focused === page || focused === page.contentItem || focused === railsView))
            page.focusPrimary();
    }

    Connections {
        target: page.rails
        function onRowsInserted() {
            Qt.callLater(page.focusWhenLoaded);
        }
        function onModelReset() {
            Qt.callLater(page.focusWhenLoaded);
        }
        function onDataChanged() {
            Qt.callLater(page.focusWhenLoaded);
        }
    }

    GenreRailsView {
        id: railsView
        connection: page.connection
        ownerPage: page
        accessibleName: page.title
        onShowAllRequested: genreId => {
            const libraryPage = page.libraryPageBelow();
            if (!libraryPage)
                return;
            libraryPage.showGenre(genreId);
            // The row slides back to the library, as Back does
            page.shell.popTo(libraryPage, true);
        }
    }
}
