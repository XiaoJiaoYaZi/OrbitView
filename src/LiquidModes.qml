import QtQuick
import QtQuick.Controls
import Orbit 1.0

Item {
    id: modes
    required property Globe controller
    required property Item backdrop
    required property Item frosted
    required property point sceneOrigin
    readonly property real stepWidth: (width - 8) / 2
    // Move immediately on input, then follow zoom again after the camera settles.
    property int requested: -1
    readonly property int selected: requested >= 0 && controller.moving ? requested : controller.overview ? 0 : 1
    function choose(index: int) {
        requested = index;
        controller.flyView(index === 0);
        if (!controller.moving)
            requested = -1;
    }
    Connections {
        target: modes.controller
        function onMovingChanged() {
            if (!modes.controller.moving)
                modes.requested = -1;
        }
    }
    // Drag writes the position directly. Settle explicitly from the last dragged
    // position, even if releasing or cancelling leaves the selection unchanged.
    property real slide: 0
    readonly property bool pressed: drag.active || wideButton.down || nearButton.down
    Component.onCompleted: slide = selected
    onPressedChanged: {
        if (pressed && lens.pressure === 0)
            trail.position = slide;
    }
    // The leading edge tracks input directly. Only the trailing glass lags;
    // decay in seconds, so a stationary pointer also lets it round out again.
    FrameAnimation {
        id: trail
        property real position: 0
        running: modes.visible && (modes.pressed || lens.pressure > 0) && modes.slide !== position
        onTriggered: {
            const d = modes.slide - position;
            position = Math.abs(d) < .0005 ? modes.slide : modes.slide - d * Math.exp(-frameTime / .076);
        }
    }
    onSelectedChanged: {
        if (!drag.active)
            modes.settleToSelection();
    }
    function settleToSelection() {
        settle.to = selected;
        settle.restart();
    }
    NumberAnimation {
        id: settle
        target: modes
        property: "slide"
        duration: 350
        easing.type: Easing.OutBack
        easing.overshoot: .68
    }
    HoverHandler {
        id: hover
        blocking: false
        cursorShape: Qt.PointingHandCursor
    }
    DragHandler {
        id: drag
        target: null
        yAxis.enabled: false
        dragThreshold: 3
        onActiveTranslationChanged: {
            if (!active)
                return;
            const x = (centroid.position.x - 4) / modes.stepWidth - .5;
            const stop = Math.max(0, Math.min(1, x));
            // Resist motion past either end without changing the release target.
            const extra = x - stop;
            settle.stop();
            modes.slide = stop + extra / (1 + 14 * Math.abs(extra));
        }
        onGrabChanged: (transition, point) => {
            // The centroid is reset at release. Use the event's scene coordinate instead.
            if (transition === PointerDevice.UngrabExclusive) {
                const pos = modes.mapFromItem(null, point.scenePosition);
                modes.choose(pos.x < modes.width / 2 ? 0 : 1);
                modes.settleToSelection();
            } else if (transition === PointerDevice.CancelGrabExclusive) {
                modes.settleToSelection();
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        onWheel: event => event.accepted = true
    }
    // The foreground is a separate alpha mask. Its white and blue versions
    // must never be painted on top of each other at the moving boundary.
    Item {
        id: labels
        anchors.fill: parent
        // Keep this subtree live when the compact catalog hides the control.
        Repeater {
            model: 2
            delegate: Item {
                required property int index
                x: 4 + index * modes.stepWidth
                width: modes.stepWidth
                height: labels.height
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 6
                    width: 27
                    height: 24
                    sourceSize: Qt.size(81, 72)
                    source: index === 0 ? "qrc:/assets/icons/mode-orbits.svg" : "qrc:/assets/icons/mode-satellite.svg"
                    fillMode: Image.PreserveAspectFit
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 30
                    height: 16
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: "white"
                    text: index === 0 ? wideButton.text : nearButton.text
                }
            }
        }
    }
    ShaderEffectSource {
        id: artwork
        sourceItem: labels
        hideSource: !fallback.visible
        visible: false
        smooth: true
    }
    ShaderEffect {
        id: lens
        objectName: "viewLens"
        anchors.fill: parent
        anchors.margins: -17
        // Expand the rendered track, not the hit targets or the drag coordinates.
        scale: 1 + .034 * pressure
        property var sceneTexture: modes.backdrop
        property var blurTexture: modes.frosted
        property var labelTexture: artwork
        property vector2d extent: Qt.vector2d(modes.width, modes.height)
        property vector2d origin: Qt.vector2d(modes.sceneOrigin.x, modes.sceneOrigin.y)
        property real padding: -anchors.margins
        property vector2d sceneSize: Qt.vector2d(modes.backdrop.width, modes.backdrop.height)
        property real travel: modes.slide
        property real pressure: modes.pressed ? 1 : 0
        property real glint: hover.hovered || modes.pressed ? 1 : 0
        // Limit the extra length even if a pointer event skips the whole track.
        property real lag: pressure * 12 * Math.tanh((modes.slide - trail.position) * modes.stepWidth / 14)
        // Follow fast moves directly and fade in place when the pointer leaves.
        property point light
        Binding on light {
            when: drag.active || hover.hovered
            value: drag.active ? drag.centroid.position : hover.point.position
            restoreMode: Binding.RestoreNone
        }
        Behavior on pressure {
            id: liftMotion
            // Let the lens start snapping horizontally before it loses height.
            NumberAnimation {
                duration: liftMotion.targetValue ? 190 : 265
                easing.type: liftMotion.targetValue ? Easing.OutCubic : Easing.InOutQuad
            }
        }
        Behavior on glint { NumberAnimation { duration: 160; easing.type: Easing.OutQuad } }
        fragmentShader: "qrc:/src/viewlens.frag.qsb"
    }
    Rectangle {
        id: fallback
        z: -1
        anchors.fill: parent
        visible: lens.status === ShaderEffect.Error || GraphicsInfo.api === GraphicsInfo.Software
        radius: height / 2
        color: '#dc152035'
        Rectangle {
            x: 4 + modes.slide * modes.stepWidth
            y: 4
            width: modes.stepWidth
            height: parent.height - 8
            radius: height / 2
            color: '#48ffffff'
        }
    }
    component Segment: AbstractButton {
        required property int index
        readonly property bool current: modes.selected === index
        x: 4 + index * modes.stepWidth
        y: 4
        width: modes.stepWidth
        height: modes.height - 8
        hoverEnabled: true
        Accessible.name: text
        Accessible.role: Accessible.RadioButton
        Accessible.checked: current
        onClicked: modes.choose(index)
        background: Rectangle {
            radius: height / 2
            color: fallback.visible && parent.hovered ? '#21ffffff' : 'transparent'
            Behavior on color { ColorAnimation { duration: 160 } }
            border.color: parent.visualFocus ? '#89f4dc' : 'transparent'
        }
        contentItem: Item {}
    }
    Segment { id: wideButton; index: 0; objectName: 'overview'; text: '天体总览' }
    Segment { id: nearButton; index: 1; objectName: 'closeup'; text: '卫星近景' }
}
