pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    property string markdown
    property string releaseUrl

    readonly property var parts: AppUpdate.notesBlocks(markdown !== "" ? markdown : qsTr("No release notes."), ({
        link: Theme.gameEditor.linkColor,
        quoteText: Theme.gameEditor.updateNotesQuoteText,
        lineHeight: Theme.gameEditor.updateNotesLineHeight,
        repo: root.releaseUrl
    }))

    implicitHeight: column.implicitHeight

    function follow(link: string): void {
        const prefix = "lattis-image:"
        if (!link.startsWith(prefix)) {
            GameRunner.openUrl(link)
            return
        }
        const item = { id: link, kind: "screenshot", image: link.slice(prefix.length) }
        viewer.active = true
        (viewer.item as MediaViewer).show(item, [item])
    }

    Loader {
        id: viewer
        active: false
        source: "MediaViewer.qml"
    }

    ColumnLayout {
        id: column
        width: root.width
        spacing: 0

        Repeater {
            model: root.parts

            Loader {
                id: part

                required property var modelData

                Layout.fillWidth: true
                sourceComponent: modelData.type === "table" ? tableComponent
                                 : modelData.type === "code" ? codeComponent
                                 : modelData.type === "image" ? imageComponent : textComponent

                Component {
                    id: imageComponent

                    Item {
                        id: picture

                        // Never enlarged past its own size; the height follows from the fitted width.
                        readonly property real fitted: Math.min(width, image.implicitWidth)

                        width: parent.width
                        implicitHeight: image.height + 16

                        Image {
                            id: image
                            width: picture.fitted
                            height: implicitWidth > 0 ? width * implicitHeight / implicitWidth : 0
                            source: part.modelData.source
                            asynchronous: true
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.follow(part.modelData.link)
                            }
                        }
                    }
                }

                Component {
                    id: textComponent

                    Item {
                        id: textPart

                        readonly property bool ruled: part.modelData.rule ?? false
                        // A paragraph's own bottom margin is the 16 above; the heading adds to it.
                        readonly property real headingGap: ruled ? 8 : 0

                        width: parent.width
                        implicitHeight: headingGap + label.implicitHeight + (ruled ? 17 : 0)

                        NotesText {
                            id: label
                            y: textPart.headingGap
                            width: parent.width
                            html: part.modelData.html
                            chips: part.modelData.chips
                            onLinkActivated: link => root.follow(link)
                        }

                        Rectangle {
                            visible: textPart.ruled
                            y: textPart.headingGap + label.implicitHeight
                            width: parent.width
                            height: 1
                            color: Theme.gameEditor.updateNotesRule
                        }
                    }
                }

                Component {
                    id: codeComponent

                    Item {
                        width: parent.width
                        implicitHeight: box.height + 16

                        Rectangle {
                            id: box
                            width: parent.width
                            height: codeText.implicitHeight + 2 * Theme.gameEditor.updateNotesCodePadding
                            radius: Theme.gameEditor.updateNotesCodeRadius
                            color: Theme.gameEditor.updateNotesCodeBackground

                            Label {
                                id: codeText
                                x: Theme.gameEditor.updateNotesCodePadding
                                y: Theme.gameEditor.updateNotesCodePadding
                                width: parent.width - 2 * Theme.gameEditor.updateNotesCodePadding
                                wrapMode: Text.WrapAnywhere
                                textFormat: Text.PlainText
                                lineHeight: 1.3
                                font.family: Theme.font.monoFamily
                                font.pixelSize: Theme.gameEditor.updateNotesFontSize * 0.9
                                color: Theme.gameEditor.updateNotesText
                                text: part.modelData.text
                            }
                        }
                    }
                }

                Component {
                    id: tableComponent

                    Item {
                        id: table

                        readonly property var rows: part.modelData.rows
                        readonly property int columnCount: rows.length > 0 ? rows[0].length : 1
                        readonly property int pad: Theme.gameEditor.updateNotesTablePadding
                        // Each column's widest cell, unwrapped, and each row's tallest at the width its column gets.
                        property var naturals: []
                        property var rowHeights: []
                        readonly property var columnWidths: fit(naturals, width)
                        readonly property var cellList: {
                            const out = []
                            for (let row = 0; row < rows.length; ++row)
                                for (let column = 0; column < columnCount; ++column)
                                    out.push({ row, column })
                            return out
                        }
                        readonly property var columnStarts: starts(columnWidths)
                        readonly property var rowStarts: starts(rowHeights)

                        // Columns that fit in an even share of the room keep their natural width and the rest
                        // share what is left, so a long Notes column wraps instead of squeezing the short ones.
                        function fit(natural: var, room: real): var {
                            const widths = natural.slice()
                            let open = natural.map((_, index) => index)
                            while (open.length > 0) {
                                const share = room / open.length
                                const fixed = open.filter(index => natural[index] <= share)
                                if (fixed.length === 0) {
                                    open.forEach(index => { widths[index] = share })
                                    break
                                }
                                fixed.forEach(index => { room -= natural[index] })
                                open = open.filter(index => !fixed.includes(index))
                            }
                            return widths
                        }

                        function sizeAt(sizes: var, index: int): real {
                            return index < sizes.length ? sizes[index] : 0
                        }

                        // Where each size begins, with the total at the end.
                        function starts(sizes: var): var {
                            const out = [0]
                            for (const size of sizes)
                                out.push(out[out.length - 1] + size)
                            return out
                        }

                        function measure(): void {
                            const widest = new Array(columnCount).fill(0)
                            const tallest = new Array(rows.length).fill(0)
                            for (let index = 0; index < cells.count; ++index) {
                                const cell = cells.itemAt(index)
                                if (!cell)
                                    continue
                                widest[cell.column] = Math.max(widest[cell.column], cell.natural)
                                tallest[cell.row] = Math.max(tallest[cell.row], cell.contentHeight)
                            }
                            naturals = widest
                            rowHeights = tallest
                        }

                        width: parent.width
                        implicitHeight: grid.height + 16

                        Item {
                            id: grid
                            width: table.sizeAt(table.columnStarts, table.columnCount)
                            height: table.sizeAt(table.rowStarts, table.rows.length)

                            Repeater {
                                id: cells
                                model: table.cellList

                                Rectangle {
                                    id: cell

                                    required property var modelData
                                    readonly property int row: modelData.row
                                    readonly property int column: modelData.column
                                    readonly property real natural: label.naturalWidth + 2 * table.pad
                                    readonly property real contentHeight: label.implicitHeight + 2 * table.pad

                                    // cell.row and cell.column spelled out: bare row and column in these bindings kept the first cell's value.
                                    anchors.left: parent.left
                                    anchors.leftMargin: table.sizeAt(table.columnStarts, cell.column)
                                    anchors.top: parent.top
                                    anchors.topMargin: table.sizeAt(table.rowStarts, cell.row)
                                    width: table.sizeAt(table.columnWidths, cell.column)
                                    height: table.sizeAt(table.rowHeights, cell.row)
                                    color: row > 0 && row % 2 === 0 ? Theme.gameEditor.updateNotesTableStripe : "transparent"

                                    onNaturalChanged: Qt.callLater(() => table.measure())
                                    onContentHeightChanged: Qt.callLater(() => table.measure())
                                    Component.onCompleted: Qt.callLater(() => table.measure())

                                    NotesText {
                                        id: label
                                        x: table.pad
                                        y: table.pad
                                        width: parent.width - 2 * table.pad
                                        horizontalAlignment: cell.row === 0 ? Text.AlignHCenter : Text.AlignLeft
                                        html: table.rows[cell.row][cell.column].html
                                        chips: table.rows[cell.row][cell.column].chips
                                        onLinkActivated: link => root.follow(link)
                                    }

                                    Rectangle {
                                        visible: cell.column < table.columnCount - 1
                                        anchors.right: parent.right
                                        width: 1
                                        height: parent.height
                                        color: Theme.gameEditor.updateNotesBorder
                                    }

                                    Rectangle {
                                        visible: cell.row < table.rows.length - 1
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: 1
                                        color: Theme.gameEditor.updateNotesBorder
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.fill: grid
                            color: "transparent"
                            border.width: Theme.layout.borderWidth
                            border.color: Theme.gameEditor.updateNotesBorder
                        }
                    }
                }
            }
        }
    }
}
