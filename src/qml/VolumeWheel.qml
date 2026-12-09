// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The wheel steps the volume: five per notch, a touchpad's travel added up to whole notches; presses go through to what is under it. Over a slider it also keeps the style from moving it on the wheel
MouseArea {
    id: wheelArea
    signal stepped(int steps)
    property real travel: 0
    property double lastWheel: 0
    acceptedButtons: Qt.NoButton
    onWheel: wheel => {
        // A half notch left from a pause ago or from the other direction does not count
        const now = Date.now();
        if (now - wheelArea.lastWheel > 500 || wheelArea.travel * wheel.angleDelta.y < 0)
            wheelArea.travel = 0;
        wheelArea.lastWheel = now;
        wheelArea.travel += wheel.angleDelta.y;
        while (Math.abs(wheelArea.travel) >= 120) {
            const up = wheelArea.travel > 0;
            wheelArea.travel -= up ? 120 : -120;
            wheelArea.stepped(up ? 1 : -1);
        }
    }
}
