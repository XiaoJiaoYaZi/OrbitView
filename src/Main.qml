import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Orbit 1.0
import MapNative 1.0

ApplicationWindow {
    id: win
    width: 1360
    height: 850
    minimumWidth: 970
    minimumHeight: 670
    visible: true
    color: "#040b18"
    title: "OrbitView  ·  卫星与天体追踪"
    readonly property color ink: "#e7effa"
    readonly property color muted: "#8da4bb"
    readonly property color cyan: "#69ead1"
    readonly property var icons: ["sat", "sun", "moon", "comet", "rock", "starlink"]
    readonly property var names: ["其他卫星", "太阳", "月亮", "彗星", "小行星", "星链"]
    readonly property var groups: ["精选", "全部", "空间站", "导航", "气象", "对地观测", "科学", "通信", "其他"]
    readonly property var info: globe.detail
    readonly property var time: globe.clock
    property int mask: 31
    property int category: 0
    property int savedLayers: 31
    property bool savedOverview: true
    property int catalogRevision: 0
    function soloStarlink() {
        if (mask === 32) {
            mask = savedLayers;
            globe.flyView(savedOverview);
            quickKind = -1;
        } else {
            savedLayers = mask;
            savedOverview = globe.overview;
            globe.flyView(false);
            mask = 32;
            quickKind = 5;
            flybys = false;
            objects.positionViewAtBeginning();
        }
        filter();
    }
    property bool flybys: false
    property bool actual: false
    property var results: []
    property var shortcuts: []
    property int quickKind: -1
    function jump(kind) {
        let matches = kind === 5 ? (globe.starlinkCount ? [globe.starlinkAt(0)] : []) : shortcuts.filter(o => o.kind === kind);
        if (!matches.length)
            return;
        flybys = false;
        quickKind = kind;
        objects.positionViewAtBeginning();
        choose(matches[0]);
    }
    function filter() {
        globe.filter(category, mask);
    }
    function choose(item) {
        if (!item || item.idx === undefined)
            return;
        if (query.text.length && (item.kind === 5 || quickKind === 5)) {
            quickKind = item.kind === 5 ? 5 : -1;
            flybys = false;
        }
        mask |= 1 << item.kind;
        if (item.kind === 0 && category !== 1 && groups[category] !== item.group && !(category === 0 && ["空间站", "导航", "科学", "气象"].includes(item.group)))
            category = groups.indexOf(item.group);
        filter();
        globe.flyTo(item.idx);
        query.clear();
        globe.forceActiveFocus();
    }
    function populate() {
        ++catalogRevision;
        let a = [];
        for (let code of ["25544", "48274", "20580"]) {
            let match = globe.search(code);
            if (match.length && match[0].code === code)
                a.push(match[0]);
        }
        shortcuts = a.concat(Array.from(globe.catalog));
    }
    Component.onCompleted: {
        populate();
        if (Qt.application.arguments.includes("--starlink") && globe.starlinkCount)
            soloStarlink();
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            query.clear();
            globe.forceActiveFocus();
            globe.select(-1);
        }
    }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: query.forceActiveFocus()
    }
    Shortcut {
        sequence: "Space"
        enabled: !query.activeFocus
        onActivated: globe.play(time.rate ? 0 : 1)
    }
    component Caption: Text {
        color: win.muted
        font.pixelSize: 12
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
    component Panel: Rectangle {
        color: "#e00b192a"
        border.color: "#293c51"
        radius: 14
    }
    component Separator: Rectangle {
        height: 1
        color: "#1e3043"
        width: parent.width
    }
    component CatalogRow: AbstractButton {
        id: entry
        required property var itemData
        height: 46
        hoverEnabled: true
        width: parent.width
        onClicked: choose(itemData)
        background: Rectangle {
            radius: 8
            color: info.idx === entry.itemData.idx ? "#143039" : entry.hovered ? "#172a40" : "transparent"
        }
        contentItem: RowLayout {
            spacing: 10
            Item {
                width: 1
            }
            Glyph {
                icon: icons[entry.itemData.kind] || ""
                extent: 17
            }
            Caption {
                Layout.fillWidth: true
                text: entry.itemData.name || ""
                color: info.idx === entry.itemData.idx ? cyan : ink
                font.pixelSize: 13
            }
            Caption {
                Layout.maximumWidth: 96
                text: entry.itemData.code || ""
                font.pixelSize: 11
            }
            Glyph {
                icon: "arrow"
                extent: 13
                opacity: .65
            }
            Item {
                width: 1
            }
        }
    }
    Rectangle {
        id: side
        anchors.left: parent.left
        height: parent.height
        width: win.width < 1120 ? 266 : 306
        color: "#0a1524"
        z: 3
        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: "#23364a"
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            anchors.topMargin: 22
            anchors.bottomMargin: 14
            spacing: 0
            RowLayout {
                spacing: 9
                Glyph {
                    icon: "logo"
                    extent: 38
                }
                Text {
                    text: "OrbitView"
                    font.family: "Segoe UI"
                    font.pixelSize: 25
                    font.weight: Font.DemiBold
                    color: ink
                }
                Item {
                    Layout.fillWidth: true
                }
                Caption {
                    text: "轨道追踪"
                    font.letterSpacing: 2
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 42
                Layout.topMargin: 18
                radius: 10
                color: "#101f32"
                border.color: query.activeFocus ? cyan : "#263b52"
                Glyph {
                    anchors.left: parent.left
                    anchors.leftMargin: 13
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "search"
                    extent: 17
                }
                TextField {
                    id: query
                    objectName: "search"
                    anchors.fill: parent
                    leftPadding: 40
                    rightPadding: 34
                    background: null
                    color: ink
                    font.pixelSize: 13
                    placeholderText: "搜索名称或 NORAD 编号"
                    placeholderTextColor: muted
                    selectByMouse: true
                    onTextChanged: results = globe.search(text)
                    onAccepted: if (results.length)
                        choose(results[0])
                }
                ToolKey {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: query.text.length
                    flatStyle: true
                    glyph: "close"
                    hint: "清除"
                    onClicked: query.clear()
                }
            }
            ColumnLayout {
                visible: !query.text.length
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0
                RowLayout {
                    Layout.topMargin: 20
                    Layout.bottomMargin: 8
                    spacing: 8
                    Glyph {
                        icon: "layers"
                        extent: 16
                    }
                    Caption {
                        text: "显示图层"
                        font.pixelSize: 13
                        color: "#b6c8dc"
                        font.bold: true
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    ToolKey {
                        objectName: "soloStarlink"
                        text: mask === 32 ? "恢复" : "只看星链"
                        active: mask === 32
                        implicitWidth: 62
                        implicitHeight: 24
                        enabled: globe.starlinkCount > 0
                        flatStyle: true
                        onClicked: soloStarlink()
                    }
                    ToolKey {
                        objectName: "allLayers"
                        implicitWidth: 58
                        text: mask === 63 ? "全部关闭" : "全部开启"
                        flatStyle: true
                        height: 24
                        implicitHeight: 24
                        onClicked: {
                            mask = mask === 63 ? 0 : 63;
                            filter();
                        }
                    }
                }
                Repeater {
                    model: [0, 5, 1, 2, 3, 4]
                    delegate: AbstractButton {
                        id: layer
                        required property int modelData
                        readonly property int index: modelData
                        objectName: "layer" + index
                        Layout.fillWidth: true
                        Layout.preferredHeight: win.height < 750 ? 32 : 40
                        hoverEnabled: true
                        readonly property bool on: !!(mask & (1 << index))
                        Accessible.name: names[index]
                        onClicked: jump(index)
                        ToolTip.visible: hovered && !toggle.hovered
                        ToolTip.delay: 500
                        ToolTip.text: "定位" + names[index] + "并查看列表"
                        background: Rectangle {
                            radius: 8
                            color: layer.hovered ? "#13243a" : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 11
                            opacity: layer.on ? 1 : .55
                            Item {
                                width: 0
                            }
                            Glyph {
                                icon: icons[layer.index]
                                extent: 20
                            }
                            Caption {
                                text: names[layer.index]
                                font.pixelSize: 14
                                color: ink
                                Layout.fillWidth: true
                            }
                            Caption {
                                text: [(globe.count - globe.starlinkCount).toLocaleString(Qt.locale("en_US"), "f", 0), "1", "1", shortcuts.filter(o => o.kind === 3).length, shortcuts.filter(o => o.kind === 4).length, globe.starlinkCount.toLocaleString(Qt.locale("en_US"), "f", 0)][layer.index]
                                font.family: "Consolas"
                                font.pixelSize: 13
                            }
                            AbstractButton {
                                id: toggle
                                objectName: "toggle" + layer.index
                                implicitWidth: 35
                                implicitHeight: 31
                                Accessible.name: "显示" + names[layer.index]
                                checkable: false
                                onClicked: {
                                    mask ^= 1 << layer.index;
                                    filter();
                                }
                                contentItem: Item {
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 32
                                        height: 18
                                        radius: 9
                                        color: layer.on ? "#4ed5bc" : "#374960"
                                        Rectangle {
                                            x: layer.on ? 16 : 2
                                            y: 2
                                            width: 14
                                            height: 14
                                            radius: 7
                                            color: layer.on ? "#08232b" : "#b8c7d5"
                                            Behavior on x {
                                                NumberAnimation {
                                                    duration: 120
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                            Item {
                                width: 1
                            }
                        }
                    }
                }
                ComboBox {
                    id: combo
                    objectName: "filter"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 37
                    Layout.topMargin: 8
                    model: groups
                    currentIndex: category
                    onActivated: {
                        category = currentIndex;
                        mask |= 1;
                        filter();
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#101f32"
                        border.color: "#263b52"
                    }
                    contentItem: Caption {
                        leftPadding: 9
                        verticalAlignment: Text.AlignVCenter
                        text: ((mask & 1) ? "分类  " + groups[category] : (mask & 32) ? "仅星链" : "卫星已关闭") + "   ·   共显示 " + globe.filteredCount.toLocaleString(Qt.locale("en_US"), "f", 0)
                        color: ink
                    }
                    indicator: Glyph {
                        x: combo.width - 29
                        y: 10
                        icon: "down"
                        extent: 16
                    }
                    delegate: ItemDelegate {
                        required property string modelData
                        width: combo.width
                        height: 33
                        text: modelData
                        palette.text: ink
                        background: Rectangle {
                            color: parent.highlighted ? "#1b4050" : "#102338"
                        }
                    }
                    popup.background: Rectangle {
                        color: "#102338"
                        radius: 8
                        border.color: "#37516d"
                    }
                }
                Separator {
                    Layout.topMargin: 18
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.topMargin: 12
                    Layout.bottomMargin: 7
                    spacing: 8
                    ToolKey {
                        text: quickKind < 0 || flybys ? "快速定位" : names[quickKind] + "  ×"
                        active: !flybys
                        flatStyle: true
                        onClicked: {
                            quickKind = -1;
                            flybys = false;
                        }
                    }
                    ToolKey {
                        text: "近地掠过"
                        objectName: "flybys"
                        active: flybys
                        flatStyle: true
                        onClicked: flybys = true
                    }
                }
                Caption {
                    visible: flybys
                    Layout.bottomMargin: 6
                    text: "JPL " + globe.passSource + "  ·  UTC  ·  LD 地月距离"
                }
                ListView {
                    id: objects
                    objectName: "objects"
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: flybys ? globe.approaches : quickKind === 5 ? globe.starlinkCount : quickKind < 0 ? shortcuts : shortcuts.filter(o => o.kind === quickKind)
                    delegate: flybys ? pass : quickKind === 5 ? linkRow : quick
                    Component {
                        id: linkRow
                        CatalogRow {
                            required property int index
                            itemData: {
                                return win.catalogRevision > 0 ? globe.starlinkAt(index) : {};
                            }
                            objectName: "link" + index
                            width: objects.width
                        }
                    }
                    spacing: 1
                    ScrollBar.vertical: ScrollBar {
                        width: 5
                    }
                    Component {
                        id: quick
                        CatalogRow {
                            required property var modelData
                            itemData: typeof modelData === "object" ? modelData : {}
                            width: objects.width
                        }
                    }
                    Component {
                        id: pass
                        Item {
                            required property var modelData
                            width: objects.width
                            height: 55
                            Column {
                                spacing: 4
                                anchors.verticalCenter: parent.verticalCenter
                                Caption {
                                    text: modelData.name
                                    color: ink
                                    font.pixelSize: 14
                                }
                                Caption {
                                    text: modelData.date
                                }
                            }
                            Column {
                                anchors.right: parent.right
                                anchors.rightMargin: 8
                                spacing: 4
                                anchors.verticalCenter: parent.verticalCenter
                                Caption {
                                    anchors.right: parent.right
                                    text: modelData.distance || ""
                                    color: "#f9b681"
                                }
                                Caption {
                                    anchors.right: parent.right
                                    text: modelData.speed
                                }
                            }
                        }
                    }
                }
            }
            ColumnLayout {
                visible: !!query.text.length
                Layout.fillWidth: true
                Layout.fillHeight: true
                Caption {
                    Layout.topMargin: 16
                    text: results.length ? "搜索结果  ·  点击定位" : "没有匹配的目标"
                }
                ListView {
                    id: resultList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: results
                    delegate: CatalogRow {
                        required property var modelData
                        itemData: modelData
                        width: resultList.width
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
            }
            Separator {
                Layout.topMargin: 8
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.topMargin: 10
                Column {
                    Layout.fillWidth: true
                    spacing: 3
                    Caption {
                        text: "CelesTrak  ·  " + globe.status
                        color: "#bed0e0"
                    }
                    Caption {
                        text: "轨道历元中值  " + time.epoch + " UTC"
                        font.pixelSize: 11
                    }
                }
                ToolKey {
                    glyph: "refresh"
                    hint: globe.status === "离线目录" ? "离线模式" : "刷新卫星目录"
                    enabled: globe.status !== "离线目录"
                    opacity: enabled ? 1 : .4
                    onClicked: globe.refresh()
                }
            }
        }
    }
    Item {
        id: scene
        anchors.left: side.right
        anchors.right: parent.right
        height: parent.height
        MapItem {
            id: baseMap
            objectName: "earth"
            anchors.fill: globe
            enabled: false
            latitude: 0
            longitude: 0
            zoom: 1.68
            styleJson: JSON.stringify({
                version: 8,
                projection: {
                    name: "globe"
                },
                sources: {},
                fog: {
                    "space-color": "#030918",
                    "star-intensity": 0
                },
                layers: [
                    {
                        id: "ocean",
                        type: "background",
                        paint: {
                            "background-color": "#030918"
                        }
                    }
                ]
            })
        }
        Globe {
            id: globe
            cardBounds: {
                const panel = satCard.visible ? satCard : card;
                return Qt.rect(panel.x, panel.y, panel.width, panel.height);
            }
            FrameAnimation {
                objectName: "cameraFrames"
                running: globe.moving
                onTriggered: globe.advance(frameTime)
            }
            earthMap: baseMap
            objectName: "globe"
            anchors.fill: parent
            anchors.bottomMargin: 92
            clip: true
            onCatalogChanged: {
                if (win.visible) {
                    populate();
                    results = globe.search(query.text);
                }
            }
            MouseArea {
                anchors.fill: parent
                property point last
                property point origin
                property bool dragged
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: m => {
                    globe.forceActiveFocus();
                    globe.beginDrag();
                    last = origin = Qt.point(m.x, m.y);
                    dragged = false;
                }
                onPositionChanged: m => {
                    if (pressed) {
                        if (Math.hypot(m.x - origin.x, m.y - origin.y) > 4)
                            dragged = true;
                        if (dragged)
                            globe.dragBy(m.x - last.x, m.y - last.y);
                        last = Qt.point(m.x, m.y);
                    }
                }
                onReleased: m => {
                    if (dragged)
                        globe.releaseDrag();
                    else
                        globe.pick(m.x, m.y);
                }
                onCanceled: globe.beginDrag()
                onWheel: e => globe.smoothZoom(Math.pow(1.12, e.pixelDelta.y ? e.pixelDelta.y / 60 : e.angleDelta.y / 120))
            }
        }
        SatelliteCard {
            id: satCard
            x: 22
            y: 22
            width: win.width < 1150 ? 272 : 306
            maxHeight: globe.height - 95
            dataRow: win.info
            following: win.time.following
            visible: info.kind === 0 || info.kind === 5
            onDismiss: globe.select(-1)
            onTrack: globe.follow()
            Connections {
                target: globe
                function onTargetOpened() {
                    satCard.openDetails();
                }
            }
        }
        Panel {
            id: card
            objectName: "card"
            x: 22
            y: 22
            width: win.width < 1150 ? 232 : 261
            height: 191
            visible: info.idx !== undefined && !satCard.visible
            MouseArea {
                anchors.fill: parent
                onWheel: e => e.accepted = true
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 5
                RowLayout {
                    spacing: 8
                    Glyph {
                        icon: icons[info.kind] || ""
                        extent: 19
                    }
                    Caption {
                        text: info.name || ""
                        font.pixelSize: 17
                        font.bold: true
                        color: ink
                        Layout.fillWidth: true
                    }
                    ToolKey {
                        flatStyle: true
                        glyph: "close"
                        implicitWidth: 22
                        implicitHeight: 24
                        hint: "取消选择"
                        onClicked: globe.select(-1)
                    }
                }
                Caption {
                    text: (info.group || "") + "   /   " + (info.kind === 0 || info.kind === 5 ? "NORAD " : "") + (info.code || "")
                    Layout.fillWidth: true
                }
                Separator {
                    Layout.fillWidth: true
                    Layout.topMargin: 5
                    Layout.bottomMargin: 5
                }
                RowLayout {
                    spacing: 10
                    Repeater {
                        model: 2
                        delegate: Column {
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredWidth: 100
                            spacing: 3
                            Caption {
                                text: (index ? info.right : info.left) || ""
                            }
                            Caption {
                                text: (index ? info.rv : info.lv) || ""
                                color: ink
                                font.pixelSize: 14
                                font.bold: true
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.topMargin: 5
                    Caption {
                        text: info.location || ""
                        font.pixelSize: 11
                        Layout.fillWidth: true
                    }
                    ToolKey {
                        text: time.following ? "取消跟随" : "跟随"
                        objectName: "follow"
                        active: true
                        implicitHeight: 29
                        onClicked: globe.follow()
                    }
                }
            }
        }
        Row {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 24
            spacing: 10
            Rectangle {
                width: 7
                height: 7
                radius: 4
                y: 7
                color: time.live ? cyan : "#feb56e"
            }
            Caption {
                text: !time.rate ? "已暂停" : time.replay ? "历史回放" : time.live ? "实时推演" : "时间推演"
                color: time.live ? cyan : "#feb56e"
                font.pixelSize: 13
            }
            Caption {
                text: time.stamp + " UTC"
                color: ink
                font.family: "Consolas"
                font.pixelSize: 14
                y: 2
            }
        }
        Row {
            anchors.top: parent.top
            anchors.topMargin: 56
            anchors.right: parent.right
            anchors.rightMargin: 24
            spacing: 6
            ToolKey {
                objectName: "trails"
                text: "小天体轨迹"
                active: globe.trails
                hint: "显示或隐藏彗星和小行星的推算轨迹"
                onClicked: globe.trails = !globe.trails
            }
            ToolKey {
                objectName: "trailDays"
                visible: globe.trails && (mask & 24) !== 0
                text: "±" + globe.trailDays + " 天"
                hint: "切换轨迹时长，前后各 60、180 或 365 天"
                onClicked: globe.trailDays = globe.trailDays === 180 ? 365 : globe.trailDays === 365 ? 60 : 180
            }
            ToolKey {
                objectName: "overview"
                text: "天体总览"
                active: globe.overview
                onClicked: globe.flyView(true)
            }
            ToolKey {
                objectName: "closeup"
                text: "卫星近景"
                active: !globe.overview
                onClicked: globe.flyView(false)
            }
        }
        Column {
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: globe.verticalCenter
            spacing: 7
            ToolKey {
                glyph: "plus"
                hint: "放大"
                onClicked: globe.smoothZoom(1.25)
            }
            ToolKey {
                glyph: "minus"
                hint: "缩小"
                onClicked: globe.smoothZoom(.8)
            }
            ToolKey {
                objectName: "focusTarget"
                glyph: "focus"
                hint: "定位所选目标"
                enabled: info.idx !== undefined
                opacity: enabled ? 1 : .5
                onClicked: globe.flyTo(info.idx)
            }
            ToolKey {
                glyph: "earth"
                hint: "重置地球视角"
                onClicked: globe.flyHome()
            }
            ToolKey {
                glyph: "scale"
                hint: "切换卫星高度比例"
                active: actual
                onClicked: {
                    actual = !actual;
                    globe.trueScale(actual);
                }
            }
        }
        Caption {
            anchors.left: parent.left
            anchors.leftMargin: 24
            anchors.bottom: globe.bottom
            anchors.bottomMargin: 14
            text: (actual ? "卫星真实高度" : "卫星压缩高度") + ((mask & 30) ? "   ·   天体距离压缩示意" : "") + ((info.kind === 0 || info.kind === 5) ? "   ·   卫星轨迹  +60 min" : "")
        }
        Row {
            anchors.left: parent.left
            anchors.leftMargin: 24
            anchors.bottom: globe.bottom
            anchors.bottomMargin: 39
            spacing: 9
            visible: globe.trails && (mask & 24) !== 0
            Caption {
                text: "小天体推算"
                color: "#bed1e2"
            }
            Caption {
                text: "┄┄  过去 " + globe.trailDays + " 天"
                color: "#95acc6"
            }
            Caption {
                text: "━━  未来 " + globe.trailDays + " 天"
                color: "#bed1e2"
            }
        }
        Caption {
            visible: scene.width > 800 && globe.overview && (mask & 30) !== 0
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.bottom: globe.bottom
            anchors.bottomMargin: 39
            text: "参考圈    38.44 万公里   /   1,000 万公里   /   1 AU"
            color: "#8198b1"
        }
        Caption {
            visible: scene.width > 800
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.bottom: globe.bottom
            anchors.bottomMargin: 14
            text: "MapNative    ·    NASA  /  MPC  /  JPL"
            font.letterSpacing: 1
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 92
            color: "#0a1626"
            Separator {
                width: parent.width
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 16
                ToolKey {
                    glyph: time.rate ? "pause" : "play"
                    objectName: "play"
                    hint: time.rate ? "暂停" : "播放"
                    accent: true
                    implicitWidth: 42
                    implicitHeight: 42
                    onClicked: globe.play(time.rate ? 0 : 1)
                }
                ToolKey {
                    text: (time.rate || 1) + "×"
                    hint: "切换播放速度"
                    implicitWidth: 59
                    onClicked: globe.play(time.rate === 1 ? 10 : time.rate === 10 ? 60 : time.rate === 60 ? 300 : 1)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Slider {
                        id: line
                        objectName: "timeline"
                        from: 0
                        to: 3600
                        value: time.offset
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        onMoved: globe.seek(value)
                        background: Rectangle {
                            x: line.leftPadding
                            y: line.height / 2 - 2
                            width: line.availableWidth
                            height: 4
                            radius: 2
                            color: "#31445a"
                            Rectangle {
                                width: line.visualPosition * parent.width
                                height: parent.height
                                radius: 2
                                color: cyan
                            }
                        }
                        handle: Rectangle {
                            x: line.leftPadding + (line.availableWidth - width) * line.visualPosition
                            y: (line.height - height) / 2
                            width: 13
                            height: 13
                            radius: 7
                            color: cyan
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 5
                        Layout.rightMargin: 5
                        Repeater {
                            model: 5
                            Caption {
                                required property int index
                                Layout.fillWidth: true
                                horizontalAlignment: index === 0 ? Text.AlignLeft : index === 4 ? Text.AlignRight : Text.AlignHCenter
                                text: index === 0 ? "起点" : "+" + (index * 15) + " min"
                                font.family: "Consolas"
                            }
                        }
                    }
                }
                ToolKey {
                    text: time.replay ? "回到历元" : "回到现在"
                    active: time.live
                    onClicked: globe.now()
                }
            }
        }
    }
}
