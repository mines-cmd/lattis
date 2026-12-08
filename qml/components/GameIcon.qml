pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects

// See docs/code/qml.md.
Item {
    id: root

    property url source
    property string title
    property real hue: 0
    property real size: Theme.list.iconSize
    property real radius: Theme.list.iconRadius
    // An icon drawn on a plain square in place of the title's letter, for what has no picture.
    property string glyph

    implicitWidth: size
    implicitHeight: size

    // Switching platforms reloads every row; without the delay the placeholder flashes for a frame or two.
    property bool slowLoad: false

    Timer {
        interval: 150
        running: icon.status === Image.Loading
        onRunningChanged: if (running) root.slowLoad = false
        onTriggered: root.slowLoad = true
    }

    Rectangle {
        anchors.fill: parent
        visible: icon.status === Image.Null || icon.status === Image.Error || (root.slowLoad && icon.opacity < 1)
        radius: root.radius
        color: root.glyph !== "" ? Theme.gameEditor.appNoIconBackground
               : Qt.hsla(root.hue, Theme.list.iconPlaceholderSaturation, Theme.list.iconPlaceholderLightness, 1)

        Icon {
            anchors.centerIn: parent
            visible: root.glyph !== ""
            path: root.glyph
            size: root.size / 2
            color: Theme.gameEditor.hintColor
        }

        Label {
            anchors.centerIn: parent
            visible: root.glyph === ""
            text: root.title.charAt(0)
            color: Theme.list.iconPlaceholderText
            font.pixelSize: root.size * 0.6
            font.weight: Theme.font.strongWeight
        }
    }

    // Fitted to the painted picture, so an icon that isn't square still gets its corners rounded.
    Rectangle {
        id: iconMask
        width: icon.width
        height: icon.height
        visible: false
        layer.enabled: true
        color: "transparent"

        Rectangle {
            anchors.centerIn: parent
            width: icon.paintedWidth
            height: icon.paintedHeight
            radius: root.radius
        }
    }

    FadeImage {
        id: icon
        anchors.fill: parent
        source: root.source
        sourceSize: Qt.size(root.size * 2, root.size * 2)
        fillMode: Image.PreserveAspectFit
        smooth: true

        // Masked only once loaded: a layer made before the picture arrived could stay blank until redrawn.
        layer.enabled: status === Image.Ready && root.radius > 0
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: iconMask
            // Without a threshold every half-covered edge pixel counts as inside, which eats the corner's curve.
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }
    }
}
