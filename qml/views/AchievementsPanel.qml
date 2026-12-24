pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Surface {
    id: root

    property var game: ({})
    // The game about to be shown: its list is fetched ahead so it is there when the panel arrives.
    property var incoming: ({})
    property var cache: ({})
    property var items: []
    property bool active: true
    // The panels list of the page or view that shows it.
    property var panels: General.gamePagePanels
    property int settledCount: 0
    readonly property bool wanted: active && panels.includes("achievements") && (game.platform ?? "") === "steam" && (game.id ?? "") !== ""
    readonly property int unlocked: items.filter(a => a.unlocked).length
    readonly property bool complete: items.length > 0 && unlocked === items.length
    readonly property int perRow: Math.max(1, Math.floor((icons.width + Theme.achievements.iconGap)
                                                         / (Theme.achievements.iconSize + Theme.achievements.iconGap)))
    readonly property int fitting: perRow * Theme.achievements.maxRows
    readonly property bool cut: items.length > fitting
    readonly property int shownCount: Math.min(items.length, fitting)

    readonly property bool shown: wanted && items.length > 0

    visible: shown
    implicitHeight: column.implicitHeight + 2 * Theme.achievements.padding
    radius: Theme.achievements.radius
    fill: Theme.achievements.background
    fillEnd: Theme.achievements.backgroundEnd
    direction: Theme.achievements.gradientDirection
    border.color: Theme.achievements.border
    border.width: Theme.achievements.borderWidth
    fillOpacity: frost.tint

    Frost { id: frost; radius: root.radius; fill: root.fill; borderWidth: root.border.width }

    function reload() {
        if (wanted) {
            items = cache[game.id] ?? []
            Library.achievements(game.id)
        } else {
            items = []
        }
    }

    onIncomingChanged: {
        const id = incoming.id ?? ""
        if (active && panels.includes("achievements") && incoming.platform === "steam" && id !== "" && id !== game.id)
            Library.achievements(id)
    }

    // The tile under the pointer; the tooltip keeps the last one's content while it fades out.
    property Item tipTile: null
    onTipTileChanged: {
        if (!tipTile)
            return
        tip.parent = tipTile
        tip.item = tipTile.modelData
        tip.icon = tipTile.source
    }

    AchievementTip {
        id: tip
        visible: root.tipTile !== null
    }

    function openViewer() {
        viewer.active = true
        viewer.item.show(game, items)
    }

    onGameChanged: reload()
    onWantedChanged: reload()
    Component.onCompleted: reload()

    Loader {
        id: viewer
        active: false
        source: "AchievementsViewer.qml"
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        onTapped: root.openViewer()
    }

    Connections {
        target: Library
        function onAchievementsReady(id, list) {
            const next = Object.assign({}, root.cache)
            next[id] = list
            root.cache = next
            if (id === root.game.id)
                root.items = root.wanted ? list : []
        }
    }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Theme.achievements.padding
                  leftMargin: Theme.achievements.sidePadding; rightMargin: Theme.achievements.sidePadding }
        spacing: Theme.layout.spacing * 2

        RowLayout {
            Layout.fillWidth: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Achievements")
                color: Theme.achievements.titleColor
                font.weight: Theme.achievements.titleWeight
            }
            Label {
                text: qsTr("%1 / %2").arg(root.unlocked).arg(root.items.length)
                color: root.complete ? Theme.achievements.completeColor : Theme.achievements.countColor
                Behavior on color { enabled: Motion.fades; MotionColor {} }
            }
            Label {
                text: qsTr("(%1%)").arg(root.items.length > 0 ? Math.round(100 * root.unlocked / root.items.length) : 0)
                color: root.complete ? Qt.alpha(Theme.achievements.completeColor, Theme.achievements.completePercentOpacity)
                                     : Theme.achievements.percentColor
                Behavior on color { enabled: Motion.fades; MotionColor {} }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Icon {
                visible: root.complete
                path: Icons.medal
                size: Theme.achievements.trophySize
                color: Theme.achievements.completeColor
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Theme.achievements.barHeight
                radius: height / 2
                color: Theme.achievements.barColor

                Rectangle {
                    width: root.items.length > 0 ? parent.width * root.unlocked / root.items.length : 0
                    height: parent.height
                    radius: parent.radius
                    color: Theme.achievements.barFill
                    Behavior on width { enabled: Motion.on; MotionNumber {} }
                }
            }
        }

        // Placed by hand: a Flow whose spacing follows its own width kept re-polishing itself.
        Item {
            id: icons
            Layout.fillWidth: true
            // iconGap is the least space; the rest of the row is shared out so both edges line up.
            readonly property real step: root.perRow > 1 ? (width - Theme.achievements.iconSize) / (root.perRow - 1)
                                                         : Theme.achievements.iconSize + Theme.achievements.iconGap
            readonly property int rows: Math.ceil(root.shownCount / root.perRow)
            implicitHeight: rows > 0 ? (rows - 1) * (Theme.achievements.iconSize + Theme.achievements.iconGap)
                                       + Theme.achievements.iconSize : 0

            // Counted afresh from the tiles each time: adding and subtracting as they settled and were reset
            // drifted below zero when games were switched quickly, and the tiles past the third never started.
            Timer {
                id: settleTimer
                interval: 0
                onTriggered: {
                    let n = 0
                    for (let i = 0; i < tiles.count; i++) {
                        if ((tiles.itemAt(i) as Tile)?.settled)
                            n++
                    }
                    root.settledCount = n
                    for (let i = 0; i < tiles.count; i++) {
                        const t = tiles.itemAt(i) as Tile
                        if (t && t.due && !t.started)
                            t.started = true
                    }
                }
            }

            Repeater {
                id: tiles
                model: root.shownCount
                onCountChanged: settleTimer.running = true

                Tile {
                    id: tile
                    required property int index
                    readonly property var modelData: root.items[index]
                    x: (index % root.perRow) * icons.step
                    y: Math.floor(index / root.perRow) * (Theme.achievements.iconSize + Theme.achievements.iconGap)
                    width: Theme.achievements.iconSize
                    height: Theme.achievements.iconSize

                    aspect: 1
                    cornerRadius: Theme.achievements.iconRadius
                    color: Theme.frost.enabled ? Theme.frost.control : Theme.achievements.iconPlaceholder
                    implicitHeight: Theme.achievements.iconSize
                    // Steam's CDN answers 503 to a burst of requests, so icons start a few at a time and a
                    // failed one is tried again.
                    property int tries: 0
                    readonly property bool concealed: (modelData?.hidden ?? false) && !modelData.unlocked
                    settled: concealed || status === Image.Ready || (status === Image.Error && tries >= 5)
                    failedIcon: Icons.medal
                    iconWhenEmpty: !concealed
                    source: started && !concealed ? ((tries % 2 ? modelData?.iconFallback : modelData?.icon) ?? "") : ""

                    Label {
                        visible: tile.concealed
                        anchors.centerIn: parent
                        text: "?"
                        color: Theme.achievements.countColor
                        font.pixelSize: parent.height * 0.5
                    }
                    // A property and its handler, not a method called as settledCount grows: Qt 6.11's compiled
                    // QML can throw on the first call of a method on an object (FadeImage has the same note).
                    due: index < root.settledCount + 3
                    // Deferred: a cached icon is Ready as soon as its source is set, so starting synchronously
                    // nests one tile's source binding inside another's and Qt drops it as a binding loop.
                    onDueChanged: if (due && !started) Qt.callLater(() => { tile.started = true })
                    Component.onCompleted: if (due) Qt.callLater(() => { tile.started = true })
                    onSettledChanged: settleTimer.running = true
                    // Another game's icon starts over: the tries a previous game used up say nothing about it.
                    readonly property string iconKey: modelData?.icon ?? ""
                    // It also goes back through the start-a-few-at-a-time queue: a reused tile that kept
                    // `started` sent every icon of the new game at once, and Steam's CDN answered that burst
                    // with 503s that used up the tries. The start is deferred until every tile has let go of
                    // its old icon, so the count it goes by is what the queue really holds.
                    onIconKeyChanged: {
                        retry.stop()
                        tries = 0
                        started = false
                        settleTimer.running = true
                    }
                    onStatusChanged: {
                        if (status === Image.Error && tries < 5)
                            retry.start()
                    }
                    Timer {
                        id: retry
                        interval: 1000 * (tile.tries + 1)
                        onTriggered: {
                            tile.tries++
                            tile.started = false
                            Qt.callLater(() => { tile.started = true })
                        }
                    }
                    opacity: modelData?.unlocked ? 1 : Theme.achievements.lockedOpacity

                    RareGlow {
                        anchors.fill: parent
                        active: (tile.modelData?.unlocked ?? false) && (tile.modelData.percent ?? 100) < Theme.achievements.rarePercent
                    }

                    HoverHandler {
                        onHoveredChanged: {
                            if (hovered)
                                root.tipTile = tile
                            else if (root.tipTile === tile)
                                root.tipTile = null
                        }
                    }
                }
            }
        }

        Label {
            visible: root.cut
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Show all (%1)").arg(root.items.length)
            color: moreArea.containsMouse ? Theme.achievements.linkHoverColor : Theme.achievements.linkColor
            Behavior on color { enabled: Motion.fades; MotionColor {} }

            MouseArea {
                id: moreArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.openViewer()
            }
        }
    }

    component Tile: ArtThumb {
        property bool settled: false
        property bool due: false
        // Latched: a source that follows settledCount would loop through its own status.
        property bool started: false
    }
}
