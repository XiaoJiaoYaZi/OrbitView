import QtQuick
import QtQuick.Controls

AbstractButton {
    id: button
    property string glyph: ''
    property string hint: ''
    property bool active: false
    property bool accent: false
    property bool flatStyle: false
    property bool segment: false
    property color textTint: active ? '#91f5e0' : '#f1f5ff'
    implicitWidth: text ? label.implicitWidth + 26 + (glyph ? 26 : 0) : 44
    implicitHeight: 44
    hoverEnabled: true
    Accessible.name: text || hint
    background: LiquidSurface {
        hot: button.hovered
        pressed: button.down
        focused: button.visualFocus
        opacity: !button.flatStyle || button.active || focused ? 1 : glint
        visible: opacity > 0
        frost: button.segment ? .68 : .28
        tint: button.accent ? '#d575f1d5' : button.active ? (button.segment ? '#38c6eaff' : '#3557eccf') : '#14ffffff'
        Behavior on tint { ColorAnimation { duration: 150 } }
        scale: 1 + glint * .025 + pressure * .07
    }
    contentItem: Row {
        scale: button.down ? .93 : 1
        Behavior on scale {
            NumberAnimation { duration: 165; easing.type: Easing.OutCubic }
        }
        spacing: 7
        leftPadding: Math.max(0, (width - (button.glyph ? 20 : 0) - label.implicitWidth - (button.glyph && button.text ? spacing : 0)) / 2)
        Glyph {
            visible: !!button.glyph
            anchors.verticalCenter: parent.verticalCenter
            icon: button.glyph
            extent: 20
        }
        Text {
            id: label
            visible: !!text
            anchors.verticalCenter: parent.verticalCenter
            text: button.text
            color: button.segment ? (button.active ? 'white' : '#c4d0e1') : button.textTint
            font.pixelSize: 14
            font.weight: button.active ? Font.DemiBold : Font.Medium
        }
    }
}
