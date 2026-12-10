// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

// The playback speeds, the current one checked: a submenu of the full player's More Actions and the picture-in-picture window's Playback Speed menu
Controls.Menu {
    id: speedMenu
    required property var player
    // A SyncPlay group the playback follows plays at the group's pace
    property bool groupFollowing: false
    // A group plays at its own pace, and a cast has no local rate
    readonly property bool available: !groupFollowing && !(player?.casting ?? false)
    enabled: available
    title: KI18n.i18n("Playback Speed")
    icon.name: "speedometer"
    readonly property var steps: [0.5, 0.75, 1, 1.25, 1.5, 2, 3, 4]
    // The default speed setting takes any value from 0.5 to 4 and the player may be at one that is no step: it shows as an entry of its own, checked, in its place among the steps (a real property, so the entries are built again only when this value changes and not at every change of the player)
    readonly property real customRate: speedMenu.steps.some(step => Math.abs(step - (speedMenu.player?.rate ?? 1)) < 0.005) ? 0 : (speedMenu.player?.rate ?? 1)
    Instantiator {
        model: speedMenu.customRate > 0 ? speedMenu.steps.concat([speedMenu.customRate]).sort((a, b) => a - b) : speedMenu.steps
        delegate: Controls.MenuItem {
            required property real modelData
            text: KI18n.i18nc("@item:inmenu playback speed, %1 is the factor", "%1×", modelData)
            checkable: true
            autoExclusive: true
            // mpv round-trips the speed as a double: a near-one value is the 1× step
            checked: Math.abs((speedMenu.player?.rate ?? 1) - modelData) < 0.005
            onTriggered: speedMenu.player?.setRate(modelData)
        }
        onObjectAdded: (index, object) => speedMenu.insertItem(index, object)
        onObjectRemoved: (index, object) => speedMenu.removeItem(object)
    }
}
