// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

// The subtitle tracks of the playback and Off, one checked: the picture-in-picture window's Subtitles menu, and the first entries of the full player's, which adds its own after them
Controls.Menu {
    id: self
    required property var player
    // The prefix of the entries' object names, so each instance has names of its own
    property string namePrefix: "player"

    Controls.MenuItem {
        objectName: self.namePrefix + "SubtitlesOff"
        text: KI18n.i18nc("@item:inmenu no subtitles", "Off")
        checkable: true
        autoExclusive: true
        checked: !(self.player?.subtitleTracks ?? []).some(track => track.selected)
        onTriggered: self.player?.selectSubtitleTrack(0)
    }
    Instantiator {
        model: self.player?.subtitleTracks ?? []
        delegate: PlainMenuItem {
            required property var modelData
            plainText: modelData.name
            checkable: true
            autoExclusive: true
            checked: modelData.selected
            onTriggered: self.player?.selectSubtitleTrack(modelData.id)
        }
        onObjectAdded: (index, object) => self.insertItem(index + 1, object)
        onObjectRemoved: (index, object) => self.removeItem(object)
    }
}
