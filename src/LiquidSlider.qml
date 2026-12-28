import QtQuick
import QtQuick.Controls

// Horizontal slider. Keep Qt's input geometry fixed as the lens lifts.
Slider {
    id: control
    implicitWidth: 200
    implicitHeight: 44
    padding: 0
    hoverEnabled: true
    palette.mid: '#52d8e6ff'
    opacity: enabled ? 1 : .45

    HoverHandler { id: hover; blocking: false }
    handle: Item {
        id: thumb
        objectName: 'timeThumb'
        x: control.leftPadding + (control.availableWidth - width) * control.visualPosition
        y: (control.height - height) / 2
        width: 28
        height: 22
        // Stretch the trailing side only. The progress cap stays under the pointer.
        FrameAnimation {
            id: tail
            property real position: 0
            running: thumb.visible && bubble.pressure > 0 && position !== thumb.x
            onTriggered: {
                const delta = thumb.x - position;
                position = Math.abs(delta) < .01 ? thumb.x : thumb.x - delta * Math.exp(-frameTime / .065);
            }
        }
        Rectangle {
            id: bubble
            objectName: 'thumbLens'
            property real pressure: control.pressed ? 1 : 0
            property real glint: control.hovered ? 1 : 0
            readonly property real lag: pressure * 5 * Math.tanh((thumb.x - tail.position) / 12)
            Behavior on pressure {
                NumberAnimation { duration: control.pressed ? 155 : 230; easing.type: Easing.OutCubic }
            }
            Behavior on glint { NumberAnimation { duration: 150; easing.type: Easing.OutQuad } }
            x: (thumb.width - width - lag) / 2
            y: (thumb.height - height) / 2
            width: 36 + 14 * pressure + Math.abs(lag) + 2 * glint * (1 - pressure)
            height: 24 + 9 * pressure - Math.abs(lag) * .2 + glint * (1 - pressure)
            radius: height / 2
            visible: !lens.visible || control.visualFocus
            color: lens.visible ? 'transparent' : '#42ffffff'
            border.color: control.visualFocus ? control.palette.highlight : '#c0ffffff'
        }
    }
    onPressedChanged: if (pressed) tail.position = thumb.x

    background: Item {
        id: track
        readonly property real firstStop: control.leftPadding + thumb.width / 2
        readonly property real span: Math.max(0, control.availableWidth - thumb.width)
        readonly property real cap: thumb.x + thumb.width / 2
        readonly property real thickness: 5.5
        ShaderEffect {
            id: lens
            anchors.fill: parent
            anchors.margins: -16
            visible: GraphicsInfo.api !== GraphicsInfo.Software && status !== ShaderEffect.Error
            property vector2d extent: Qt.vector2d(width, height)
            property vector2d thumbSize: Qt.vector2d(bubble.width, bubble.height)
            property real lag: bubble.lag
            property real lift: bubble.pressure
            property real glint: bubble.glint
            property vector2d light: Qt.vector2d(hover.point.position.x - track.cap,
                                                 hover.point.position.y - control.height / 2)
            property vector4d rail: Qt.vector4d(track.firstStop - x, track.span, track.cap - x, track.thickness)
            property real direction: control.mirrored ? -1 : 1
            property color accent: control.palette.highlight
            property color inactive: control.palette.mid
            fragmentShader: 'qrc:/src/sliderlens.frag.qsb'
        }
        Rectangle {
            visible: !lens.visible
            x: track.firstStop - radius
            anchors.verticalCenter: parent.verticalCenter
            width: track.span + height
            height: track.thickness
            radius: height / 2
            color: control.palette.mid
            Rectangle {
                width: parent.width * control.position
                x: control.mirrored ? parent.width - width : 0
                height: parent.height
                radius: height / 2
                color: control.palette.highlight
            }
        }
    }
}
