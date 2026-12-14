pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Install <game>": the title, how it runs, where the game goes. Adds the game from its installer; Main starts the
// installer. Loaded on first use.
AppDialog {
    id: root

    property var info: ({})
    property string runWith: "steam"
    // "" = the default: [steam] install_folder/<title>, the default prefixes folder.
    property string chosenFolder: ""
    property string chosenPrefix: ""
    property string error: ""

    readonly property bool windowsKind: (info.kind ?? "other") !== "other"
    readonly property bool umu: runWith === "umu"
    readonly property string umuMissing: info.missing ?? ""
    readonly property string gameTitle: titleField.text.trim()
    readonly property var folder: Library.installFolderFor(gameTitle, chosenFolder)
    readonly property var steamNames: (info.protonTools ?? []).map(t => t.name)
    // A Steam-run game's Proton is one Steam has too, so that its shortcut can name it.
    readonly property var protons: umu ? (info.tools ?? []) : (info.tools ?? []).filter(t => steamNames.includes(t.name))
    readonly property string suggestedPrefix: chosenPrefix !== "" ? chosenPrefix : gameTitle === "" ? "" : Library.newPrefixFolder(gameTitle)

    // `added` has the new game's id, and whether the installer's own windows are shown.
    signal added(string id, bool showWindows)

    function openFor(file) {
        info = Library.installerInfo(file)
        runWith = info.steamFound ? info.defaultRunWith : "umu"
        chosenFolder = ""
        chosenPrefix = ""
        error = ""
        titleField.text = info.title ?? ""
        windowsBox.checked = true
        folderField.revert()
        prefixField.revert()
        pickProton()
        open()
    }

    function stepForScreenshot(step) {
        if (step === "umu" || step === "steam")
            runWith = step
        else if (step === "windows")
            windowsBox.checked = !windowsBox.checked
        else if (step.startsWith("folder="))
            chosenFolder = step.slice(7)
        else if (step.startsWith("prefix="))
            chosenPrefix = step.slice(7)
        else if (step === "install")
            install()
    }

    function pickProton() {
        const want = info.defaultProton || (info.steamDefaultProton ?? "")
        const at = protons.findIndex(t => t.name === want)
        protonBox.currentIndex = Math.max(0, at)
    }

    function install() {
        if (!folderField.keep() || !prefixField.keep())
            return
        if (gameTitle === "") {
            error = qsTr("A game needs a title")
            titleField.forceActiveFocus()
            return
        }
        const values = {
            proton: protons[protonBox.currentIndex]?.name ?? "",
            install_dir: folder.folder,
            launch_options: info.launchOptions ?? ""
        }
        if (umu)
            values.run_with = "umu"
        if (chosenPrefix !== "")
            values.prefix_dir = chosenPrefix
        const result = Library.addInstaller(info.path, gameTitle, values)
        if (result.id === "") {
            error = result.error
            return
        }
        close()
        added(result.id, windowsKind ? windowsBox.checked : true)
    }

    carded: false
    size: "medium"
    title: qsTr("Install a game")
    subheader: Component {
        PlainLabel {
            color: Theme.gameEditor.hintColor
            elide: Text.ElideMiddle
            text: root.info.fileName ?? ""
        }
    }

    sectionSpacing: Theme.layout.spacing

    onOpened: titleField.forceActiveFocus()
    onUmuChanged: pickProton()

    // A click on no field takes the focus from the one that has it, which commits a typed path.
    TapHandler { onTapped: root.contentItem.forceActiveFocus() }

    LazyFolderDialog {
        id: folderDialog
        title: qsTr("Choose the folder for the game")
        onPicked: path => root.chosenFolder = path
    }
    LazyFolderDialog {
        id: prefixDialog
        title: qsTr("Choose the game's prefix folder")
        onPicked: path => root.chosenPrefix = path
    }

    EditorField {
        label: qsTr("Title")

        SettingsTextField {
            id: titleField
            Layout.fillWidth: true
            onAccepted: root.install()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.gameEditor.columnSpacing

        RunWithField {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignTop
            current: root.runWith
            installing: true
            steamAvailable: root.info.steamFound ?? false
            onPicked: id => root.runWith = id
        }
        EditorField {
            Layout.alignment: Qt.AlignTop
            label: qsTr("Proton version")
            help: root.umu ? qsTr("The Proton umu-launcher runs the installer and the game with.")
                           : qsTr("The Proton the game's Steam shortcut names. Only the ones Steam has are listed, "
                                  + "since the installer runs with the same one.")

            SettingsComboBox {
                id: protonBox
                Layout.fillWidth: true
                model: root.protons.map(t => t.displayName)
            }
        }
    }

    EditorHint {
        open: !(root.info.steamFound ?? true)
        text: qsTr("Steam isn't installed, so umu-launcher is the only choice.")
    }
    EditorHint {
        open: root.umuMissing !== ""
        color: Theme.gameEditor.warningColor
        text: root.umuMissing
    }
    EditorHint {
        open: root.umuMissing === "" && root.protons.length === 0
        color: Theme.gameEditor.warningColor
        text: qsTr("Steam has no Proton version to run this with.")
    }

    EditorField {
        label: qsTr("Prefix")
        help: qsTr("The Wine prefix the installer runs in, and the game after it: what the installer sets up "
                   + "(libraries, settings) stays with the game.")

        PathField {
            id: prefixField
            Layout.fillWidth: true
            copyable: false
            editable: true
            mayBeMissing: true
            keepTail: true
            path: root.suggestedPrefix
            missingText: root.umu ? qsTr("A folder umu-launcher makes") : qsTr("Steam's folder")
            onCommitted: path => root.chosenPrefix = path

            SettingsButton {
                visible: root.chosenPrefix !== ""
                text: qsTr("Default")
                onClicked: root.chosenPrefix = ""
            }
            SettingsButton {
                text: qsTr("Change")
                onClicked: prefixDialog.active = true
            }
        }
    }

    EditorField {
        label: qsTr("Install folder")
        help: root.windowsKind ? qsTr("Lattis gives the installer this folder, so you don't have to type it into the wizard.")
                               : qsTr("This installer takes no folder from Lattis: pick this one in its wizard. "
                                      + "Copy gives it as Windows sees it.")

        PathField {
            id: folderField
            Layout.fillWidth: true
            copyable: !root.windowsKind
            copyValue: root.folder.windows
            copyTip: qsTr("Copy the folder as the installer sees it")
            editable: true
            mayBeMissing: true
            keepTail: true
            path: root.folder.shown
            editPath: root.folder.folder
            onCommitted: path => root.chosenFolder = path

            SettingsButton {
                visible: root.chosenFolder !== ""
                text: qsTr("Default")
                onClicked: root.chosenFolder = ""
            }
            SettingsButton {
                text: qsTr("Change")
                onClicked: folderDialog.active = true
            }
        }
        DialogHint {
            indented: false
            visible: !root.windowsKind
            textFormat: Text.PlainText
            text: qsTr("In the installer, choose %1").arg(root.folder.windows)
        }
        DialogHint {
            indented: false
            visible: root.folder.exists
            color: Theme.gameEditor.warningColor
            text: qsTr("The folder is there already; the installer may mix its files with what is in it.")
        }
    }

    EditorField {
        visible: root.windowsKind
        label: qsTr("Show the installer's windows")
        help: qsTr("Off runs the installer without asking anything, which most game installers ignore: "
                   + "leave it on for a GOG installer.")

        SettingsSwitch {
            id: windowsBox
            checked: true
        }
    }

    PlainLabel {
        visible: root.error !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: root.error
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Install")
            primary: true
            // A click leaves a typed path its focus, so install() is the one to commit it and can stop.
            focusPolicy: Qt.TabFocus
            enabled: root.umuMissing === "" && root.protons.length > 0
            onClicked: root.install()
        }
    ]
}
