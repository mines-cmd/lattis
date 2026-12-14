pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// A paragraph of release notes with its inline code in rounded chips. Text.RichText can only fill a
// square behind code, so the chips are drawn here, from where a hidden copy of the text puts the
// characters `chips` names.
Item {
    id: root

    property string html
    // [[first, last + 1]] character positions, from AppUpdate.notesBlocks.
    property var chips: []
    property int horizontalAlignment: Text.AlignLeft

    signal linkActivated(string link)

    property var rects: []

    // Without a width to wrap at, which the label's own implicitWidth follows once it has one.
    readonly property real naturalWidth: natural.implicitWidth

    implicitWidth: naturalWidth
    implicitHeight: label.implicitHeight

    function layoutChips(): void {
        const out = []
        const chipHeight = Math.round(label.font.pixelSize * 1.45)
        for (const [first, last] of root.chips) {
            let line = null
            let step = label.font.pixelSize * 0.6
            for (let position = first; position < last; ++position) {
                const at = probe.positionToRectangle(position)
                const next = probe.positionToRectangle(position + 1)
                if (next.y === at.y && next.x > at.x)
                    step = next.x - at.x
                if (line === null || Math.abs(line.y - at.y) > 1) {
                    if (line !== null)
                        out.push(line)
                    line = { x: at.x, right: at.x + step, y: at.y, bottom: at.y + at.height }
                } else {
                    line.right = at.x + step
                }
            }
            if (line !== null)
                out.push(line)
        }
        root.rects = out.map(line => ({
            x: line.x, y: line.bottom - chipHeight, width: line.right - line.x, height: chipHeight
        }))
    }

    onHtmlChanged: Qt.callLater(layoutChips)
    onChipsChanged: Qt.callLater(layoutChips)
    onWidthChanged: Qt.callLater(layoutChips)
    Component.onCompleted: Qt.callLater(layoutChips)

    Repeater {
        model: root.rects

        Rectangle {
            required property var modelData

            x: modelData.x
            y: modelData.y
            width: modelData.width
            height: modelData.height
            radius: Theme.gameEditor.updateNotesChipRadius
            color: Theme.gameEditor.updateNotesCodeBackground
        }
    }

    Label {
        id: natural
        visible: false
        textFormat: Text.RichText
        font: label.font
        text: root.html
    }

    TextEdit {
        id: probe
        width: label.width
        opacity: 0
        enabled: false
        readOnly: true
        padding: 0
        wrapMode: label.wrapMode
        textFormat: TextEdit.RichText
        horizontalAlignment: root.horizontalAlignment
        font: label.font
        text: root.html
        onContentHeightChanged: Qt.callLater(root.layoutChips)
    }

    Label {
        id: label
        width: root.width
        wrapMode: Text.WordWrap
        textFormat: Text.RichText
        horizontalAlignment: root.horizontalAlignment
        color: Theme.gameEditor.updateNotesText
        font.pixelSize: Theme.gameEditor.updateNotesFontSize
        text: root.html
        onLinkActivated: link => root.linkActivated(link)

        HoverHandler {
            enabled: label.hoveredLink !== ""
            cursorShape: Qt.PointingHandCursor
        }
    }
}
