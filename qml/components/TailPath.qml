pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Item {
    id: root

    property string text
    property color color: Theme.controls.inputText
    // The part before the last `tailSegments`, where it should read as less important.
    property color headColor: color
    property int pixelSize: Theme.controls.pathFontSize
    // How many of the last segments are never cut: what names the folder.
    property int tailSegments: 2
    // Whether the front is cut.
    readonly property bool truncated: head.truncated || tail.truncated

    readonly property var segments: text.split("/")
    readonly property string tailText: segments.slice(-tailSegments).join("/")
    readonly property string headText: segments.length > tailSegments ? segments.slice(0, -tailSegments).join("/") + "/" : ""

    implicitHeight: tail.implicitHeight
    implicitWidth: head.implicitWidth + tail.implicitWidth

    PlainLabel {
        id: head
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, Math.max(0, root.width - tail.width))
        text: root.headText
        color: root.headColor
        font.family: Theme.font.monoFamily
        font.pixelSize: root.pixelSize
        elide: Text.ElideRight
        wrapMode: Text.NoWrap
    }
    PlainLabel {
        id: tail
        anchors.verticalCenter: parent.verticalCenter
        x: head.width
        width: Math.min(implicitWidth, root.width)
        text: root.tailText
        color: root.color
        font.family: Theme.font.monoFamily
        font.pixelSize: root.pixelSize
        elide: Text.ElideMiddle
        wrapMode: Text.NoWrap
    }
}
