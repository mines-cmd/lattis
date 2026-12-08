pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Label {
    id: root

    property string markdown

    wrapMode: Text.WordWrap
    textFormat: Text.RichText
    color: Theme.gameEditor.updateNotesText
    text: AppUpdate.notesHtml(markdown !== "" ? markdown : qsTr("No release notes."),
                              Qt.alpha(Theme.gameEditor.updateNotesText, 0.25), Theme.gameEditor.linkColor)

    onLinkActivated: link => {
        const prefix = "lattis-image:"
        if (!link.startsWith(prefix)) {
            GameRunner.openUrl(link)
            return
        }
        const item = { id: link, kind: "screenshot", image: link.slice(prefix.length) }
        viewer.active = true
        (viewer.item as MediaViewer).show(item, [item])
    }

    HoverHandler {
        enabled: root.hoveredLink !== ""
        cursorShape: Qt.PointingHandCursor
    }

    Loader {
        id: viewer
        active: false
        source: "MediaViewer.qml"
    }
}
