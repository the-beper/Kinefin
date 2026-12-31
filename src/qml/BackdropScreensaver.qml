// SPDX-FileCopyrightText: 2026 Kinefin contributors
// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The backdrop screensaver: a black layer over the whole window, dialogs and popups included, with one backdrop of a random movie or series at a time and its title, one cross-fading into the next. The controller (BackdropScreensaver, C++) decides when it shows and consumes the input that ends it, so the popup takes no key or click itself and keeps no focus
Controls.Popup {
    id: popup
    objectName: "backdropScreensaver"

    // The BackdropScreensaver controller; null when the application gives none
    property var controller: null
    readonly property bool covering: !!controller && controller.showing
    // The title of the backdrop on screen: it changes when the next picture is shown, not when the controller moves on to it
    property string shownTitle: ""
    // The backdrop the controller is on, which loads in the layer that is not shown yet
    readonly property url slideSource: covering ? controller.source : ""

    parent: Controls.Overlay.overlay
    modal: true
    focus: false
    closePolicy: Controls.Popup.NoAutoClose
    // Above a dialog that is opened later
    z: 100000
    x: 0
    y: 0
    width: parent?.width ?? 0
    height: parent?.height ?? 0
    padding: 0

    // It fades in and goes at once: a popup still fading out would keep taking the input of the window
    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }
    exit: null

    onCoveringChanged: {
        if (covering) {
            open();
        } else {
            close();
            titleFade.stop();
            titleLabel.opacity = 0;
            shownTitle = "";
        }
    }
    onSlideSourceChanged: content.showSlide(slideSource)
    Component.onCompleted: {
        if (covering) {
            open();
            content.showSlide(slideSource);
        }
    }

    Controls.Overlay.modal: Item {}
    background: Rectangle {
        color: "black"
    }

    contentItem: Item {
        id: content

        // The width of the screen, which does not follow a resize of the window: the picture is asked for once at the step that covers it
        readonly property real screenPixelWidth: Screen.width * Screen.devicePixelRatio
        // The picture on screen, and the other one, which the next backdrop loads in and fades in on top of it
        property FadeInImage front: imageA
        readonly property FadeInImage back: front === imageA ? imageB : imageA

        // The next picture loads in the back layer, and the one in front stays until it is fully covered
        function showSlide(slide: url): void {
            if (slide.toString() === "") {
                imageA.source = "";
                imageB.source = "";
                front = imageA;
                return;
            }
            back.source = slide;
        }
        function imageShown(image: FadeInImage): void {
            if (image === back && image.shown && popup.covering)
                showTitle(popup.controller.title);
        }
        function imageOpaque(image: FadeInImage): void {
            if (image !== back || !image.shown || image.opacity < 1)
                return;
            const old = front;
            front = image;
            old.source = "";
        }
        // A backdrop that does not load would leave the layer black for a whole interval: the controller goes on to the next one
        function imageFailed(image: FadeInImage): void {
            if (image === back && image.status === Image.Error && popup.covering && image.source.toString() === popup.slideSource.toString())
                popup.controller.skipSlide();
        }

        // The pointer is of no use over the layer
        HoverHandler {
            cursorShape: Qt.BlankCursor
        }

        Binding {
            target: popup.controller
            property: "pixelWidth"
            value: content.screenPixelWidth
            when: !!popup.controller
        }

        // Only URLs built by JellyfinClient::imageUrl belong here: the controller gives nothing else
        FadeInImage {
            id: imageA
            anchors.fill: parent
            z: content.back === imageA ? 1 : 0
            fillMode: Image.PreserveAspectCrop
            // The widest step of the controller's URLs, a limit and no scale: a size that followed the window would reload the picture at every pixel of a resize
            sourceSize.width: 1920
            onShownChanged: content.imageShown(imageA)
            onOpacityChanged: content.imageOpaque(imageA)
        }
        FadeInImage {
            id: imageB
            anchors.fill: parent
            z: content.back === imageB ? 1 : 0
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: 1920
            onShownChanged: content.imageShown(imageB)
            onOpacityChanged: content.imageOpaque(imageB)
        }
        Connections {
            target: imageA
            function onStatusChanged() {
                content.imageFailed(imageA);
            }
        }
        Connections {
            target: imageB
            function onStatusChanged() {
                content.imageFailed(imageB);
            }
        }

        // Strong where the title is, so that white text keeps its contrast over a bright backdrop
        Rectangle {
            z: 2
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }
            height: titleLabel.height + Kirigami.Units.gridUnit * 9
            opacity: Math.max(imageA.opacity, imageB.opacity)
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 0.4; color: Qt.rgba(0, 0, 0, 0.65) }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.8) }
            }
        }

        // Server text: shown as plain text, never as markup
        Kirigami.Heading {
            id: titleLabel
            objectName: "backdropScreensaverTitle"
            z: 3
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                leftMargin: Math.max(Kirigami.Units.gridUnit * 3, PageMetrics.safeInsetX)
                rightMargin: Math.max(Kirigami.Units.gridUnit * 3, PageMetrics.safeInsetX)
                bottomMargin: Math.max(Kirigami.Units.gridUnit * 3, PageMetrics.safeInsetY)
            }
            level: 1
            text: popup.shownTitle
            textFormat: Text.PlainText
            color: "white"
            elide: Text.ElideRight
            maximumLineCount: 1
            font.weight: Font.Bold
            opacity: 0
        }

        property string pendingTitle: ""
        function showTitle(newTitle: string): void {
            if (newTitle === popup.shownTitle && titleLabel.opacity === 1)
                return;
            pendingTitle = newTitle;
            titleFade.restart();
        }

        // The title goes out and the next one comes in when its picture shows
        SequentialAnimation {
            id: titleFade
            NumberAnimation {
                target: titleLabel
                property: "opacity"
                to: 0
                duration: Kirigami.Units.shortDuration
            }
            ScriptAction {
                script: popup.shownTitle = content.pendingTitle
            }
            NumberAnimation {
                target: titleLabel
                property: "opacity"
                to: 1
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }
    }
}
