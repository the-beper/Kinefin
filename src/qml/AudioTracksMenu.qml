// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls

// The audio tracks of the playback, the current one checked: the picture-in-picture window's Audio menu, and the first entries of the full player's, which adds its own after them
Controls.Menu {
    id: self
    required property var player

    Instantiator {
        model: self.player?.audioTracks ?? []
        delegate: PlainMenuItem {
            required property var modelData
            plainText: modelData.name
            checkable: true
            autoExclusive: true
            checked: modelData.selected
            onTriggered: self.player?.selectAudioTrack(modelData.id)
        }
        onObjectAdded: (index, object) => self.insertItem(index, object)
        onObjectRemoved: (index, object) => self.removeItem(object)
    }
}
