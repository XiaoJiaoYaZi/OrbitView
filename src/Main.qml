import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import Orbit 1.0
import MapNative 1.0

ApplicationWindow {
    id: win
    width: 1360
    height: 850
    minimumWidth: 360
    minimumHeight: 580
    visible: true
    color: "#040b18"
    title: "OrbitView  ·  卫星与天体追踪"
    readonly property color ink: "#e7effa"
    readonly property color muted: "#acbbd2"
    readonly property color cyan: "#83f4db"
    readonly property var icons: ["sat", "sun", "moon", "comet", "rock", "starlink"]
    readonly property var names: ["卫星分类", "太阳", "月亮", "彗星", "小行星", "星链"]
    readonly property var categories: globe.categories
    readonly property int activeBits: (mask & 1) ? categoriesOn : 0
    readonly property int activeCount: globe.filteredCount - ((mask & 32) ? globe.starlinkCount : 0)
    property int categoriesOn: globe.featuredCategories
    property bool browsing: false
    property int categoryIndex: -1
    readonly property var currentCategory: categories[categoryIndex] || ({})
    function setCategories(bits) {
        if (bits) {
            categoriesOn = bits;
            mask |= 1;
        } else {
            mask &= ~1;
        }
        filter();
    }
    function backCategories() {
        if (categoryIndex >= 0)
            categoryIndex = -1;
        else
            browsing = false;
    }
    function numberText(n) {
        return n.toLocaleString(Qt.locale("en_US"), "f", 0);
    }
    readonly property var info: globe.detail
    readonly property var time: globe.clock
    readonly property bool compact: contentItem.width < 1080
    readonly property bool narrow: contentItem.width < 660
    readonly property bool shortLayout: contentItem.height < 755
    readonly property int edge: narrow ? 12 : contentItem.width < 1200 ? 16 : 22
    property bool browserOpen: !compact
    property bool legendOpen: false
    property bool preferCatalog: false
    readonly property bool catalogShown: browserOpen && (!hasTarget || preferCatalog) && (!compact || !legendOpen)
    onHasTargetChanged: if (!hasTarget)
        preferCatalog = false
    readonly property bool hasTarget: info.idx !== undefined
    readonly property real railWidth: !compact && (catalogShown || hasTarget) ? side.width + edge : 0
    readonly property real viewCenter: (contentItem.width + railWidth) / 2
    onCompactChanged: browserOpen = !compact
    function showCatalog(search) {
        legendOpen = false;
        preferCatalog = hasTarget;
        browserOpen = true;
        if (search)
            query.forceActiveFocus();
    }
    property int mask: 31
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
        if (compact)
            browserOpen = false;
    }
    property bool flybys: false
    property bool actual: false
    property var results: []
    property var shortcuts: []
    property int quickKind: -1
    function jump(kind) {
        if (kind === 0) {
            browsing = true;
            categoryIndex = -1;
            return;
        }
        let matches = kind === 5 ? (globe.starlinkCount ? [globe.starlinkAt(0)] : []) : shortcuts.filter(o => o.kind === kind);
        if (!matches.length)
            return;
        flybys = false;
        quickKind = kind;
        objects.positionViewAtBeginning();
        choose(matches[0]);
    }
    function filter() {
        globe.filter(categoriesOn, mask);
    }
    function choose(item) {
        if (!item || item.idx === undefined)
            return;
        if (query.text.length && (item.kind === 5 || quickKind === 5)) {
            quickKind = item.kind === 5 ? 5 : -1;
            flybys = false;
        }
        if (item.kind === 0)
            categoriesOn = activeBits | item.categoryBit;
        mask |= 1 << item.kind;
        filter();
        if (compact)
            browserOpen = false;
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
            if (legendOpen)
                legendOpen = false;
            else if (query.text.length)
                query.clear();
            else if (browsing && catalogShown)
                backCategories();
            else if (compact && browserOpen)
                browserOpen = false;
            else
                globe.select(-1);
            globe.forceActiveFocus();
        }
    }
    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: showCatalog(true)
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
    component Panel: Glass {
        backdrop: blur
    }
    component Separator: Rectangle {
        height: 1
        color: "#21e4efff"
        width: parent.width
    }
    component LayerSwitch: AbstractButton {
        id: control
        required property bool active
        implicitWidth: 46
        implicitHeight: 44
        Accessible.role: Accessible.CheckBox
        Accessible.checked: active
        contentItem: Item {
            Rectangle {
                anchors.centerIn: parent
                width: 38
                height: 23
                radius: 12
                color: control.active ? "#44d6b1" : "#42a2b2c9"
                border.color: control.visualFocus ? win.cyan : "transparent"
                Rectangle {
                    x: control.active ? 17 : 2
                    y: 2
                    width: 19
                    height: 19
                    radius: 10
                    color: "white"
                    Behavior on x {
                        NumberAnimation {
                            duration: 120
                        }
                    }
                }
            }
        }
    }
    component CatalogRow: AbstractButton {
        id: entry
        required property var itemData
        height: 46
        hoverEnabled: true
        width: parent.width
        onClicked: choose(itemData)
        background: Rectangle {
            radius: 14
            color: info.idx === entry.itemData.idx ? "#2665efdb" : entry.hovered ? "#1affffff" : "transparent"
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
                font.pixelSize: 14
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
    Item {
        id: scene
        anchors.fill: parent
        clip: true
        MapItem {
            id: baseMap
            objectName: "earth"
            readonly property int dx: Math.round(win.viewCenter - globe.width / 2)
            readonly property int dy: win.narrow && win.hasTarget ? -Math.min(135, Math.round(globe.height * .17)) : -12
            width: globe.width + 2 * Math.abs(dx)
            height: globe.height + 2 * Math.abs(dy)
            x: dx - Math.abs(dx)
            y: dy - Math.abs(dy)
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
                return panel.visible ? Qt.rect(panel.x, panel.y, panel.width, panel.height) : Qt.rect(0, 0, 0, 0);
            }
            FrameAnimation {
                objectName: "cameraFrames"
                running: globe.moving
                onTriggered: globe.advance(frameTime)
            }
            earthMap: baseMap
            objectName: "globe"
            anchors.fill: parent
            viewRect: Qt.rect(baseMap.x, baseMap.y, baseMap.width, baseMap.height)
            framing: Math.max(80, Math.min(width - win.railWidth - (win.narrow ? 24 : 96), height - 122))
            catalogBounds: win.catalogShown ? Qt.rect(side.x, side.y, side.width, side.height) : Qt.rect(0, 0, 0, 0)
            PinchHandler {
                id: pinch
                target: null
                onActiveChanged: if (active)
                    globe.beginDrag()
                onScaleChanged: delta => {
                    if (active && delta > 0)
                        globe.magnify(delta);
                }
            }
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
                    win.legendOpen = false;
                    globe.beginDrag();
                    last = origin = Qt.point(m.x, m.y);
                    dragged = false;
                }
                onPositionChanged: m => {
                    if (pressed && !pinch.active) {
                        if (Math.hypot(m.x - origin.x, m.y - origin.y) > 4)
                            dragged = true;
                        if (dragged)
                            globe.dragBy(m.x - last.x, m.y - last.y);
                        last = Qt.point(m.x, m.y);
                    }
                }
                onReleased: m => {
                    if (pinch.active)
                        return;
                    if (dragged)
                        globe.releaseDrag();
                    else
                        globe.pick(m.x, m.y);
                }
                onCanceled: globe.beginDrag()
                onWheel: e => globe.smoothZoom(Math.pow(1.12, e.pixelDelta.y ? e.pixelDelta.y / 60 : e.angleDelta.y / 120))
            }
        }
    }
    // Downsample once for all glass controls. Keep labels and controls out of the feedback loop.
    ShaderEffectSource {
        id: reduced
        sourceItem: scene
        visible: false
        textureSize: Qt.size(Math.ceil(scene.width / 4), Math.ceil(scene.height / 4))
        smooth: true
    }
    MultiEffect {
        id: blur
        width: scene.width / 4
        height: scene.height / 4
        visible: false
        source: reduced
        blurEnabled: true
        blur: 0.78
        blurMax: 8
        autoPaddingEnabled: false
        layer.enabled: true
    }
    Panel {
        id: side
        objectName: "catalogPanel"
        x: win.edge
        y: win.edge
        width: Math.min(parent.width - win.edge * 2, win.compact ? 336 : win.width < 1200 ? 288 : 306)
        height: Math.min(886, parent.height - win.edge * 2)
        visible: win.catalogShown
        dense: true
        radius: 30
        z: 5
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            anchors.topMargin: 12
            anchors.bottomMargin: 12
            spacing: 0
            RowLayout {
                spacing: 8
                Glyph {
                    icon: "logo"
                    extent: 34
                }
                Text {
                    text: "OrbitView"
                    font.pixelSize: 23
                    font.weight: Font.DemiBold
                    color: "white"
                    font.letterSpacing: -.5
                }
                Item {
                    Layout.fillWidth: true
                }
                ToolKey {
                    objectName: "collapseCatalog"
                    glyph: win.compact ? "close" : "sidebar"
                    flatStyle: true
                    hint: "收起目录"
                    onClicked: {
                        win.browserOpen = false;
                        globe.forceActiveFocus();
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                Layout.topMargin: win.shortLayout ? 5 : 12
                radius: 21
                color: "#54071222"
                border.color: query.activeFocus ? cyan : "#25dbeaff"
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
                visible: !query.text.length && !win.browsing
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0
                RowLayout {
                    Layout.topMargin: 6
                    Layout.bottomMargin: 0
                    spacing: 8
                    ToolKey {
                        id: fold
                        objectName: "foldLayers"
                        property bool opened: true
                        glyph: "layers"
                        text: "图层"
                        flatStyle: true
                        implicitWidth: 64
                        hint: opened ? "折叠图层" : "展开图层"
                        onClicked: opened = !opened
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    ToolKey {
                        objectName: "soloStarlink"
                        text: mask === 32 ? "恢复" : "只看星链"
                        active: mask === 32
                        implicitWidth: 68
                        implicitHeight: 40
                        enabled: globe.starlinkCount > 0
                        flatStyle: true
                        onClicked: soloStarlink()
                    }
                    ToolKey {
                        objectName: "allLayers"
                        implicitWidth: 64
                        text: mask === 63 ? "全部关闭" : "全部开启"
                        flatStyle: true
                        height: 40
                        implicitHeight: 40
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
                        visible: fold.opened
                        required property int modelData
                        readonly property int index: modelData
                        objectName: "layer" + index
                        Layout.fillWidth: true
                        Layout.preferredHeight: 44
                        hoverEnabled: true
                        readonly property bool on: !!(mask & (1 << index))
                        Accessible.name: names[index]
                        onClicked: jump(index)
                        ToolTip.visible: hovered && !toggle.hovered
                        ToolTip.delay: 500
                        ToolTip.text: index === 0 ? "查看卫星分类" : "定位" + names[index] + "并查看列表"
                        background: Rectangle {
                            radius: 14
                            color: layer.hovered ? "#17ffffff" : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 8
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
                                text: [win.numberText(win.activeCount) + " / " + win.numberText(globe.count - globe.starlinkCount), "", "", shortcuts.filter(o => o.kind === 3).length, shortcuts.filter(o => o.kind === 4).length, globe.starlinkCount.toLocaleString(Qt.locale("en_US"), "f", 0)][layer.index]
                                font.weight: Font.Medium
                                font.pixelSize: 13
                            }
                            Glyph {
                                visible: layer.index === 0
                                icon: "arrow"
                                extent: 13
                            }
                            LayerSwitch {
                                id: toggle
                                objectName: "toggle" + layer.index
                                active: layer.on
                                Accessible.name: "显示" + names[layer.index]
                                onClicked: {
                                    mask ^= 1 << layer.index;
                                    filter();
                                }
                            }
                            Item {
                                width: 1
                            }
                        }
                    }
                }
                Separator {
                    Layout.topMargin: win.shortLayout ? 5 : 12
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.topMargin: 6
                    Layout.bottomMargin: 4
                    spacing: 8
                    ToolKey {
                        text: quickKind < 0 || flybys ? "快速定位" : names[quickKind] + "  ×"
                        Layout.fillWidth: true
                        segment: true
                        active: !flybys
                        flatStyle: true
                        onClicked: {
                            quickKind = -1;
                            flybys = false;
                        }
                    }
                    ToolKey {
                        text: "近地掠过"
                        Layout.fillWidth: true
                        segment: true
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
                visible: win.browsing && !query.text.length
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: 8
                spacing: 6
                RowLayout {
                    spacing: 3
                    ToolKey {
                        objectName: "backCategories"
                        glyph: "back"
                        hint: win.categoryIndex < 0 ? "返回图层" : "返回卫星分类"
                        flatStyle: true
                        onClicked: win.backCategories()
                    }
                    Caption {
                        Layout.fillWidth: true
                        text: win.categoryIndex < 0 ? "卫星分类" : win.currentCategory.name || ""
                        color: win.ink
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                    }
                    Caption {
                        text: win.categoryIndex < 0 ? win.numberText(win.activeCount) + " 颗已显示" : win.numberText(win.currentCategory.count || 0) + " 颗"
                        color: win.cyan
                    }
                }
                RowLayout {
                    visible: win.categoryIndex < 0
                    spacing: 6
                    Repeater {
                        model: [
                            {
                                title: "精选",
                                bits: globe.featuredCategories,
                                key: "featured"
                            },
                            {
                                title: "全选",
                                bits: globe.allCategories,
                                key: "all"
                            },
                            {
                                title: "清空",
                                bits: 0,
                                key: "clear"
                            }
                        ]
                        delegate: ToolKey {
                            required property var modelData
                            objectName: modelData.key + "Categories"
                            text: modelData.title
                            active: win.activeBits === modelData.bits
                            Layout.fillWidth: true
                            onClicked: win.setCategories(modelData.bits)
                        }
                    }
                }
                Flickable {
                    id: categoryList
                    objectName: "categoryList"
                    visible: win.categoryIndex < 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: width
                    contentHeight: categoryRows.height
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {
                        width: 4
                    }
                    Column {
                        id: categoryRows
                        width: categoryList.width - 5
                        Repeater {
                            model: win.categories
                            delegate: Column {
                                id: groupRow
                                required property var modelData
                                required property int index
                                width: categoryRows.width
                                RowLayout {
                                    visible: groupRow.index === 0 || win.categories[groupRow.index - 1].section !== groupRow.modelData.section
                                    width: parent.width
                                    Caption {
                                        Layout.fillWidth: true
                                        text: groupRow.modelData.section
                                        font.weight: Font.DemiBold
                                    }
                                    ToolKey {
                                        readonly property int bits: groupRow.modelData.sectionBits
                                        readonly property bool allOn: (win.activeBits & bits) === bits
                                        objectName: "section" + groupRow.modelData.section + groupRow.index
                                        text: allOn ? "清除此组" : "全选此组"
                                        textTint: win.cyan
                                        flatStyle: true
                                        onClicked: win.setCategories(allOn ? win.activeBits & ~bits : win.activeBits | bits)
                                    }
                                }
                                RowLayout {
                                    width: parent.width
                                    spacing: 6
                                    AbstractButton {
                                        id: browseGroup
                                        objectName: "browse" + groupRow.modelData.name
                                        Accessible.name: groupRow.modelData.name + "卫星列表"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 46
                                        enabled: groupRow.modelData.count > 0
                                        onClicked: {
                                            win.categoryIndex = groupRow.index;
                                            members.positionViewAtBeginning();
                                        }
                                        background: Rectangle {
                                            radius: 14
                                            color: browseGroup.down || browseGroup.visualFocus ? "#3457eccf" : browseGroup.hovered ? "#16ffffff" : "transparent"
                                        }
                                        contentItem: RowLayout {
                                            spacing: 8
                                            Glyph {
                                                Layout.leftMargin: 5
                                                icon: groupRow.modelData.icon
                                                extent: 18
                                            }
                                            Caption {
                                                Layout.fillWidth: true
                                                text: groupRow.modelData.name
                                                color: win.ink
                                                font.pixelSize: 14
                                            }
                                            Caption {
                                                text: win.numberText(groupRow.modelData.count)
                                            }
                                            Glyph {
                                                icon: "arrow"
                                                extent: 13
                                            }
                                        }
                                    }
                                    LayerSwitch {
                                        objectName: "toggle" + groupRow.modelData.name
                                        Accessible.name: "显示" + groupRow.modelData.name
                                        active: !!(win.activeBits & groupRow.modelData.bit)
                                        enabled: groupRow.modelData.count > 0
                                        onClicked: win.setCategories(win.activeBits ^ groupRow.modelData.bit)
                                    }
                                }
                            }
                        }
                    }
                }
                Caption {
                    visible: win.categoryIndex < 0
                    text: "星链在图层中单独控制"
                }
                RowLayout {
                    visible: win.categoryIndex >= 0
                    ToolKey {
                        objectName: "onlyCategory"
                        text: "仅此分类"
                        active: win.activeBits === win.currentCategory.bit && !(mask & 32)
                        onClicked: {
                            mask &= ~32;
                            win.setCategories(win.currentCategory.bit);
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Caption {
                        text: "显示"
                    }
                    LayerSwitch {
                        objectName: "currentSwitch"
                        Accessible.name: "显示当前分类"
                        active: !!(win.activeBits & win.currentCategory.bit)
                        onClicked: win.setCategories(win.activeBits ^ win.currentCategory.bit)
                    }
                }
                ListView {
                    id: members
                    objectName: "categoryMembers"
                    visible: win.categoryIndex >= 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: win.currentCategory.count || 0
                    delegate: CatalogRow {
                        required property int index
                        objectName: "member" + index
                        width: members.width
                        itemData: win.catalogRevision ? globe.categoryAt(win.categoryIndex, index) : ({})
                    }
                    ScrollBar.vertical: ScrollBar {
                        width: 4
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
                visible: !win.browsing && (!win.shortLayout || !fold.opened)
                Layout.topMargin: 8
                Layout.fillWidth: true
            }
            RowLayout {
                visible: !win.browsing && (!win.shortLayout || !fold.opened)
                Layout.topMargin: 5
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
                    flatStyle: true
                    hint: globe.status === "离线目录" ? "离线模式" : "刷新卫星目录"
                    enabled: globe.status !== "离线目录"
                    opacity: enabled ? 1 : .4
                    onClicked: globe.refresh()
                }
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        color: "#66000715"
        z: 4
        visible: win.compact && win.catalogShown
        MouseArea {
            anchors.fill: parent
            onClicked: {
                win.browserOpen = false;
                globe.forceActiveFocus();
            }
        }
    }
    Panel {
        objectName: "openCatalog"
        visible: !win.catalogShown
        x: win.edge
        y: win.edge
        height: 52
        width: win.narrow ? 52 : 169
        ToolKey {
            anchors.fill: parent
            objectName: "showCatalog"
            flatStyle: true
            glyph: win.hasTarget ? "back" : "sidebar"
            text: win.narrow ? "" : win.hasTarget ? "返回目录" : "OrbitView"
            hint: win.hasTarget ? "返回目录" : "打开目录"
            onClicked: win.showCatalog(false)
        }
    }
    SatelliteCard {
        id: satCard
        backdrop: blur
        x: win.edge
        y: win.compact ? dock.y - height - 12 : win.edge + 66
        width: Math.min(parent.width - 2 * win.edge, win.compact ? 338 : win.width < 1200 ? 286 : 312)
        maxHeight: win.compact ? Math.min(dock.y - 100, Math.max(330, parent.height * .46)) : dock.y - win.edge - 78
        dataRow: win.info
        following: win.time.following
        visible: (info.kind === 0 || info.kind === 5) && !win.catalogShown
        onDismiss: globe.select(-1)
        onTrack: globe.follow()
        Connections {
            target: globe
            function onTargetOpened() {
                win.preferCatalog = false;
                if (win.compact)
                    satCard.expanded = false;
                else
                    satCard.openDetails();
            }
        }
    }
    Panel {
        id: card
        objectName: "card"
        x: win.edge
        y: win.compact ? dock.y - height - 12 : win.edge + 66
        dense: true
        width: Math.min(satCard.width, 292)
        height: 206
        visible: info.idx !== undefined && info.kind !== 0 && info.kind !== 5 && !win.catalogShown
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
                    implicitWidth: 40
                    implicitHeight: 40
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
                    implicitHeight: 40
                    onClicked: globe.follow()
                }
            }
        }
    }
    Item {
        id: modes
        objectName: "viewModes"
        // The Apple bridge installs a platform view here when available.
        property bool nativeGlass: false
        width: win.narrow ? 166 : 210
        height: 52
        x: Math.round(win.narrow ? (parent.width - width) / 2 : Math.max(win.catalogShown && !win.compact ? side.x + side.width + 12 : 198, Math.min(win.viewCenter - width / 2, parent.width - width - 256)))
        y: win.edge
        visible: !(win.compact && win.catalogShown)
        Panel {
            visible: !modes.nativeGlass
            anchors.fill: parent
            Rectangle {
                x: globe.overview ? 4 : parent.width / 2
                y: 4
                height: 44
                width: parent.width / 2 - 4
                radius: 22
                color: '#42e0f1ff'
                border.color: '#42ffffff'
                Behavior on x {
                    NumberAnimation {
                        duration: 220
                        easing.type: Easing.OutCubic
                    }
                }
            }
            Row {
                x: 4
                y: 4
                ToolKey {
                    objectName: 'overview'
                    text: '天体总览'
                    width: modes.width / 2 - 4
                    flatStyle: true
                    textTint: globe.overview ? 'white' : win.muted
                    onClicked: globe.flyView(true)
                }
                ToolKey {
                    objectName: 'closeup'
                    text: '卫星近景'
                    width: modes.width / 2 - 4
                    flatStyle: true
                    textTint: !globe.overview ? 'white' : win.muted
                    onClicked: globe.flyView(false)
                }
            }
        }
    }
    Panel {
        id: displayTools
        height: 52
        width: options.width + 8
        x: parent.width - width - win.edge
        y: win.edge
        Row {
            id: options
            x: 4
            y: 4
            ToolKey {
                objectName: 'trails'
                visible: !win.narrow
                glyph: 'path'
                text: '轨迹'
                active: globe.trails
                flatStyle: true
                hint: '显示或隐藏小天体轨迹'
                onClicked: globe.trails = !globe.trails
            }
            ToolKey {
                objectName: 'trailDays'
                visible: !win.narrow && globe.trails && (mask & 24) !== 0
                text: '±' + globe.trailDays + ' 天'
                flatStyle: true
                hint: '切换过去和未来的推算时长'
                onClicked: win.nextSpan()
            }
            ToolKey {
                objectName: 'showLegend'
                glyph: 'info'
                active: win.legendOpen
                flatStyle: true
                hint: '显示说明'
                onClicked: win.legendOpen = !win.legendOpen
            }
        }
    }
    function nextSpan() {
        globe.trailDays = globe.trailDays === 180 ? 365 : globe.trailDays === 365 ? 60 : 180;
    }
    Panel {
        id: keyPanel
        objectName: "legendPanel"
        z: 3
        visible: win.legendOpen
        x: parent.width - width - win.edge
        y: displayTools.y + 64
        width: Math.min(318, parent.width - 2 * win.edge)
        height: legend.height + 32
        dense: true
        Column {
            id: legend
            x: 18
            y: 16
            spacing: 11
            Text {
                text: '图例与比例'
                font.pixelSize: 17
                font.bold: true
                color: ink
            }
            Row {
                visible: win.narrow
                ToolKey {
                    text: '小天体轨迹'
                    active: globe.trails
                    onClicked: globe.trails = !globe.trails
                }
                ToolKey {
                    text: '±' + globe.trailDays + ' 天'
                    enabled: globe.trails
                    onClicked: win.nextSpan()
                }
            }
            Item {
                id: mobileTools
                width: 270
                height: 52
                visible: win.narrow
            }
            Caption {
                text: '●  彗星'
                color: '#68ead3'
            }
            Caption {
                text: '●  小行星'
                color: '#ffb570'
            }
            Caption {
                text: '虚线为过去，实线为未来，各 ' + globe.trailDays + ' 天'
            }
            Caption {
                text: '参考圈   38.44 万公里 / 1,000 万公里 / 1 AU'
            }
            Caption {
                text: actual ? '卫星真实高度，天体距离压缩显示' : '卫星高度和天体距离均压缩显示'
            }
            Caption {
                text: '选中卫星可查看未来 60 分钟的轨迹'
            }
            Caption {
                text: 'MapNative   ·   NASA / MPC / JPL'
            }
        }
    }
    Panel {
        id: tools
        objectName: 'cameraTools'
        width: 52
        height: cameraButtons.height + 8
        x: parent.width - width - win.edge
        y: Math.round((parent.height - height) / 2) - 10
        visible: !win.narrow && !(win.compact && win.catalogShown) && !win.legendOpen
        Grid {
            id: cameraButtons
            objectName: "cameraButtons"
            horizontalItemAlignment: Grid.AlignHCenter
            verticalItemAlignment: Grid.AlignVCenter
            parent: win.narrow ? mobileTools : tools
            columns: win.narrow ? 6 : 1
            x: 4
            y: 4
            spacing: 1
            ToolKey {
                glyph: 'plus'
                flatStyle: true
                hint: '放大'
                onClicked: globe.smoothZoom(1.25)
            }
            ToolKey {
                glyph: 'minus'
                flatStyle: true
                hint: '缩小'
                onClicked: globe.smoothZoom(.8)
            }
            Rectangle {
                width: win.narrow ? 1 : 28
                height: win.narrow ? 36 : 1
                color: '#32ffffff'
            }
            ToolKey {
                objectName: 'focusTarget'
                glyph: 'focus'
                hint: '定位所选目标'
                enabled: win.hasTarget
                opacity: enabled ? 1 : .45
                flatStyle: true
                onClicked: globe.flyTo(info.idx)
            }
            ToolKey {
                glyph: 'earth'
                hint: '重置地球视角'
                flatStyle: true
                onClicked: globe.flyHome()
            }
            ToolKey {
                glyph: 'scale'
                hint: '切换卫星高度比例'
                active: actual
                flatStyle: true
                onClicked: {
                    actual = !actual;
                    globe.trueScale(actual);
                }
            }
        }
    }
    Panel {
        id: dock
        objectName: 'timeDock'
        width: Math.min(880, parent.width - win.railWidth - 2 * win.edge - (win.railWidth ? 14 : 0))
        height: win.narrow ? 100 : 78
        x: Math.round(win.viewCenter - width / 2 + (win.railWidth && width < 880 ? 7 : 0))
        y: parent.height - win.edge - height
        radius: 30
        RowLayout {
            x: 14
            y: win.narrow ? 6 : 0
            height: win.narrow ? 44 : parent.height
            width: parent.width - 28
            spacing: win.narrow ? 4 : 12
            ToolKey {
                glyph: time.rate ? 'pause' : 'play'
                objectName: 'play'
                hint: time.rate ? '暂停' : '播放'
                accent: true
                onClicked: globe.play(time.rate ? 0 : 1)
            }
            ToolKey {
                text: (time.rate || 1) + '×'
                hint: '切换播放速度'
                implicitWidth: win.narrow ? 50 : 60
                onClicked: globe.play(time.rate === 1 ? 10 : time.rate === 10 ? 60 : time.rate === 60 ? 300 : 1)
            }
            Column {
                spacing: 2
                Layout.leftMargin: win.narrow ? 2 : 5
                Layout.minimumWidth: win.narrow ? 130 : 155
                Row {
                    spacing: 6
                    Rectangle {
                        y: 5
                        width: 7
                        height: 7
                        radius: 4
                        color: time.live ? cyan : '#ffc783'
                    }
                    Caption {
                        text: !time.rate ? '已暂停' : time.replay ? '历史回放' : time.live ? '实时推演' : '时间推演'
                        color: time.live ? cyan : '#ffd295'
                        font.weight: Font.DemiBold
                    }
                    Caption {
                        text: 'UTC'
                        font.pixelSize: 11
                    }
                }
                Caption {
                    text: time.stamp
                    font.pixelSize: win.narrow ? 12 : 14
                    color: 'white'
                    font.weight: Font.Medium
                }
            }
            Item {
                id: timelineSpace
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
            ToolKey {
                objectName: 'now'
                glyph: 'now'
                text: dock.width >= 710 ? (time.replay ? '回到历元' : '现在') : ''
                hint: time.replay ? '回到历元' : '回到现在'
                active: time.live
                onClicked: globe.now()
            }
        }
        Item {
            x: win.narrow ? 14 : timelineSpace.x + 14
            y: win.narrow ? 45 : 10
            width: win.narrow ? parent.width - 28 : timelineSpace.width
            height: 50
            Slider {
                id: line
                objectName: 'timeline'
                from: 0
                to: 3600
                value: time.offset
                width: parent.width
                height: 44
                onMoved: globe.seek(value)
                background: Rectangle {
                    x: line.leftPadding
                    y: line.height / 2 - 2
                    width: line.availableWidth
                    height: 4
                    radius: 2
                    color: '#36d8e6ff'
                    Rectangle {
                        width: line.visualPosition * parent.width
                        height: 4
                        radius: 2
                        color: cyan
                    }
                    Repeater {
                        model: 13
                        Rectangle {
                            required property int index
                            x: (parent.width - 2) * index / 12
                            width: 2
                            height: 4
                            color: '#72ffffff'
                            radius: 1
                        }
                    }
                }
                handle: Rectangle {
                    x: line.leftPadding + (line.availableWidth - width) * line.visualPosition
                    y: (line.height - height) / 2
                    width: 16
                    height: 16
                    radius: 8
                    color: 'white'
                    scale: line.pressed ? 1.23 : 1
                }
            }
            Repeater {
                model: 5
                Caption {
                    required property int index
                    y: 34
                    visible: parent.width >= 248 || index % 2 === 0
                    x: 5 + (parent.width - 10 - width) * index / 4
                    text: index === 0 ? '起点' : '+' + (index * 15) + ' min'
                    font.pixelSize: 11
                }
            }
        }
    }
}
