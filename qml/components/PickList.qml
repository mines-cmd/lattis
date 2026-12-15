pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // Strings, or { title, detail, iconUrl, tag, done } when `detailed`.
    property var model: []
    property bool detailed: false
    // The part of a title that matches it is tinted.
    property string query
    property int rowHeight: Theme.controls.buttonHeight
    property int visibleRows: 8
    // The box keeps its height whatever it holds, and shows `empty` with nothing to list.
    property bool fixedHeight: false
    property int padding: 0
    property int rowSpacing: 0
    // A detailed row without a picture shows the title's first letter, as the game list does, not a package.
    property bool letterIcons: false
    property int rowRadius: Theme.gameEditor.cardRadius
    property color rowHighlight: Theme.gameEditor.cardBackground
    property color rowPressed: rowHighlight
    property color titleColor: Theme.gameEditor.labelColor
    property var titleColorOf: null
    // A list worked with the keys has a current row, which the pointer takes with it.
    property bool keyboard: false
    // A list that chooses without acting: each row shows a radio mark and the chosen one is tinted. The owner sets
    // selectedIndex on picked.
    property bool selectable: false
    property int selectedIndex: -1
    // The second line in the mono font (a path, a version) or the hint text (a count).
    property bool monoDetail: true
    // An outline on each row, and on the chosen one.
    property color rowBorder: "transparent"
    property color chosenBorder: rowBorder
    default property alias empty: emptyHolder.data

    readonly property alias count: list.count
    readonly property alias currentIndex: list.currentIndex
    readonly property bool listFocused: list.activeFocus

    signal picked(int index)

    function move(step) {
        if (list.count === 0)
            return
        list.currentIndex = Math.max(0, Math.min(list.count - 1, list.currentIndex + step))
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }

    function pickCurrent() {
        if (list.currentIndex >= 0 && list.currentIndex < list.count)
            picked(list.currentIndex)
    }

    function setCurrent(index) {
        list.currentIndex = index
        list.positionViewAtIndex(index, ListView.Contain)
    }

    function focusList() {
        list.forceActiveFocus(Qt.TabFocusReason)
    }

    // Titles come from files, so every character that could start markup is escaped.
    function escaped(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    color: "transparent"
    implicitHeight: (fixedHeight ? visibleRows * (rowHeight + rowSpacing)
                                 : Math.min(list.contentHeight, visibleRows * (rowHeight + rowSpacing)))
                    + 2 * padding

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: root.padding
        clip: true
        spacing: root.rowSpacing
        model: root.model
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: false
        // Or a pointer on a row cut off by the edge would scroll the list under itself.
        highlightFollowsCurrentItem: false
        activeFocusOnTab: root.keyboard
        ScrollBar.vertical: SettingsScrollBar { id: bar; trackless: root.keyboard }
        onModelChanged: {
            currentIndex = count > 0 ? 0 : -1
            positionViewAtBeginning()
        }

        Keys.onUpPressed: event => { event.accepted = root.keyboard; if (root.keyboard) root.move(-1) }
        Keys.onDownPressed: event => { event.accepted = root.keyboard; if (root.keyboard) root.move(1) }
        Keys.onReturnPressed: event => { event.accepted = root.keyboard; if (root.keyboard) root.pickCurrent() }
        Keys.onEnterPressed: event => { event.accepted = root.keyboard; if (root.keyboard) root.pickCurrent() }

        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property var entry: typeof modelData === "string" ? ({ title: modelData }) : modelData
            readonly property bool current: root.keyboard && ListView.isCurrentItem
            readonly property bool done: entry.done ?? false
            readonly property int matchAt: root.query === "" ? -1
                                           : entry.title.toLowerCase().indexOf(root.query.toLowerCase())

            width: list.width - (bar.shown ? bar.reserve : 0)
            height: root.rowHeight
            radius: root.rowRadius
            readonly property bool chosen: root.selectable && root.selectedIndex === index
            border.color: chosen ? root.chosenBorder : root.rowBorder
            border.width: Theme.layout.borderWidth
            color: tap.pressed && root.keyboard ? root.rowPressed
                 : (root.keyboard ? current : hover.hovered) || chosen ? root.rowHighlight : "transparent"

            Rectangle {
                anchors.fill: parent
                visible: row.current && list.activeFocus
                radius: row.radius
                color: "transparent"
                border.color: Qt.alpha(Theme.controls.inputBorderFocus, 0.55)
                border.width: Theme.layout.hairlineWidth
            }

            RowLayout {
                anchors {
                    fill: parent
                    leftMargin: root.detailed ? Theme.layout.spacingSmall + 2 : Theme.layout.spacing
                    rightMargin: root.detailed ? Theme.layout.spacing + 2 : Theme.layout.spacing
                }
                spacing: Theme.layout.spacing + 2

                SettingsRadioMark {
                    visible: root.selectable
                    checked: row.chosen
                    hovered: hover.hovered
                }
                GameIcon {
                    visible: root.detailed
                    size: Theme.gameEditor.appIconSize
                    radius: Theme.gameEditor.appIconRadius
                    source: row.entry.iconUrl ?? ""
                    title: root.letterIcons ? row.entry.title : ""
                    glyph: root.letterIcons ? "" : Icons.packageBox
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Label {
                        Layout.fillWidth: true
                        textFormat: row.matchAt < 0 ? Text.PlainText : Text.StyledText
                        text: row.matchAt < 0 ? row.entry.title
                              : root.escaped(row.entry.title.slice(0, row.matchAt)) + "<font color=\""
                                + Qt.lighter(Theme.segmented.checkedText, Theme.segmented.lightBrightness) + "\">"
                                + root.escaped(row.entry.title.slice(row.matchAt, row.matchAt + root.query.length))
                                + "</font>" + root.escaped(row.entry.title.slice(row.matchAt + root.query.length))
                        color: row.done ? Qt.alpha(Theme.controls.labelColor, Theme.gameEditor.appLabelOpacity)
                               : root.titleColorOf ? root.titleColorOf(row.entry.title) : root.titleColor
                        font.weight: root.detailed ? Theme.gameEditor.appTitleWeight : Font.Normal
                        elide: Text.ElideRight
                    }
                    PlainLabel {
                        visible: text !== ""
                        Layout.fillWidth: true
                        text: row.entry.detail ?? ""
                        color: Theme.gameEditor.hintColor
                        font.family: root.monoDetail ? Theme.font.monoFamily : Theme.font.family
                        font.pixelSize: root.monoDetail ? Theme.font.smallSize : Theme.gameEditor.hintFontSize
                        elide: Text.ElideRight
                    }
                }
                RowLayout {
                    visible: (row.entry.tag ?? "") !== ""
                    spacing: Theme.layout.spacingSmall + 2

                    Icon {
                        visible: row.done
                        path: Icons.check
                        size: Theme.font.size - 1
                        color: Theme.palette.accent
                    }
                    PlainLabel {
                        text: row.entry.tag ?? ""
                        color: row.done ? Qt.alpha(Theme.controls.labelColor, Theme.gameEditor.appLabelOpacity)
                                        : Theme.gameEditor.hintColor
                        font.pixelSize: Theme.font.size - 1
                    }
                }
            }

            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { id: tap; onTapped: root.picked(row.index) }
        }
    }

    // Only a pointer that moved takes the current row: the list scrolling under a still one doesn't.
    HoverHandler {
        id: pointer
        enabled: root.keyboard
        property var last: null
        onPointChanged: {
            const at = point.scenePosition
            const moved = last !== null && (at.x !== last.x || at.y !== last.y)
            last = Qt.point(at.x, at.y)
            if (!moved)
                return
            const index = list.indexAt(point.position.x - list.x + list.contentX,
                                       point.position.y - list.y + list.contentY)
            if (index >= 0)
                list.currentIndex = index
        }
    }

    Item {
        id: emptyHolder
        anchors.fill: parent
        anchors.margins: root.padding
        visible: root.fixedHeight && list.count === 0
    }
}
