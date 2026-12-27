import QtQuick

// The logical handle (and therefore the hit geometry) never stretches. Only
// the optical surface grows and trails the leading edge while dragging.
Item {
    id: thumb
    required property bool pressed
    required property bool hot
    property bool focused: false
    property Item rail: null
    property alias railOpacity: bubble.railOpacity
    property color tint: '#88eaffff'
    readonly property real lift: bubble.pressure
    readonly property real lag: lift * 9 * Math.tanh((x - tail.position) / 12)
    onPressedChanged: if (pressed) tail.position = x
    FrameAnimation {
        id: tail
        property real position: 0
        running: thumb.visible && thumb.lift > 0 && position !== thumb.x
        onTriggered: {
            const delta = thumb.x - position;
            position = Math.abs(delta) < .01 ? thumb.x : thumb.x - delta * Math.exp(-frameTime / .076);
        }
    }
    Rectangle {
        anchors.fill: bubble
        anchors.margins: -1
        anchors.topMargin: 2
        radius: height / 2
        color: '#56010b1a'
    }
    LiquidSurface {
        id: bubble
        objectName: 'thumbLens'
        x: (thumb.width - width - thumb.lag) / 2
        y: (thumb.height - height) / 2
        width: thumb.width + glint * 2 + pressure * 9 + Math.abs(thumb.lag)
        height: thumb.height + glint * 2 + pressure * 5 - Math.abs(thumb.lag) * .2
        hot: thumb.hot
        pressed: thumb.pressed
        focused: thumb.focused
        rail: thumb.rail
        tint: Qt.rgba(thumb.tint.r, thumb.tint.g, thumb.tint.b, thumb.tint.a * (1 - .67 * pressure))
    }
}
