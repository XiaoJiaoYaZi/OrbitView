import QtQuick
import QtQuick.Controls

Switch {
    id: control
    required property bool active
    checked: active
    implicitWidth: 46
    implicitHeight: 44
    padding: 0
    hoverEnabled: true
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
    contentItem: null
    background: null
    opacity: enabled ? 1 : .45

    // Let even a short tap finish lifting. Re-grabbing during the descent
    // reverses from the current height, without flashing the opaque thumb.
    onDownChanged: {
        if (down) {
            lower.stop();
            raiseLens.restart();
        } else if (!raiseLens.running) {
            lower.restart();
        }
    }
    NumberAnimation {
        id: raiseLens
        target: track
        property: 'pressure'
        to: 1
        duration: 140
        easing.type: Easing.OutCubic
        onFinished: if (!control.down) lower.restart()
    }
    NumberAnimation {
        id: lower
        target: track
        property: 'pressure'
        to: 0
        duration: 240
        easing.type: Easing.InOutQuad
    }
    HoverHandler { id: hover; blocking: false }
    indicator: Item {
        id: track
        objectName: 'thumbLens'
        anchors.centerIn: parent
        width: 46
        height: 20
        property real pressure: 0
        // Switch.position previews the drag; only onToggled changes the model.
        // Keep the optical center under the finger between the two end stops.
        property real travel: Math.max(0, Math.min(1, .5 + (control.visualPosition - .5) * 2.15))
        Behavior on travel {
            NumberAnimation {
                duration: control.down ? 96 : 210
                easing.type: control.down ? Easing.OutQuad : Easing.OutBack
                easing.overshoot: .55
            }
        }
        property real fill: control.position >= .5 ? 1 : 0
        Behavior on fill {
            NumberAnimation { duration: 315; easing.type: Easing.InOutQuad }
        }
        readonly property color railColor: Qt.rgba(.34 - .15 * fill, .385 + .42 * fill, .46 - .10 * fill, 1)
        readonly property real centerX: width / 2 + (travel - .5) * (16 + 5 * pressure)
        readonly property real thumbWidth: 27 + 16 * pressure
        readonly property real thumbHeight: 17 + 11 * pressure
        ShaderEffect {
            id: lens
            anchors.fill: parent
            anchors.margins: -16
            visible: GraphicsInfo.api !== GraphicsInfo.Software && status !== ShaderEffect.Error
            property vector2d extent: Qt.vector2d(width, height)
            property vector2d railSize: Qt.vector2d(track.width, track.height)
            property vector2d thumbSize: Qt.vector2d(track.thumbWidth, track.thumbHeight)
            property real shift: track.centerX - track.width / 2
            property color railColor: track.railColor
            property real pressure: track.pressure
            property real glint: control.hovered ? 1 : 0
            property vector2d light: Qt.vector2d(hover.point.position.x - control.width / 2,
                                                 hover.point.position.y - control.height / 2)
            Behavior on glint { NumberAnimation { duration: 140 } }
            fragmentShader: 'qrc:/src/switchlens.frag.qsb'
        }
        Rectangle {
            visible: !lens.visible
            anchors.fill: parent
            radius: height / 2
            color: track.railColor
            Rectangle {
                x: track.centerX - width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: track.thumbWidth
                height: track.thumbHeight
                radius: height / 2
                color: Qt.rgba(1, 1, 1, 1 - .72 * track.pressure)
                border.color: 'white'
            }
        }
        Rectangle {
            visible: control.visualFocus
            anchors.fill: parent
            anchors.margins: -2
            radius: height / 2
            color: 'transparent'
            border.color: '#89f4dc'
        }
    }
}
