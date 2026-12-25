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
    ToolTip.visible: hovered && hint !== '' && !down
    ToolTip.text: hint
    ToolTip.delay: 600
    scale: down ? .92 : hovered && !flatStyle ? 1.025 : 1
    Behavior on scale {
        NumberAnimation {
            duration: 135
            easing.type: Easing.OutCubic
        }
    }
    background: Rectangle {
        radius: height / 2
        color: button.accent ? (button.hovered ? '#abfff0' : '#75f1d5') : button.down ? '#47ffffff' : button.segment && button.active ? '#33ffffff' : button.active ? '#2857eccf' : button.hovered ? '#21ffffff' : button.flatStyle ? 'transparent' : '#16ffffff'
        border.width: button.visualFocus || button.active || !button.flatStyle ? 1 : 0
        border.color: button.visualFocus ? '#8eeedf' : button.accent ? '#c6fff4' : '#26e7f8ff'
        Behavior on color {
            ColorAnimation {
                duration: 125
            }
        }
    }
    contentItem: Row {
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
