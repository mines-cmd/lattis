pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Effects

// See docs/code/qml.md.
Item {
    id: root

    // Fans the stack out as the pointer on it would, for a screenshot.
    property bool heldOpen: false
    // Shows the front toast's close button as the pointer on it would, for a screenshot.
    property bool heldHover: false
    // How much of the left edge is taken by what a toast at the bottom left mustn't cover.
    property real leftInset: 0
    readonly property int actionDuration: 15000
    // The key of the toast the pointer is dragging; 0: none.
    property int swiping: 0

    // Newest last, in the same order as `order`. An entry is replaced, never edited, so that
    // what binds to it is told.
    property var toasts: []
    // Each toast's own height by key, which its delegate measures.
    property var heights: ({})
    // Each toast's own width by key, from its words, icon and action.
    property var widths: ({})
    property int lastKey: 0

    readonly property var live: toasts.filter(t => !t.leaving)
    readonly property bool keepOpen: (hover.hovered || headerHover.hovered || heldOpen || swiping !== 0) && live.length > 1
    property bool open: false
    readonly property bool fanned: open && live.length > 1
    readonly property bool detailsShown: details.item?.visible ?? false
    readonly property bool paused: hover.hovered || fanned || swiping !== 0 || detailsShown || !Window.active

    // From the window's side to a toast at the bottom left or right.
    readonly property real edge: 3 * Theme.layout.spacing
    // "bottom_center", "bottom_left", "bottom_right", "top_left" or "top_right": where the stack stands in its parent. A
    // second stack for the messages of friends (`channel`) takes its own from the theme.
    property string position: Theme.toast.position
    // "" takes every toast that is pushed to it; another name only those pushed with that `channel`.
    property string channel: ""
    readonly property bool atTop: position.startsWith("top_")
    readonly property bool atLeft: position.endsWith("_left")
    readonly property bool atRight: position.endsWith("_right")
    readonly property real available: parent ? parent.width - (atLeft ? leftInset : 0) - 2 * edge : Infinity
    // The widest a toast gets: the theme's width, or less where the window is narrower.
    readonly property real toastWidth: Math.max(0, Math.min(Theme.toast.width, available))
    // What a toast's icon, words and action share.
    readonly property real room: toastWidth - 40
    // How far the close button reaches out past its toast's corner.
    readonly property int overhang: Math.round(Theme.toast.closeSize / 3)

    // The header above a fanned column and the gap under it.
    readonly property real headerHeight: 3 * Theme.layout.spacing
    readonly property real headerRoom: fanned ? headerHeight + Theme.toast.gap : 0

    readonly property var places: {
        const front = live.filter(t => heights[t.key] !== undefined).reverse()
        const count = Theme.toast.visibleCount
        const at = {}
        let height = 0, row = 0, top = 0
        // The backmost card that shows folded, which the count pill sits on.
        const backKey = front.length > count ? front[count - 1].key : 0
        // The front one's width folded; the widest of all, hidden ones too, fanned.
        let width = 0
        for (const t of front)
            width = Math.max(width, widths[t.key] ?? toastWidth)
        if (!fanned && front.length > 0)
            width = widths[front[0].key] ?? toastWidth
        for (let depth = 0; depth < front.length; ++depth) {
            const hidden = !fanned && depth >= count
            const step = Math.min(depth, count - 1)
            const own = heights[front[fanned ? depth : 0].key]
            if (fanned)
                row = top
            const lift = fanned ? row : step * Theme.toast.peekOffset
            const scale = fanned ? 1 : Math.pow(Theme.toast.peekScale, step)
            at[front[depth].key] = { depth, hidden, fanned, lift, scale, height: own, width }
            if (!hidden) {
                height = Math.max(height, Math.ceil(lift + own * scale))
                top = row + own + Theme.toast.gap
            }
        }
        // Fanned past the window: the column stops `3 × spacing` below the window's top.
        const cap = Math.max(parent ? parent.height - edge - (atTop ? anchors.topMargin : anchors.bottomMargin) - headerRoom
                                    : Infinity,
                             front.length > 0 ? heights[front[0].key] : 0)
        return { at, height: fanned ? Math.min(height, cap) : height, full: height, width, backKey,
                 hiddenCount: Math.max(0, front.length - count) }
    }
    // How far the fanned column can scroll up from the newest toast.
    readonly property real maxScroll: Math.max(0, places.full - places.height)
    readonly property bool overflowing: fanned && maxScroll > 0.5
    // How far the column is scrolled up from the newest toast at the bottom.
    property real scroll: 0
    onMaxScrollChanged: if (scroll > maxScroll) scroll = maxScroll
    onFannedChanged: if (!fanned) scroll = 0
    // The toasts that are cut off by the column's top edge or out of it.
    readonly property int above: {
        if (!overflowing)
            return 0
        let n = 0
        for (const key in places.at) {
            const p = places.at[key]
            if (p.lift + p.height > scroll + places.height + 0.5)
                ++n
        }
        return n
    }
    Behavior on scroll {
        enabled: Motion.on
        MotionNumber { speed: "fast" }
    }
    // The card the count pill sits on; none while nothing is hidden.
    readonly property Item backCard: {
        const key = places.backKey
        if (key === 0 || cards.count === 0)
            return null
        for (let i = 0; i < cards.count; ++i) {
            const card = cards.itemAt(i)
            if (card && card.key === key)
                return card
        }
        return null
    }
    // Follows the toasts' width, so the stack's edge, and the pointer's reach, stay with them.
    property real stackWidth: places.width
    Behavior on stackWidth {
        enabled: Motion.on && root.stackWidth > 0 && root.places.width > 0
        MotionNumber { speed: "fast" }
    }

    function push(options: var): string {
        if (channel !== "" && (options.channel ?? "") !== channel)
            return ""
        const fields = {
            text: options.text ?? "",
            details: options.details ?? "",
            kind: options.kind ?? "",
            action: options.action ?? null,
            duration: options.duration ?? 0,
            // A toast with a title is a friend's message: a picture, the name above the words, and a click anywhere
            // on it runs `open`.
            title: options.title ?? "",
            image: options.image ?? "",
            open: options.open ?? null
        }
        // Two changes can word their toasts alike; each keeps its own Undo unless it says it replaces one.
        const undo = fields.action?.isUndo === true
        const merge = fields.action?.merge
        const named = (options.id ?? "") !== ""
        const old = named ? live.find(t => t.id === options.id)
                          : live.find(t => t.text === fields.text && t.details === fields.details && t.kind === fields.kind
                                          && t.title === fields.title
                                          && (undo ? merge !== undefined && t.action?.merge === merge
                                                   : t.action?.isUndo !== true))
        if (old) {
            // A plain message that repeats a named toast leaves that one as its owner made it.
            replace(old, named || !old.named ? fields : {})
            if (!named)
                bringToFront(old.key)
            return old.id
        }
        const key = ++lastKey
        const id = named ? options.id : "toast-" + key
        toasts = toasts.concat([Object.assign(fields, { key, id, named, stamp: 0, leaving: false })])
        order.append({ key })
        return id
    }

    function update(id: string, changes: var) {
        if (!live.some(t => t.id === id))
            return
        const fields = {}
        for (const name of ["text", "details", "kind", "action", "duration"]) {
            if (changes[name] !== undefined)
                fields[name] = changes[name]
        }
        replace(live.find(t => t.id === id), fields)
    }

    // Takes the action off the toasts it matches. Their time runs on: only a new stamp restarts it.
    function dropActions(matches: var) {
        const drop = t => !t.leaving && t.action !== null && matches(t.action)
        if (toasts.some(drop))
            toasts = toasts.map(t => drop(t) ? Object.assign({}, t, { action: null }) : t)
    }

    // For a job that ended with no result to turn its toast into.
    function dismissLoading(id: string) {
        if (live.some(t => t.id === id && t.kind === "loading"))
            dismiss(id)
    }

    // No id: all of them.
    function dismiss(id) {
        toasts = toasts.map(t => !t.leaving && (id === undefined || t.id === id)
                                 ? Object.assign({}, t, { leaving: true }) : t)
    }

    // Running jobs stay: dismissing one would drop the result its job pushes later.
    function clearAll() {
        toasts = toasts.map(t => !t.leaving && t.kind !== "loading"
                                 ? Object.assign({}, t, { leaving: true }) : t)
    }

    // A new stamp restarts the toast's time.
    function replace(old: var, fields: var) {
        const next = Object.assign({}, old, fields, { stamp: old.stamp + 1 })
        toasts = toasts.map(t => t.key === old.key ? next : t)
        // A job's result is news, so it doesn't stay behind what arrived while the job ran.
        if (old.kind === "loading" && next.kind !== "loading")
            bringToFront(old.key)
    }

    function bringToFront(key: int) {
        const i = toasts.findIndex(t => t.key === key)
        if (i < 0 || i === toasts.length - 1)
            return
        toasts = toasts.filter(t => t.key !== key).concat([toasts[i]])
        order.move(i, order.count - 1, 1)
    }

    // What a window that is about to close hands to another stack: every toast still up, oldest
    // first, each with the time it has left (`duration`, as `push` takes it).
    function handOver(): var {
        const list = []
        for (let i = 0; i < order.count; ++i) {
            const card = cards.itemAt(i)
            const entry = card?.entry
            if (!entry || entry.leaving)
                continue
            const left = Math.round(card.timeLeft())
            if (left === 0)
                continue
            list.push({ text: entry.text, details: entry.details, kind: entry.kind, action: entry.action,
                        title: entry.title, image: entry.image, open: entry.open, channel,
                        duration: left, id: entry.named ? entry.id : "" })
        }
        return list
    }

    // A dismissed toast has faded out.
    function drop(key: int) {
        const i = toasts.findIndex(t => t.key === key)
        if (i < 0)
            return
        order.remove(i)
        toasts = toasts.filter(t => t.key !== key)
        const rest = Object.assign({}, heights)
        delete rest[key]
        heights = rest
        const narrow = Object.assign({}, widths)
        delete narrow[key]
        widths = narrow
    }

    function measure(key: int, height: real, width: real) {
        if (widths[key] !== width) {
            const wide = Object.assign({}, widths)
            wide[key] = width
            widths = wide
        }
        if (heights[key] === height)
            return
        const next = Object.assign({}, heights)
        next[key] = height
        heights = next
    }

    // `linked`: the toast has a link, its action or "Show".
    function lifetime(entry: var, linked: bool): int {
        // A running job stays until it's updated to another kind.
        if (entry.kind === "loading")
            return -1
        if (entry.duration !== 0)
            return Math.max(-1, entry.duration)
        return linked || entry.open ? Math.max(Theme.toast.duration, actionDuration) : Theme.toast.duration
    }

    function show(text: string, link, minimum = 0) {
        // A caller's own time wins: an Undo handed over from a popup has only what's left of it.
        push({ text, action: link, duration: minimum > 0 ? Math.max(Theme.toast.duration, minimum) : 0 })
    }

    // A failure: its whole message where one line holds it, else the title with "Show", which
    // opens the message.
    function fail(title: string, message: string, link, minimum = 0) {
        push({ text: title, details: message, kind: "error", action: link,
               duration: minimum > 0 ? Math.max(Theme.toast.duration, minimum) : 0 })
    }

    // `failure`: the title where `text` is an error instead.
    function showUndo(text: string, token, failure = "") {
        if (failure !== "") {
            fail(failure, text)
            return
        }
        if (token === 0) {
            show(text)
            return
        }
        show(text, {
            text: qsTr("Undo"),
            isUndo: true,
            token,
            run: () => {
                const error = Library.undo(token)
                if (error !== "")
                    fail(qsTr("Couldn't undo"), error)
                return error === ""
            }
        })
    }

    function undo() {
        const undoable = live.filter(t => t.action?.isUndo === true)
        if (undoable.length > 0)
            act(undoable[undoable.length - 1])
    }

    // Dismissed before it runs, so a message the action shows is a new one. An Undo that returns
    // false was refused: its toast stays, to be tried again, and Ctrl+Z doesn't skip past it.
    function act(entry: var) {
        const { run, isUndo } = entry.action
        // Not one that has taken its place since the details dialog showed it.
        const same = () => live.some(t => t.key === entry.key && t.details === entry.details)
        if (isUndo !== true) {
            if (same())
                dismiss(entry.id)
            run()
        } else if (run() !== false && same()) {
            dismiss(entry.id)
        }
    }

    function showDetails(entry: var) {
        details.active = true
        details.item.openFor(entry)
    }

    Loader {
        id: details
        active: false
        source: "ToastDetailsDialog.qml"
    }
    Connections {
        target: details.item
        function onActed(entry) { root.act(entry) }
    }

    // Pushed out, restored or expired: its link would only say there is nothing to undo.
    Connections {
        target: Library
        function onUndoDropped(token) { root.dropActions(action => action.token === token) }
    }

    onKeepOpenChanged: {
        if (keepOpen) {
            closeTimer.stop()
            open = true
        } else if (open) {
            closeTimer.restart()
        }
    }
    onLiveChanged: if (live.length < 2) {
        closeTimer.stop()
        open = false
    }

    // Over a modal dialog's scrim while one is showing in this window, so a message about what
    // the dialog did isn't dimmed. It moves to the overlay and back; `home` is where it started.
    property bool liftable: true
    property Item home: null
    readonly property bool lifted: liftable && OpenDialogs.showingIn(Overlay.overlay)
    onLiftedChanged: if (home) parent = lifted ? Overlay.overlay : home
    z: lifted ? 1000 : 0
    Component.onCompleted: {
        home = parent
        if (lifted)
            parent = Overlay.overlay
    }

    implicitWidth: stackWidth
    implicitHeight: places.height
    visible: toasts.length > 0
    x: !parent ? 0 : atLeft ? leftInset + edge
        : atRight ? parent.width - width - edge : Math.round((parent.width - width) / 2)

    // On the whole stack, the gaps between rows too, so the pointer crossing them keeps it open.
    HoverHandler {
        id: hover
        // The count pill sticks out above the stack by half its height.
        margin: Math.max(root.overhang, Math.ceil(more.height / 2), Math.ceil(older.height / 2))
    }

    // The fanned stack takes the clicks between its rows too.
    MouseArea {
        anchors.fill: parent
        enabled: root.fanned
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.ArrowCursor
    }

    Timer {
        id: closeTimer
        interval: Theme.toast.fanCloseDelay
        onTriggered: root.open = false
    }

    ListModel { id: order }

    component Shift: SequentialAnimation {
        id: shift
        required property int wait
        required property string speed
        property bool fade: false
        PauseAnimation { duration: shift.wait }
        MotionNumber { speed: shift.speed; fade: shift.fade }
    }

    // The fanned column's window: clipped where the toasts reach past the window's top, with the
    // close buttons' overhang inside it; the top fades out while older ones wait above.
    Item {
        id: column

        // 0 where the column is at its oldest toast, 1 where older ones wait above.
        property real fade: root.scroll < root.maxScroll - 0.5 ? 1 : 0
        readonly property real fadeHeight: 3 * Theme.layout.spacing
        readonly property real dpr: Screen.devicePixelRatio

        x: -root.overhang
        y: -root.overhang
        width: root.width + 2 * root.overhang
        height: root.height + root.overhang
        clip: root.overflowing
        layer.enabled: root.overflowing
        layer.textureSize: Qt.size(Math.ceil(width * dpr), Math.ceil(height * dpr))
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: columnMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        Behavior on fade {
            enabled: Motion.fades
            MotionNumber { fade: true; speed: "fast" }
        }

        Item {
            id: columnMask
            visible: false
            layer.enabled: true
            width: column.width
            height: column.height
            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    orientation: Gradient.Vertical
                    // The end older toasts wait beyond fades out: the top of a stack at the bottom, the bottom of one at the top.
                    GradientStop { position: 0; color: root.atTop ? "white" : Qt.rgba(1, 1, 1, 1 - column.fade) } // ui-lint: allow mask alpha, not a color
                    GradientStop {
                        position: root.atTop ? Math.max(0, 1 - column.fadeHeight / Math.max(1, column.height))
                                           : Math.min(1, (root.overhang + column.fadeHeight) / Math.max(1, column.height))
                        color: "white"
                    }
                    GradientStop { position: 1; color: root.atTop ? Qt.rgba(1, 1, 1, 1 - column.fade) : "white" } // ui-lint: allow mask alpha, not a color
                }
            }
        }

        WheelHandler {
            enabled: root.overflowing
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => root.scroll = Math.max(0, Math.min(root.maxScroll,
                                                                 root.scroll + (root.atTop ? -event.angleDelta.y : event.angleDelta.y) / 2))
        }

    // The stack's bottom center (its top center at the top of the window), which stays put while the stack's size changes.
    Item {
        x: Math.round(root.width / 2) + root.overhang
        y: root.atTop ? root.overhang : root.height + root.overhang

        Repeater {
            id: cards
            model: order

            delegate: Surface {
                id: card

                required property int key
                readonly property var entry: root.toasts.find(t => t.key === card.key) ?? ({})
                readonly property var action: entry.action ?? null
                readonly property bool leaving: entry.leaving === true
                readonly property var place: root.places.at[card.key]
                readonly property string kind: entry.kind ?? ""
                readonly property color kindColor: kind === "success" ? Theme.toast.successIcon
                                                 : kind === "error" ? Theme.toast.errorIcon
                                                 : kind === "loading" ? Theme.toast.loadingIcon : Theme.toast.infoIcon

                // Its message doesn't fit one line: the title and "Show" stand for it.
                readonly property bool shortened: tooLong(entry)
                readonly property string shownText: (shortened ? entry.text : entry.details || entry.text) ?? ""
                readonly property string linkText: shortened ? qsTr("Show") : action?.text ?? ""
                // A friend's message: their picture, then their name over the words, which stay on one line.
                readonly property bool rich: (entry.title ?? "") !== ""
                readonly property real iconSize: rich ? Theme.notifications.tileSize : kindIcon.size
                // What the icon and the link take beside the words.
                readonly property real beside: iconSize + row.spacing
                                             + (linkText !== "" ? row.spacing + link.implicitWidth : 0)
                // The words on one line, or the most the card leaves them, where they wrap.
                readonly property real labelWidth: Math.max(0, Math.min(root.room - beside,
                    metrics.height > 0 ? Math.ceil(Math.max(metrics.advanceWidth(shownText),
                                                            rich ? titleMetrics.advanceWidth(entry.title) : 0)) + 1
                                       : root.room - beside))
                // Its own width: the padding, the icon, the words and the link.
                readonly property real naturalWidth: 40 + beside + labelWidth
                readonly property real naturalHeight: Math.max(44, Math.ceil(Math.max(
                    words.implicitHeight, linkText !== "" ? link.implicitHeight : 0, iconSize)) + 24)

                // Measured from the entry itself: the text and link shown follow from the answer, and the
                // clock asks before the bindings have caught up with a new entry.
                function tooLong(toast): bool {
                    const message = toast.details ?? ""
                    if (message === "")
                        return false
                    // metrics.height is read so that a change of font asks again.
                    if (message.includes("\n") || metrics.height <= 0)
                        return true
                    const icon = Theme.toast.iconSize + row.spacing
                    const action = toast.action ? row.spacing + Math.ceil(metrics.advanceWidth(toast.action.text)) : 0
                    return Math.ceil(metrics.advanceWidth(message)) > root.room - icon - action
                }

                property bool ready: false
                property int depth: 0
                property bool hidden: false
                property bool fannedOut: false
                // How far its bottom edge is above the stack's.
                property real lift: 0
                // Arrival and dismissal, on top of its place: a slide and a fade.
                property real rise: 0
                property real side: 0
                property real appear: 0
                // How far the pointer has dragged it from its place.
                property real pullX: 0
                property real pullY: 0
                // The way it was dragged out: "x", "y", or "" for one that wasn't.
                property string thrown: ""
                readonly property bool held: root.swiping === key
                readonly property bool reachable: !leaving && !hidden && (depth === 0 || fannedOut)
                // 0 past the visible count.
                property real shade: 1
                // 0 behind the front one while folded: only the edge shows.
                property real contentShade: 1
                property int wait: 0
                property string speed: "fast"
                // The slide and fade of arriving, then of leaving.
                property string edgeSpeed: "normal"

                property int stamp: -1
                // Milliseconds still to show; -1: until dismissed.
                property real remaining: -1
                property real since: 0
                // A hidden one hasn't shown yet: its time starts when it reaches the visible ones.
                readonly property bool ticking: ready && !leaving && !hidden && !root.paused

                function settle() {
                    const p = place
                    if (!p)
                        return
                    // An arrival pushes the others back at its own pace.
                    speed = p.depth > depth && p.fanned === fannedOut ? "normal" : "fast"
                    wait = p.fanned && !fannedOut ? Motion.duration(Theme.toast.fanStagger) * p.depth : 0
                    fannedOut = p.fanned
                    depth = p.depth
                    hidden = p.hidden
                    height = p.height
                    width = p.width
                    scale = p.scale
                    lift = p.lift
                    shade = p.hidden ? 0 : 1
                    contentShade = p.depth === 0 || p.fanned ? 1 : 0
                }

                // Milliseconds left to show; -1: until dismissed.
                function timeLeft(): real {
                    if (remaining < 0)
                        return -1
                    return life.running ? Math.max(0, remaining - (Date.now() - since)) : remaining
                }

                function clock() {
                    // No entry: dropped, and about to be destroyed. A time of its own would end every toast.
                    if (entry.key === undefined)
                        return
                    if (entry.stamp !== stamp) {
                        life.stop()
                        stamp = entry.stamp
                        remaining = root.lifetime(entry, !!entry.action || tooLong(entry))
                    }
                    const run = ticking && remaining >= 0
                    if (run && !life.running) {
                        since = Date.now()
                        life.interval = remaining
                        life.start()
                    } else if (!run && life.running) {
                        life.stop()
                        remaining = Math.max(0, remaining - (Date.now() - since))
                    }
                }

                // Its left edge from the stack's middle: it grows the way the stack is anchored.
                readonly property real edgeX: root.atLeft ? -root.width / 2
                    : root.atRight ? root.width / 2 - width : -width / 2
                x: Math.round(side + pullX + edgeX)
                // `rise` and `pullY` run toward the window's edge the stack stands at, `lift` and `scroll` away from it.
                y: Math.round(root.atTop ? lift - rise - pullY - root.scroll : rise + pullY - lift - height + root.scroll)
                // A dragged one passes over the others, until it's back in its place.
                z: pullX !== 0 || pullY !== 0 || thrown !== "" ? 1 : -depth
                transformOrigin: root.atTop ? Item.Top : Item.Bottom
                opacity: appear * shade
                radius: Theme.toast.radius
                fill: Theme.toast.background
                fillEnd: Theme.toast.backgroundEnd
                direction: Theme.toast.gradientDirection
                border.color: Theme.toast.border
                border.width: Theme.toast.borderWidth
                fillOpacity: toastFrost.tint

                RectangularShadow {
                    z: -1
                    visible: Theme.toast.shadowSize > 0
                    anchors.fill: parent
                    offset.y: Theme.toast.shadowSize / 4
                    radius: card.radius
                    blur: Theme.toast.shadowSize
                    color: Theme.toast.shadowColor
                }

                Frost { id: toastFrost; overlay: true; radius: card.radius; fill: card.fill; borderWidth: card.border.width }

                onPlaceChanged: settle()
                onNaturalHeightChanged: if (ready) root.measure(key, naturalHeight, naturalWidth)
                onNaturalWidthChanged: if (ready) root.measure(key, naturalHeight, naturalWidth)
                onEntryChanged: if (ready) clock()
                onTickingChanged: if (ready) clock()
                onLeavingChanged: if (leaving) {
                    // Set here: a binding on `leaving` may not have run yet when the animations start.
                    edgeSpeed = "fast"
                    appear = 0
                    if (held)
                        root.swiping = 0
                    // A dragged one goes on the way it was going; the others drop a little.
                    if (!Motion.on)
                        return
                    if (thrown === "x")
                        side = Math.sign(pullX) * width
                    else
                        rise = thrown === "y" ? height : Theme.toast.leaveOffset
                }

                Component.onCompleted: {
                    root.measure(key, naturalHeight, naturalWidth)
                    settle()
                    // It starts below the window's bottom edge; with motion off it only fades in.
                    if (Motion.on) {
                        appear = 1
                        rise = root.atTop ? root.y + height
                                        : (root.parent ? root.parent.height - root.y - root.height : 0) + height
                    }
                    ready = true
                    appear = 1
                    rise = 0
                    clock()
                }

                Behavior on height {
                    enabled: Motion.on && card.ready
                    Shift { wait: card.wait; speed: card.speed }
                }
                Behavior on width {
                    enabled: Motion.on && card.ready
                    Shift { wait: card.wait; speed: card.speed }
                }
                Behavior on scale {
                    enabled: Motion.on && card.ready
                    Shift { wait: card.wait; speed: card.speed }
                }
                Behavior on lift {
                    enabled: Motion.on && card.ready
                    Shift { wait: card.wait; speed: card.speed }
                }
                Behavior on shade {
                    enabled: Motion.fades && card.ready
                    Shift { wait: card.wait; speed: card.speed; fade: true }
                }
                Behavior on contentShade {
                    enabled: Motion.fades && card.ready
                    Shift { wait: card.wait; speed: card.speed; fade: true }
                }
                Behavior on rise {
                    enabled: Motion.on && card.ready
                    MotionNumber { speed: card.edgeSpeed }
                }
                Behavior on side {
                    enabled: Motion.on && card.ready
                    MotionNumber { speed: card.edgeSpeed }
                }
                Behavior on pullX {
                    enabled: Motion.on && !card.held
                    MotionSpring {}
                }
                Behavior on pullY {
                    enabled: Motion.on && !card.held
                    MotionSpring {}
                }
                Behavior on appear {
                    enabled: Motion.fades && card.ready
                    MotionNumber { fade: true; speed: card.edgeSpeed }
                }

                FontMetrics {
                    id: metrics
                    font: label.font
                }
                FontMetrics {
                    id: titleMetrics
                    font: titleLabel.font
                }
                Timer {
                    id: life
                    onTriggered: root.dismiss(card.entry.id)
                }
                Timer {
                    running: card.leaving
                    interval: Motion.fadeDuration(Motion.speedMs("fast"))
                    onTriggered: root.drop(card.key)
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: card.border.width
                    radius: Math.max(0, card.radius - card.border.width)
                    visible: Theme.toast.richColors && (card.kind === "success" || card.kind === "error")
                    color: Qt.alpha(card.kindColor, Theme.toast.tintOpacity)
                }

                // The toast and the part of the close button outside it: the pointer on either is on the
                // toast, as the button's own hover doesn't reach a handler beside it.
                Item {
                    x: -root.overhang
                    y: -root.overhang
                    width: card.width + root.overhang
                    height: card.height + root.overhang

                    HoverHandler { id: reach }

                    Item {
                        x: root.overhang
                        y: root.overhang
                        width: card.width
                        height: card.height

                        // Takes the clicks, so none reaches what is under the toast, and drags it down or sideways.
                        MouseArea {
                            id: grip

                            property point from
                            property bool pressedToSwipe: false
                            // The way this drag goes, settled once it's long enough to tell.
                            property string axis: ""

                            function release(throwable: bool) {
                                if (!pressedToSwipe)
                                    return
                                pressedToSwipe = false
                                if (axis === "" || card.leaving)
                                    return
                                const far = Math.abs(axis === "x" ? card.pullX : card.pullY) > Theme.toast.swipeThreshold
                                if (throwable && far) {
                                    card.thrown = axis
                                    root.dismiss(card.entry.id)
                                } else {
                                    root.swiping = 0
                                    card.pullX = 0
                                    card.pullY = 0
                                }
                            }

                            anchors.fill: parent
                            enabled: !card.leaving && !card.hidden
                            hoverEnabled: true
                            acceptedButtons: Qt.AllButtons
                            cursorShape: card.entry.open && card.reachable ? Qt.PointingHandCursor : Qt.ArrowCursor
                            preventStealing: true

                            onPressed: mouse => {
                                pressedToSwipe = mouse.button === Qt.LeftButton && card.reachable
                                // In the window's coordinates: the toast moves with the pointer.
                                from = mapToItem(null, mouse.x, mouse.y)
                                axis = ""
                            }
                            onPositionChanged: mouse => {
                                if (!pressedToSwipe)
                                    return
                                const at = mapToItem(null, mouse.x, mouse.y)
                                const x = at.x - from.x, y = at.y - from.y
                                if (axis === "") {
                                    if (Math.max(Math.abs(x), Math.abs(y)) < Qt.styleHints.startDragDistance)
                                        return
                                    axis = Math.abs(x) > Math.abs(y) ? "x" : "y"
                                    root.swiping = card.key
                                }
                                card.pullX = axis === "x" ? x : 0
                                card.pullY = axis === "y" ? Math.max(0, root.atTop ? -y : y) : 0
                            }
                            onReleased: release(true)
                            onCanceled: release(false)
                            // A friend's message opens its chat when it is clicked, not when it is dragged.
                            onClicked: mouse => {
                                if (mouse.button !== Qt.LeftButton || axis !== "" || !card.reachable || !card.entry.open)
                                    return
                                const open = card.entry.open
                                root.dismiss(card.entry.id)
                                open()
                            }
                        }

                        // Cuts the message off while the toast is still growing to its own height.
                        Item {
                            anchors.fill: parent
                            clip: true

                            Row {
                                id: row
                                x: 20
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.layout.spacing
                                opacity: card.contentShade
                                enabled: card.reachable

                                BusyIcon {
                                    id: kindIcon
                                    visible: !card.rich
                                    anchors.verticalCenter: parent.verticalCenter
                                    busy: card.kind === "loading"
                                    idlePath: card.kind === "success" ? Icons.check : card.kind === "error" ? Icons.alertLine : Icons.informationLine
                                    size: Theme.toast.iconSize
                                    color: card.kindColor
                                }

                                // The friend's picture with the chat badge, as in the notification center; the envelope
                                // for someone who isn't a friend.
                                Item {
                                    visible: card.rich
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.notifications.tileSize
                                    height: width

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: Theme.notifications.tileRadius
                                        color: Theme.notifications.tileBackground
                                        visible: (card.entry.image ?? "") === ""

                                        Icon {
                                            anchors.centerIn: parent
                                            path: Icons.mail
                                            size: Theme.notifications.tileIconSize
                                            color: Theme.notifications.tileIcon
                                        }
                                    }
                                    ArtThumb {
                                        anchors.fill: parent
                                        visible: (card.entry.image ?? "") !== ""
                                        aspect: 1
                                        cornerRadius: Theme.notifications.tileRadius
                                        color: Theme.notifications.tileBackground
                                        source: card.entry.image ?? ""
                                    }
                                    Rectangle {
                                        visible: (card.entry.image ?? "") !== ""
                                        x: parent.width - width + Theme.layout.spacingSmall
                                        y: parent.height - height + Theme.layout.spacingSmall
                                        width: Theme.notifications.messageBadgeSize
                                        height: width
                                        radius: width / 2
                                        color: Theme.notifications.messageBadgeBackground
                                        border.color: Theme.toast.background
                                        border.width: Theme.layout.ringWidth

                                        Icon {
                                            anchors.centerIn: parent
                                            path: Icons.chatBubble
                                            size: Theme.notifications.messageBadgeIconSize
                                            strokeWidth: 3
                                            color: Theme.notifications.messageBadgeIcon
                                        }
                                    }
                                }

                                Column {
                                    id: words
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: 1

                                    PlainLabel {
                                        id: titleLabel
                                        visible: card.rich
                                        width: card.labelWidth
                                        text: card.entry.title ?? ""
                                        elide: Text.ElideRight
                                        color: Theme.toast.text
                                        font.weight: Theme.font.emphasisWeight
                                    }
                                    PlainLabel {
                                        id: label
                                        width: card.labelWidth
                                        text: card.shownText
                                        // A path has no spaces to break at; a message from a friend is cut instead.
                                        wrapMode: card.rich ? Text.NoWrap : Text.Wrap
                                        elide: card.rich ? Text.ElideRight : Text.ElideNone
                                        color: card.rich ? Theme.notifications.mutedText : Theme.toast.text
                                        font.pixelSize: card.rich ? Theme.notifications.detailSize : Theme.font.size
                                    }
                                }
                            }

                            // At the right edge of a card wider than its own width.
                            Item {
                                x: parent.width - 20 - width
                                width: link.implicitWidth
                                height: parent.height
                                opacity: card.contentShade
                                enabled: card.reachable
                                visible: card.linkText !== ""

                                TextLink {
                                    id: link
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: card.linkText
                                    padding: 0
                                    leftPadding: 0
                                    rightPadding: 0
                                    // Not dimmed while it fades out or sits behind.
                                    opacity: 1
                                    // A click mustn't take the keys from the list.
                                    focusPolicy: Qt.NoFocus
                                    textColor: Theme.toast.link
                                    hoverColor: Theme.toast.linkHover
                                    underlined: true
                                    underlineColor: Qt.alpha(Theme.toast.linkHover, 0)
                                    underlineHoverColor: Theme.toast.linkHover
                                    onClicked: card.shortened ? root.showDetails(card.entry) : root.act(card.entry)
                                }
                            }
                        }
                    }

                    IconButton {
                        id: close

                        readonly property bool wanted: Theme.toast.closeButton && card.reachable
                            && (reach.hovered || (root.heldHover && card.depth === 0))

                        width: Theme.toast.closeSize
                        height: Theme.toast.closeSize
                        radius: Theme.radius.pill
                        fill: hovered ? Theme.toast.closeHoverBackground : Theme.toast.background
                        fillEnd: fill
                        border.color: Theme.toast.border
                        border.width: Theme.toast.borderWidth
                        icon: Icons.close
                        iconSize: Theme.toast.closeIconSize
                        iconColor: Theme.toast.text
                        tip: qsTr("Dismiss")
                        opacity: wanted ? 1 : 0
                        visible: opacity > 0
                        onClicked: root.dismiss(card.entry.id)

                        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                    }
                }
            }
        }

        // How many messages wait out of sight, half over the back peek's top edge.
        Rectangle {
            id: more

            readonly property int hiddenCount: root.places.hiddenCount
            // What it says while it fades out, after the last hidden one has gone.
            property int shown: 0
            readonly property Item back: root.backCard

            onHiddenCountChanged: if (hiddenCount > 0) shown = hiddenCount
            Component.onCompleted: shown = hiddenCount
            width: Math.max(height, moreLabel.implicitWidth + 2 * Theme.layout.spacing + 2)
            height: Math.ceil(moreLabel.implicitHeight) + Theme.layout.spacingSmall + 2
            x: Math.round((back ? back.x + back.width / 2 : 0) - width / 2)
            y: Math.round(root.atTop ? (back ? back.lift + back.height * back.scale : 0) - height / 2
                                   : -(back ? back.lift + back.height * back.scale : 0) - height / 2)
            z: 2
            radius: Theme.toast.moreRadius
            color: Theme.toast.moreBackground
            border.color: Theme.toast.border
            border.width: Theme.toast.borderWidth
            opacity: hiddenCount > 0 && !root.fanned ? 1 : 0
            visible: opacity > 0

            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

            PlainLabel {
                id: moreLabel
                anchors.centerIn: parent
                text: "+" + more.shown
                color: Theme.toast.moreText
                font.pixelSize: Theme.font.smallSize
                font.weight: Theme.font.strongWeight
                font.letterSpacing: 0.2
            }
        }
    }
    }

    // Above the fanned column, outside what scrolls. It reaches down over the gap, so the pointer
    // crossing from a toast to it keeps the stack open.
    Item {
        id: header

        // What it says while it fades out, after the stack has folded.
        property int shown: 0
        readonly property bool wanted: root.fanned

        onWantedChanged: if (wanted) shown = root.live.length
        Connections {
            target: root
            function onLiveChanged() { if (root.fanned) header.shown = root.live.length }
        }
        Component.onCompleted: shown = root.live.length

        // Past the end the fanned column grows toward: above a stack at the bottom, under one at the top.
        readonly property real below: root.atTop ? Theme.toast.gap : 0

        x: 0
        y: root.atTop ? root.height : -(root.headerHeight + Theme.toast.gap)
        width: root.width
        height: root.headerHeight + Theme.toast.gap
        opacity: wanted ? 1 : 0
        visible: opacity > 0
        z: 3

        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true; speed: "fast" } }

        HoverHandler { id: headerHover }

        MouseArea {
            anchors.fill: parent
            enabled: header.wanted
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            cursorShape: Qt.ArrowCursor
        }

        PlainLabel {
            x: Theme.layout.spacing / 2
            y: Math.round(header.below + (root.headerHeight - height) / 2)
            text: qsTr("%n message(s)", "", header.shown)
            color: Theme.toast.headerText
            font.pixelSize: Theme.font.smallSize
        }

        TextLink {
            x: parent.width - width - Theme.layout.spacing / 2
            y: Math.round(header.below + (root.headerHeight - height) / 2)
            enabled: header.wanted
            text: qsTr("Clear all")
            padding: 0
            leftPadding: 0
            rightPadding: 0
            opacity: 1
            focusPolicy: Qt.NoFocus
            font.pixelSize: Theme.font.smallSize
            textColor: Theme.toast.text
            hoverColor: Theme.toast.linkHover
            underlined: true
            underlineColor: Qt.alpha(Theme.toast.linkHover, 0)
            underlineHoverColor: Theme.toast.linkHover
            onClicked: root.clearAll()
        }
    }

    // How many messages are cut off above the fanned column; a click scrolls to them.
    Rectangle {
        id: older

        // What it says while it fades out, after the last one is back in view.
        property int shown: 0
        readonly property bool wanted: root.above > 0

        Connections {
            target: root
            function onAboveChanged() { if (root.above > 0) older.shown = root.above }
        }
        Component.onCompleted: shown = root.above
        width: Math.max(height, olderLabel.implicitWidth + 2 * Theme.layout.spacing + 2)
        height: Math.ceil(olderLabel.implicitHeight) + Theme.layout.spacingSmall + 2
        x: Math.round((root.width - width) / 2)
        y: Math.round(root.atTop ? root.height - height / 2 : -height / 2)
        z: 3
        radius: Theme.toast.moreRadius
        color: Theme.toast.moreBackground
        border.color: Theme.toast.border
        border.width: Theme.toast.borderWidth
        opacity: wanted ? 1 : 0
        visible: opacity > 0

        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

        PlainLabel {
            id: olderLabel
            anchors.centerIn: parent
            text: qsTr("+%1 more").arg(older.shown)
            color: Theme.toast.text
            font.pixelSize: Theme.font.smallSize
            font.weight: Theme.font.strongWeight
            font.letterSpacing: 0.2
        }

        MouseArea {
            anchors.fill: parent
            enabled: older.wanted
            cursorShape: Qt.PointingHandCursor
            onClicked: root.scroll = root.maxScroll
        }
    }
}
