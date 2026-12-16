pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // Rows are { id, title, info, enabled }; info is the muted text at the row's right, enabled
    // defaults to true. A disabled row can't be ticked and is drawn dimmed.
    property var model: []
    // (id) => text, for notes that change while the list is open: a new model would lose the scroll position.
    property var infoOf: null
    property int infoFontSize: Theme.controls.labelFontSize
    // (id) => text kept whole after the note, in the body color, like a size.
    property var detailOf: null
    // The note under the box.
    property string hint
    property var ticked: []
    property string label
    property color labelColor: Theme.controls.labelColor
    // The count line's noun with its number, e.g. qsTr("%n game(s)"); no count line without one.
    property string noun
    // "auto" shows the search row once the rows don't fit in the box; true and false force it.
    property var searchable: "auto"
    property string searchPlaceholder: qsTr("Search games")
    // True when the caller sets `model` from `query` itself, so the list doesn't filter by title.
    property bool customSearch: false
    property bool withSelectAll: false
    // The thin scroll bar, for a list in a popup or a card.
    property bool thinBar: false
    // The caller shows `countText` itself (in a card's heading), so the list keeps no row for it.
    property bool countOutside: false
    property string emptyText
    property int maxListHeight: Theme.collections.importListHeight
    // Lets a taller parent squeeze the list below maxListHeight (it never grows past its rows).
    property bool fill: false
    // The box and rows, for a list drawn as the ones around it.
    property int rowHeight: Theme.collections.checklistRowHeight
    property int rowRadius: Theme.collections.rowRadius
    property color rowHover: Theme.collections.rowHover
    property color boxColor: Theme.controls.inputBackground
    property color boxBorderColor: Theme.controls.inputBorder
    property int boxBorderWidth: Theme.controls.inputBorderWidth
    property int boxRadius: Theme.controls.inputRadius
    property int boxPadding: Theme.collections.checklistPadding
    property color selectAllColor: Theme.controls.labelColor
    // Around the line under Select all.
    property int separatorInset: 0
    property int separatorMargin: 0

    readonly property string query: search.text.trim()
    readonly property alias onlySelected: onlyTicked.checked
    readonly property bool searchShown: searchable === true || (searchable === "auto" && model.length > rowsThatFit) || query !== ""

    signal toggled(string id)
    signal toggledMany(var ids, bool on)

    readonly property int rowsThatFit: Math.max(1, Math.floor(maxListHeight / rowHeight))
    // Select all counts for itself until a search or Selected leaves rows out of its count.
    readonly property bool countShown: noun !== "" && (!withSelectAll || query !== "" || onlySelected)
    // With no label to hold it, the count's row stays under a search field, or typing would move the field.
    readonly property bool countRoom: noun !== "" && label === "" && searchShown && !countOutside
    // With customSearch the model already is the search's results, so only Selected narrows it.
    readonly property string countText: {
        if (!countShown)
            return ""
        const results = customSearch && query !== "" && !onlySelected
        const narrowed = onlySelected || (query !== "" && !customSearch)
        return (results ? qsTr("%1 shown").arg(shown.length)
                : narrowed ? qsTr("%1 of %2 shown").arg(shown.length).arg(model.length)
                : noun.replace("%n", model.length))
               + " · " + qsTr("%1 selected").arg(ticked.length)
    }
    // A lookup instead of `ticked.includes()` per row: libraries have a thousand games.
    readonly property var tickedSet: {
        const set = {}
        for (const id of ticked)
            set[id] = true
        return set
    }
    // What was ticked when the search or Selected last changed. Rows ticked or unticked after that stay
    // where they are, so a row doesn't leave from under the pointer.
    property var shownTicked: []
    readonly property var shown: {
        const needle = customSearch ? "" : query.toLowerCase()
        const only = onlySelected
        const keep = shownTicked
        return model.filter(r => (needle === "" || r.title.toLowerCase().includes(needle)) && (!only || keep.includes(r.id)))
    }
    readonly property var shownSelectable: shown.filter(r => r.enabled !== false).map(r => r.id)

    property string anchorId
    property bool anchorOn: true

    onQueryChanged: shownTicked = ticked
    Component.onCompleted: shownTicked = ticked

    function isTicked(id) {
        return tickedSet[id] === true
    }

    function indexOfShown(id) {
        return shown.findIndex(r => r.id === id)
    }

    function toggleRow(index, withShift) {
        const id = shown[index].id
        const anchor = indexOfShown(anchorId)
        if (withShift && anchor >= 0) {
            anchorOn = !isTicked(id)
            tickRange(anchor, index, anchorOn)
        } else {
            anchorOn = !isTicked(id)
            toggled(id)
        }
        anchorId = id
        list.currentIndex = index
        list.forceActiveFocus()
    }

    function tickRange(from, to, on) {
        const ids = shown.slice(Math.min(from, to), Math.max(from, to) + 1)
            .filter(r => r.enabled !== false && isTicked(r.id) !== on).map(r => r.id)
        if (ids.length > 0)
            toggledMany(ids, on)
    }

    function extend(step) {
        const next = Math.max(0, Math.min(shown.length - 1, list.currentIndex + step))
        if (indexOfShown(anchorId) < 0) {
            anchorId = shown[list.currentIndex].id
            anchorOn = !isTicked(anchorId)
        }
        list.currentIndex = next
        tickRange(indexOfShown(anchorId), next, anchorOn)
    }

    function selectAllShown() {
        const on = shownSelectable.some(id => !isTicked(id))
        const ids = shownSelectable.filter(id => isTicked(id) !== on)
        if (ids.length > 0)
            toggledMany(ids, on)
    }

    function clearSearch() {
        search.clear()
    }

    function focusSearch(text) {
        if (!searchShown)
            return
        search.forceActiveFocus()
        search.insert(search.length, text)
    }

    spacing: Theme.layout.spacing
    opacity: enabled ? 1 : 0.5

    component Tally: Label {
        anchors.right: parent.right
        anchors.rightMargin: Theme.collections.checklistRowPadding
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.collections.rowCountColor
        font.pixelSize: Theme.controls.labelFontSize
        // A path or a size keeps its start and its end.
        elide: Text.ElideMiddle
        textFormat: Text.PlainText
        font.features: { "tnum": 1 }
    }

    RowLayout {
        visible: root.label !== "" || (root.countShown && !root.countOutside) || root.countRoom
        Layout.fillWidth: true
        spacing: Theme.controls.controlSpacing

        Label {
            visible: root.label !== ""
            text: root.label
            color: root.labelColor
            font.pixelSize: Theme.controls.labelFontSize
            font.weight: Theme.font.strongWeight
        }
        Item { Layout.fillWidth: true }
        Label {
            visible: (root.countShown && !root.countOutside) || root.countRoom
            text: root.countOutside ? "" : root.countText
            color: Theme.collections.checklistCountColor
            font.pixelSize: Theme.controls.descriptionFontSize
        }
    }

    RowLayout {
        visible: root.searchShown
        Layout.fillWidth: true
        spacing: Theme.controls.controlSpacing

        SettingsSearchField {
            id: search
            Layout.fillWidth: true
            implicitHeight: Theme.controls.inputHeight
            placeholderText: root.searchPlaceholder
            Keys.onEscapePressed: event => {
                event.accepted = text !== ""
                if (event.accepted)
                    clear()
            }
            Keys.onShortcutOverride: event => {
                if (event.key === Qt.Key_Escape && text !== "")
                    event.accepted = true
            }
        }
        SettingsButton {
            id: onlyTicked
            implicitHeight: Theme.controls.inputHeight
            checkable: true
            enabled: root.ticked.length > 0 || checked
            text: qsTr("Selected")
            tip: qsTr("Show only the ones you've checked")
            textColor: checked ? Theme.settingsWindow.markerColor : foreground
            onToggled: root.shownTicked = root.ticked
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: root.fill
        Layout.maximumHeight: root.fill ? implicitHeight : Infinity
        implicitHeight: box.implicitHeight + 2 * root.boxPadding
        radius: root.boxRadius
        color: root.boxColor
        border.color: root.boxBorderColor
        border.width: root.boxBorderWidth

        ColumnLayout {
            id: box
            anchors.fill: parent
            anchors.margins: root.boxPadding
            spacing: 0

            SettingsCheckBox {
                id: selectAll
                readonly property int count: root.shownSelectable.filter(id => root.isTicked(id)).length
                visible: root.withSelectAll
                Layout.fillWidth: true
                Layout.preferredHeight: root.rowHeight
                textColor: root.selectAllColor
                leftPadding: Theme.collections.checklistRowPadding
                rightPadding: Theme.collections.checklistRowPadding + tally.implicitWidth + spacing
                enabled: root.shownSelectable.length > 0
                text: qsTr("Select all")
                checked: count > 0 && count === root.shownSelectable.length
                partial: count > 0 && count < root.shownSelectable.length
                nextCheckState: () => {
                    root.selectAllShown()
                    return checkState
                }

                Tally {
                    id: tally
                    font.pixelSize: root.infoFontSize
                    text: qsTr("%1 of %2 selected").arg(selectAll.count).arg(root.shownSelectable.length)
                }
            }

            Rectangle {
                visible: root.withSelectAll
                Layout.fillWidth: true
                Layout.leftMargin: root.separatorInset
                Layout.rightMargin: root.separatorInset
                Layout.topMargin: root.separatorMargin
                Layout.bottomMargin: root.separatorMargin
                implicitHeight: 1
                color: root.boxBorderColor
            }

            Label {
                visible: root.shown.length === 0
                Layout.fillWidth: true
                Layout.preferredHeight: 2 * root.rowHeight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: root.query !== "" || root.onlySelected ? qsTr("No games match") : root.emptyText
                color: Theme.controls.descriptionColor
            }

            ListView {
                id: list
                visible: root.shown.length > 0
                Layout.fillWidth: true
                Layout.fillHeight: root.fill
                Layout.maximumHeight: root.fill ? contentHeight : Infinity
                Layout.preferredHeight: Math.min(contentHeight, root.rowsThatFit * root.rowHeight)
                clip: true
                // A curve-rendered check mark in a row cut off by the edge isn't clipped, only a layer is.
                layer.enabled: interactive
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height
                keyNavigationEnabled: false
                activeFocusOnTab: true
                model: root.shown
                ScrollBar.vertical: SettingsScrollBar { id: bar; trackless: true; thin: root.thinBar }

                // The window's list shortcuts and Ctrl+A would otherwise take these keys.
                Keys.onShortcutOverride: event => {
                    const ctrl = event.modifiers & Qt.ControlModifier
                    if (event.key === Qt.Key_Up || event.key === Qt.Key_Down || event.key === Qt.Key_Space
                            || (ctrl && (event.key === Qt.Key_A || event.key === Qt.Key_F))
                            || (!ctrl && event.text.length === 1 && event.text.trim() !== ""))
                        event.accepted = true
                }
                Keys.onPressed: event => {
                    const ctrl = event.modifiers & Qt.ControlModifier
                    const shift = event.modifiers & Qt.ShiftModifier
                    if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                        const step = event.key === Qt.Key_Up ? -1 : 1
                        if (shift)
                            root.extend(step)
                        else
                            currentIndex = Math.max(0, Math.min(count - 1, currentIndex + step))
                        positionViewAtIndex(currentIndex, ListView.Contain)
                    } else if (event.key === Qt.Key_Space && currentIndex >= 0 && root.shown[currentIndex].enabled !== false) {
                        root.toggleRow(currentIndex)
                    } else if (ctrl && event.key === Qt.Key_A) {
                        root.selectAllShown()
                    } else if (ctrl && event.key === Qt.Key_F) {
                        root.focusSearch("")
                    } else if (!ctrl && event.text.length === 1 && event.text.trim() !== "") {
                        root.focusSearch(event.text)
                    } else {
                        return
                    }
                    event.accepted = true
                }

                delegate: SettingsCheckBox {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool off: modelData.enabled === false
                    width: list.width - (bar.visible ? bar.thickness + Theme.layout.spacing : 0)
                    height: root.rowHeight
                    leftPadding: Theme.collections.checklistRowPadding
                    readonly property real detailRoom: detail.text !== "" ? detail.implicitWidth + Theme.layout.spacing : 0
                    rightPadding: Theme.collections.checklistRowPadding + info.width + detailRoom + spacing
                    enabled: !off
                    focusPolicy: Qt.NoFocus
                    opacity: off ? 0.5 : 1
                    text: modelData.title
                    checked: root.isTicked(modelData.id)
                    // The press's own modifiers: the application's global state lags on some platforms.
                    property bool shiftHeld: false
                    nextCheckState: () => {
                        root.toggleRow(index, shiftHeld)
                        return checkState
                    }

                    PointHandler {
                        acceptedButtons: Qt.LeftButton
                        onActiveChanged: if (active) row.shiftHeld = (point.modifiers & Qt.ShiftModifier) !== 0
                    }

                    background: Rectangle {
                        radius: root.rowRadius
                        color: row.hovered ? root.rowHover : Qt.alpha(root.rowHover, 0)
                        border.color: Theme.controls.inputBorderFocus
                        border.width: list.activeFocus && row.index === list.currentIndex ? Math.max(1, Theme.controls.inputBorderWidth) : 0
                        Behavior on color { enabled: Motion.fades; MotionColor {} }
                    }

                    Tally {
                        id: info
                        anchors.rightMargin: Theme.collections.checklistRowPadding + row.detailRoom
                        width: Math.min(implicitWidth, Math.floor(row.width * Theme.collections.checklistInfoPercent / 100)
                                                       - row.detailRoom)
                        font.pixelSize: root.infoFontSize
                        text: root.infoOf ? root.infoOf(row.modelData.id) : row.modelData.info ?? ""
                    }
                    Tally {
                        id: detail
                        visible: text !== ""
                        color: Theme.collections.checklistDetailColor
                        font.pixelSize: root.infoFontSize
                        text: root.detailOf ? root.detailOf(row.modelData.id) : ""
                    }
                }
            }
        }
    }

    DialogHint {
        visible: root.hint !== ""
        indented: false
        Layout.preferredWidth: 0
        text: root.hint
    }
}
