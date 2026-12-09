// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// A thin cut in a timeline's groove where each chapter but the first starts, at the handle's middle for that time; the one under the handle hides with it, one too close to the last one drawn is left out, and the bar's own tick marks stay off. A child of the timeline, which it fills
Item {
    id: marks
    required property Controls.Slider slider
    // The player's chapters: `startTicks` each
    required property var chapters
    // Read once by the owner: the player notifies its duration with every position
    required property real duration
    // The object name of each mark, which the UI tests find them by
    required property string markName

    // Whether each chapter has its mark: a film with dozens of chapters on a short groove would draw a comb, so a mark stands at least this far from the last one drawn
    readonly property real leastGap: Kirigami.Units.smallSpacing
    readonly property var drawn: {
        const span = marks.slider.availableWidth - marks.slider.handle.width;
        const result = [];
        let last = -Infinity;
        for (const chapter of marks.chapters) {
            const fraction = marks.duration > 0 ? Math.min(1, chapter.startTicks / marks.duration) : 0;
            const keep = fraction > 0 && fraction * span - last >= marks.leastGap;
            if (keep)
                last = fraction * span;
            result.push(keep);
        }
        return result;
    }

    anchors.fill: parent
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    Accessible.ignored: true
    Repeater {
        model: marks.chapters
        delegate: Rectangle {
            required property var modelData
            required property int index
            readonly property real fraction: marks.duration > 0 ? Math.min(1, modelData.startTicks / marks.duration) : 0
            readonly property real middle: marks.slider.leftPadding + marks.slider.handle.width / 2 + (marks.slider.mirrored ? 1 - fraction : fraction) * (marks.slider.availableWidth - marks.slider.handle.width)
            objectName: marks.markName
            visible: (marks.drawn[index] ?? false) && Math.abs(middle - marks.slider.handle.x - marks.slider.handle.width / 2) > marks.slider.handle.width / 2
            x: Math.round(middle)
            y: Math.round(marks.slider.topPadding + (marks.slider.availableHeight - height) / 2)
            width: 1
            height: Kirigami.Units.smallSpacing * 2
            color: Kirigami.Theme.backgroundColor
        }
    }
}
