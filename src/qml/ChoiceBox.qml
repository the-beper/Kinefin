// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The drop-down list of the app (the settings rows use the delegates of kirigami-addons), `textRole` naming the field with the text of a row: the names come from the server, and the style's own rows read them as mnemonic rich text, so rows are plain text
Controls.ComboBox {
    id: choiceBox

    // The start of the object names of the rows (the index follows), none when empty
    property string choicePrefix: ""
    // What the closed box shows, the current row unless set; the style's painter clips it at the arrow, so it is cut with an ellipsis before and shown whole in a tooltip
    property string shownText: currentText
    // How the closed box and the rows cut a text too long for them
    property int nameElide: Text.ElideRight

    displayText: shownMetrics.elidedText
    // Qt gives a combo box no value of its own and the callers name the box after its label, so the whole text of the closed box (`displayText` is cut short) is its description
    Accessible.description: shownText

    PopupPlacement { popup: choiceBox.popup; anchor: choiceBox }

    TextMetrics {
        id: shownMetrics
        font: choiceBox.font
        text: choiceBox.shownText
        elide: choiceBox.nameElide
        // The style paints the arrow inside the padding: room for it and a gap on each side
        elideWidth: Math.max(0, choiceBox.availableWidth - Kirigami.Units.iconSizes.small - Kirigami.Units.largeSpacing * 2)
    }
    PlainToolTip {
        visible: (choiceBox.hovered || choiceBox.visualFocus) && !choiceBox.popup.visible && shownMetrics.elidedText !== choiceBox.shownText
        text: choiceBox.shownText
    }

    delegate: Controls.MenuItem {
        id: choice

        required property int index
        required property var modelData

        // The row's text as the data holds it
        readonly property string plain: String(choiceBox.textRole.length > 0 ? modelData[choiceBox.textRole] : modelData)

        objectName: choiceBox.choicePrefix.length > 0 ? choiceBox.choicePrefix + index : ""
        // The popup of the style (6.33 and later) lists the rows in a ListView over the delegate model, which does not size them: like the style's own delegate, the row takes the width of the list, otherwise a label is never cut
        width: ListView.view ? ListView.view.width : implicitWidth
        // The style builds its own label for a row before this one replaces it, and that one reads `text` as rich text: the markup of a name from the server is made inert there
        text: plain.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
        Accessible.name: plain
        highlighted: choiceBox.highlightedIndex === index
        Kirigami.MnemonicData.enabled: false
        contentItem: Controls.Label {
            id: choiceLabel
            text: choice.plain
            textFormat: Text.PlainText
            elide: choiceBox.nameElide
            font: choice.font
            verticalAlignment: Text.AlignVCenter
            color: choice.highlighted || choice.pressed ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
        }

        ButtonHold {
            id: choiceHold
            named: choiceLabel.truncated
        }
        PlainToolTip {
            // The highlighted row (under the pointer or reached with the arrow keys) or one a finger holds, which it then does not choose
            held: choiceHold.held
            visible: (choice.highlighted || choiceHold.held) && choiceLabel.truncated
            text: choice.plain
        }
    }
}
