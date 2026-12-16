pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: true
    size: "medium"
    title: editing ? qsTr("Edit mod manager") : qsTr("Add mod manager")

    property string editId: ""
    property var linkable: []
    property var checked: ({})
    property var tools: []
    property string runner: "steam"
    property var shortcut: null

    readonly property bool editing: editId !== ""
    readonly property bool adopting: !editing && shortcut !== null
    readonly property string exe: exeField.text.trim()
    readonly property bool proton: exe.toLowerCase().endsWith(".exe")
    readonly property var linked: linkable.filter(g => checked[g.id])
    readonly property var prefixGames: linked.filter(g => g.platform === "steam" || g.platform === "proton"
                                                          || (g.platform === "epic" && epicInfo[g.id]?.shareable === true))
    readonly property bool canChoosePrefix: proton && !adopting && prefixGames.length === 1
    readonly property bool sharesPrefix: canChoosePrefix && prefixChoice.currentIndex === 0
    readonly property bool sharesEpicPrefix: sharesPrefix && prefixGames[0].platform === "epic"
    readonly property bool sharesDefaultPrefix: sharesEpicPrefix && epicInfo[prefixGames[0].id]?.sharedDefault === true
    // A Flatpak Heroic's Wine builds run inside its sandbox, so an Epic game under it lends nothing.
    readonly property bool flatpakEpicLinked: proton && !adopting && !canChoosePrefix
                                              && linked.some(g => g.platform === "epic" && epicInfo[g.id]?.flatpak === true)
    readonly property bool canSave: nameField.text.trim() !== "" && exe !== ""
    readonly property bool protonChoiceShown: proton && !adopting && !sharesPrefix
    readonly property string programHint: {
        if (exe === "")
            return ""
        if (adopting)
            return runner === "umu" ? qsTr("It keeps its launch options, Proton version and Wine prefix, and runs with umu-launcher.")
                                    : qsTr("It keeps its Steam shortcut: launch options, Proton version and Wine prefix stay as they are.")
        if (sharesEpicPrefix)
            return qsTr("Runs the way Heroic runs the game, with no Steam shortcut.")
        if (!proton)
            return ""
        return runner === "umu" ? qsTr("Runs through Proton with umu-launcher.")
             : runner === "steam" ? qsTr("Runs through Proton as a Steam shortcut.")
                                  : qsTr("Install umu-launcher to run it.")
    }
    readonly property string prefixHint: !canChoosePrefix ? ""
        : sharesPrefix ? qsTr("It runs in %1's Wine prefix, so it sees the game's registry and saves.").arg(prefixGames[0].title)
                       : qsTr("It gets a Wine prefix of its own.")

    // The Updates card (EditorUpdatesCard, shared with Properties) reads these. A manager not saved yet is "new".
    readonly property bool dialogOpened: opened
    readonly property var manager: editing ? Library.modManagers.find(m => m.id === editId) : undefined
    readonly property var updEmbedded: exe === "" ? ({}) : Library.appImageSource(exe)
    readonly property bool appImage: updEmbedded.appImage === true
    readonly property string updId: "mod-manager:" + (editing ? editId : "new")
    readonly property string updTitle: nameField.text.trim() !== "" ? nameField.text.trim() : exe
    readonly property bool updManager: true
    readonly property bool updCanInstall: editing
    readonly property string exeShown: PathInput.check(exe, "file", true).path ?? exe
    readonly property bool updOwn: (manager?.updateSource ?? "") !== ""
    readonly property var updBase: updOwn ? { source: manager.updateSource, asset: manager.updateAsset ?? "",
                                              pre: manager.updatePrereleases ?? false }
        : { source: updEmbedded.source ?? "", asset: updEmbedded.asset ?? "", pre: updEmbedded.prereleases ?? false }
    property string updSource: ""
    property string updAsset: ""
    property bool updPre: false
    // "Use the AppImage's" was clicked while the manager has its own keys: Save removes them.
    property bool updReset: false
    // What Check now was last asked with, so an answer isn't shown for fields edited since.
    property string updCheckedWith: ""
    readonly property string updKey: updSource.trim() + "|" + updAsset.trim() + "|" + updPre
    readonly property bool updDirty: updSource.trim() !== updBase.source || updAsset.trim() !== updBase.asset
                                     || updPre !== updBase.pre
    readonly property bool updFromAppImage: appImage && !updDirty && !updOwn && updBase.source !== ""
                                            || appImage && updReset
    readonly property bool updCanUseEmbedded: appImage && (updEmbedded.source ?? "") !== ""
                                              && (updOwn || updDirty) && !updReset
    onUpdBaseChanged: loadUpdateFields()

    function loadUpdateFields() {
        updSource = updBase.source
        updAsset = updBase.asset
        updPre = updBase.pre
        updReset = false
        updCheckedWith = ""
    }

    function useEmbeddedSource() {
        updSource = updEmbedded.source
        updAsset = updEmbedded.asset
        updPre = updEmbedded.prereleases
        updReset = updOwn
    }

    // `gameId`: the first game it is linked to; empty with none.
    signal saved(string name, string gameId)

    // Heroic's files are read for the Epic games ticked, when they are ticked.
    property var epicInfo: ({})

    function readEpicInfo(ids) {
        const info = Object.assign({}, epicInfo)
        let added = false
        for (const id of ids) {
            if (info[id] === undefined && linkable.some(g => g.id === id && g.platform === "epic")) {
                info[id] = Library.epicPrefixInfo(id)
                added = true
            }
        }
        if (added)
            epicInfo = info
    }

    function setLinked(id, on) {
        if (on)
            readEpicInfo([id])
        const c = Object.assign({}, checked)
        c[id] = on
        checked = c
    }

    function setLinkedMany(ids, on) {
        if (on)
            readEpicInfo(ids)
        const c = Object.assign({}, checked)
        for (const id of ids)
            c[id] = on
        checked = c
    }

    function useShortcut(s) {
        shortcut = s
        nameField.text = s.name
        exeField.text = s.exe
    }

    function openFor(manager, gameIds) {
        const choices = Library.modManagerChoices(manager ? manager.id : "")
        tools = choices.tools
        runner = choices.runner
        linkable = Library.linkableGames()
        editId = manager ? manager.id : ""
        nameField.text = manager ? manager.name : ""
        exeField.text = manager ? manager.exe : ""
        startField.text = manager ? manager.startDir : ""
        optionsField.text = manager ? manager.launchOptions : ""
        const c = {}
        for (const g of manager ? manager.games : (gameIds ?? []))
            c[typeof g === "string" ? g : g.id] = true
        epicInfo = ({})
        readEpicInfo(Object.keys(c))
        checked = c
        prefixChoice.currentIndex = manager && manager.prefix === "own" ? 1 : 0
        protonChoice.currentIndex = Math.max(0, tools.findIndex(t => t.name === (manager?.protonTool ?? "")))
        shortcut = null
        loadUpdateFields()
        gameList.clearSearch()
        error.text = ""
        open()
        nameField.forceActiveFocus()
    }

    function save() {
        if (!canSave)
            return
        if (adopting) {
            const ids = linked.map(g => g.id)
            error.text = Library.addSteamShortcutAsModManager(shortcut.appId, ids)
            if (error.text === "") {
                close()
                saved(shortcut.name, ids[0] ?? "")
            }
            return
        }
        const values = {
            name: nameField.text.trim(),
            exe: exe,
            start_dir: startField.text.trim(),
            launch_options: optionsField.text.trim(),
            games: Object.keys(checked).filter(id => checked[id] && linkable.some(g => g.id === id)),
            prefix: canChoosePrefix ? (prefixChoice.currentIndex === 0 ? "game" : "own") : "",
            proton: proton && !sharesPrefix ? tools[protonChoice.currentIndex]?.name ?? "" : ""
        }
        if (appImage && updReset) {
            values.update_source = null
            values.update_asset = null
            values.update_prereleases = null
        } else if (appImage && updDirty) {
            values.update_source = updSource.trim()
            values.update_asset = updAsset.trim()
            values.update_prereleases = updPre ? true : null
        }
        if (editing) {
            error.text = Library.setModManagerValues(editId, values)
        } else {
            for (const key of Object.keys(values)) {
                if (values[key] === "" || values[key] === null)
                    delete values[key]
            }
            error.text = Library.addModManager(values).error ?? ""
        }
        if (error.text === "") {
            close()
            saved(values.name, (values.games ?? [])[0] ?? "")
        }
    }

    // The typed source stands in for the saved one only while the dialog is open.
    onClosed: if (updatesCard.item) Installer.forgetGameSource(updId)

    width: Math.min(Theme.settingsWindow.pickerWidth, parent.width - 2 * Theme.gameEditor.padding)
    height: Math.min(implicitHeight, parent.height - 2 * Theme.gameEditor.padding)

    component Hint: DialogHint {
        indented: false
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
    }

    component Divider: SettingsDivider {
        Layout.leftMargin: -Theme.gameEditor.cardPadding
        Layout.rightMargin: -Theme.gameEditor.cardPadding
    }

    Flickable {
        id: flick
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: form.implicitHeight
        // The bar sits in the dialog's side padding, centered between the cards and the dialog's edge.
        readonly property real gap: Theme.gameEditor.padding + 2 * Theme.layout.spacing
        readonly property real barSpace: (gap + bar.thickness) / 2
        Layout.rightMargin: gap - Theme.gameEditor.padding - barSpace
        clip: true
        contentHeight: form.implicitHeight
        implicitHeight: form.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: SettingsScrollBar { id: bar; topPadding: programCard.cardTop }

        ColumnLayout {
            id: form
            width: flick.width - flick.barSpace
            spacing: Theme.gameEditor.cardSpacing

            EditorCard {
                id: programCard
                title: qsTr("Program")

                EditorField {
                    label: qsTr("Name")
                    SettingsTextField {
                        id: nameField
                        enabled: !root.adopting
                        Layout.fillWidth: true
                        implicitHeight: Theme.controls.inputHeight
                        placeholderText: qsTr("e.g. Mod Organizer 2")
                        onAccepted: root.save()
                    }
                }

                EditorField {
                    label: qsTr("Program")
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.controls.controlSpacing
                        SettingsTextField {
                            id: exeField
                            Layout.fillWidth: true
                            implicitHeight: Theme.controls.inputHeight
                            placeholderText: qsTr("A .exe, a script, an AppImage or a Flatpak app id")
                            onTextEdited: root.shortcut = null
                        }
                        SettingsButton {
                            text: qsTr("Browse")
                            onClicked: programDialog.active = true
                            Loader {
                                id: programDialog
                                active: false
                                sourceComponent: ProgramDialog {
                                    title: qsTr("Choose the mod manager's program")
                                    onPicked: path => {
                                        root.shortcut = null
                                        exeField.text = path
                                    }
                                    onClosed: programDialog.active = false
                                }
                            }
                        }
                        SettingsButton {
                            visible: !root.editing
                            text: qsTr("From Steam")
                            tip: qsTr("Use a non-Steam game Steam already has")
                            onClicked: {
                                shortcutPicker.active = true
                                shortcutPicker.item.openFresh()
                            }
                            Loader {
                                id: shortcutPicker
                                active: false
                                sourceComponent: ShortcutPicker {
                                    choosing: true
                                    onChoice: s => root.useShortcut(s)
                                }
                            }
                        }
                    }
                    Hint {
                        visible: text !== ""
                        text: root.programHint
                    }
                }
            }

            EditorCard {
                title: qsTr("Games it mods")
                actions: Label {
                    text: gameList.countText
                    color: Theme.collections.checklistCountColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }

                CheckList {
                    id: gameList
                    Layout.fillWidth: true
                    countOutside: true
                    noun: qsTr("%n game(s)", "", root.linkable.length)
                    withSelectAll: true
                    thinBar: true
                    emptyText: qsTr("No Steam, Epic, Proton or Linux games yet")
                    maxListHeight: 5 * Theme.collections.checklistRowHeight
                    hint: qsTr("Emulated games can't be linked.")
                    model: root.linkable.map(g => ({ id: g.id, title: g.title, info: g.platformName }))
                    ticked: root.linkable.filter(g => root.checked[g.id]).map(g => g.id)
                    onToggled: id => root.setLinked(id, !root.checked[id])
                    onToggledMany: (ids, on) => root.setLinkedMany(ids, on)
                }
                Hint {
                    visible: root.flatpakEpicLinked
                    text: qsTr("With Heroic's Flatpak, a manager gets a prefix of its own.")
                }
            }

            EditorCard {
                visible: !root.adopting
                title: qsTr("Launch")

                SettingsLabeledRow {
                    visible: root.canChoosePrefix
                    label: qsTr("Prefix")
                    SettingsComboBox {
                        id: prefixChoice
                        model: [qsTr("The game's prefix"), qsTr("Its own prefix")]
                        ToolTip.visible: hovered
                        ToolTip.delay: Theme.tooltip.delay
                        ToolTip.text: root.prefixHint
                    }
                }
                Hint {
                    visible: root.sharesDefaultPrefix
                    text: qsTr("This prefix is shared by the games in Heroic that have no prefix of their own.")
                }
                Divider { visible: root.canChoosePrefix }

                SettingsLabeledRow {
                    visible: root.protonChoiceShown
                    label: qsTr("Proton version")
                    SettingsComboBox {
                        id: protonChoice
                        model: root.tools.map(t => t.displayName)
                    }
                }
                Divider { visible: root.protonChoiceShown }

                EditorField {
                    label: qsTr("Launch options")
                    SettingsTextField {
                        id: optionsField
                        Layout.fillWidth: true
                        implicitHeight: Theme.controls.inputHeight
                        placeholderText: qsTr("Arguments, or VAR=value %command% for a Proton program")
                        font.family: Theme.font.monoFamily
                    }
                }
                Divider {}
                EditorField {
                    label: qsTr("Start folder")
                    SettingsTextField {
                        id: startField
                        Layout.fillWidth: true
                        implicitHeight: Theme.controls.inputHeight
                        placeholderText: qsTr("The program's folder")
                    }
                }
            }

            Loader {
                id: updatesCard
                Layout.fillWidth: true
                active: root.appImage && !root.adopting
                sourceComponent: EditorUpdatesCard { editor: root }
            }

            Label {
                id: error
                visible: text !== ""
                Layout.fillWidth: true
                color: Theme.controls.problemsText
                wrapMode: Text.WordWrap
            }
        }
    }

    footer: [
        SettingsButton { text: qsTr("Cancel"); onClicked: root.close() },
        SettingsButton {
            primary: true
            text: root.editing ? qsTr("Save") : qsTr("Add")
            enabled: root.canSave
            onClicked: root.save()
        }
    ]
}
