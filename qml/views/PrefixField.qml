pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
EditorField {
    id: root

    required property var editor
    required property string proton
    required property string launchOptions

    // The folder picked in this edit: {folder ("" = Steam's), kind, source, warnings, foreign, made}; null
    // while nothing was picked. kind: "new", "existing", "inside", "copy" and "asis" (a Wine prefix), "reset".
    property var pending: null
    property string refusal
    property var wineFound: ({}) // the Wine prefix the dialog asks about
    // The pick other games use already, while "Share this prefix?" asks about it: {next, sharing}.
    property var asked: ({})
    readonly property bool adding: editor.adding
    // A game run with umu-launcher has no Steam folder: without a chosen one, its first launch picks one.
    readonly property bool umu: editor.umuGame
    readonly property string saved: editor.game.prefixDir ?? ""
    readonly property string title: editor.titleField.text.trim()
    // What a game added now gets from the default prefixes folder, until a folder is picked here.
    readonly property string suggested: adding && pending === null && !Library.setsPrefix(launchOptions)
                                        ? Library.newPrefixFolder(title) : ""
    readonly property string folder: pending === null ? (adding ? suggested : saved)
        : pending.kind === "copy" ? Library.wineCopyTarget(pending.source, title) : pending.folder
    // Saving has something to do first: a Wine prefix to copy or link, or another folder for a game that
    // may have a prefix.
    readonly property bool needsSteps: pending !== null && (pending.kind === "copy" || pending.kind === "asis"
                                                            || !adding && folder !== saved)

    property int revision: 0
    readonly property var info: {
        void revision
        return editor.isOpen && visible ? Library.prefixInfo(adding ? "" : (editor.game.id ?? ""), folder) : ({})
    }
    readonly property bool there: info.there ?? false
    readonly property string editedId: adding ? "" : (editor.game.id ?? "")
    // A copy about to be made is nobody else's.
    readonly property var sharing: {
        void revision
        return editor.isOpen && visible && folder !== "" && pending?.kind !== "copy"
               ? Library.prefixSharing(editedId, folder, proton) : ({})
    }
    readonly property bool shared: (sharing.names?.length ?? 0) > 0

    readonly property var warnings: {
        const own = ownWarnings
        const other = sharing.warning ?? ""
        return other === "" || (pending?.versionWarned ?? false) ? own : own.concat([other])
    }
    readonly property var ownWarnings: {
        if (pending !== null)
            return folder === "" ? [] : pending.warnings
        if (folder === "" || info.path === undefined)
            return []
        if (!info.available)
            return [qsTr("The prefix folder isn't available. Connect its drive, or choose another folder.")]
        if (!adding && !info.there)
            return [qsTr("The folder isn't there. Lattis makes it before the next launch, and Proton starts a new prefix in it.")]
        return info.warnings
    }
    readonly property string note: {
        if (warnings.length > 0 || folder === "")
            return ""
        if (pending === null)
            return suggested !== "" ? qsTr("From the default prefixes folder. It follows the title until the game is added.") : ""
        switch (pending.kind) {
        case "new":
            return adding ? qsTr("A new prefix. Lattis makes the folder when you add the game, and Proton fills it at the first launch.")
                          : qsTr("A new prefix. Lattis makes the folder when you save, and Proton fills it at the first launch.")
        case "existing": return qsTr("An existing prefix, used as it is.")
        case "inside": return qsTr("Using the prefix that holds the folder you picked.")
        case "copy":
            return (adding ? qsTr("A copy of %1 is made when you add the game.")
                           : qsTr("A copy of %1 is made when you save.")).arg(pending.source)
        case "asis":
            return adding ? qsTr("A Wine prefix, used as it is. Lattis adds the links Proton needs when you add the game.")
                          : qsTr("A Wine prefix, used as it is. Lattis adds the links Proton needs when you save.")
        }
        return ""
    }

    // As PathField.keep(), and false too when pick() refuses the folder or asks about it.
    function keep() {
        const typed = box.editing && box.text !== box.editPath
        if (!box.keep())
            return false
        return !typed || (refusal === "" && !wineDialog.active && !shareDialog.active)
    }

    function clear() {
        box.revert()
        pending = null
        refusal = ""
    }

    // The copy that was made is the folder from here on.
    function settle(made) {
        pending = { folder: made, kind: "existing", warnings: [], foreign: false, made: made }
    }

    function pick(path) {
        refusal = ""
        if (Library.setsPrefix(launchOptions)) {
            refusal = qsTr("Remove STEAM_COMPAT_DATA_PATH from the launch options first")
            return
        }
        const found = Library.checkPrefix(path, proton)
        if (found.problem !== "") {
            refusal = found.problem
            return
        }
        if (!adding && found.folder === saved) {
            pending = null
            return
        }
        if (found.wine) {
            wineFound = found
            wineDialog.active = true
            return
        }
        const existing = found.content === "prefix"
        offer({ folder: found.folder, kind: found.inside ? "inside" : existing ? "existing" : "new",
                warnings: found.warnings, versionWarned: found.versionWarned, foreign: existing && !found.made })
    }

    // A folder other games use is taken only once the user has been told whose it is.
    function offer(next) {
        const others = Library.prefixSharing(editedId, next.folder, proton)
        if (others.names.length === 0) {
            pending = next
            return
        }
        asked = { next: next, sharing: others }
        shareDialog.active = true
    }

    function chooseWineForScreenshot(kind) {
        (wineDialog.item as PrefixWineDialog)?.choose(kind)
    }

    function chooseWine(found, kind) {
        refusal = ""
        if (kind === "copy")
            pending = { folder: "", kind: kind, source: found.folder, warnings: [], foreign: false }
        else
            offer({ folder: found.folder, kind: kind, source: found.folder, warnings: found.warnings,
                    versionWarned: found.versionWarned, foreign: !found.made })
    }

    function shareForScreenshot() {
        (shareDialog.item as PrefixShareDialog)?.share()
    }

    function useSteamFolder() {
        refusal = ""
        pending = !adding && saved === "" ? null : { folder: "", kind: "reset", warnings: [], foreign: false }
    }

    // In the current folder's parent, else the default prefixes folder, else home.
    function browse() {
        const path = folder === "" ? "" : (info.path ?? "")
        folderDialog.startFolder = path !== "" ? path.slice(0, path.lastIndexOf("/"))
                                               : Library.prefixFolderState(Library.steam.prefixFolder).path
        folderDialog.active = true
    }

    // The warning about another Proton goes by the version chosen now.
    onProtonChanged: {
        if (pending === null || pending.folder === "" || pending.kind === "copy" || proton === "")
            return
        const found = Library.checkPrefix(pending.folder, proton)
        if (found.problem === "")
            pending = Object.assign({}, pending, { warnings: found.warnings, versionWarned: found.versionWarned })
    }

    label: qsTr("Prefix")
    help: qsTr("The folder with the Windows system Proton runs this game in. The game's saves and settings live in it.")

    Connections {
        target: Library
        enabled: root.editor.isOpen
        function onGamesChanged() { root.revision++ }
    }

    PathField {
        id: box
        editable: true
        mayBeMissing: true
        onCommitted: path => root.pick(path)
        Layout.fillWidth: true
        Layout.minimumHeight: Theme.controls.inputHeight
        path: root.folder === "" ? "" : (root.info.path ?? "")
        missingText: root.umu ? qsTr("umu's own folder") : qsTr("Steam's folder")
        missingColor: Theme.gameEditor.hintColor
        fontSize: Theme.gameEditor.pathFontSize
        onCopied: root.editor.message(qsTr("Copied"))

        SettingsButton {
            visible: !root.adding
            iconPath: Icons.folder
            unavailable: !root.there
            tip: root.there ? qsTr("Open the prefix folder")
                 : root.folder === "" ? (root.umu ? qsTr("It is made at the first launch") : qsTr("Steam makes it at the first launch"))
                 : qsTr("The folder isn't there")
            onClicked: {
                if (unavailable)
                    return
                const error = GameRunner.openPath(root.info.path)
                if (error !== "")
                    root.editor.failed(qsTr("Couldn't open the folder"), error)
            }
        }
        SettingsButton {
            iconPath: Icons.editLine
            tip: qsTr("Change the prefix folder")
            onClicked: root.browse()
        }
        SettingsButton {
            visible: root.folder !== ""
            iconPath: Icons.undo
            tip: root.umu ? qsTr("Use umu's own folder") : qsTr("Use Steam's folder")
            onClicked: root.useSteamFolder()
        }
    }

    EditorHint {
        open: root.refusal !== ""
        color: Theme.gameEditor.warningColor
        text: root.refusal
    }
    EditorHint {
        open: access.visible
        color: Theme.gameEditor.warningColor
        textFormat: Text.PlainText
        text: root.info.accessText ?? ""
    }
    CommandField {
        id: access
        visible: command !== ""
        command: root.folder === "" ? "" : (root.info.accessCommand ?? "")
    }
    Repeater {
        model: root.warnings

        EditorHint {
            required property string modelData
            color: Theme.gameEditor.warningColor
            // A prefix's `version` file is in them.
            textFormat: Text.PlainText
            text: modelData
        }
    }
    EditorHint {
        open: root.note !== ""
        text: root.note
    }
    EditorHint {
        open: root.shared
        textFormat: Text.PlainText
        text: qsTr("Shared with %1.").arg(root.sharing.listed ?? "")
    }
    EditorHint {
        open: root.folder !== "" && (root.pending?.foreign ?? false)
        text: qsTr("Other launchers can use it by turns, with the same Proton version, never at the same time.")
    }

    LazyFolderDialog {
        id: folderDialog
        visible: false
        title: qsTr("Choose the Wine prefix folder")
        onPicked: path => root.pick(path)
    }

    Loader {
        id: wineDialog
        visible: false
        active: false
        sourceComponent: PrefixWineDialog {
            adding: root.adding
            found: root.wineFound
            target: Library.wineCopyTarget(root.wineFound.folder, root.title)
            onChosen: (picked, kind) => root.chooseWine(picked, kind)
            onClosed: wineDialog.active = false
            Component.onCompleted: open()
        }
    }

    Loader {
        id: shareDialog
        visible: false
        active: false
        sourceComponent: PrefixShareDialog {
            folder: root.asked.next?.folder ?? ""
            sharing: root.asked.sharing ?? ({})
            onShared: root.pending = root.asked.next
            onClosed: shareDialog.active = false
            Component.onCompleted: open()
        }
    }
}
