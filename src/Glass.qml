import QtQuick
import QtQuick.Effects

// All panels sample one reduced-resolution copy of the scene, never other controls.
Item {
    id: plate
    required property Item backdrop
    property real radius: 26
    property bool dense: false
    property real frost: dense ? 0.52 : 0.39
    property real ratio: backdrop ? backdrop.width / Math.max(1, backdrop.parent.width) : 1
    readonly property point origin: {
        x;
        y;
        parent.x;
        parent.y;
        return backdrop ? mapToItem(backdrop.parent, 0, 0) : Qt.point(0, 0);
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        anchors.topMargin: 2
        radius: plate.radius + 1
        color: '#28020612'
    }
    ShaderEffectSource {
        id: sample
        visible: false
        sourceItem: plate.visible ? plate.backdrop : null
        sourceRect: Qt.rect(plate.origin.x * plate.ratio, plate.origin.y * plate.ratio, plate.width * plate.ratio, plate.height * plate.ratio)
        textureSize: Qt.size(Math.max(2, Math.ceil(plate.width * plate.ratio)), Math.max(2, Math.ceil(plate.height * plate.ratio)))
        smooth: true
    }
    Rectangle {
        id: shape
        anchors.fill: parent
        radius: plate.radius
        visible: false
        layer.enabled: true
    }
    MultiEffect {
        anchors.fill: parent
        autoPaddingEnabled: false
        source: sample
        maskEnabled: true
        maskSource: shape
        saturation: 0.38
        brightness: 0.08
    }
    Rectangle {
        anchors.fill: parent
        radius: plate.radius
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Qt.rgba(.18, .235, .326, plate.frost + .10)
            }
            GradientStop {
                position: .34
                color: Qt.rgba(.073, .112, .19, plate.frost)
            }
            GradientStop {
                position: 1
                color: Qt.rgba(.047, .071, .129, plate.frost + .13)
            }
        }
        border.color: '#44ddedff'
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.max(0, plate.radius - 1)
            color: 'transparent'
            border.color: '#0bffffff'
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.max(0, parent.width - plate.radius * 1.65)
            height: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop {
                    position: 0
                    color: '#00ffffff'
                }
                GradientStop {
                    position: .23
                    color: '#7dffffff'
                }
                GradientStop {
                    position: 1
                    color: '#00ffffff'
                }
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        onWheel: event => event.accepted = true
    }
}
