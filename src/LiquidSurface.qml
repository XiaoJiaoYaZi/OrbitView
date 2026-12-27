import QtQuick

// Shared by panels, keys and handles. Only the scene is captured; children
// (labels and icons) are drawn normally after the glass.
Item {
    id: surface
    property real radius: Math.min(width, height) / 2
    property real frost: .12
    property color tint: 'transparent'
    property bool pressed: false
    property bool hot: hover.hovered
    property bool focused: false
    property Item rail: null
    property real railOpacity: 1
    property real pressure: pressed ? 1 : 0
    property real glint: hot || pressed ? 1 : 0
    Behavior on pressure {
        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
    }
    Behavior on glint {
        NumberAnimation { duration: 150; easing.type: Easing.OutQuad }
    }
    HoverHandler {
        id: hover
        blocking: false
    }
    readonly property Item scene: Window.window ? Window.window.glassScene : null
    readonly property Item blur: Window.window ? Window.window.glassBlur : null
    // mapToItem alone doesn't track changes in ancestor layouts or scrolling.
    readonly property point origin: {
        if (!scene || !visible)
            return Qt.point(0, 0);
        for (let node = surface; node; node = node.parent) {
            node.x; node.y; node.scale;
        }
        return mapToItem(scene, 0, 0);
    }
    ShaderEffect {
        id: lens
        anchors.fill: parent
        visible: surface.scene !== null && surface.blur !== null && GraphicsInfo.api !== GraphicsInfo.Software && status !== ShaderEffect.Error
        property var sceneTexture: surface.scene
        property var blurTexture: surface.blur
        property var railTexture: surface.rail || surface.scene
        property vector2d extent: Qt.vector2d(width, height)
        property vector2d origin: Qt.vector2d(surface.origin.x, surface.origin.y)
        property vector2d sceneSize: surface.scene ? Qt.vector2d(surface.scene.width, surface.scene.height) : Qt.vector2d(1, 1)
        property vector2d light: Qt.vector2d(width / 2, height / 2)
        Binding on light {
            when: hover.hovered
            value: Qt.vector2d(hover.point.position.x, hover.point.position.y)
            restoreMode: Binding.RestoreNone
        }
        property real radius: Math.min(surface.radius, width / 2, height / 2)
        property real frost: surface.frost
        property real pressure: surface.pressure
        property real glint: surface.glint
        property color tint: surface.tint
        property real railOpacity: surface.railOpacity
        property vector4d railRect: {
            const r = surface.rail;
            if (!r || !surface.visible)
                return Qt.vector4d(0, 0, 0, 0);
            surface.origin; r.x; r.y;
            const pos = r.mapToItem(surface, 0, 0);
            return Qt.vector4d(pos.x, pos.y, r.width, r.height);
        }
        fragmentShader: 'qrc:/src/surface.frag.qsb'
    }
    Rectangle {
        anchors.fill: parent
        radius: surface.radius
        visible: !lens.visible
        color: '#e016243b'
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: surface.tint
            border.color: surface.hot ? '#aaffffff' : '#55ddedff'
        }
    }
    Rectangle {
        visible: surface.focused
        anchors.fill: parent
        radius: surface.radius
        color: 'transparent'
        border.color: '#89f4dc'
    }
}
