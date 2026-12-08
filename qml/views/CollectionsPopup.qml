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
        signal menuRequested(real x, real y)

        width: parent?.width ?? 0
        implicitHeight: Theme.collections.rowHeight
        leftPadding: Theme.layout.spacing
        rightPadding: Theme.layout.spacing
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
            radius: Theme.collections.rowRadius
            color: row.selected ? Theme.collections.rowSelected
                 : row.hovered ? Theme.collections.rowHover : Theme.collections.rowBackground
        }
        contentItem: RowLayout {
            spacing: Theme.layout.spacing

            Icon {
                visible: row.iconPath !== ""
                path: row.iconPath
                size: Theme.controls.iconSize
                color: row.selected ? Theme.collections.rowSelectedText : Theme.collections.rowText
            }
            Label {
                id: nameLabel
                Layout.fillWidth: true
                text: row.text
                elide: Text.ElideRight
                font.weight: row.selected ? Theme.font.onAccentWeight : Font.Normal
                color: row.selected ? Theme.collections.rowSelectedText : Theme.collections.rowText
            }
            Label {
                text: row.detail
                font.weight: Theme.font.emphasisWeight
                color: row.selected ? Theme.collections.rowSelectedText : Theme.collections.rowCountColor
                opacity: row.selected ? 0.75 : 1
            }
        }
        PopoverFocusRing {}
    }

    contentItem: ColumnLayout {
        id: content
        spacing: Theme.layout.spacing

        Keys.onEscapePressed: {
            root.close()
            root.closedByKey()
        }

        PopoverHeading { title: qsTr("Collections") }
        Flickable {
            id: collectionsFlick
            visible: Library.collections.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(collectionRows.implicitHeight, Theme.collections.listMaxHeight)
            contentHeight: collectionRows.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height

            Grid {
                id: collectionRows
                width: collectionsFlick.width
                columns: 2
                spacing: Theme.collections.rowSpacing

                Repeater {
                    id: collectionRepeater
                    model: Library.collections

                    CollectionRow {
                        required property var modelData
                        width: (collectionRows.width - collectionRows.spacing) / 2
                        text: modelData.name
                        detail: modelData.count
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
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            CollectionRow {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                iconPath: Icons.add
                text: qsTr("New collection")
                onClicked: root.collectionDialogRequested("new", "")
            }
            CollectionRow {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: Library.steam.found
                iconPath: Icons.steamLine
                text: qsTr("Import from Steam")
                onClicked: root.steamImportRequested()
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
                readonly property bool pinned: collectionMenu.collection.pinToolbar ?? false
                iconPath: pinned ? Icons.pinOffLine : Icons.pinLine
                text: pinned ? qsTr("Unpin from toolbar") : qsTr("Pin to toolbar")
                onTriggered: {
                    const id = collectionMenu.collection.id
                    let error = pinned ? "" : General.moveToolbarPinLast(id)
                    if (error === "")
                        error = Library.setCollectionToolbarPin(id, !pinned)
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
