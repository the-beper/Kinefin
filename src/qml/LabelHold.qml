// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A finger held on the item it is declared in (a label that is no button), as a touch screen has no hover: `held` shows the item's tooltip until the finger lifts. The grab is passive, so the list or page under the item still flicks
TapHandler {
    id: hold

    property bool held: false

    acceptedDevices: PointerDevice.TouchScreen
    onLongPressed: hold.held = true
    onPressedChanged: {
        if (!hold.pressed)
            hold.held = false;
    }
}
