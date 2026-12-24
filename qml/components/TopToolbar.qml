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

    // Not before the first frame: the friends button reads Steam's files once it exists.
    property bool started: false
    // The notification center's popover is open: the bell looks as under the pointer.
    property bool bellOpen: false
    readonly property bool steamFound: Library.steam.found === true

    readonly property var fixedButtons: ({
        add_game: { icon: Icons.add, tip: qsTr("Add game"), action: "add_game" },
        overview: { icon: Icons.book, checkedIcon: Icons.bookFill, tip: qsTr("Library overview"), action: "overview" },
        play_statistics: { icon: Icons.barChartFill, tip: qsTr("Play statistics"), action: "play_statistics" },
        gallery: { icon: Icons.image, checkedIcon: Icons.imageFill, tip: qsTr("Gallery"), action: "gallery" },
        toggle_view: { icon: Icons.layoutGrid, gridIcon: Icons.viewList, tip: qsTr("Grid view"), gridTip: qsTr("List view"),
                       menuText: qsTr("Switch view"), action: "toggle_view" },
        notifications: { icon: Icons.bell, tip: qsTr("Notifications"), action: "notifications", bell: true },
        open_settings: { icon: Icons.gear, tip: qsTr("Settings"), action: "open_settings" }
    })
    readonly property var known: steamFound
        ? Object.assign({}, fixedButtons, { steam_friends: { icon: Icons.users, tip: qsTr("Steam friends"), friends: true } })
        : fixedButtons
    // The bell is only in the place Notifications picks, even though both button lists name it.
    readonly property var buttons: General.toolbar
        ? General.toolbarButtonOrder.filter(b => known[b] !== undefined && !General.toolbarHiddenButtons.includes(b)
                                                 && (b !== "notifications" || General.bellPlace === "toolbar")) : []

    // Where the notification center anchors, in `target`'s coordinates: across the whole toolbar, at the height of the
    // bell's button as it is at rest (not dipped or dragged). Null without a bell.
    function bellRect(target) {
        const button = repeater.itemAt(buttons.indexOf("notifications"))
        if (!button)
            return null
        const at = button.parent.mapToItem(target, button.x, button.y)
        return Qt.rect(root.mapToItem(target, 0, 0).x, at.y, root.width, button.height)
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
        const order = General.toolbarButtonOrder.map(name => buttons.includes(name) ? moved[next++] : name)
        const error = General.setToolbarButtonOrder(order)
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
    color: Qt.alpha(Theme.toolbar.background, Theme.toolbar.background.a * (barFrost.sampled === null ? 1 : Theme.frost.cardTint))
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

    Timer {
        id: settleTimer
        interval: 800
        onTriggered: root.resetDrag()
    }

    HoverHandler { id: hover }

    Frost { id: barFrost; radius: root.radius; fill: Theme.toolbar.background; borderWidth: root.border.width }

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

        Repeater {
            id: repeater
            model: root.buttons

            Surface {
                id: button
                required property string modelData
                required property int index
                readonly property var info: root.known[modelData]
                readonly property bool checked: root.checkedButton === modelData
                readonly property bool open: info.bell === true && root.bellOpen
                readonly property bool dragged: root.dragging && root.dragName === modelData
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
                readonly property color restFill: mouse.containsMouse || open ? Theme.toolbar.hoverBackground
                                                                      : Qt.alpha(Theme.toolbar.hoverBackground, 0)
                fill: checked ? Theme.toolbar.checkedBackground : restFill
                fillEnd: checked ? Theme.toolbar.checkedBackgroundEnd : restFill
                direction: Theme.layout.gradientDirection
                scale: lifted ? Theme.toolbar.dragScale : mouse.pressed ? Theme.motion.pressScale : 1
                opacity: lifted && !root.dragSettling ? Theme.toolbar.dragOpacity : 1
                z: lifted || offsetX !== 0 ? 1 : 0

                // Not at creation: when the toolbar reloads in its new order, the new buttons first see the
                // drag's offsets and drop them in the same event, so nothing should animate yet.
                property bool ready: false
                Component.onCompleted: Qt.callLater(() => { ready = true })

                Behavior on scale { enabled: Motion.on; MotionNumber {} }
                Behavior on fill { enabled: Motion.fades; MotionColor {} }
                Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }
                Behavior on opacity { enabled: Motion.fades && button.ready; MotionNumber { fade: true } }

                transform: Translate {
                    x: button.offsetX
                    Behavior on x { enabled: Motion.on && button.ready && !(button.dragged && !root.dragSettling); MotionSpring {} }
                }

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

                BellSwing {
                    id: bellSwing
                    started: root.started && button.info.bell === true
                }
                Icon {
                    anchors.centerIn: parent
                    visible: !face.item
                    size: Theme.toolbar.iconSize
                    transform: Rotation {
                        origin.x: Theme.toolbar.iconSize / 2
                        origin.y: Theme.toolbar.iconSize * bellSwing.pivot
                        angle: button.info.bell === true ? bellSwing.angle : 0
                    }
                    color: button.checked ? Theme.toolbar.checkedIcon : Theme.toolbar.icon
                    path: button.checked && button.info.checkedIcon ? button.info.checkedIcon
                        : button.info.gridIcon && General.view === "grid" ? button.info.gridIcon : button.info.icon

                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                }

                NotificationBadge {
                    place: "toolbar"
                    started: root.started && button.info.bell === true
                }

                MouseArea {
                    id: mouse
                    property real pressX
                    property real pressY
                    property bool dragging: false
                    property bool suppressClick: false

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

                    onPressed: m => {
                        pressX = m.x
                        pressY = m.y
                        suppressClick = false
                    }
                    onPositionChanged: m => {
                        if (!pressed)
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
                        if (button.info.friends)
                            root.openStatusMenu(button)
                        else
                            root.triggered(button.info.action)
                    }
                }

                readonly property string tip: button.info.friends ? (face.item?.text ?? button.info.tip)
                    : button.info.bell && root.started ? Actions.tip(Notifications.tooltip, Actions.keys[button.info.action] ?? [])
                    : Actions.tip(button.info.gridTip && General.view === "grid" ? button.info.gridTip : button.info.tip,
                                  Actions.keys[button.info.action] ?? [])
                ToolTip.visible: mouse.containsMouse && !mouse.dragging && !root.dragging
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
