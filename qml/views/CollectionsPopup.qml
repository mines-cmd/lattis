pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
MotionPopup {
    id: root

    signal closedByKey()
    signal collectionDialogRequested(string mode, string id)
    signal collectionDeleted(string id)
    signal steamImportRequested()
    signal failed(string title, string error)

    width: Theme.collections.popupWidth
    padding: Theme.filters.padding
    modal: false
    focus: true
    closePolicy: Popup.CloseOnPressOutsideParent

    onOpened: root.forceActiveFocus(Qt.PopupFocusReason)

    // How far PopoverFocusRing reaches outside its button. The list clips that much further out than its rows.
    readonly property int ringRoom: 3

    // Scrolls by as little as brings the row in whole, which keeps the rows on the list's edges.
    function reveal(row) {
        if (row.y < collectionsFlick.contentY)
            collectionsFlick.contentY = row.y
        else if (row.y + row.height > collectionsFlick.contentY + listHeight)
            collectionsFlick.contentY = row.y + row.height - listHeight
    }

    // What the window has under the popup's top, less everything in the popup but the list.
    readonly property real listRoom: {
        const windowHeight = parent?.Window.height ?? 0
        const top = visible && parent ? parent.mapToItem(null, 0, y).y : 0
        return windowHeight - top - Theme.layout.margin - topPadding - bottomPadding
               - heading.implicitHeight - footer.implicitHeight - 2 * content.spacing
    }
    // All the collections, or as many whole rows as fit.
    readonly property real listHeight: {
        const cap = Theme.collections.listMaxHeight
        const room = cap > 0 ? Math.min(cap, listRoom) : listRoom
        if (collectionRows.implicitHeight <= room)
            return collectionRows.implicitHeight
        const pitch = Theme.collections.rowHeight + collectionRows.spacing
        return Math.max(1, Math.floor((room + collectionRows.spacing) / pitch)) * pitch - collectionRows.spacing
    }

    // LATTIS_COLLECTION_MENU's "<id>" or "<id>/icon".
    property string screenshotMenu
    onScreenshotMenuChanged: Qt.callLater(openMenuForScreenshot)

    function openMenuForScreenshot() {
        const [id, what] = screenshotMenu.split("/")
        const row = collectionRepeater.itemAt(Library.collections.findIndex(c => c.id === id)) as CollectionRow
        if (!row)
            return
        row.menuRequested(row.width / 2, row.height / 2)
        if (what === "icon") {
            collectionMenu.wantsIcon = true
            collectionMenu.close()
        }
    }

    background: PopoverBackground {
        dense: true
        radius: Theme.filters.radius
        fill: Theme.filters.background
        fillEnd: Theme.filters.backgroundEnd
        direction: Theme.filters.gradientDirection
        borderColor: Theme.filters.border
        borderWidth: Theme.filters.borderWidth
    }

    component CollectionRow: AbstractButton {
        id: row
        property bool selected: false
        property string detail
        property string iconPath
        // A link in the footer: smaller, with no fill until the mouse is over it.
        property bool quiet: false
        readonly property color foreground: quiet ? (hovered ? Theme.collections.footerHoverText : Theme.collections.footerText)
                                            : selected ? Theme.collections.rowSelectedText : Theme.collections.rowText
        signal menuRequested(real x, real y)

        width: parent?.width ?? 0
        implicitHeight: quiet ? Theme.collections.footerHeight : Theme.collections.rowHeight
        leftPadding: quiet ? Theme.collections.footerPadding : Theme.layout.spacing
        rightPadding: leftPadding
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true

        PopoverPressDip { pressed: row.pressed }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: eventPoint => row.menuRequested(eventPoint.position.x, eventPoint.position.y)
        }
        Keys.onMenuPressed: row.menuRequested(row.width / 2, row.height)
        ToolTip.visible: hovered && nameLabel.truncated
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: row.text

        background: Rectangle {
            // A link's corners follow the card's, but don't turn square when the card's padding is the larger.
            radius: row.quiet ? Math.max(Theme.radius.small, Theme.filters.radius - Theme.filters.padding)
                              : Theme.collections.rowRadius
            color: row.selected ? Qt.alpha(Theme.collections.rowSelected,
                                           Theme.frost.enabled ? Theme.frost.selectedOpacity : 1)
                 : Theme.frost.enabled ? (row.hovered ? Qt.tint(Theme.frost.control, Theme.frost.controlHover)
                                          : row.quiet ? "transparent" : Theme.frost.control)
                 : row.hovered ? Theme.collections.rowHover
                 : row.quiet ? "transparent" : Theme.collections.rowBackground
        }
        contentItem: RowLayout {
            spacing: row.quiet ? Theme.collections.footerPadding : Theme.layout.spacing

            Icon {
                visible: row.iconPath !== ""
                path: row.iconPath
                size: row.quiet ? Theme.collections.footerIconSize : Theme.controls.iconSize
                color: row.foreground
            }
            Label {
                id: nameLabel
                Layout.fillWidth: true
                text: row.text
                elide: Text.ElideRight
                font.weight: row.selected ? Theme.font.onAccentWeight : Font.Normal
                font.pixelSize: row.quiet ? Theme.collections.footerFontSize : Theme.font.size
                color: row.foreground
            }
            Label {
                visible: row.detail !== ""
                text: row.detail
                font.weight: Theme.font.emphasisWeight
                color: row.selected ? Theme.collections.rowSelectedText : Theme.collections.rowCountColor
                opacity: row.selected ? 0.75 : 1
            }
        }
        PopoverFocusRing { radius: (row.background as Rectangle).radius - anchors.margins }
    }

    contentItem: ColumnLayout {
        id: content
        spacing: Theme.layout.spacing

        Keys.onEscapePressed: {
            root.close()
            root.closedByKey()
        }

        PopoverHeading {
            id: heading
            title: qsTr("Collections")
        }
        Flickable {
            id: collectionsFlick
            visible: Library.collections.length > 0
            Layout.fillWidth: true
            Layout.margins: -root.ringRoom
            Layout.preferredHeight: root.listHeight + 2 * root.ringRoom
            contentHeight: collectionRows.implicitHeight + 2 * root.ringRoom
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            ScrollBar.vertical: SettingsScrollBar {
                id: scrollBar
                thin: true
                trackless: true
                topPadding: root.ringRoom
                bottomPadding: root.ringRoom
                rightPadding: root.ringRoom
            }

            Grid {
                id: collectionRows
                x: root.ringRoom
                y: root.ringRoom
                width: collectionsFlick.width - 2 * root.ringRoom - (scrollBar.shown ? scrollBar.reserve : 0)
                columns: 2
                spacing: Theme.collections.rowSpacing

                Repeater {
                    id: collectionRepeater
                    model: Library.collections

                    CollectionRow {
                        required property var modelData
                        width: (collectionRows.width - collectionRows.spacing) / 2
                        iconPath: Icons.forCollection(modelData.icon)
                        text: modelData.name
                        detail: modelData.count
                        onVisualFocusChanged: if (visualFocus) root.reveal(this)
                        selected: Library.collectionId === modelData.id
                        onClicked: Library.openCollection(modelData.id)
                        onMenuRequested: (x, y) => {
                            collectionMenu.collection = modelData
                            collectionMenu.at = mapToItem(content, x, y)
                            collectionMenu.popup(this, x, y)
                        }
                    }
                }
            }
        }
        ColumnLayout {
            id: footer
            Layout.fillWidth: true
            spacing: Theme.collections.footerPadding

            Rectangle {
                visible: Library.collections.length > 0
                Layout.fillWidth: true
                implicitHeight: Theme.layout.hairlineWidth
                color: Theme.palette.border
            }
            RowLayout {
                spacing: Theme.layout.spacing

                CollectionRow {
                    quiet: true
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    iconPath: Icons.add
                    text: qsTr("New collection")
                    onClicked: root.collectionDialogRequested("new", "")
                }
                Item { Layout.fillWidth: true }
                CollectionRow {
                    quiet: true
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    visible: Library.steam.found
                    iconPath: Icons.steamLine
                    text: qsTr("Import from Steam")
                    onClicked: root.steamImportRequested()
                }
            }
        }

        SettingsMenu {
            id: collectionMenu
            property var collection: ({})
            property point at
            property bool wantsIcon: false
            atPointer: true
            // Once closed, not on the click: the menu hands the focus back as it goes, which would
            // take it from the picker.
            onClosed: {
                if (!wantsIcon)
                    return
                wantsIcon = false
                iconPicker.collection = collection
                iconPicker.x = at.x
                iconPicker.y = at.y
                iconPicker.open()
            }

            SettingsMenuItem {
                iconPath: Icons.gear
                text: qsTr("Edit")
                onTriggered: root.collectionDialogRequested("edit", collectionMenu.collection.id)
            }
            SettingsMenuItem {
                readonly property bool pinned: (collectionMenu.collection.pinRail ?? 0) > 0
                iconPath: pinned ? Icons.pinOffLine : Icons.pinLine
                text: pinned ? qsTr("Unpin from rail") : qsTr("Pin to rail")
                onTriggered: {
                    const error = Library.setCollectionRailPin(collectionMenu.collection.id, !pinned)
                    if (error !== "")
                        root.failed(pinned ? qsTr("Couldn't unpin the collection") : qsTr("Couldn't pin the collection"), error)
                }
            }
            SettingsMenuItem {
                iconPath: Icons.forCollection(collectionMenu.collection.icon ?? "")
                text: qsTr("Icon")
                onTriggered: collectionMenu.wantsIcon = true
            }
            SettingsMenuSeparator {}
            SettingsMenuItem {
                iconPath: Icons.deleteBin6Line
                text: qsTr("Delete")
                danger: true
                onTriggered: root.collectionDeleted(collectionMenu.collection.id)
            }
        }

        // Outside the rows, which are rebuilt when the icon changes.
        CollectionIconPicker {
            id: iconPicker
            onFailed: (title, error) => root.failed(title, error)
            onClosed: if (root.visible) root.forceActiveFocus(Qt.PopupFocusReason)
        }
    }
}
