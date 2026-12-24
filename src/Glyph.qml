import QtQuick

Item {
    id: holder
    property string icon
    property int extent: 18
    implicitWidth: extent
    implicitHeight: extent
    Image {
        anchors.fill: parent
        source: holder.icon ? "qrc:/assets/icons/" + holder.icon + ".svg" : ""
        sourceSize.width: holder.extent * 2
        sourceSize.height: holder.extent * 2
        fillMode: Image.PreserveAspectFit
    }
}
