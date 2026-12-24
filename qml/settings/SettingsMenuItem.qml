pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

MenuItem {
    id: item

    property string keys
    // A smaller second line under the text.
    property string hint
    property bool danger: false
    // The entry doesn't close the menu: it takes the click, Enter and Space itself and emits `activated`
    // instead of `triggered`, which closes the menu.
    property bool keepOpen: false
    // What the entry asks for, as opposed to `visible`, which is also false while the menu is closed, when its
    // width and icon column are worked out.
    property var want: undefined
    visible: want !== false
    // Qt's arrow keys stop on a hidden entry unless it takes no focus.
    focusPolicy: visible ? Qt.StrongFocus : Qt.NoFocus
    signal activated()
    property string iconPath: ""
    readonly property string effectiveIconPath: iconPath !== "" ? iconPath : (item.subMenu?.iconPath ?? "")
    // For a row that is only about its check: it keeps the check column in a menu that shows icons.
    property bool checkRow: false
    property bool partial: false
    property Component leading: null
    // Something at the right, after the text and before the keys (the logo menu's Notifications badge).
    property Component trailing: null
    property int textFormat: Text.AutoText
    readonly property bool iconColumnActive: !checkRow && (item.menu?.iconColumn ?? false)
    readonly property bool checkShown: !iconColumnActive && (checkRow || checkable || (item.menu?.checkColumn ?? false))

    implicitHeight: visible ? (hint !== "" ? hintColumn.implicitHeight + 2 * Theme.menu.hintPadding : Theme.menu.itemHeight) : 0
    leftPadding: Theme.menu.itemPadding
    rightPadding: Theme.menu.itemPadding
    opacity: enabled ? 1 : 0.45
    // Qt closes an open submenu the moment the pointer touches another entry, so a diagonal path to
    // the submenu lost it. While another entry's submenu is open, this one takes hover only once the
    // pointer has rested on it or isn't heading for the submenu.
    readonly property bool submenuOpen: item.subMenu?.visible ?? false
    onSubmenuOpenChanged: {
        if (submenuOpen)
            item.menu.openSubmenuItem = item
        else if (item.menu?.openSubmenuItem === item)
            item.menu.openSubmenuItem = null
    }
    readonly property bool blocked: (item.menu?.openSubmenuItem ?? null) !== null && item.menu.openSubmenuItem !== item
    hoverEnabled: !blocked
    HoverHandler {
        id: pointer
        cursorShape: item.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onHoveredChanged: if (!hovered) rest.stop()
        onPointChanged: {
            if (!hovered || !item.menu)
                return
            const p = point.scenePosition
            if (item.blocked) {
                if (item.menu.headingToSubmenu(p))
                    rest.restart()
                else
                    item.takeOver()
            }
            item.menu.lastPointer = p
        }
    }
    Timer {
        id: rest
        interval: 300
        onTriggered: item.takeOver()
    }
    function takeOver() {
        const menu = item.menu
        menu.openSubmenuItem?.subMenu?.close()
        // Now, not when its exit transition ends: until then every move would take over again.
        menu.openSubmenuItem = null
        for (let i = 0; i < menu.count; ++i) {
            if (menu.itemAt(i) === item)
                menu.currentIndex = i
        }
        if (item.subMenu && item.enabled)
            item.subMenu.popup(item, item.width, 0)
    }

    Keys.onReturnPressed: event => { if (keepOpen) { activated(); event.accepted = true } else event.accepted = false }
    Keys.onEnterPressed: event => { if (keepOpen) { activated(); event.accepted = true } else event.accepted = false }
    Keys.onSpacePressed: event => { if (keepOpen) { activated(); event.accepted = true } else event.accepted = false }

    // Measured with TextMetrics: the labels and the layout refresh their implicit widths only on polish,
    // which an unshown menu doesn't get, so a menu sized from them was wrong until after it opened.
    TextMetrics { id: textMetrics; font: textLabel.font; text: item.text }
    TextMetrics { id: hintMetrics; font.pixelSize: Theme.menu.hintFontSize; text: item.hint }
    TextMetrics { id: keysMetrics; font: keysLabel.font; text: item.keys }
    readonly property real naturalWidth: {
        const spacing = iconColumnActive ? Theme.menu.iconSpacing : Theme.menu.itemSpacing
        let width = leftPadding + rightPadding + Math.max(Math.ceil(textMetrics.advanceWidth), Math.ceil(hintMetrics.advanceWidth))
        let parts = 1
        if (checkShown) { width += 16; ++parts }
        if (iconColumnActive) { width += Theme.menu.iconSize; ++parts }
        if (leadingLoader.item) { width += (leadingLoader.item as Item).implicitWidth; ++parts }
        if (trailingLoader.item) { width += Theme.menu.keysSpacing + (trailingLoader.item as Item).implicitWidth; ++parts }
        if (keys !== "") { width += Theme.menu.keysSpacing + Math.ceil(keysMetrics.advanceWidth); ++parts }
        if (subMenu !== null) { width += Theme.menu.keysSpacing + 16; ++parts }
        return width + spacing * (parts - 1)
    }

    indicator: null
    arrow: null
    contentItem: RowLayout {
        spacing: item.iconColumnActive ? Theme.menu.iconSpacing : Theme.menu.itemSpacing
        Item {
            visible: item.checkShown
            implicitWidth: 16
            Layout.fillHeight: true
            MarkPop {
                anchors.fill: parent
                shown: item.checked

                Icon {
                    anchors.centerIn: parent
                    path: Icons.check
                    size: 16
                    color: Theme.controls.inputText
                }
            }
            Rectangle {
                anchors.centerIn: parent
                visible: item.partial
                width: 8
                height: 2
                color: Theme.controls.inputText
            }
        }
        Item {
            visible: item.iconColumnActive
            implicitWidth: Theme.menu.iconSize
            Layout.fillHeight: true
            Icon {
                anchors.centerIn: parent
                visible: item.effectiveIconPath !== ""
                path: item.effectiveIconPath || Icons.check
                size: Theme.menu.iconSize
                color: item.danger ? Theme.menu.dangerText : Theme.menu.iconColor
            }
        }
        Loader {
            id: leadingLoader
            active: item.leading !== null
            visible: active
            sourceComponent: item.leading
        }
        ColumnLayout {
            id: hintColumn
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Label {
                id: textLabel
                Layout.fillWidth: true
                Layout.fillHeight: item.hint === ""
                text: item.text
                textFormat: item.textFormat
                color: item.danger ? Theme.menu.dangerText : (item.menu?.textColor ?? Theme.controls.inputText)
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
            Label {
                visible: item.hint !== ""
                Layout.fillWidth: true
                text: item.hint
                color: Theme.menu.keysColor
                font.pixelSize: Theme.menu.hintFontSize
                elide: Text.ElideRight
            }
        }
        Loader {
            id: trailingLoader
            Layout.leftMargin: Theme.menu.keysSpacing
            Layout.fillHeight: true
            active: item.trailing !== null
            visible: active
            sourceComponent: item.trailing
        }
        Label {
            id: keysLabel
            visible: item.keys !== ""
            Layout.leftMargin: Theme.menu.keysSpacing
            Layout.fillHeight: true
            text: item.keys
            color: Theme.menu.keysColor
            verticalAlignment: Text.AlignVCenter
        }
        Icon {
            visible: item.subMenu !== null
            Layout.leftMargin: Theme.menu.keysSpacing
            path: Icons.chevronRight
            size: 16
            color: Theme.menu.keysColor
        }
    }
    background: Rectangle {
        radius: Theme.menu.itemRadius
        color: item.highlighted ? Theme.controls.hover : Qt.alpha(Theme.controls.hover, 0)
        // The fill alone can be see-through (Ember's), which would leave the keyboard's place unmarked.
        border.color: Theme.menu.focusRing
        border.width: item.visualFocus ? Theme.menu.focusRingWidth : 0

        Behavior on color { enabled: Motion.fades; MotionColor {} }
    }
    // Qt closes the menu on any click that triggers a direct entry, and only a MenuItem that isn't one
    // takes the click from it.
    MenuItem {
        anchors.fill: parent
        enabled: item.keepOpen
        visible: item.keepOpen
        hoverEnabled: false
        background: null
        contentItem: Item {}
        onTriggered: item.activated()
    }
}
