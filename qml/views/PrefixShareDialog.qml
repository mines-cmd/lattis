pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    property string folder
    // What Library.prefixSharing() said about the folder.
    property var sharing: ({})
    readonly property var names: sharing.names ?? []
    // A longer list scrolls.
    readonly property int rows: Math.min(names.length, 6)
    readonly property int rowHeight: Math.ceil(metrics.height)

    signal shared()

    function share() {
        close()
        shared()
    }

    carded: false
    scrim: false
    title: qsTr("Share this prefix?")

    onOpened: shareButton.forceActiveFocus()

    FontMetrics {
        id: metrics
        font.family: Theme.font.family
        font.pixelSize: Theme.font.size
    }

    DialogPathHint {
        indented: false
        textFormat: Text.PlainText
        text: root.folder
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: root.names.length === 1 ? qsTr("This game uses it already:") : qsTr("These games use it already:")
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.leftMargin: 2
        implicitHeight: root.rows * (root.rowHeight + spacing) - spacing
        spacing: Theme.layout.spacingSmall
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: root.names.length > root.rows
        model: root.names
        ScrollBar.vertical: SettingsScrollBar { id: bar; trackless: true }

        delegate: PlainLabel {
            required property string modelData
            width: list.width - (bar.shown ? bar.reserve : 0)
            height: root.rowHeight
            elide: Text.ElideRight
            color: Theme.gameEditor.headingColor
            text: modelData
        }
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("They share its saves and settings. While it's shared, Lattis won't move or delete it.")
    }

    PlainLabel {
        visible: text !== ""
        Layout.fillWidth: true
        // Not the width of the sentence on one line, which would widen the dialog.
        Layout.preferredWidth: 0
        wrapMode: Text.Wrap
        color: Theme.gameEditor.warningColor
        text: root.sharing.versionText ?? ""
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            id: shareButton
            text: qsTr("Share it")
            primary: true
            onClicked: root.share()
        }
    ]
}
