// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

// A tooltip that shows its text as plain text: the style's own tooltip lets Qt guess the format, so server text (item, library, user and device names) that starts with a tag would be read as rich text, and it builds that label even when a replacement content item takes its place (Qt 6.12 requests the images of such a text as soon as it is set). It is therefore built on the template, with the look of the desktop style's tooltip (ToolTip.qml of qqc2-desktop-style 6.33). Declare it inside the control it belongs to and bind `visible`, with the `held` of a ButtonHold or LabelHold for touch (for example `held: hold.held` and `visible: (hovered || hold.held) && label.truncated`); a control's own fixed text keeps the attached Controls.ToolTip
T.ToolTip {
    id: tip

    Kirigami.Theme.colorSet: parent && parent.Kirigami.Theme.colorSet === Kirigami.Theme.Complementary ? Kirigami.Theme.Complementary : Kirigami.Theme.Tooltip
    Kirigami.Theme.inherit: false

    x: parent ? Math.round((parent.width - implicitWidth) / 2) : 0
    y: -implicitHeight - 3
    z: Kirigami.OverlayZStacking.z

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, Math.ceil(contentWidth) + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, Math.ceil(contentHeight) + topPadding + bottomPadding)

    margins: 6
    padding: 6
    // A press held on the control: the hold was the wait, so the tip shows at once
    property bool held: false
    delay: held ? 0 : Kirigami.Units.toolTipDelay
    timeout: -1
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent | T.Popup.CloseOnReleaseOutsideParent

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0.0
            to: 1.0
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }

    exit: Transition {
        NumberAnimation {
            property: "opacity"
            from: 1.0
            to: 0.0
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }

    contentItem: Item {
        implicitWidth: Math.min(Kirigami.Units.gridUnit * 14, label.implicitWidth)
        implicitHeight: label.implicitHeight

        Controls.Label {
            id: label

            width: parent.width
            text: tip.text
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font: tip.font
            color: Kirigami.Theme.textColor

            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: tip.Kirigami.Theme.colorSet
        }
    }

    background: Kirigami.ShadowedRectangle {
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        Kirigami.Theme.colorSet: tip.Kirigami.Theme.colorSet

        shadow.xOffset: 0
        shadow.yOffset: 4
        shadow.size: 16
        shadow.color: Qt.rgba(0, 0, 0, 0.2)

        border.width: 1
        border.color: Kirigami.ColorUtils.linearInterpolation(color, Kirigami.Theme.textColor, Kirigami.Theme.frameContrast)
    }
}
