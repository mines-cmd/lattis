pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One row of the notification center: an icon in a square, a title, a line of detail (or a progress bar) and buttons
// at the right (centered on the text, also in the tinted boxes of a row that needs you and of Lattis's own update).
// See docs/code/qml.md.
Item {
    id: root

    // "", "warning", "danger", "success" or "accent": the color of the icon's square.
    property string tone: ""
    property string iconPath
    // A number in the square in place of an icon.
    property string tileText
    property string title
    // The part of title kept bold while the rest is lighter; empty: all of it is bold.
    property string strong
    property int titleWeight: Theme.font.emphasisWeight
    property string detail
    // When it happened ("4 min ago"), faint, after the title.
    property string stamp
    property real stampOpacity: Theme.notifications.recentTimeOpacity
    property color detailColor: Theme.notifications.mutedText
    property color titleColor: Theme.palette.text
    // A box tinted with the row's tone (its color, not always the warning's), the detail wrapping.
    property bool needs: false
    // The detail wraps instead of being cut off (a long Import line next to its three buttons).
    property bool wrapDetail: false
    // Tinted accent, the same layout: Lattis's own update.
    property bool card: false
    // Square bottom corners, for a card that something is attached under.
    property bool openBottom: false
    property int cardRadius: Theme.notifications.cardRadius
    // Whether the pointer is over the row or a button in it has the keyboard focus: what shows only then (a row's ⋯).
    readonly property bool active: hovered || focusWithin || reveal
    // Screenshot hook: shows what shows on hover.
    property bool reveal: false
    // Inside the "N updates" group: smaller, indented.
    property bool kid: false
    property bool clickable: false
    property string tip
    // 0 to 1 shows a bar (in place of the detail, or under it with `detailWithBar`), and `percent` at the right.
    property real progress: -1
    property bool detailWithBar: false
    property string percent
    // The buttons: a Component, made where the row wants them.
    property Component actions
    property bool actionsShown: true
    // Something in the square in place of the icon (the dog).
    property Component tileContent
    // A picture in place of the square (an emulator's or a game's icon); until it loads, or without one, the square
    // with `iconPath` stays.
    property string tileImage
    // A dot on the square's corner for a friend's presence: "playing", "online" or "offline"; "" for none.
    property string presence

    readonly property bool stacked: needs || card
    readonly property bool hovered: hover.hovered
    readonly property Item focusItem: Window.window ? Window.window.activeFocusItem : null
    readonly property bool focusWithin: {
        for (let item = focusItem; item; item = item.parent) {
            if (item === root)
                return true
        }
        return false
    }
    readonly property real tileSize: kid ? Theme.notifications.kidTileSize : Theme.notifications.tileSize
    readonly property real padding: card ? Theme.notifications.cardPadding : needs ? Theme.notifications.needsPadding
                                                                                   : Theme.notifications.rowPadding
    readonly property color toneColor: tone === "warning" ? Theme.notifications.warningColor
                                     : tone === "danger" ? Theme.notifications.dangerColor
                                     : tone === "success" ? Theme.notifications.successColor
                                     : tone === "accent" ? Theme.notifications.accentColor
                                     : Theme.notifications.tileIcon

    signal clicked()

    implicitHeight: Math.max(kid ? Theme.notifications.kidMinHeight : stacked ? 0 : Theme.notifications.rowMinHeight,
                             column.implicitHeight + 2 * padding)

    HoverHandler { id: hover; cursorShape: root.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor }

    Surface {
        anchors.fill: parent
        radius: root.card ? root.cardRadius : Theme.notifications.rowRadius
        bottomLeftRadius: root.openBottom ? 0 : radius
        bottomRightRadius: bottomLeftRadius
        fill: root.card ? Qt.alpha(Theme.notifications.cardColor, Theme.notifications.cardTopOpacity)
            : root.needs ? Qt.alpha(root.toneColor, root.hovered ? Theme.notifications.needsHoverOpacity
                                                                 : Theme.notifications.needsFillOpacity)
            : root.hovered ? Qt.alpha(Theme.notifications.rowHover, Theme.notifications.rowHover.a * Theme.notifications.rowHoverStrength)
            : "transparent"
        fillEnd: root.card ? Qt.alpha(Theme.notifications.cardColor, Theme.notifications.cardBottomOpacity) : fill
        direction: "down"
        border.width: root.stacked ? Theme.layout.hairlineWidth : 0
        border.color: Qt.alpha(root.card ? Theme.notifications.cardColor : root.toneColor,
                               root.card ? Theme.notifications.cardBorderOpacity : Theme.notifications.needsBorderOpacity)

        Behavior on fill { enabled: Motion.fades; MotionColor {} }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.clickable
        onClicked: root.clicked()
    }

    ToolTip.visible: root.tip !== "" && hover.hovered
    ToolTip.delay: Theme.tooltip.delay
    ToolTip.text: root.tip

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: root.stacked ? root.padding : root.kid ? Theme.notifications.kidIndent : Theme.notifications.rowSidePadding
        anchors.rightMargin: root.stacked ? root.padding : Theme.notifications.rowSidePadding
        spacing: Theme.layout.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.notifications.rowGap

            Rectangle {
                Layout.alignment: root.stacked ? Qt.AlignTop : Qt.AlignVCenter
                implicitWidth: root.tileSize
                implicitHeight: root.tileSize
                radius: root.kid ? Theme.notifications.kidTileRadius : Theme.notifications.tileRadius
                color: root.tileContent || picture.visible ? "transparent"
                     : root.tone === "" ? (root.active ? Qt.lighter(Theme.notifications.tileBackground, Theme.notifications.buttonRowHoverLighten)
                                                        : Theme.notifications.tileBackground)
                                        : Qt.alpha(root.toneColor, Theme.notifications.tileOpacity)

                Behavior on color { enabled: Motion.fades; MotionColor {} }

                Loader {
                    anchors.fill: parent
                    active: root.tileContent !== null
                    sourceComponent: root.tileContent
                }
                Image {
                    id: picture
                    anchors.fill: parent
                    visible: status === Image.Ready
                    source: root.tileImage
                    sourceSize.width: width
                    sourceSize.height: height
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
                Icon {
                    anchors.centerIn: parent
                    visible: root.iconPath !== "" && root.tileText === "" && !picture.visible
                    path: root.iconPath
                    size: root.kid ? Theme.notifications.tileIconSize - 2 : Theme.notifications.tileIconSize
                    color: root.toneColor
                }
                Label {
                    anchors.centerIn: parent
                    visible: root.tileText !== ""
                    text: root.tileText
                    textFormat: Text.PlainText
                    color: root.toneColor
                    font.pixelSize: Theme.notifications.buttonSize
                    font.weight: Theme.font.strongWeight
                }
                Rectangle {
                    visible: root.presence !== ""
                    x: parent.width - width + Theme.notifications.messageStatusOverhang
                    y: parent.height - height + Theme.notifications.messageStatusOverhang
                    width: Theme.notifications.messageStatusSize
                    height: width
                    radius: width / 2
                    color: root.presence === "playing" ? Theme.notifications.messagePlayingColor
                         : root.presence === "online" ? Theme.notifications.messageOnlineColor
                         : Theme.notifications.messageOfflineColor
                    // The panel's own color around it, so it reads on the picture.
                    border.color: Theme.popover.background
                    border.width: Theme.layout.ringWidth
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: root.stacked ? Qt.AlignTop : Qt.AlignVCenter
                spacing: 1

                // Not a layout: the title's width comes from the line's, and a layout that sizes a child from its own
                // width rearranges itself forever.
                Item {
                    id: titleLine
                    Layout.fillWidth: true
                    implicitHeight: titleLabel.implicitHeight

                    // Its own width, so the stamp sits right after it; the title is the one that gives way.
                    Label {
                        id: titleLabel
                        readonly property int at: root.strong === "" ? -1 : root.title.indexOf(root.strong)
                        function escaped(s) {
                            return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
                        }
                        width: Math.min(implicitWidth, Math.max(0, titleLine.width - (stampLabel.visible ? stampLabel.implicitWidth + Theme.layout.spacingSmall : 0)))
                        textFormat: at < 0 ? Text.PlainText : Text.RichText
                        text: at < 0 ? root.title
                            : escaped(root.title.slice(0, at))
                              + "<span style=\"font-weight:" + Theme.font.emphasisWeight + "\">" + escaped(root.strong) + "</span>"
                              + escaped(root.title.slice(at + root.strong.length))
                        color: root.titleColor
                        elide: Text.ElideRight
                        font.pixelSize: Theme.notifications.titleSize
                        font.weight: root.titleWeight
                    }
                    PlainLabel {
                        id: stampLabel
                        x: titleLabel.width + Theme.layout.spacingSmall
                        anchors.baseline: titleLabel.baseline
                        visible: root.stamp !== ""
                        text: qsTr("· %1").arg(root.stamp)
                        color: Theme.notifications.timeText
                        opacity: root.stampOpacity
                        font.pixelSize: Theme.notifications.timeSize
                    }
                }
                PlainLabel {
                    Layout.fillWidth: true
                    visible: (root.progress < 0 || root.detailWithBar) && root.detail !== ""
                    text: root.detail
                    color: root.detailColor
                    elide: root.needs || root.wrapDetail ? Text.ElideNone : Text.ElideRight
                    wrapMode: root.needs || root.wrapDetail ? Text.WordWrap : Text.NoWrap
                    font.pixelSize: Theme.notifications.detailSize
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.layout.spacingSmall
                    visible: root.progress >= 0
                    implicitHeight: Theme.notifications.barHeight
                    radius: Theme.radius.pill
                    color: Theme.palette.border

                    Rectangle {
                        width: parent.width * Math.max(0, Math.min(1, root.progress))
                        height: parent.height
                        radius: parent.radius
                        color: Theme.notifications.accentColor

                        Behavior on width { enabled: Motion.on; NumberAnimation { duration: Theme.motion.fast; easing.type: Easing.Linear } }
                    }
                }
            }

            Label {
                visible: root.progress >= 0 && root.percent !== ""
                Layout.preferredWidth: Theme.notifications.percentWidth
                horizontalAlignment: Text.AlignRight
                text: root.percent
                textFormat: Text.PlainText
                color: Theme.notifications.mutedText
                font.pixelSize: Theme.notifications.detailSize
                font.features: { "tnum": 1 }
            }

            Loader {
                Layout.alignment: Qt.AlignVCenter
                active: root.actionsShown && root.actions !== null
                sourceComponent: root.actions
            }
        }
    }
}
