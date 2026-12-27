import QtQuick

LiquidSurface {
    id: plate
    property bool dense: false
    radius: 26
    frost: dense ? .96 : .09
    Rectangle {
        z: -1
        anchors.fill: parent
        anchors.margins: -1
        anchors.topMargin: 2
        radius: plate.radius + 1
        color: '#28020612'
    }
    MouseArea {
        anchors.fill: parent
        onWheel: event => event.accepted = true
    }
}
