pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Rectangle {
    id: root

    property string checkedButton: ""
    readonly property bool hovered: hover.hovered || dragging

    signal triggered(string name)
    signal failed(string title, string error)
    signal editCollection(string id)

    // Not before the first frame: the friends button reads Steam's files once it exists.
    property bool started: false
    readonly property bool steamFound: Library.steam.found === true

    readonly property var fixedButtons: ({
        add_game: { icon: Icons.add, tip: qsTr("Add game"), action: "add_game" },
        overview: { icon: Icons.book, checkedIcon: Icons.bookFill, tip: qsTr("Library overview"), action: "overview" },
        play_statistics: { icon: Icons.barChartFill, tip: qsTr("Play statistics"), action: "play_statistics" },
        gallery: { icon: Icons.image, checkedIcon: Icons.imageFill, tip: qsTr("Gallery"), action: "gallery" },
        toggle_view: { icon: Icons.layoutGrid, gridIcon: Icons.viewList, tip: qsTr("Grid view"), gridTip: qsTr("List view"),
                       menuText: qsTr("Switch view"), action: "toggle_view" },
        open_settings: { icon: Icons.gear, tip: qsTr("Settings"), action: "open_settings" }
    })
    readonly property var friendsButton: ({ icon: Icons.users, tip: qsTr("Steam friends"), friends: true })
    readonly property var allButtons: Object.assign({ steam_friends: friendsButton }, fixedButtons)
    readonly property var known: steamFound ? allButtons : fixedButtons

    readonly property string pinPrefix: "collection:"
    readonly property var pins: {
        const out = {}
        for (const c of Library.collections) {
            if (c.pinToolbar)
                out[pinPrefix + c.id] = c
        }
        return out
    }
    // A pin the order doesn't list (pinned by hand in the file) goes last.
    readonly property var order: General.toolbarButtonOrder.concat(
        Object.keys(pins).filter(name => !General.toolbarButtonOrder.includes(name)))
    readonly property var buttons: General.toolbar
        ? order.filter(name => pins[name] !== undefined
                               || (known[name] !== undefined && !General.toolbarHiddenButtons.includes(name)))
        : []

    // Not for the buttons that come with the toolbar itself, only for those that join it later.
    property bool settled: false
    onVisibleChanged: {
        if (visible)
            Qt.callLater(() => { settled = visible })
        else
            settled = false
    }
    Component.onCompleted: Qt.callLater(() => { settled = visible })

    KeyedListModel {
        id: buttonModel
        leaveSpeed: "fast"
        source: root.buttons.map(name => ({ key: name, name: root.pins[name]?.name ?? "", icon: root.pins[name]?.icon ?? "" }))
    }

    property string dragName: ""
    property int dragFrom: -1
    property int dragTo: -1
    property real dragPressX: 0
    property real dragDx: 0
    property bool dragOutside: false
    property bool dragSettling: false
    // The order when the drag began: once the toolbar reloads in the new order the drag is over, so the
    // rebuilt buttons start in place instead of animating from where the drag had put them.
    property string dragOrder: ""
    readonly property bool dragging: dragName !== "" && buttons.join(",") === dragOrder
    readonly property real dragStep: Theme.toolbar.size + row.spacing

    function shiftOf(index) {
        if (!dragging || index === dragFrom)
            return 0
        if (dragTo > dragFrom && index > dragFrom && index <= dragTo)
            return -dragStep
        if (dragTo < dragFrom && index >= dragTo && index < dragFrom)
            return dragStep
        return 0
    }

    function startDrag(button, index, x, y) {
        dragName = buttons[index]
        dragOrder = buttons.join(",")
        dragFrom = index
        dragTo = index
        dragPressX = button.mapToItem(row, x, y).x
        dragDx = 0
        dragOutside = false
        dragSettling = false
    }

    function moveDrag(button, x, y) {
        if (!dragging || dragSettling)
            return
        const p = button.mapToItem(root, x, y)
        dragDx = button.mapToItem(row, x, y).x - dragPressX
        dragOutside = p.x < 0 || p.x > width || p.y < 0 || p.y > height
        const last = buttons.length - 1
        dragDx = Math.max(-dragFrom * dragStep, Math.min((last - dragFrom) * dragStep, dragDx))
        dragTo = dragOutside ? dragFrom : Math.max(0, Math.min(last, dragFrom + Math.round(dragDx / dragStep)))
    }

    function endDrag(dropped) {
        if (!dragging || dragSettling)
            return
        if (!dropped || dragOutside || dragTo === dragFrom) {
            resetDrag()
            return
        }
        // The hidden buttons keep their places among the shown ones' slots.
        const moved = buttons.slice()
        moved.splice(dragTo, 0, moved.splice(dragFrom, 1)[0])
        let next = 0
        const error = General.setToolbarButtonOrder(order.map(name => buttons.includes(name) ? moved[next++] : name))
        if (error !== "") {
            resetDrag()
            failed(qsTr("Couldn't save the setting"), error)
            return
        }
        dragSettling = true
        settleTimer.restart()
    }

    function dragForScreenshot(name, offset) {
        const from = buttons.indexOf(name)
        if (from < 0)
            return
        const button = repeater.itemAt(from)
        const mid = button.height / 2
        startDrag(button, from, button.width / 2, mid)
        moveDrag(button, button.width / 2 + offset, mid)
    }

    function cancelDrag() {
        repeater.itemAt(dragFrom)?.cancelDrag()
        resetDrag()
    }

    function resetDrag() {
        settleTimer.stop()
        dragName = ""
        dragFrom = -1
        dragTo = -1
        dragDx = 0
        dragOutside = false
        dragSettling = false
    }

    function openMenu(x, y) {
        menu.active = true
        const popup = menu.item
        if (popup.visible) {
            popup.close()
            return
        }
        if (Date.now() - menu.closedAt < 200)
            return
        popup.popup(root, x, y)
    }

    function pinEntry(name) {
        const c = pins[name]
        return { id: c.id, name: c.name, icon: c.icon }
    }

    // LATTIS_TOOLBAR_PIN_MENU's "<id>" or "<id>/icon".
    function openPinMenuForScreenshot(spec) {
        const [id, what] = spec.split("/")
        const name = pinPrefix + id
        const button = repeater.itemAt(buttons.indexOf(name))
        if (!button)
            return
        const x = row.x + button.x + button.width / 2
        if (what === "icon")
            pinPopups.openIconPicker(pinEntry(name), x, underButtons)
        else
            pinPopups.openMenu(pinEntry(name), x, underButtons)
    }

    // Where a pin menu hangs: not the button's own geometry, which the press dip scales.
    readonly property real underButtons: row.y + Theme.toolbar.size + Theme.layout.hairlineWidth

    function clickPin(id) {
        // A page covers the library: the pin closes it and shows its collection.
        if (checkedButton !== "") {
            triggered(checkedButton)
            if (Library.collectionId !== id)
                Library.openCollection(id)
        } else if (Library.collectionId === id) {
            Library.closeCollection()
        } else {
            Library.openCollection(id)
        }
    }

    function unpin(id) {
        const error = Library.setCollectionToolbarPin(id, false)
        if (error !== "")
            failed(qsTr("Couldn't unpin the collection"), error)
    }

    PinPopups {
        id: pinPopups
        host: root
        popDirection: "down"
        onEditRequested: id => root.editCollection(id)
        onUnpinRequested: id => root.unpin(id)
        onFailed: (title, error) => root.failed(title, error)
    }

    function openStatusMenu(button) {
        statusMenu.active = true
        const popup = statusMenu.item
        if (popup.visible) {
            popup.close()
            return
        }
        if (Date.now() - statusMenu.closedAt < 200)
            return
        popup.popDirection = "down"
        // Placed from the button's unscaled geometry: the press dip scales it, and a menu parented to
        // the button would follow its corner back out as the button springs back.
        popup.popup(button.parent, button.x, button.y + button.height)
    }

    visible: buttons.length > 0
    implicitWidth: row.implicitWidth + 2 * Theme.toolbar.padding
    implicitHeight: row.implicitHeight + 2 * Theme.toolbar.padding
    radius: Theme.toolbar.backgroundRadius
    color: Theme.toolbar.background
    border.color: Theme.toolbar.border
    border.width: Theme.layout.borderWidth

    Shortcut {
        sequence: "Escape"
        enabled: root.dragging && !root.dragSettling
        onActivated: root.cancelDrag()
    }

    Connections {
        target: General
        function onToolbarButtonOrderChanged() { root.resetDrag() }
        function onToolbarHiddenButtonsChanged() { root.resetDrag() }
    }

    // Counts change the collections too; only another set of buttons ends a drag.
    Connections {
        target: Library
        function onCollectionsChanged() {
            if (root.dragName !== "" && !root.dragging)
                root.resetDrag()
        }
    }

    Timer {
        id: settleTimer
        interval: 800
        onTriggered: root.resetDrag()
    }

    HoverHandler { id: hover }

    // Also keeps the strip's drag-to-move zone from starting under the toolbar.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            if (mouse.button === Qt.RightButton)
                root.openMenu(mouse.x, mouse.y)
        }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.toolbar.spacing

        add: Transition {
            enabled: Motion.on && root.settled && !buttonModel.rebuilt
            MotionNumber { property: "opacity"; from: 0; to: 1 }
            MotionPop { property: "popScale"; from: Theme.motion.chipScale; to: 1; speed: "normal" }
        }
        move: Transition {
            enabled: Motion.on && root.settled && !buttonModel.rebuilt
            MotionNumber { property: "x"; speed: "normal" }
        }

        Repeater {
            id: repeater
            model: buttonModel

            Surface {
                id: button
                required property var model
                required property int index
                readonly property string key: model.key
                readonly property bool pin: key.startsWith(root.pinPrefix)
                readonly property string pinId: pin ? key.slice(root.pinPrefix.length) : ""
                readonly property var info: pin ? ({ icon: Icons.forCollection(model.icon), tip: model.name })
                                                : root.allButtons[key]
                readonly property bool menuOpen: pin && pinPopups.openId === pinId
                readonly property bool checked: pin ? root.checkedButton === "" && Library.collectionId === pinId
                                                    : root.checkedButton === key
                readonly property bool dragged: root.dragging && root.dragName === key
                readonly property bool leaving: model.leaving
                // Separate from `scale`, which the drag and the press own.
                property real popScale: 1
                readonly property bool lifted: mouse.dragging
                readonly property real offsetX: !dragged ? root.shiftOf(index)
                                                : root.dragSettling ? (root.dragTo - root.dragFrom) * root.dragStep : root.dragDx

                function cancelDrag() {
                    mouse.dragging = false
                    mouse.suppressClick = true
                }

                width: Theme.toolbar.size
                height: Theme.toolbar.size
                radius: Theme.toolbar.radius
                readonly property color restFill: mouse.containsMouse || menuOpen ? Theme.toolbar.hoverBackground
                                                                      : Qt.alpha(Theme.toolbar.hoverBackground, 0)
                fill: checked ? Theme.toolbar.checkedBackground : restFill
                fillEnd: checked ? Theme.toolbar.checkedBackgroundEnd : restFill
                direction: Theme.layout.gradientDirection
                scale: lifted ? Theme.toolbar.dragScale : mouse.pressed ? Theme.motion.pressScale : 1
                opacity: lifted && !root.dragSettling ? Theme.toolbar.dragOpacity : 1
                z: lifted || offsetX !== 0 ? 1 : 0
                enabled: !leaving

                PopLeave { target: button; scaleProperty: "popScale"; leaving: button.leaving; animated: Motion.on && root.settled }

                // Not at creation: when the toolbar reloads in its new order, the new buttons first see the
                // drag's offsets and drop them in the same event, so nothing should animate yet.
                property bool ready: false
                Component.onCompleted: Qt.callLater(() => { ready = true })

                Behavior on scale { enabled: Motion.on; MotionNumber {} }
                Behavior on fill { enabled: Motion.fades; MotionColor {} }
                Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }
                Behavior on opacity { enabled: Motion.fades && button.ready; MotionNumber { fade: true } }

                transform: [
                    Translate {
                        x: button.offsetX
                        Behavior on x { enabled: Motion.on && button.ready && !(button.dragged && !root.dragSettling); MotionSpring {} }
                    },
                    Scale {
                        origin.x: button.width / 2
                        origin.y: button.height / 2
                        xScale: button.popScale
                        yScale: button.popScale
                    }
                ]

                Loader {
                    id: face
                    anchors.centerIn: parent
                    active: button.info.friends === true && root.started
                    source: "SteamFriendsFace.qml"
                }
                Binding {
                    target: face.item
                    property: "hovered"
                    value: mouse.containsMouse
                }

                Icon {
                    anchors.centerIn: parent
                    visible: !face.item
                    size: Theme.toolbar.iconSize
                    color: button.checked ? Theme.toolbar.checkedIcon : Theme.toolbar.icon
                    path: button.checked && button.info.checkedIcon ? button.info.checkedIcon
                        : button.info.gridIcon && General.view === "grid" ? button.info.gridIcon : button.info.icon

                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                }

                MouseArea {
                    id: mouse
                    property real pressX
                    property real pressY
                    property bool dragging: false
                    property bool suppressClick: false

                    anchors.fill: parent
                    // Only a pin has a menu of its own; elsewhere the right press reaches the toolbar's.
                    acceptedButtons: button.pin ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
                    hoverEnabled: true
                    cursorShape: dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

                    onPressed: m => {
                        if (m.button === Qt.RightButton) {
                            suppressClick = true
                            pinPopups.openMenu(root.pinEntry(button.key), mouse.mapToItem(root, m.x, m.y).x, root.underButtons)
                            return
                        }
                        pressX = m.x
                        pressY = m.y
                        suppressClick = false
                    }
                    onPositionChanged: m => {
                        if (!(pressedButtons & Qt.LeftButton) || buttonModel.leaving)
                            return
                        if (!dragging) {
                            if (Math.hypot(m.x - pressX, m.y - pressY) <= Qt.styleHints.startDragDistance)
                                return
                            dragging = true
                            root.startDrag(button, button.index, pressX, pressY)
                        }
                        root.moveDrag(button, m.x, m.y)
                    }
                    onReleased: {
                        const wasDragging = dragging
                        dragging = false
                        if (wasDragging) {
                            suppressClick = true
                            root.endDrag(true)
                        }
                    }
                    onCanceled: {
                        const wasDragging = dragging
                        dragging = false
                        if (wasDragging)
                            root.endDrag(false)
                    }
                    onClicked: {
                        if (suppressClick)
                            return
                        if (button.pin)
                            root.clickPin(button.pinId)
                        else if (button.info.friends)
                            root.openStatusMenu(button)
                        else
                            root.triggered(button.info.action)
                    }
                }

                readonly property string tip: button.pin ? button.info.tip
                    : button.info.friends ? (face.item?.text ?? button.info.tip)
                    : Actions.tip(button.info.gridTip && General.view === "grid" ? button.info.gridTip : button.info.tip,
                                  Actions.keys[button.info.action] ?? [])
                ToolTip.visible: mouse.containsMouse && !mouse.dragging && !root.dragging && !menuOpen
                    && !(button.info.friends && statusMenu.item?.visible)
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: tip
            }
        }
    }

    Loader {
        id: menu
        property double closedAt: 0
        active: false
        source: "ToolbarMenu.qml"
    }
    Binding {
        target: menu.item
        property: "known"
        value: root.known
    }
    Connections {
        target: menu.item
        function onClosed() { menu.closedAt = Date.now() }
        function onFailed(title, error) { root.failed(title, error) }
    }

    Loader {
        id: statusMenu
        property double closedAt: 0
        active: false
        source: "SteamStatusMenu.qml"
    }
    Connections {
        target: statusMenu.item
        function onClosed() { statusMenu.closedAt = Date.now() }
        function onFailed(title, error) { root.failed(title, error) }
    }
}
