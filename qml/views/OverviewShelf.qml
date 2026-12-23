pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The Continue playing card: a title that picks the mode, and the covers in a wrapping grid that is one row
// tall or three. See docs/code/qml.md.
OverviewCard {
    id: root

    property var overview: ({})

    readonly property string shelf: General.overviewShelf
    readonly property bool recent: shelf === "recently_added"
    readonly property var games: (recent ? overview.recentlyAdded : overview.continuePlaying) ?? []
    readonly property int total: (recent ? overview.recentlyAddedTotal : overview.continuePlayingTotal) ?? games.length
    readonly property real gap: Theme.overview.coverSpacing

    readonly property int columns: Math.max(1, Math.floor((grid.width + gap) / (Theme.overview.coverWidth + gap)))
    readonly property real coverWidth: Math.min(Theme.overview.coverMaxWidth,
        Math.max(Theme.overview.coverWidth, (grid.width - (columns - 1) * gap) / columns))
    readonly property bool canExpand: total > columns
    readonly property bool expanded: canExpand && General.overviewExpanded.includes(shelf)
    readonly property int rows: expanded ? 3 : 1
    readonly property var shown: games.slice(0, columns * rows)

    // How far the date pill and the New badge reach past the covers, kept inside the height animation's clip.
    readonly property int bottomHang: hang.below
    readonly property int topHang: recent ? hang.above : 0

    readonly property CoverPillHang hang: CoverPillHang { style: Theme.overview }

    signal gameRequested(string id)
    signal gameMenuRequested(string id, Item item, point position)
    signal playRequested(string id)
    signal allRequested(string mode)
    signal failed(string title, string message)

    function titleOf(mode: string): string {
        return mode === "recently_added" ? qsTr("Recently added") : qsTr("Continue playing")
    }

    function choose(mode: string) {
        const error = General.setOverviewShelf(mode)
        if (error !== "")
            failed(qsTr("Couldn't save the layout"), error)
    }

    function toggleExpanded() {
        const error = General.setOverviewExpanded(shelf, !expanded)
        if (error !== "")
            failed(qsTr("Couldn't save the layout"), error)
    }

    RowLayout {
        Layout.fillWidth: true

        Item {
            id: titleButton
            implicitWidth: titleRow.implicitWidth
            implicitHeight: titleRow.implicitHeight
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: root.titleOf(root.shelf)
            Accessible.onPressAction: shelfMenu.toggle(titleButton, 0, titleButton.height)
            Keys.onReturnPressed: shelfMenu.toggle(titleButton, 0, titleButton.height)
            Keys.onEnterPressed: shelfMenu.toggle(titleButton, 0, titleButton.height)
            Keys.onSpacePressed: shelfMenu.toggle(titleButton, 0, titleButton.height)

            Row {
                id: titleRow
                spacing: Theme.layout.spacingSmall

                OverviewCardTitle {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.titleOf(root.shelf)
                }
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    path: Icons.chevronDown
                    size: Theme.controls.iconSize
                    color: titleMouse.containsMouse || shelfMenu.showing ? Theme.palette.text : Theme.overview.textMuted
                    rotation: shelfMenu.showing ? 180 : 0
                    Behavior on rotation { enabled: Motion.on; MotionNumber {} }
                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                }
            }
            MouseArea {
                id: titleMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: shelfMenu.toggle(titleButton, 0, titleButton.height)
            }
            PopoverFocusRing { radius: Theme.controls.inputRadius + 3; visible: titleButton.activeFocus }

            SettingsMenu {
                id: shelfMenu
                checkColumn: true
                SettingsMenuItem {
                    text: root.titleOf("continue_playing")
                    checkable: true
                    checked: !root.recent
                    onTriggered: root.choose("continue_playing")
                }
                SettingsMenuItem {
                    text: root.titleOf("recently_added")
                    checkable: true
                    checked: root.recent
                    onTriggered: root.choose("recently_added")
                }
            }
        }

        Item { Layout.fillWidth: true }

        TextLink {
            visible: root.total > root.columns * 3
            Layout.rightMargin: root.canExpand ? 0 : -rightPadding
            text: qsTr("View all")
            onClicked: root.allRequested(root.shelf)
        }

        IconButton {
            visible: root.canExpand
            Layout.preferredWidth: titleButton.implicitHeight
            Layout.preferredHeight: titleButton.implicitHeight
            plain: true
            icon: Icons.chevronDown
            iconColor: Theme.overview.textMuted
            tip: root.expanded ? qsTr("Show fewer") : qsTr("Show more")
            Accessible.name: tip
            rotation: root.expanded ? 180 : 0
            Behavior on rotation { enabled: Motion.on; MotionNumber {} }
            onClicked: root.toggleExpanded()
        }
    }

    OverviewQuiet {
        Layout.fillWidth: true
        visible: root.games.length === 0
        wrapMode: Text.WordWrap
        text: root.recent ? qsTr("No games with an added date yet") : qsTr("Nothing played yet")
    }

    AnimatedHeight {
        visible: root.games.length > 0
        Layout.topMargin: -root.topHang
        Layout.bottomMargin: -root.bottomHang
        Grid {
            id: grid
            Layout.fillWidth: true
            Layout.topMargin: root.topHang
            Layout.bottomMargin: root.bottomHang
            columns: root.columns
            columnSpacing: root.gap
            rowSpacing: Math.max(root.gap, root.bottomHang + root.topHang + Theme.layout.spacingSmall)

            Repeater {
                model: root.shown

                Item {
                    id: entry
                    required property var modelData
                    readonly property bool hovered: hover.hovered
                    readonly property bool artless: cover.source === "" || cover.status === Image.Error

                    width: root.coverWidth
                    height: cover.height

                    ArtThumb {
                        id: cover
                        width: parent.width
                        height: Math.round(width * Theme.overview.coverRatio)
                        cornerRadius: Theme.overview.coverRadius
                        color: Theme.overview.coverPlaceholder
                        iconWhenEmpty: !entry.artless
                        source: entry.modelData.coverUrl
                        zoom: entry.hovered ? Theme.overview.coverHoverZoom : 1
                        Behavior on zoom { enabled: Motion.on; MotionNumber {} }

                        PlainLabel {
                            anchors.centerIn: parent
                            width: parent.width - 2 * Theme.overview.coverTitlePadding
                            visible: entry.artless
                            text: entry.modelData.title
                            color: Theme.overview.coverTitleColor
                            font.pixelSize: Theme.overview.coverTitleSize
                            font.weight: Theme.font.emphasisWeight
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            maximumLineCount: 4
                            elide: Text.ElideRight
                        }

                        CoverPill {
                            z: 1
                            style: Theme.overview
                            text: (root.recent ? entry.modelData.addedText : entry.modelData.lastPlayedText) ?? ""
                            isNew: root.recent && entry.modelData.isNew === true
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: mouse => {
                                if (mouse.button === Qt.RightButton)
                                    root.gameMenuRequested(entry.modelData.id, cover, Qt.point(mouse.x, mouse.y))
                                else
                                    root.gameRequested(entry.modelData.id)
                            }
                            Accessible.role: Accessible.Button
                            Accessible.name: entry.modelData.title
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: cover.radius
                            gradient: Gradient {
                                GradientStop { position: 0; color: "transparent" }
                                GradientStop { position: 1; color: Theme.overview.coverHoverOverlay }
                            }
                            opacity: entry.hovered ? 1 : 0
                            visible: opacity > 0
                            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

                            Rectangle {
                                id: playButton
                                visible: entry.modelData.installed
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: Theme.overview.coverPlayInset
                                width: Theme.overview.coverPlaySize
                                height: width
                                radius: width / 2
                                color: playMouse.containsMouse ? Theme.overview.coverPlayHoverBackground
                                                               : Theme.overview.coverPlayBackground
                                scale: playMouse.pressed ? Theme.motion.pressScale : 1
                                Behavior on color { enabled: Motion.fades; MotionColor {} }
                                Behavior on scale { enabled: Motion.on; MotionNumber {} }

                                Icon {
                                    anchors.centerIn: parent
                                    size: Theme.overview.coverPlayIconSize
                                    color: Theme.overview.coverPlayIcon
                                    path: Icons.playFill
                                }
                                MouseArea {
                                    id: playMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.playRequested(entry.modelData.id)
                                }
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Play")
                            }
                        }
                    }

                    HoverHandler { id: hover }
                }
            }
        }
    }
}
