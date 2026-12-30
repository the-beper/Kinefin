// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// A button of the player bars: icon only unless it says otherwise, its text as tooltip and accessible name, and no keyboard focus from a click, so the page keeps the keys
Controls.ToolButton {
    id: osdButton

    // A finger held shows the tooltip and its lift clicks nothing; off for a button without a tooltip or whose own press and hold does something else
    property bool tipOnHold: true
    readonly property alias held: osdHold.held

    // Hover drives the tooltips and the volume slider whatever the platform's hover hint says
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    display: Controls.AbstractButton.IconOnly
    Controls.ToolTip.text: text
    Controls.ToolTip.visible: display === Controls.AbstractButton.IconOnly && (hovered || visualFocus || held)
    Controls.ToolTip.delay: held ? 0 : Kirigami.Units.toolTipDelay

    ButtonHold {
        id: osdHold
        enabled: osdButton.tipOnHold
        named: osdButton.display === Controls.AbstractButton.IconOnly
    }
}
