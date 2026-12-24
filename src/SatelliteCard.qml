import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "satelliteCard"
    required property var dataRow
    required property bool following
    required property real maxHeight
    property bool expanded: false
    readonly property bool station: dataRow.code === "25544"
    signal dismiss
    signal track
    function openDetails() {
        details.cancelFlick();
        expanded = true;
        details.contentY = 0;
    }
    radius: 14
    color: "#f40a1728"
    border.color: "#2c4157"
    height: header.height + details.height + footer.height + 24
    MouseArea {
        anchors.fill: parent
        onWheel: e => e.accepted = true
    }
    component LabelText: Text {
        color: "#9cb4cb"
        font.pixelSize: 12
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component DataLine: Item {
        id: line
        required property string symbol
        required property string title
        required property string value
        property color tint: "#e7f0fc"
        width: parent.width
        height: Math.max(31, valueText.implicitHeight + 12)
        Rectangle {
            width: parent.width
            height: 1
            color: "#203045"
        }
        Glyph {
            icon: line.symbol
            extent: 14
            anchors.verticalCenter: parent.verticalCenter
        }
        LabelText {
            id: keyText
            x: 20
            anchors.verticalCenter: parent.verticalCenter
            text: line.title
        }
        LabelText {
            id: valueText
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            width: parent.width - keyText.x - keyText.width - 8
            horizontalAlignment: Text.AlignRight
            text: line.value || "暂无资料"
            color: line.value ? line.tint : "#849bb3"
            wrapMode: Text.Wrap
            elide: Text.ElideNone
            font.weight: Font.DemiBold
        }
    }
    Column {
        id: header
        x: 16
        y: 12
        width: parent.width - 32
        spacing: 4
        RowLayout {
            width: parent.width
            spacing: 6
            Glyph {
                icon: panel.dataRow.kind === 5 ? "starlink" : "sat"
                extent: 16
            }
            LabelText {
                text: panel.dataRow.group || ""
                color: "#6be4ce"
                font.weight: Font.DemiBold
            }
            LabelText {
                text: "·  " + (panel.dataRow.orbit || "")
                Layout.fillWidth: true
            }
            ToolKey {
                flatStyle: true
                glyph: "close"
                implicitWidth: 22
                implicitHeight: 22
                hint: "取消选择"
                onClicked: panel.dismiss()
            }
        }
        LabelText {
            width: parent.width
            text: panel.dataRow.title || panel.dataRow.name || ""
            font.pixelSize: 18
            font.bold: true
            color: "#f0f6ff"
            maximumLineCount: 2
            wrapMode: Text.Wrap
        }
        LabelText {
            width: parent.width
            text: (panel.dataRow.title ? panel.dataRow.name + "   ·   " : "") + "NORAD " + (panel.dataRow.code || "")
        }
        Item {
            width: 1
            height: 2
        }
        Row {
            width: parent.width
            Repeater {
                model: 2
                Column {
                    required property int index
                    width: header.width / 2
                    spacing: 2
                    LabelText {
                        text: index ? "飞行速度" : "飞行高度"
                    }
                    LabelText {
                        text: (index ? panel.dataRow.speedHour : panel.dataRow.lv) || ""
                        font.pixelSize: 14
                        font.bold: true
                        color: "#eaf3ff"
                    }
                }
            }
        }
        Item {
            width: 1
            height: 2
        }
        LabelText {
            visible: !panel.expanded
            text: panel.dataRow.location || ""
            width: parent.width
            font.pixelSize: 11
        }
    }
    Flickable {
        id: details
        objectName: "satelliteFacts"
        anchors.top: header.bottom
        width: panel.width - 12
        x: 6
        height: panel.expanded ? Math.min(contentHeight, Math.max(0, panel.maxHeight - header.height - footer.height - 24)) : 0
        visible: height > 0
        contentWidth: width
        contentHeight: facts.height
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        WheelHandler {
            target: null
            onWheel: event => {
                details.cancelFlick();
                const step = event.pixelDelta.y || event.angleDelta.y * 0.55;
                details.contentY = Math.max(0, Math.min(details.contentHeight - details.height, details.contentY - step));
                event.accepted = true;
            }
        }
        ScrollBar.vertical: ScrollBar {
            policy: details.contentHeight > details.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        }
        Column {
            id: facts
            x: 10
            width: parent.width - 20
            Item {
                width: parent.width
                height: visible ? width * .51 + 6 : 0
                visible: panel.station
                Image {
                    id: photo
                    anchors.fill: parent
                    anchors.bottomMargin: 6
                    fillMode: Image.PreserveAspectCrop
                    source: panel.station ? "qrc:/assets/iss.jpg" : ""
                    clip: true
                }
                Rectangle {
                    anchors.right: photo.right
                    anchors.bottom: photo.bottom
                    width: 48
                    height: 19
                    color: "#c0000a16"
                    LabelText {
                        anchors.centerIn: parent
                        text: "NASA"
                        color: "white"
                        font.pixelSize: 10
                    }
                }
            }
            LabelText {
                width: parent.width
                visible: !!panel.dataRow.summary
                text: panel.dataRow.summary || ""
                color: "#c0d2e4"
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                lineHeight: 1.2
                bottomPadding: 8
            }
            DataLine {
                symbol: "position"
                title: "星下点"
                value: panel.dataRow.location || ""
            }
            DataLine {
                symbol: "sun"
                title: "日照状态"
                value: panel.dataRow.light || ""
                tint: value === "阳光照射" ? "#ffd185" : "#a3c6fa"
            }
            DataLine {
                symbol: "orbit"
                title: "轨道周期"
                value: panel.dataRow.period || ""
            }
            DataLine {
                symbol: "ellipse"
                title: "近地点 / 远地点"
                value: panel.dataRow.apsides || ""
            }
            DataLine {
                symbol: "inclination"
                title: "轨道倾角"
                value: panel.dataRow.inclination || ""
            }
            DataLine {
                symbol: "ellipse"
                title: "偏心率"
                value: panel.dataRow.eccentricity || ""
            }
            DataLine {
                symbol: "speed"
                title: "轨道速度"
                value: panel.dataRow.rv || ""
            }
            DataLine {
                symbol: "number"
                title: "国际编号"
                value: panel.dataRow.designator || ""
            }
            DataLine {
                symbol: "agency"
                title: panel.dataRow.agency ? "合作机构" : "所属国家或机构"
                value: panel.dataRow.agency || panel.dataRow.owner || ""
            }
            DataLine {
                symbol: "date"
                title: "发射日期"
                value: panel.dataRow.launch || ""
            }
            DataLine {
                symbol: "launch"
                title: "发射场"
                value: panel.dataRow.site || ""
            }
            DataLine {
                symbol: "date"
                title: "轨道历元 (UTC)"
                value: panel.dataRow.epoch || ""
            }
            DataLine {
                symbol: "orbit"
                title: "相对推演时刻"
                value: panel.dataRow.age || ""
            }
            LabelText {
                width: parent.width
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                lineHeight: 1.22
                topPadding: 7
                bottomPadding: 6
                font.pixelSize: 11
                text: "飞行高度相对地球椭球面计算。近、远地点采用历元平均轨道和地球赤道半径，数值可能与即时高度略有差异。"
            }
        }
    }
    Rectangle {
        visible: details.visible && !details.atYEnd
        width: panel.width - 38
        height: 16
        x: 16
        anchors.bottom: details.bottom
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#000a1728"
            }
            GradientStop {
                position: 1
                color: "#ff0a1728"
            }
        }
    }
    RowLayout {
        id: footer
        anchors.top: details.bottom
        x: 16
        width: parent.width - 32
        height: 42
        ToolKey {
            objectName: "moreFacts"
            text: panel.expanded ? "收起详情  −" : "卫星详情  +"
            implicitHeight: 30
            onClicked: {
                if (panel.expanded)
                    panel.expanded = false;
                else
                    panel.openDetails();
            }
        }
        Item {
            Layout.fillWidth: true
        }
        ToolKey {
            objectName: "satFollow"
            text: panel.following ? "取消跟随" : "跟随"
            active: true
            implicitHeight: 30
            onClicked: panel.track()
        }
    }
}
