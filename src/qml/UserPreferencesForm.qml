// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.ki18n
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

// The preferences the signed-in user keeps on the Jellyfin server (UserConfiguration). The model holds the draft and the whole read-modify-write cycle; this form only edits it, and leaving it with a draft asks first (the Settings page and the shell call askBeforeLeaving before the form is dropped). The Save bar is UserPreferencesSaveBar.qml, shown by the page that holds the form
ColumnLayout {
    id: form
    // Null in a window that is not Main
    readonly property var shell: Window.window
    objectName: "userPreferencesForm"

    required property ConnectionController connection

    // The Settings page opens this entry of its own list: "audio", "subtitles" or "library"
    signal linkRequested(string section)

    readonly property UserConfigurationModel prefs: connection.userConfiguration
    // The Settings page and the shell read this before they drop the form
    readonly property bool hasUnsavedChanges: prefs.dirty
    readonly property bool saving: prefs.state === UserConfigurationModel.Saving || prefs.state === UserConfigurationModel.Verifying
    // What to do once a save started from the unsaved changes dialog is confirmed
    property var pendingLeave: null
    // True while the form could not be edited: the keyboard goes back to it when it can
    property bool wasBlocked: true

    spacing: 0

    function focusPrimary() {
        if (prefs.editable)
            audioLanguage.focusBox();
        else
            form.forceActiveFocus();
    }

    // Save and Discard turn disabled once they did their work and take the focus with them: it goes to the form unless a control that can hold it still has it
    function keepFocus() {
        const focus = Window.window?.activeFocusItem;
        if (!focus || focus === Window.window.contentItem || !focus.enabled || !focus.visible || !focus.activeFocusOnTab)
            focusPrimary();
    }

    function isMalformed(key) {
        return prefs.malformedFields.indexOf(key) >= 0;
    }

    function malformedNote() {
        return KI18n.i18n("The server stores this in a form Kinefin cannot edit");
    }

    function libraryName(id) {
        const wanted = id.toLowerCase();
        const library = prefs.libraries.find(entry => entry.id.toLowerCase() === wanted);
        return library ? library.name : "";
    }

    function listsId(ids, id) {
        const wanted = id.toLowerCase();
        return ids.some(entry => entry.toLowerCase() === wanted);
    }

    // The modes of the server's enum; one this client does not know stays selected as such until another is chosen
    readonly property var subtitleModeEntries: {
        const labels = {
            "Default": KI18n.i18nc("@item:inlistbox subtitle mode", "Default"),
            "Always": KI18n.i18nc("@item:inlistbox subtitle mode", "Always show subtitles"),
            "OnlyForced": KI18n.i18nc("@item:inlistbox subtitle mode", "Only forced subtitles"),
            "None": KI18n.i18nc("@item:inlistbox subtitle mode", "No subtitles"),
            "Smart": KI18n.i18nc("@item:inlistbox subtitle mode", "Smart")
        };
        const entries = prefs.subtitleModes.map(mode => ({ value: mode, text: labels[mode] ?? mode }));
        if (prefs.subtitleMode.length > 0 && prefs.subtitleModes.indexOf(prefs.subtitleMode) < 0)
            entries.push({ value: prefs.subtitleMode, text: KI18n.i18nc("@item:inlistbox subtitle mode", "Not supported by Kinefin") });
        return entries;
    }

    // Asked before the form is dropped (another entry of Settings opens, Back, a tab opens, Ctrl+F, closing the window): `proceed` runs at once when no draft is at stake, else once the user chose to save or discard it. Cancel, and a save that does not end well, drop it
    function askBeforeLeaving(proceed) {
        if (!prefs.dirty) {
            proceed();
        } else if (saving) {
            pendingLeave = proceed;
        } else {
            leaveDialog.proceed = proceed;
            leaveDialog.open();
        }
    }

    // The row moves one place and the keyboard follows it: the rows are rebuilt with the new order
    function moveLibrary(from, delta) {
        const to = from + delta;
        if (to < 0 || to >= prefs.orderedViews.length)
            return;
        prefs.moveOrderedView(from, to);
        Qt.callLater(() => orderRepeater.itemAt(to)?.forceActiveFocus(Qt.TabFocusReason));
    }

    // Values already loaded show at once while the server is read again; without them the form waits for the load. A form that opens editable is not blocked: the answer of the read must not take the keys back
    Component.onCompleted: {
        wasBlocked = !prefs.editable;
        prefs.refresh();
    }
    // The draft is not kept: the next visit shows the server's values and reads them again
    Component.onDestruction: {
        const state = prefs?.state;
        if (prefs?.dirty && (state === UserConfigurationModel.Ready || state === UserConfigurationModel.Conflict || (state === UserConfigurationModel.Failed && prefs.failure === UserConfigurationModel.SaveFailed)))
            prefs.discardDraft();
    }

    // Owned by the form, so that nothing runs once a Discard or a leave has taken the form away
    Timer {
        id: keepFocusTimer
        interval: 0
        onTriggered: form.keepFocus()
    }
    Timer {
        id: focusPageTimer
        interval: 0
        onTriggered: form.shell?.focusCurrentPage()
    }
    Timer {
        id: leaveFocusTimer
        interval: 0
        onTriggered: leaveDialog.standardButton(Kirigami.Dialog.Cancel)?.forceActiveFocus((form.shell?.keyboardDriven ?? true) ? Qt.TabFocusReason : Qt.PopupFocusReason)
    }

    Connections {
        target: form.prefs
        function onSaved() {
            form.shell?.showPassiveNotification(KI18n.i18n("Preferences saved"));
            const leave = form.pendingLeave;
            form.pendingLeave = null;
            if (leave)
                leave();
            else
                keepFocusTimer.restart();
        }
        function onDraftChanged() {
            if (!form.prefs.dirty)
                keepFocusTimer.restart();
        }
        function onStateChanged() {
            const state = form.prefs.state;
            if (state === UserConfigurationModel.Conflict || state === UserConfigurationModel.Failed)
                form.pendingLeave = null;
            const blocked = !form.prefs.editable;
            if (form.wasBlocked && !blocked)
                focusPageTimer.restart();
            form.wasBlocked = blocked;
        }
    }

    // A picker over the language catalog of the server. The stored code stays selected even when the catalog lacks it, until another is chosen. Names are server text: plain text only
    component LanguageRow: FormCard.AbstractFormDelegate {
        id: row

        required property CultureOptionsModel cultures
        // The code of the draft, empty for Automatic
        property string code
        signal picked(string selected)

        readonly property var entries: {
            let list = [{ code: "", name: KI18n.i18nc("@item:inlistbox no language preference", "Automatic") }];
            if (cultures.available)
                list = list.concat(cultures.entries());
            if (code.length > 0 && !cultures.contains(code))
                list.push({ code: code, name: KI18n.i18nc("@item:inlistbox %1 is a language code the server stores", "%1 (not in the catalog)", code) });
            return list;
        }
        readonly property int currentRow: {
            if (code.length === 0)
                return 0;
            const index = cultures.indexOfCode(code);
            return index >= 0 ? index + 1 : entries.length - 1;
        }

        function focusBox() {
            box.forceActiveFocus(Qt.TabFocusReason);
        }

        // The box is the tab stop, a click on the rest of the row opens it
        focusPolicy: Qt.NoFocus
        onClicked: box.popup.open()

        contentItem: GridLayout {
            id: grid

            columns: row.width > Kirigami.Units.gridUnit * 28 ? 2 : 1
            columnSpacing: Kirigami.Units.largeSpacing
            rowSpacing: Kirigami.Units.smallSpacing

            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: row.text
                Accessible.ignored: true
            }

            ChoiceBox {
                id: box

                Layout.fillWidth: grid.columns === 1
                Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                model: row.entries
                textRole: "name"
                currentIndex: row.currentRow
                Accessible.name: row.text
                onActivated: index => row.picked(row.entries[index].code)

                // A new list puts the box back on its first entry without changing the value the binding computes (the code keeps the same position when the catalog arrives), so the choice is bound again
                function followChoice() {
                    currentIndex = Qt.binding(() => row.currentRow);
                }
                onModelChanged: {
                    followChoice();
                    Qt.callLater(followChoice);
                }
                onCountChanged: {
                    followChoice();
                    Qt.callLater(followChoice);
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                Layout.columnSpan: grid.columns
                visible: !row.cultures.available
                wrapMode: Text.Wrap
                opacity: 0.7
                textFormat: Text.PlainText
                text: KI18n.i18n("The language list is not available: only Automatic and the current choice can be selected")
            }
        }
    }

    // A check box that follows a value of the draft (nothing applies until Save, so no switch). The stock delegate writes its own `checked` back while it follows its inner check box, which drops a plain binding on it with the first change: the value source is a Binding, which keeps working
    component PreferenceCheck: FormCard.FormCheckDelegate {
        id: preferenceCheck

        property bool draftValue

        Binding on checked {
            value: preferenceCheck.draftValue
        }
    }

    // The background of a row that is created and deleted with its list. The stock one reads the parent of its row, which is already gone while the row is being deleted
    component RowBackground: Rectangle {
        // The row this paints: a template button, which is not the Controls type, so it is read without a type
        required property var control

        color: {
            const text = Kirigami.Theme.textColor;
            const opacity = !control?.enabled ? 0 : control.pressed ? 0.2 : control.visualFocus ? 0.1 : control.hovered ? 0.07 : 0;
            return Qt.rgba(text.r, text.g, text.b, opacity);
        }
    }

    // A library with a check box. The name is server text and goes in a plain-text label: the stock form check delegate would render it as rich text
    component LibraryCheckRow: FormCard.AbstractFormDelegate {
        id: row

        // What a screen reader says: the row text alone does not tell what checking it does
        property string accessibleLabel

        checkable: true
        background: RowBackground {
            control: row
        }
        Accessible.role: Accessible.CheckBox
        Accessible.name: accessibleLabel.length > 0 ? accessibleLabel : text
        Accessible.checked: checked

        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing

            Controls.CheckBox {
                focusPolicy: Qt.NoFocus
                checked: row.checked
                contentItem: null
                spacing: 0
                padding: 0
                // The row is the source of truth: use clicked, not toggled, because syncing `checked` from the row must never toggle it again; row.toggle() emits toggled itself, updating the draft once
                onClicked: row.toggle()
                Accessible.ignored: true
            }

            Controls.Label {
                Layout.fillWidth: true
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: row.text
            }
        }
    }

    // A message of the form, as wide as the cards
    component PageMessage: MessageBox {
        Layout.maximumWidth: Kirigami.Units.gridUnit * 30
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.largeSpacing
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 10
        visible: !form.prefs.loaded && form.prefs.state !== UserConfigurationModel.Failed

        Kirigami.LoadingPlaceholder {
            FadeInOnShow {}
            anchors.centerIn: parent
            text: KI18n.i18n("Loading…")
        }
    }

    PageMessage {
        objectName: "prefsError"
        visible: form.prefs.state === UserConfigurationModel.Failed
        type: form.prefs.failure === UserConfigurationModel.NotVerified ? Kirigami.MessageType.Warning : Kirigami.MessageType.Error
        text: {
            switch (form.prefs.failure) {
            case UserConfigurationModel.InvalidProfile:
                return KI18n.i18n("The server sent preferences that Kinefin cannot read");
            case UserConfigurationModel.SaveFailed:
                return KI18n.i18n("Could not save the preferences, your changes are kept: check the connection to the server and try again");
            case UserConfigurationModel.NotVerified:
                return KI18n.i18n("The preferences were sent but could not be confirmed: reload them before trusting what is shown");
            }
            return KI18n.i18n("Could not load the preferences: check the connection to the server and try again");
        }
        actions: [
            Kirigami.Action {
                text: form.prefs.failure === UserConfigurationModel.NotVerified ? KI18n.i18nc("@action:button", "Reload") : KI18n.i18nc("@action:button", "Retry")
                icon.name: "view-refresh"
                onTriggered: form.prefs.retry()
            },
            Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Keep Editing")
                icon.name: "document-edit"
                visible: form.prefs.failure === UserConfigurationModel.SaveFailed && form.prefs.loaded
                onTriggered: form.prefs.keepEditing()
            }
        ]
    }

    PageMessage {
        objectName: "prefsConflict"
        visible: form.prefs.state === UserConfigurationModel.Conflict
        type: Kirigami.MessageType.Warning
        text: KI18n.i18n("Some preferences were changed on another system, so nothing was saved: keep editing to review your changes, or discard them")
        actions: [
            Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Keep Editing")
                icon.name: "document-edit"
                onTriggered: form.prefs.keepEditing()
            },
            Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Discard")
                icon.name: "edit-delete"
                onTriggered: form.prefs.discard()
            }
        ]
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        visible: form.prefs.loaded
        enabled: form.prefs.editable

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Audio")
        }
        FormCard.FormCard {
            LanguageRow {
                id: audioLanguage
                objectName: "prefAudioLanguage"

                text: KI18n.i18n("Audio language")
                enabled: !form.isMalformed("AudioLanguagePreference")
                cultures: form.prefs.cultures
                code: form.prefs.audioLanguage
                onPicked: selected => form.prefs.audioLanguage = selected
            }
            PreferenceCheck {
                objectName: "prefPlayDefaultAudioTrack"

                text: KI18n.i18n("Play the default audio track")
                description: form.isMalformed("PlayDefaultAudioTrack") ? form.malformedNote() : KI18n.i18n("Use the track the file marks as default, whatever its language")
                enabled: !form.isMalformed("PlayDefaultAudioTrack")
                draftValue: form.prefs.playDefaultAudioTrack
                onToggled: form.prefs.playDefaultAudioTrack = checked
            }
            PreferenceCheck {
                objectName: "prefRememberAudioSelections"

                text: KI18n.i18n("Remember the audio track")
                description: form.isMalformed("RememberAudioSelections") ? form.malformedNote() : KI18n.i18n("Start an item with the audio track chosen for the previous one when possible")
                enabled: !form.isMalformed("RememberAudioSelections")
                draftValue: form.prefs.rememberAudioSelections
                onToggled: form.prefs.rememberAudioSelections = checked
            }
            FormCard.FormButtonDelegate {
                objectName: "userLinkToDevice_audio"

                text: KI18n.i18n("Audio on this system")
                onClicked: form.linkRequested("audio")
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Subtitles")
        }
        FormCard.FormCard {
            LanguageRow {
                objectName: "prefSubtitleLanguage"

                text: KI18n.i18n("Subtitle language")
                enabled: !form.isMalformed("SubtitleLanguagePreference")
                cultures: form.prefs.cultures
                code: form.prefs.subtitleLanguage
                onPicked: selected => form.prefs.subtitleLanguage = selected
            }
            FormCard.FormComboBoxDelegate {
                objectName: "prefSubtitleMode"

                text: KI18n.i18n("Subtitle mode")
                enabled: !form.isMalformed("SubtitleMode")
                model: form.subtitleModeEntries
                textRole: "text"
                valueRole: "value"
                currentIndex: Math.max(0, form.subtitleModeEntries.findIndex(entry => entry.value === form.prefs.subtitleMode))
                onActivated: form.prefs.subtitleMode = currentValue
            }
            PreferenceCheck {
                objectName: "prefRememberSubtitleSelections"

                text: KI18n.i18n("Remember the subtitle track")
                description: form.isMalformed("RememberSubtitleSelections") ? form.malformedNote() : KI18n.i18n("Start an item with the subtitles chosen for the previous one when possible")
                enabled: !form.isMalformed("RememberSubtitleSelections")
                draftValue: form.prefs.rememberSubtitleSelections
                onToggled: form.prefs.rememberSubtitleSelections = checked
            }
            FormCard.FormButtonDelegate {
                objectName: "userLinkToDevice_subtitles"

                text: KI18n.i18n("Subtitles on this system")
                onClicked: form.linkRequested("subtitles")
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Playback")
        }
        FormCard.FormCard {
            PreferenceCheck {
                objectName: "prefEnableNextEpisodeAutoPlay"

                text: KI18n.i18n("Play the next episode automatically")
                description: form.isMalformed("EnableNextEpisodeAutoPlay") ? form.malformedNote() : ""
                enabled: !form.isMalformed("EnableNextEpisodeAutoPlay")
                draftValue: form.prefs.enableNextEpisodeAutoPlay
                onToggled: form.prefs.enableNextEpisodeAutoPlay = checked
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Libraries and Home")
        }
        FormCard.FormCard {
            PreferenceCheck {
                objectName: "prefDisplayMissingEpisodes"

                text: KI18n.i18n("Show missing episodes")
                description: form.isMalformed("DisplayMissingEpisodes") ? form.malformedNote() : ""
                enabled: !form.isMalformed("DisplayMissingEpisodes")
                draftValue: form.prefs.displayMissingEpisodes
                onToggled: form.prefs.displayMissingEpisodes = checked
            }
            PreferenceCheck {
                objectName: "prefHidePlayedInLatest"

                text: KI18n.i18n("Leave played items out of Recently Added")
                description: form.isMalformed("HidePlayedInLatest") ? form.malformedNote() : ""
                enabled: !form.isMalformed("HidePlayedInLatest")
                draftValue: form.prefs.hidePlayedInLatest
                onToggled: form.prefs.hidePlayedInLatest = checked
            }
            FormCard.FormButtonDelegate {
                objectName: "userLinkToDevice_library"

                text: KI18n.i18n("Library tabs on this system")
                onClicked: form.linkRequested("library")
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Order of the libraries")
        }
        FormCard.FormCard {
            FormCard.FormSectionText {
                text: form.isMalformed("OrderedViews") ? form.malformedNote() : KI18n.i18n("The order of the library tiles on Home. Select a library and press Ctrl+Up or Ctrl+Down to move it")
            }
            FormCard.FormSectionText {
                visible: form.prefs.libraries.length === 0
                text: KI18n.i18n("No libraries are available")
            }
            Repeater {
                id: orderRepeater

                model: form.prefs.orderedViews
                delegate: FormCard.AbstractFormDelegate {
                    id: orderRow

                    required property int index
                    required property string modelData

                    objectName: "prefOrderRow_" + index
                    text: form.libraryName(modelData)
                    background: RowBackground {
                        control: orderRow
                    }
                    enabled: !form.isMalformed("OrderedViews")
                    Accessible.role: Accessible.ListItem
                    Accessible.name: KI18n.i18n("%1, %2 of %3", text, index + 1, form.prefs.orderedViews.length)
                    // The two buttons end the row, which a right-to-left layout mirrors: the arrow toward its end reaches them, the other one comes back
                    readonly property int keyToButtons: Application.layoutDirection === Qt.RightToLeft ? Qt.Key_Left : Qt.Key_Right
                    readonly property int keyToRow: Application.layoutDirection === Qt.RightToLeft ? Qt.Key_Right : Qt.Key_Left
                    // Ctrl+Up and Ctrl+Down need a keyboard: the arrow toward the two buttons reaches them, which a pad presses
                    Keys.onPressed: event => {
                        if (event.modifiers === Qt.ControlModifier && event.key === Qt.Key_Up) {
                            form.moveLibrary(index, -1);
                            event.accepted = true;
                        } else if (event.modifiers === Qt.ControlModifier && event.key === Qt.Key_Down) {
                            form.moveLibrary(index, 1);
                            event.accepted = true;
                        } else if (event.key === orderRow.keyToButtons) {
                            const target = moveUpButton.enabled ? moveUpButton : moveDownButton;
                            if (target.enabled) {
                                target.forceActiveFocus(Qt.TabFocusReason);
                                event.accepted = true;
                            }
                        }
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Controls.Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            text: orderRow.text
                        }
                        Controls.ToolButton {
                            id: moveUpButton
                            objectName: "prefMoveUp_" + orderRow.index
                            // Tab and the pad reach it, a click does not take the focus from the row
                            focusPolicy: Qt.TabFocus
                            Keys.onPressed: event => {
                                if (event.key === orderRow.keyToRow) {
                                    orderRow.forceActiveFocus(Qt.BacktabFocusReason);
                                    event.accepted = true;
                                }
                            }
                            text: KI18n.i18nc("@action:button", "Move Up")
                            icon.name: "arrow-up"
                            display: Controls.AbstractButton.IconOnly
                            Accessible.name: KI18n.i18nc("@action:button %1 is a library name", "Move %1 up", orderRow.text)
                            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Move up")
                            Controls.ToolTip.visible: hovered || visualFocus || upHold.held
                            Controls.ToolTip.delay: upHold.held ? 0 : Kirigami.Units.toolTipDelay
                            enabled: orderRow.index > 0
                            onClicked: form.moveLibrary(orderRow.index, -1)

                            ButtonHold {
                                id: upHold
                            }
                        }
                        Controls.ToolButton {
                            id: moveDownButton
                            objectName: "prefMoveDown_" + orderRow.index
                            // Tab and the pad reach it, a click does not take the focus from the row
                            focusPolicy: Qt.TabFocus
                            Keys.onPressed: event => {
                                if (event.key === orderRow.keyToRow) {
                                    orderRow.forceActiveFocus(Qt.BacktabFocusReason);
                                    event.accepted = true;
                                }
                            }
                            text: KI18n.i18nc("@action:button", "Move Down")
                            icon.name: "arrow-down"
                            display: Controls.AbstractButton.IconOnly
                            Accessible.name: KI18n.i18nc("@action:button %1 is a library name", "Move %1 down", orderRow.text)
                            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Move down")
                            Controls.ToolTip.visible: hovered || visualFocus || downHold.held
                            Controls.ToolTip.delay: downHold.held ? 0 : Kirigami.Units.toolTipDelay
                            enabled: orderRow.index < form.prefs.orderedViews.length - 1
                            onClicked: form.moveLibrary(orderRow.index, 1)

                            ButtonHold {
                                id: downHold
                            }
                        }
                    }
                }
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Libraries on Home")
        }
        FormCard.FormCard {
            FormCard.FormSectionText {
                text: form.isMalformed("MyMediaExcludes") ? form.malformedNote() : KI18n.i18n("Checked libraries get no tile and no Recently Added row on Home. Hiding a library here does not remove access to it: it stays available in Movies, Shows, Favorites, and Search")
            }
            Repeater {
                model: form.prefs.libraries
                delegate: LibraryCheckRow {
                    id: hideRow

                    required property var modelData

                    objectName: "prefMyMediaExclude_" + modelData.id
                    text: modelData.name
                    accessibleLabel: KI18n.i18nc("@option:check %1 is a library name", "Hide %1 from the Home tiles and Recently Added rows", modelData.name)
                    enabled: !form.isMalformed("MyMediaExcludes")
                    checked: form.listsId(form.prefs.myMediaExcludes, modelData.id)
                    onToggled: form.prefs.setMyMediaExcluded(modelData.id, checked)
                }
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Recently Added rows on Home")
        }
        FormCard.FormCard {
            FormCard.FormSectionText {
                text: form.isMalformed("LatestItemsExcludes") ? form.malformedNote() : KI18n.i18n("Checked libraries get no Recently Added row on Home. Their tiles, Continue Watching, and Next Up are not affected")
            }
            Repeater {
                model: form.prefs.libraries
                delegate: LibraryCheckRow {
                    id: latestRow

                    required property var modelData

                    objectName: "prefLatestExclude_" + modelData.id
                    text: modelData.name
                    accessibleLabel: KI18n.i18nc("@option:check %1 is a library name", "Leave %1 out of the Recently Added rows", modelData.name)
                    enabled: !form.isMalformed("LatestItemsExcludes")
                    checked: form.listsId(form.prefs.latestItemsExcludes, modelData.id)
                    onToggled: form.prefs.setLatestExcluded(modelData.id, checked)
                }
            }
            FormCard.FormSectionText {
                objectName: "prefUnavailableLibraries"
                visible: form.prefs.unavailableLibraryCount > 0
                text: KI18n.i18np("The preferences of %1 library that is not available are kept", "The preferences of %1 libraries that are not available are kept", form.prefs.unavailableLibraryCount)
            }
        }

        FormCard.FormHeader {
            title: KI18n.i18nc("@title:group", "Home sections set in Jellyfin")
        }
        FormCard.FormCard {
            FormCard.FormSectionText {
                text: KI18n.i18n("Read only: Kinefin keeps its own Home layout")
            }
            FormCard.FormSectionText {
                objectName: "prefHomeSectionsStatus"
                visible: form.prefs.homeSectionsStatus !== UserConfigurationModel.HomeSectionsReady || form.prefs.homeSections.length === 0
                text: {
                    switch (form.prefs.homeSectionsStatus) {
                    case UserConfigurationModel.HomeSectionsUnavailable:
                        return KI18n.i18n("The Jellyfin preview is not available");
                    case UserConfigurationModel.HomeSectionsReady:
                        return KI18n.i18n("No sections are set");
                    }
                    return KI18n.i18n("Loading…");
                }
            }
            Repeater {
                model: form.prefs.homeSections
                delegate: Controls.Label {
                    required property int index
                    required property int modelData

                    objectName: "prefHomeSection_" + index
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    textFormat: Text.PlainText
                    text: {
                        switch (modelData) {
                        case UserConfigurationModel.Libraries:
                            return KI18n.i18nc("@item:intable Home section", "Libraries");
                        case UserConfigurationModel.ContinueWatching:
                            return KI18n.i18nc("@item:intable Home section", "Continue Watching");
                        case UserConfigurationModel.NextUp:
                            return KI18n.i18nc("@item:intable Home section", "Next Up");
                        case UserConfigurationModel.RecentlyAdded:
                            return KI18n.i18nc("@item:intable Home section", "Recently Added");
                        }
                        return KI18n.i18nc("@item:intable Home section", "Section not supported by Kinefin");
                    }
                }
            }
        }
    }

    Kirigami.PromptDialog {
        id: leaveDialog
        objectName: "unsavedChangesDialog"

        // Runs once the user chose to leave
        property var proceed: null

        title: KI18n.i18nc("@title:window", "Save Changes?")
        subtitle: KI18n.i18n("The changes to your preferences are not saved")
        standardButtons: Kirigami.Dialog.Cancel
        // The question starts on the answer that loses nothing: a remote's Select must not discard
        onOpened: leaveFocusTimer.restart()
        customFooterActions: [
            Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Discard")
                icon.name: "edit-delete"
                onTriggered: {
                    const leave = leaveDialog.proceed;
                    leaveDialog.close();
                    form.prefs.discard();
                    if (leave)
                        leave();
                }
            },
            Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Save")
                icon.name: "document-save"
                enabled: form.prefs.canSave
                onTriggered: {
                    form.pendingLeave = leaveDialog.proceed;
                    leaveDialog.close();
                    form.prefs.save();
                }
            }
        ]
        onClosed: proceed = null
    }
}
