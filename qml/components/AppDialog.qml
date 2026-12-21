pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
MotionPopup {
    id: root

    property string title
    property string size: "small"
    required property bool carded
    readonly property bool windowLike: size !== "small"
    // A width of its own (a theme setting), where none of the sizes fits what the dialog shows.
    property int ownWidth: 0
    readonly property int sizeWidth: ownWidth > 0 ? ownWidth
                                   : size === "large" ? Theme.gameEditor.width
                                   : size === "medium" ? Theme.gameEditor.backupWidth
                                   : Theme.gameEditor.confirmWidth

    default property alias content: body.data
    property alias footer: footerRow.data
    property alias footerStart: footerStartRow.data
    // Replaces the title text where the heading is more than a line of text (a game's icon and name).
    property Component header: null
    // A line under the title.
    property Component subheader: null
    property int sectionSpacing: Theme.gameEditor.rowSpacing
    property bool scrim: true
    // Dims only this item (a dialog this one opens over, by its `background`) instead of the whole window.
    property Item scrimTarget: null
    // False for a dialog that has a toast stack of its own, which would sit under the window's.
    property bool liftsToasts: true
    // False while the dialog does something its Escape would not interrupt: the ✕ goes too.
    property bool closable: true
    property bool footerVisible: true
    property bool closeDips: false
    // A dialog that must be asked about before it closes (unsaved edits) sets guarded and answers
    // closeRequested; its ✕ and Escape then ask instead of closing. Its caller sets closePolicy
    // to NoAutoClose, or Popup would close on Escape itself.
    property bool guarded: false
    signal closeRequested()
    function requestClose() {
        if (guarded)
            closeRequested()
        else
            close()
    }
    // For a dialog that changes state in place (a folder chosen, a stage done): the whole content fades in and
    // rises a little, as if it had been swapped. A change while the dialog is closed does nothing.
    function swapContent() {
        if (opened && Motion.fades)
            swapAnimation.restart()
    }
    ParallelAnimation {
        id: swapAnimation
        NumberAnimation {
            target: dialogContent
            property: "opacity"
            from: 0
            to: 1
            duration: Motion.fadeDuration(Theme.gameEditor.swapDuration)
            easing.type: Motion.easingType
            easing.bezierCurve: Motion.easingCurve
        }
        NumberAnimation {
            target: contentLift
            property: "y"
            from: Theme.gameEditor.swapLift
            to: 0
            duration: Motion.duration(Theme.gameEditor.swapDuration)
            easing.type: Motion.easingType
            easing.bezierCurve: Motion.easingCurve
        }
    }

    parent: Overlay.overlay
    // Not anchors.centerIn: a dialog whose content changes height after it opens (lists that
    // fill in) would stay where it was, as centerIn does not re-run then.
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    readonly property real footerWidth: footerRow.implicitWidth
        + (footerStartRow.implicitWidth > 0 ? footerStartRow.implicitWidth + 2 * Theme.layout.spacing : 0)
    width: Math.min(Math.max(sizeWidth, footerWidth + leftPadding + rightPadding),
                    parent.width - 2 * Theme.gameEditor.padding)
    modal: true
    focus: true
    padding: Theme.gameEditor.padding

    Connections {
        target: root
        function onAboutToShow() {
            if (root.liftsToasts)
                OpenDialogs.enter(root.parent)
            if (root.windowLike)
                Frosting.enterSolid(root.parent)
        }
        function onClosed() {
            OpenDialogs.leave(root.parent)
            if (root.windowLike)
                Frosting.leaveSolid(root.parent)
        }
    }
    Overlay.modal: Scrim {
        target: root.scrim ? root.scrimTarget : null
        targetRadius: Theme.gameEditor.radius
        color: target ? "transparent" : root.scrim ? Theme.gameEditor.scrim : "transparent"
    }

    background: Surface {
        radius: Theme.gameEditor.radius
        fill: root.carded ? Theme.gameEditor.background : Theme.gameEditor.plainBackground
        fillEnd: root.carded ? Theme.gameEditor.backgroundEnd : Theme.gameEditor.plainBackground
        direction: Theme.gameEditor.gradientDirection
        border.color: Theme.gameEditor.border
        border.width: Theme.gameEditor.borderWidth
        fillOpacity: dialogFrost.tint

        Frost {
            id: dialogFrost
            overlay: true
            largeDialog: root.windowLike
            radius: Theme.gameEditor.radius
            fill: root.carded ? Theme.gameEditor.background : Theme.gameEditor.plainBackground
            borderWidth: Theme.gameEditor.borderWidth
        }
    }

    contentItem: ColumnLayout {
        id: dialogContent
        readonly property bool frostSolid: root.windowLike
        spacing: root.sectionSpacing
        transform: Translate { id: contentLift }
        Keys.onEscapePressed: event => {
            if (root.guarded)
                root.closeRequested()
            else
                event.accepted = false
        }

        RowLayout {
            visible: root.title !== "" || root.windowLike || root.header !== null
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Loader {
                active: root.header !== null
                visible: active
                Layout.fillWidth: true
                sourceComponent: root.header
            }
            ColumnLayout {
                visible: root.header === null
                Layout.fillWidth: true
                // With a second line, the title stays level with the ✕.
                Layout.alignment: root.subheader !== null ? Qt.AlignTop : Qt.AlignVCenter
                Layout.topMargin: root.subheader !== null ? 2 : 0
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    // A title may hold a game's name.
                    textFormat: Text.PlainText
                    text: root.title
                    color: Theme.gameEditor.headingColor
                    font.pixelSize: root.windowLike ? Theme.gameEditor.headingFontSize : Theme.font.headingSize
                    font.weight: Theme.font.strongWeight
                    wrapMode: Text.WordWrap
                }
                Loader {
                    active: root.subheader !== null
                    visible: active
                    Layout.fillWidth: true
                    sourceComponent: root.subheader
                }
            }
            WindowControls {
                visible: root.windowLike && root.closable && buttons.length > 0
                Layout.alignment: Qt.AlignTop
                // A dialog with wider sides (About) still keeps its ✕ as far from the right edge as from the top.
                Layout.rightMargin: root.topPadding - root.rightPadding
                dialog: root
                dips: root.closeDips
            }
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.gameEditor.rowSpacing
        }

        RowLayout {
            visible: root.footerVisible && (footerRow.children.length > 0 || footerStartRow.children.length > 0)
            Layout.fillWidth: true
            // The gaps are footerStartRow's margin, so an empty one adds nothing to the footer's width.
            spacing: 0

            RowLayout {
                id: footerStartRow
                Layout.rightMargin: implicitWidth > 0 ? 2 * Theme.layout.spacing : 0
                spacing: Theme.layout.spacing
            }
            Item { Layout.fillWidth: true }
            RowLayout {
                id: footerRow
                spacing: Theme.layout.spacing
            }
        }
    }
}
