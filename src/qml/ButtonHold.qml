// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T

// A finger held on the button it is declared in, as a touch screen has no hover: `held` shows the button's tooltip until the finger lifts, and the lift clicks nothing. A button drops the click of every press held past the hold interval once pressAndHold has a handler (Qt goes on counting it connected even after a disconnection), so a held mouse press, and a held finger while `named` is false, get their click back when they end on the button. A button whose own pressAndHold does something else turns it off with `enabled`
Item {
    id: hold

    // The button shows a tooltip now: an icon-only one, a name cut short
    property bool named: true
    property bool held: false
    property bool owesClick: false

    anchors.fill: parent

    // Handlers see the press before the button does: it tells a finger from a mouse
    PointHandler {
        id: finger
        acceptedDevices: PointerDevice.TouchScreen
    }

    Connections {
        // Even a disabled handler counts, so a hold that is off connects nothing
        target: hold.enabled ? hold.parent as T.AbstractButton : null

        // A press that slid off the button and was then lost leaves no release behind
        function onPressed() {
            hold.held = false;
            hold.owesClick = false;
        }
        function onPressAndHold() {
            if (finger.active && hold.named)
                hold.held = true;
            else
                hold.owesClick = true;
        }
        // Released comes only for a press that ends on the button: one that slides off is canceled
        function onReleased() {
            hold.held = false;
            if (!hold.owesClick)
                return;
            hold.owesClick = false;
            // What a click does on a button that is not checkable: click() would be dropped too, as the button still counts the press as held
            const button = hold.parent as T.AbstractButton;
            if (button.action && button.action.enabled)
                button.action.trigger(button);
            else if (button.enabled)
                button.clicked();
        }
        function onCanceled() {
            hold.held = false;
            hold.owesClick = false;
        }
    }
}
