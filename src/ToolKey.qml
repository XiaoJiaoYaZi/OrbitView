import QtQuick
import QtQuick.Controls

AbstractButton {
    id: button
    property string glyph: ""
    property string hint: ""
    property bool active: false
    property bool accent: false
    property bool flatStyle: false
    implicitWidth: text ? label.implicitWidth + 24 : 36
    implicitHeight: 36
    hoverEnabled: true
    Accessible.name: text || hint
    ToolTip.visible: hovered && hint !== ""
    ToolTip.text: hint
    ToolTip.delay: 500
    background: Rectangle {
        radius: button.accent ? width / 2 : 9
        color: button.accent ? (button.hovered ? "#a0ffec" : "#61ebcf") : button.down ? "#234762" : button.active ? "#143b40" : button.hovered ? "#1b3249" : button.flatStyle ? "transparent" : "#df0d1c2e"
        border.width: button.flatStyle || button.accent ? 0 : 1
        border.color: button.active || button.visualFocus ? "#55d5bf" : "#2a3c50"
    }
    contentItem: Item {
        Glyph {
            anchors.centerIn: parent
            icon: button.glyph
            extent: 18
        }
        Text {
            id: label
            anchors.centerIn: parent
            text: button.text
            color: button.active ? "#68ead3" : "#d8e5f2"
            font.pixelSize: 13
            font.weight: Font.Medium
        }
    }
}
