pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Item {
    id: root

    property var art: ({})
    property var artFrom: ({})
    property var pending: ({})
    // A Windows game's program: the icon cell then offers its icon. programMissing is the one that had none.
    property string programExe
    property string programMissing

    function useProgramIcon() {
        const file = Library.programIconFile(programExe)
        if (file === "")
            programMissing = programExe
        else
            set("icon", file)
    }

    function reset(urls, from) {
        art = urls
        artFrom = from ?? {}
        pending = {}
    }

    function shown(kind) {
        return pending[kind] !== undefined ? pending[kind] : (art[kind] ?? "")
    }

    function set(kind, file) {
        const p = Object.assign({}, pending)
        p[kind] = file
        pending = p
    }

    function unset(kind) {
        const p = Object.assign({}, pending)
        delete p[kind]
        pending = p
    }

    function picked() {
        const out = {}
        for (const kind of Object.keys(pending)) {
            if (pending[kind] !== "")
                out[kind] = pending[kind]
        }
        return out
    }

    function apply(id) {
        const errors = []
        for (const kind of Object.keys(pending)) {
            const e = pending[kind] === "" ? Library.removeArt(id, kind) : Library.setArt(id, kind, pending[kind])
            if (e !== "")
                errors.push(e)
        }
        return errors
    }

    readonly property real header: geo.header

    implicitHeight: geo.implicitHeight

    ArtGeometry {
        id: geo
        width: root.width
    }

    ArtCell {
        kind: "hero"
        name: qsTr("Hero")
        previewWidth: geo.leftWidth
        previewHeight: geo.heroHeight
    }
    ArtCell {
        x: geo.leftWidth + geo.spacing
        kind: "cover"
        name: qsTr("Cover")
        previewWidth: geo.coverWidth
        previewHeight: geo.coverHeight
    }
    ArtCell {
        y: geo.rowY
        kind: "logo"
        name: qsTr("Logo")
        previewWidth: geo.logoWidth
        previewHeight: geo.smallHeight
    }
    ArtCell {
        x: geo.logoWidth + geo.spacing
        y: geo.rowY
        kind: "icon"
        name: qsTr("Icon")
        previewWidth: geo.smallHeight * geo.iconAspect
        previewHeight: geo.smallHeight
    }

    Loader {
        id: picker
        property string kind
        active: false
        sourceComponent: ImageFileDialog {
            title: qsTr("Choose art")
            onPicked: file => root.set(picker.kind, file)
            onClosed: picker.active = false
        }
    }

    component ArtCell: Item {
        id: cell

        property string kind
        property string name
        property real previewWidth
        property real previewHeight
        readonly property string source: root.shown(kind)

        width: previewWidth
        height: root.header + previewHeight

        Label {
            text: cell.name
            color: Theme.gameEditor.labelColor
        }
        Item {
            id: preview
            y: root.header
            width: cell.previewWidth
            height: cell.previewHeight

            HoverHandler { id: hover }

            ArtThumb {
                anchors.fill: parent
                cornerRadius: Theme.radius.small
                // Logos and icons are cut out on transparency; cropping would lose their edges.
                fillMode: cell.kind === "logo" || cell.kind === "icon" ? Image.PreserveAspectFit : Image.PreserveAspectCrop
                source: cell.source
            }
            Label {
                anchors.centerIn: parent
                width: parent.width - Theme.layout.spacing * 2
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                visible: cell.source === "" && !hover.hovered
                text: root.artFrom[cell.kind] !== undefined ? qsTr("From %1").arg(root.artFrom[cell.kind]) : qsTr("None")
                color: Theme.gameEditor.hintColor
            }
            Rectangle {
                anchors.fill: parent
                opacity: hover.hovered ? 1 : 0
                visible: opacity > 0
                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                radius: Theme.radius.small
                color: Theme.gameEditor.artHoverOverlay
                Icon {
                    anchors.centerIn: parent
                    path: Icons.folderImageLine
                    size: Theme.controls.iconSize * 1.5
                    color: Theme.gameEditor.artHoverIcon
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    picker.kind = cell.kind
                    picker.active = true
                }
                ToolTip.visible: hover.hovered && !remove.pointedAt
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: qsTr("Pick an image file for the %1").arg(cell.name.toLowerCase())
            }
            IconButton {
                id: programIcon
                readonly property bool none: root.programMissing === root.programExe
                anchors.top: parent.top
                // The top right corner, and beside the remove button once there is an icon to remove.
                anchors.right: cell.source !== "" ? remove.left : parent.right
                anchors.margins: Theme.layout.spacing / 2
                implicitWidth: remove.implicitWidth
                implicitHeight: implicitWidth
                iconSize: Theme.controls.iconSize
                radius: Theme.radius.tiny
                fill: programHover.hovered ? Theme.gameEditor.artProgramHoverBackground : Qt.alpha(Theme.gameEditor.artProgramHoverBackground, 0)
                fillEnd: programHover.hovered ? Theme.gameEditor.artProgramHoverBackground : Qt.alpha(Theme.gameEditor.artProgramHoverBackground, 0)
                border.width: 0
                iconColor: Theme.gameEditor.artRemoveIcon
                opacity: cell.kind === "icon" && root.programExe !== "" && hover.hovered ? (none ? 0.45 : 1) : 0
                visible: opacity > 0
                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                icon: Icons.packageBox
                tip: none ? qsTr("The program has no icon") : qsTr("Use the program's icon")
                onClicked: root.useProgramIcon()
                HoverHandler { id: programHover }
            }
            IconButton {
                id: remove
                readonly property bool pointedAt: removeHover.hovered
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: Theme.layout.spacing / 2
                implicitWidth: Theme.controls.iconSize + Theme.layout.spacing
                implicitHeight: implicitWidth
                iconSize: Theme.controls.iconSize
                radius: Theme.radius.tiny
                fill: removeHover.hovered ? Theme.gameEditor.artRemoveHoverBackground : Qt.alpha(Theme.gameEditor.artRemoveHoverBackground, 0)
                fillEnd: removeHover.hovered ? Theme.gameEditor.artRemoveHoverBackground : Qt.alpha(Theme.gameEditor.artRemoveHoverBackground, 0)
                border.width: 0
                iconColor: Theme.gameEditor.artRemoveIcon
                opacity: cell.source !== "" && hover.hovered ? 1 : 0
                visible: opacity > 0
                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                icon: Icons.close
                tip: qsTr("Remove the %1").arg(cell.name.toLowerCase())
                onClicked: root.set(cell.kind, "")
                HoverHandler { id: removeHover }
            }
        }
    }
}
