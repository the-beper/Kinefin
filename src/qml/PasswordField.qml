// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.kirigami as Kirigami

// The reveal button inside the field takes no arrow of a remote: in the TV layout the Menu key shows and hides the password, on the desktop it opens the field's context menu
Kirigami.PasswordField {
    id: field

    Keys.onMenuPressed: event => {
        event.accepted = PageMetrics.tv;
        if (PageMetrics.tv && !event.isAutoRepeat)
            field.showPassword = !field.showPassword;
    }
}
