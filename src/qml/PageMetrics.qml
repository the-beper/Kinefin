// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The room of the content pages by role, at the density the shell sets from main.uiDensity (Default when nothing sets it): Compact is the original look, largeSpacing for all three tokens, and Default and Comfortable are built from gridUnit and smallSpacing so they follow the Interface Scale as largeSpacing does
QtObject {
    // "compact", "default" or "comfortable"; any other value counts as "default"
    property string density: "default"
    // Set by the shell in the TV layout, and the size of the window, which the safe area follows
    property bool tv: false
    property real windowWidth: 0
    property real windowHeight: 0
    // The strip of the window a TV may crop (overscan): 5 % of the side, at least a grid unit and at most 5 (across) or 3 (down) grid units; the desktop has none
    readonly property int safeInsetX: tv ? Math.round(Math.min(Math.max(windowWidth * 0.05, Kirigami.Units.gridUnit), Kirigami.Units.gridUnit * 5)) : 0
    readonly property int safeInsetY: tv ? Math.round(Math.min(Math.max(windowHeight * 0.05, Kirigami.Units.gridUnit), Kirigami.Units.gridUnit * 3)) : 0
    // The room the density gives between the edge of a page and its first item
    readonly property int densityMargin: density === "compact" ? Kirigami.Units.largeSpacing : density === "comfortable" ? Math.round(Kirigami.Units.gridUnit * 1.5) : Kirigami.Units.gridUnit
    // The room between the edge of a page (the bar above it, the sides) and its first item, never less than the safe area across
    readonly property int margin: Math.max(densityMargin, safeInsetX)
    // The gap between two cards of a grid or a row
    readonly property int gutter: density === "compact" ? Kirigami.Units.largeSpacing : density === "comfortable" ? Kirigami.Units.gridUnit : Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
    // The gap between two sections of a page (the rows of Home, the groups of a details page), the same as the density margin at every density, so the safe area does not widen it
    readonly property int sectionSpacing: densityMargin
    // How much the card under the pointer or under the keyboard grows (as the focused card of Jellyfin's TV layout, and a little more in Bigscreen UI's), and the room it takes on each side of a card that tall or wide
    readonly property real cardRaise: tv ? 1.07 : 1.06
    function cardRaiseRoom(size: real): int {
        return Math.ceil(size * (cardRaise - 1) / 2);
    }
    // The width of the view of a ScrollablePage as if its scroll bar showed: the desktop style takes the bar's width from the view only while the bar shows, so cells sized on the bare width would make the bar come and go without end
    function widthWithScrollBar(page: Kirigami.ScrollablePage, width: real): real {
        const view = page.contentItem as Controls.ScrollView;
        const bar = view ? view.Controls.ScrollBar.vertical : null;
        return bar && bar.interactive && !bar.visible ? width - bar.width : width;
    }

    // Set by the shell: a Compact window has no bar, and the button that opens the navigation floats in the top corner (the leading one), which the pages keep free
    property bool cornerNavigation: false
    // The side of the buttons that float in the top corner: the navigation button and the main menu button of a window with no bar
    readonly property real cornerButton: Kirigami.Units.gridUnit * 2
    // The height of the bar of a page, which the floating button is centred in; a page with no bar leaves a strip as tall above its content
    readonly property real barHeight: Kirigami.Units.gridUnit * 2.5
}
