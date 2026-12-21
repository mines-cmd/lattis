pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window

ComboBox {
    id: root

    property color fieldBackground: Theme.frost.enabled ? Theme.frost.control : Theme.controls.inputBackground
    property color hoverBackground: Theme.controls.buttonHoverBackground
    property color textColor: Theme.controls.inputText
    property color iconColor: Theme.controls.iconColor
    // An image in front of the text, such as the App icon field's dog.
    property url leadingSource
    property int leadingSize: Theme.controls.iconSize
    property size leadingSourceSize: Qt.size(leadingSize * Screen.devicePixelRatio, leadingSize * Screen.devicePixelRatio)
    // A replacement popup sets it in its onAboutToShow and onAboutToHide, so the chevron turns with it.
    property bool popupShowing: false

    implicitHeight: Theme.controls.inputHeight
    leftPadding: Theme.layout.spacing
    rightPadding: Theme.controls.iconSize + 20
    hoverEnabled: true

    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onCurrentIndexChanged: FailedSaves.reread(root, ["currentIndex"])

    contentItem: Item {
        implicitWidth: label.x + label.implicitWidth
        implicitHeight: Math.max(label.implicitHeight, leading.visible ? leading.height : 0)

        Image {
            id: leading
            visible: root.leadingSource.toString() !== ""
            anchors.verticalCenter: parent.verticalCenter
            width: root.leadingSize
            height: root.leadingSize
            source: root.leadingSource
            sourceSize: root.leadingSourceSize
            smooth: true
            mipmap: true
        }
        PlainLabel {
            id: label
            x: leading.visible ? leading.width + Theme.layout.spacing : 0
            width: parent.width - x
            height: parent.height
            text: root.displayText
            color: root.textColor
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    indicator: Icon {
        x: root.width - width - 10
        y: (root.height - height) / 2
        path: Icons.chevronRight
        size: Theme.controls.iconSize
        color: root.iconColor
        rotation: root.popupShowing ? -90 : 90

        Behavior on rotation { enabled: Motion.on; MotionNumber {} }
    }

    background: Rectangle {
        radius: Theme.controls.inputRadius
        color: root.hovered ? root.hoverBackground : root.fieldBackground
        border.color: root.visualFocus ? Theme.controls.inputBorderFocus : Theme.controls.inputBorder
        border.width: root.visualFocus ? Theme.controls.inputBorderFocusWidth : Theme.controls.inputBorderWidth

        Behavior on color { enabled: Motion.fades; MotionColor {} }
        Behavior on border.color { enabled: Motion.fades; MotionColor {} }
    }

    delegate: ItemDelegate {
        id: item
        required property var modelData
        required property int index

        width: ListView.view.width - (ListView.view.contentHeight > ListView.view.height ? Theme.controls.scrollbarWidthThin + Theme.layout.spacing : 0)
        height: Theme.menu.itemHeight
        leftPadding: Theme.layout.spacing
        highlighted: root.highlightedIndex === index
        hoverEnabled: true

        contentItem: PlainLabel {
            text: root.textRole ? item.modelData[root.textRole] : item.modelData
            color: Theme.controls.inputText
            font.weight: root.currentIndex === item.index ? Theme.font.strongWeight : Font.Normal
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.menu.itemRadius
            color: item.highlighted ? Theme.controls.hover : Qt.alpha(Theme.controls.hover, 0)

            Behavior on color { enabled: Motion.fades; MotionColor {} }
        }
    }

    popup: Popup {
        id: dropdown

        y: root.height + 4
        clip: true
        property real reveal: 1
        height: implicitHeight * reveal
        enter: DropdownEnter {}
        exit: DropdownExit {}
        onAboutToShow: root.popupShowing = true
        onAboutToHide: root.popupShowing = false
        width: root.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
        padding: Theme.layout.spacingSmall

        // The list keeps its full height while the popup drops down, and slides down with its bottom edge
        // (the popup clips it) like a drawer. Squeezed with it, the list would scroll to keep the current
        // entry in view, then back once there's room.
        contentItem: Item {
            implicitHeight: list.implicitHeight

            ListView {
                id: list
                width: parent.width
                y: -(1 - dropdown.reveal) * height
                height: dropdown.implicitHeight - dropdown.topPadding - dropdown.bottomPadding
                clip: true
                implicitHeight: contentHeight
                model: root.popup.visible ? root.delegateModel : null
                currentIndex: root.highlightedIndex
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: SettingsScrollBar { thin: true }
            }
        }

        background: Rectangle {
            radius: Theme.controls.inputRadius
            color: Theme.menu.popupBackground
            border.color: Theme.controls.inputBorder
            border.width: Math.max(1, Theme.controls.inputBorderWidth)
        }
    }
}
