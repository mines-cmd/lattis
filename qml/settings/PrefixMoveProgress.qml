pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // Follows the batch and its job. Off, it keeps what it showed while the screen fades out.
    property bool live: false
    required property var sizeText // bytes as text, number and unit kept together

    property var items: [] // Library.prefixBatch's, in the order they run
    property int at
    property string current
    property var skipped: ({}) // the batch's skipped rows, by id
    property bool cancelling: false
    property bool cancellable: true
    property bool sized: false
    property double totalBytes

    // The job on the current game.
    property string stage
    property bool copied: false // a copy, where a rename has no bytes and no stages
    property real fraction // of the whole game: the copy is the first half, the check the second
    property double stageBytes
    property double stageTotal
    property double copiedBytes
    property string file

    readonly property var sizes: Library.prefixBatch.sizes
    readonly property var gameStates: items.map((item, i) => skipped[item.id] !== undefined ? "skipped"
                                            : i < at - 1 ? "moved" : i === at - 1 ? "current" : "waiting")
    readonly property double doneBytes: items.reduce((total, item, i) =>
        gameStates[i] === "moved" ? total + sizeOf(item.id) : total, currentBytes())
    readonly property string bytes: sized && totalBytes > 0
        ? qsTr("%1 of %2").arg(sizeText(doneBytes)).arg(sizeText(totalBytes)) : ""
    readonly property string stageText: {
        if (cancelling || stage === "removing")
            return qsTr("Removing the copy")
        if (!copied)
            return qsTr("Moving")
        if (stage === "trashing")
            return qsTr("Moving to the trash")
        const name = stage === "checking" ? qsTr("Checking") : qsTr("Copying")
        return stageTotal > 0 ? name + " · " + amount(stageBytes, stageTotal) : name
    }
    readonly property string stoppingText: {
        const moved = gameStates.filter(s => s === "moved").length
        const parts = []
        if (copied)
            parts.push(qsTr("Taking back %1's copy.").arg(current))
        if (moved === 1)
            parts.push(qsTr("The one already moved stays moved."))
        else if (moved > 1)
            parts.push(qsTr("The %1 already moved stay moved.").arg(moved))
        return parts.join(" ")
    }

    function sizeOf(id) {
        return Math.max(0, sizes[id] ?? 0)
    }

    function currentBytes() {
        const item = items[at - 1]
        if (item === undefined || skipped[item.id] !== undefined)
            return 0
        return stage === "trashing" ? Math.max(copiedBytes, sizeOf(item.id)) : copiedBytes
    }

    // "58.0 of 230.0 MB": the unit once when both have it.
    function amount(done, total) {
        const whole = sizeText(total)
        const part = sizeText(done)
        const unit = whole.slice(whole.indexOf(" "))
        return qsTr("%1 of %2").arg(part.endsWith(unit) ? part.slice(0, -unit.length) : part).arg(whole)
    }

    function start() {
        at = 0
        skipped = {}
        resetJob()
        read()
        list.contentY = 0
    }

    function resetJob() {
        stage = ""
        copied = false
        fraction = 0
        stageBytes = 0
        stageTotal = 0
        copiedBytes = 0
        file = ""
    }

    function read() {
        const batch = Library.prefixBatch
        if (!batch.running)
            return
        if (batch.index !== at) {
            resetJob()
            at = batch.index
            items = batch.items
            const rows = {}
            for (const row of batch.skipped)
                rows[row.id] = row
            skipped = rows
        }
        current = batch.current
        totalBytes = batch.totalBytes
        cancelling = batch.cancelling
        cancellable = batch.cancellable
        sized = items.every(item => batch.sizes[item.id] >= 0)
    }

    function readJob() {
        const job = Library.prefixMove
        if (!job.running)
            return
        stage = job.stage
        file = job.file
        if (stage === "trashing") {
            fraction = 1
        } else if (stage !== "removing") {
            // While the unfinished copy is removed the bar stays where it was.
            copied = true
            stageBytes = job.doneBytes
            stageTotal = job.totalBytes
            const part = stageTotal > 0 ? stageBytes / stageTotal : Math.max(0, job.progress)
            const checking = stage === "checking"
            fraction = checking ? 0.5 + part / 2 : part / 2
            copiedBytes = checking ? stageTotal : stageBytes
        }
    }

    // Keeps the current game in view, with the one after it.
    function follow() {
        const row = rows.itemAt(at - 1)
        if (row === null)
            return
        const wanted = Math.max(list.contentY, row.y + row.height + Theme.gameEditor.prefixResultRowHeight - list.height)
        const y = Math.max(0, Math.min(wanted, row.y, list.contentHeight - list.height))
        if (Math.abs(y - list.contentY) < 0.5)
            return
        scroll.to = y
        scroll.restart()
    }

    spacing: 0
    onAtChanged: Qt.callLater(follow)

    Connections {
        target: Library.prefixBatch
        enabled: root.live
        function onChanged() { root.read() }
    }

    Connections {
        target: Library.prefixMove
        enabled: root.live
        function onChanged() { root.readJob() }
    }

    component RowText: Label {
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        font.features: { "tnum": 1 }
    }

    // The icons differ in size; each takes the same room, so the titles line up.
    component Mark: Item {
        implicitWidth: Theme.gameEditor.prefixResultIconSize
        implicitHeight: Theme.gameEditor.prefixResultIconSize
    }

    component GameLine: RowLayout {
        id: line
        required property string title
        required property string what
        required property string reason
        required property string size
        readonly property bool waiting: what === "waiting"

        spacing: Theme.gameEditor.prefixResultRowSpacing

        Mark {
            Icon {
                visible: line.what === "moved"
                anchors.centerIn: parent
                path: Icons.check
                size: Theme.gameEditor.prefixResultIconSize
                color: Theme.gameEditor.prefixMovedColor
            }
            Icon {
                visible: line.what === "skipped"
                anchors.centerIn: parent
                path: Icons.alertTriangleLine
                size: Theme.gameEditor.prefixResultWarningIconSize
                color: Theme.gameEditor.warningColor
            }
            Rectangle {
                visible: line.waiting
                anchors.centerIn: parent
                width: Theme.gameEditor.prefixResultDotSize
                height: width
                radius: Theme.radius.pill
                color: "transparent"
                border.color: Theme.gameEditor.hintColor
                border.width: Theme.layout.hairlineWidth
                opacity: Theme.gameEditor.prefixProgressDotOpacity
            }
        }
        PlainLabel {
            Layout.fillWidth: true
            text: line.title
            elide: Text.ElideRight
            color: line.waiting ? Theme.gameEditor.hintColor : Theme.gameEditor.headingColor
        }
        RowText {
            visible: line.what !== "skipped"
            textFormat: Text.PlainText
            text: line.size
        }
        PlainLabel {
            visible: line.what === "skipped"
            Layout.maximumWidth: line.width / 2
            text: line.reason
            elide: Text.ElideRight
            color: Theme.gameEditor.warningColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }

    component CurrentBlock: Rectangle {
        id: block
        required property string title
        readonly property real indent: Theme.gameEditor.prefixResultIconSize + Theme.gameEditor.prefixResultRowSpacing
        readonly property bool trail: root.copied && (root.stage === "checking" || root.stage === "trashing")

        implicitHeight: parts.implicitHeight + Theme.layout.spacing + Theme.gameEditor.prefixResultRowSpacing
        radius: Theme.gameEditor.prefixResultRowRadius
        color: Theme.gameEditor.prefixProgressBlock

        ColumnLayout {
            id: parts
            anchors.fill: parent
            anchors.topMargin: Theme.layout.spacing
            anchors.bottomMargin: Theme.gameEditor.prefixResultRowSpacing
            anchors.leftMargin: Theme.gameEditor.prefixResultRowSpacing
            anchors.rightMargin: Theme.gameEditor.prefixResultRowSpacing
            spacing: Theme.gameEditor.labelSpacing

            RowLayout {
                spacing: Theme.gameEditor.prefixResultRowSpacing

                Spinner {
                    size: Theme.gameEditor.prefixResultIconSize
                    color: root.cancelling ? Theme.gameEditor.hintColor : Theme.gameEditor.prefixProgressFill
                    ringColor: Qt.alpha(Theme.gameEditor.prefixProgressFill,
                                        Theme.gameEditor.prefixProgressRingOpacity)
                }
                PlainLabel {
                    Layout.fillWidth: true
                    text: block.title
                    elide: Text.ElideRight
                    color: Theme.gameEditor.headingColor
                    font.weight: Theme.font.emphasisWeight
                }
                RowText { text: root.stageText }
            }
            InstallProgress {
                visible: !root.cancelling
                Layout.fillWidth: true
                Layout.leftMargin: block.indent
                implicitHeight: Theme.gameEditor.prefixProgressStageHeight
                radius: Theme.radius.pill
                color: Theme.gameEditor.prefixProgressStageTrack
                fillColor: Theme.gameEditor.prefixProgressFill
                progress: root.fraction
            }
            // As tall without a file, so the list never jumps.
            Item {
                visible: !root.cancelling
                Layout.fillWidth: true
                Layout.leftMargin: block.indent
                implicitHeight: fileLine.implicitHeight

                DialogPathHint {
                    id: fileLine
                    visible: !block.trail
                    indented: false
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideMiddle
                    textFormat: Text.PlainText
                    text: root.file
                }
                Row {
                    id: trail
                    visible: block.trail
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.gameEditor.labelSpacing

                    Repeater {
                        model: [qsTr("Copy"), qsTr("Check"), qsTr("Place"), qsTr("Trash old")]

                        Row {
                            id: step
                            required property int index
                            required property string modelData
                            // Placing is over before it could be drawn.
                            readonly property int now: root.stage === "trashing" ? 3 : 1

                            spacing: trail.spacing

                            RowText {
                                visible: step.index > 0
                                text: "›"
                            }
                            RowText {
                                text: step.modelData
                                color: step.index < step.now ? Theme.gameEditor.prefixMovedColor
                                     : step.index === step.now ? Theme.gameEditor.headingColor
                                     : Theme.gameEditor.hintColor
                            }
                        }
                    }
                }
            }
        }
    }

    PrefixMoveBox {
        Flickable {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight,
                Theme.gameEditor.prefixProgressRows * Theme.gameEditor.prefixResultRowHeight,
                // As the result's list: a low window keeps the footer in view.
                Math.max(3 * Theme.gameEditor.prefixResultRowHeight,
                         (root.Window.window?.height ?? 0) - 8 * Theme.controls.inputHeight))
            contentHeight: column.implicitHeight
            clip: interactive
            interactive: contentHeight > height + 0.5
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: SettingsScrollBar { id: listBar; trackless: true }
            onContentHeightChanged: Qt.callLater(root.follow)
            onHeightChanged: Qt.callLater(root.follow)

            NumberAnimation {
                id: scroll
                target: list
                property: "contentY"
                duration: Motion.duration(Theme.motion.normal)
                easing.type: Motion.easingType
                easing.bezierCurve: Motion.easingCurve
            }

            ColumnLayout {
                id: column
                width: list.width - (listBar.shown ? listBar.reserve : 0)
                spacing: 0

                Repeater {
                    id: rows
                    model: root.items

                    Item {
                        id: entry
                        required property int index
                        required property var modelData
                        readonly property string what: root.gameStates[index] ?? "waiting"
                        readonly property bool now: what === "current"

                        Layout.fillWidth: true
                        implicitHeight: now ? current.implicitHeight
                                              + 2 * Theme.gameEditor.prefixProgressBlockMargin
                                            : Theme.gameEditor.prefixResultRowHeight

                        GameLine {
                            visible: !entry.now
                            anchors.fill: parent
                            anchors.leftMargin: Theme.gameEditor.prefixResultRowSpacing
                            anchors.rightMargin: Theme.gameEditor.prefixResultRowSpacing
                            title: entry.modelData.title
                            what: entry.what
                            reason: root.skipped[entry.modelData.id]?.reason ?? ""
                            size: entry.what === "waiting" && root.cancelling ? qsTr("Won't start")
                                : root.sizes[entry.modelData.id] > 0
                                  ? root.sizeText(root.sizes[entry.modelData.id]) : ""
                        }
                        Loader {
                            id: current
                            active: entry.now
                            y: Theme.gameEditor.prefixProgressBlockMargin
                            width: parent.width

                            sourceComponent: CurrentBlock { title: entry.modelData.title }
                        }
                    }
                }
            }
        }
    }
}
