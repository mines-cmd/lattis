pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Surface {
    id: root

    property var link: null
    property int minimum: 0
    property bool open: false
    // A running job's progress: up for as long as it isn't empty, behind any message.
    property string status: ""
    // How far it has slid in from the bottom edge: 0 off the window, 1 shown. `open` is what
    // it should be, this is what you see.
    property real shown: 0
    readonly property int actionDuration: 15000
    readonly property string text: label.text

    function settle() {
        if (!open && status !== "") {
            label.text = status
            link = null
        }
        shown = open || status !== "" ? 1 : 0
    }

    function show(text: string, link, minimum = 0) {
        // A caller's own time wins: an Undo handed over from a popup has only what's left of it.
        root.minimum = link && minimum === 0 ? actionDuration : minimum
        label.text = text
        root.link = link ?? null
        open = true
        hideTimer.restart()
    }

    function showUndo(text: string, token) {
        if (token === 0) {
            show(text)
            return
        }
        show(text, {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const error = Library.undo(token)
                if (error !== "")
                    show(error)
            }
        })
    }

    function undo() {
        if (open && link?.isUndo === true)
            runLink()
    }

    // Hidden before it runs, so a message the link shows (why it failed) stays up.
    function runLink() {
        const run = root.link.run
        root.open = false
        run()
    }

    // The widest the message and its link may be together, so a long one wraps inside what holds the toast.
    readonly property real room: parent
        ? parent.width - 2 * Math.max(anchors.leftMargin, 3 * Theme.layout.spacing) - 40 : Infinity

    implicitWidth: row.implicitWidth + 40
    implicitHeight: Math.max(44, row.implicitHeight + 24)
    radius: Theme.toast.radius
    fill: Theme.toast.background
    fillEnd: Theme.toast.backgroundEnd
    direction: Theme.toast.gradientDirection
    border.color: Theme.toast.border
    border.width: Theme.toast.borderWidth
    visible: shown > 0

    Behavior on shown {
        id: slide
        enabled: Motion.fades
        MotionNumber { fade: true; speed: slide.targetValue > 0 ? "normal" : "fast" }
    }
    onOpenChanged: settle()
    onStatusChanged: settle()
    opacity: Motion.on ? 1 : shown
    transform: Translate {
        y: Motion.on ? (1 - root.shown) * (root.parent ? root.parent.height - root.y : root.height) : 0
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.layout.spacing

        Label {
            id: label
            width: Math.min(implicitWidth,
                            root.room - (root.link ? linkLabel.implicitWidth + row.spacing : 0))
            // A path has no spaces to break at.
            wrapMode: Text.Wrap
            color: Theme.toast.text
        }

        Label {
            id: linkLabel
            anchors.verticalCenter: parent.verticalCenter
            visible: root.link !== null
            text: root.link?.text ?? ""
            color: linkHover.hovered ? Theme.toast.linkHover : Theme.toast.link
            font.underline: linkHover.hovered

            HoverHandler { id: linkHover; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                onTapped: root.runLink()
            }
        }
    }

    // Stays up while the mouse is on it, so the link can be reached.
    HoverHandler {
        id: hover
        onHoveredChanged: if (!hovered && root.open) hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: Math.max(Theme.toast.duration, root.minimum)
        onTriggered: if (!hover.hovered) root.open = false
    }
}
