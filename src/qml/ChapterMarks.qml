// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// A thin cut in a timeline's groove where each chapter but the first starts, at the handle's middle for that time; the one under the handle hides with it, and the bar's own tick marks stay off. A child of the timeline, which it fills
Item {
    id: marks
    required property Controls.Slider slider
    // The player's chapters: `startTicks` each
    required property var chapters
    // Read once by the owner: the player notifies its duration with every position
    required property real duration
    // The object name of each mark, which the UI tests find them by
    required property string markName

    anchors.fill: parent
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    Accessible.ignored: true
    Repeater {
        model: marks.chapters
        delegate: Rectangle {
            required property var modelData
            readonly property real fraction: marks.duration > 0 ? Math.min(1, modelData.startTicks / marks.duration) : 0
            readonly property real middle: marks.slider.leftPadding + marks.slider.handle.width / 2 + (marks.slider.mirrored ? 1 - fraction : fraction) * (marks.slider.availableWidth - marks.slider.handle.width)
            objectName: marks.markName
            visible: fraction > 0 && Math.abs(middle - marks.slider.handle.x - marks.slider.handle.width / 2) > marks.slider.handle.width / 2
            x: Math.round(middle)
            y: Math.round(marks.slider.topPadding + (marks.slider.availableHeight - height) / 2)
            width: 1
            height: Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.backgroundColor
        }
    }
}
