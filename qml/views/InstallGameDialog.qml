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
    // A game of the library the installer runs into, a row of Library.installTargets(); null = a new game.
    property var existing: null
    property var targets: []

    readonly property bool windowsKind: (info.kind ?? "other") !== "other"
    readonly property bool umu: runWith === "umu"
    readonly property string umuMissing: info.missing ?? ""
    readonly property bool useExisting: existing !== null
    readonly property string gameTitle: useExisting ? existing.title : titleField.text.trim()
    readonly property var folder: Library.installFolderFor(gameTitle, chosenFolder)
    readonly property var steamNames: (info.protonTools ?? []).map(t => t.name)
    // A Steam-run game's Proton is one Steam has too, so that its shortcut can name it.
    readonly property var protons: umu ? (info.tools ?? []) : (info.tools ?? []).filter(t => steamNames.includes(t.name))
    readonly property string suggestedPrefix: useExisting ? existing.prefix : chosenPrefix !== "" ? chosenPrefix : gameTitle === "" ? "" : Library.newPrefixFolder(gameTitle)
    readonly property var matches: targets.filter(t => t.title.toLowerCase().includes(targetSearch.text.trim().toLowerCase()))

    // `added` has the new game's id, and whether the installer's own windows are shown.
    signal added(string id, bool showWindows)

    function openFor(file) {
        info = Library.installerInfo(file)
        runWith = info.steamFound ? info.defaultRunWith : "umu"
        chosenFolder = ""
        chosenPrefix = ""
        error = ""
        existing = null
        targets = Library.installTargets(file)
        titleField.text = info.title ?? ""
        windowsBox.checked = true
        folderField.revert()
        prefixField.revert()
        pickProton()
        open()
    }

    Timer {
        id: pickerStep
        interval: 700
        onTriggered: root.openTargets()
    }

    function openTargets() {
        const anchor = chosenGame.visible ? chosenGame : titleField
        const at = anchor.mapToItem(Overlay.overlay, 0, 0)
        targetPopup.x = at.x + anchor.width - targetPopup.width
        targetPopup.y = at.y + anchor.height + Theme.layout.spacingSmall
        targetPopup.open()
    }

    // `target` is a row of `targets`, or null for a new game.
    function useTarget(target) {
        existing = target
        runWith = target ? target.runWith : info.steamFound ? info.defaultRunWith : "umu"
        chosenFolder = target ? target.installDir : ""
        chosenPrefix = ""
        error = ""
        folderField.revert()
        prefixField.revert()
        pickProton()
        targetPopup.close()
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
        else if (step === "picker")
            pickerStep.start()
        else if (step.startsWith("existing="))
            useTarget(targets.find(t => t.title === step.slice(9)) ?? null)
        else if (step === "install")
            install()
    }

    function pickProton() {
        const want = existing?.proton || info.defaultProton || (info.steamDefaultProton ?? "")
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
            install_dir: folder.folder
        }
        if (!useExisting) {
            values.launch_options = info.launchOptions ?? ""
            if (umu)
                values.run_with = "umu"
            if (chosenPrefix !== "")
                values.prefix_dir = chosenPrefix
        }
        const result = Library.addInstaller(info.path, gameTitle, values, existing?.id ?? "")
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
        label: root.useExisting ? qsTr("Game in the library") : qsTr("Title")
        actions: EditorTextAction {
            visible: root.useExisting || root.targets.length > 0
            text: root.useExisting ? qsTr("New game instead") : qsTr("Already in the library?")
            tip: root.useExisting ? qsTr("Install as a new game") : qsTr("Install into a game you have that isn't installed")
            onClicked: {
                if (root.useExisting)
                    root.useTarget(null)
                else
                    root.openTargets()
            }
        }

        SettingsTextField {
            id: titleField
            visible: !root.useExisting
            Layout.fillWidth: true
            onAccepted: root.install()
        }
        Rectangle {
            id: chosenGame
            visible: root.useExisting
            Layout.fillWidth: true
            implicitHeight: Theme.controls.inputHeight
            radius: Theme.controls.inputRadius
            color: Theme.controls.inputBackground
            border.color: Theme.controls.inputBorder
            border.width: Theme.controls.inputBorderWidth

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.layout.spacing
                anchors.rightMargin: Theme.layout.spacing
                spacing: Theme.layout.spacing

                GameIcon {
                    size: chosenGame.height - 2 * Theme.layout.spacingSmall
                    source: root.existing?.iconUrl ?? ""
                    title: root.gameTitle
                }
                PlainLabel {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    color: Theme.controls.inputText
                    text: root.gameTitle
                }
            }
            TapHandler { onTapped: root.openTargets() }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }

        MotionPopup {
            id: targetPopup
            parent: Overlay.overlay
            width: Math.min(Theme.gameEditor.installTargetPopupWidth, root.width - 2 * Theme.layout.spacing)
            padding: Theme.layout.spacing
            modal: true
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
            // Dims nothing, and the press that closes it doesn't reach what is under it: the action that opened it
            // can't open it again.
            Overlay.modal: Item {}
            onOpened: {
                targetSearch.text = ""
                targetSearch.forceActiveFocus()
            }

            // Concentric with the search field and the rows inside it.
            background: PopoverBackground {
                radius: Theme.controls.inputRadius + targetPopup.padding
                shadowSize: Theme.gameEditor.bulkPopupShadowSize
                shadowColor: Theme.gameEditor.bulkPopupShadowColor
            }
            contentItem: ColumnLayout {
                spacing: Theme.layout.spacing

                SettingsSearchField {
                    id: targetSearch
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search games that aren't installed…")
                    Keys.onUpPressed: targetList.move(-1)
                    Keys.onDownPressed: targetList.move(1)
                    Keys.onReturnPressed: targetList.pickCurrent()
                    Keys.onEnterPressed: targetList.pickCurrent()
                }
                PickList {
                    id: targetList
                    Layout.fillWidth: true
                    model: root.matches
                    query: targetSearch.text
                    detailed: true
                    keyboard: true
                    visibleRows: 5
                    letterIcons: true
                    titleColor: Theme.controls.labelColor
                    rowSpacing: Theme.layout.spacingSmall
                    rowHeight: Theme.gameEditor.appRowHeight
                    rowRadius: Theme.controls.inputRadius
                    rowHighlight: Theme.gameEditor.appRowHighlight
                    rowPressed: Theme.gameEditor.appRowPressed
                    onPicked: index => root.useTarget(root.matches[index])
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.gameEditor.columnSpacing

        RunWithField {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignTop
            enabled: !root.useExisting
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

    EditorHint {
        open: root.useExisting
        text: qsTr("The game keeps its prefix, play time, tags and art. Run with and the prefix stay as they are; "
                   + "its program is asked for again when the installer ends.")
    }

    EditorField {
        label: qsTr("Prefix")
        help: qsTr("The Wine prefix the installer runs in, and the game after it: what the installer sets up "
                   + "(libraries, settings) stays with the game.")

        PathField {
            id: prefixField
            Layout.fillWidth: true
            copyable: false
            editable: !root.useExisting
            mayBeMissing: true
            keepTail: true
            path: root.suggestedPrefix
            missingText: root.umu ? qsTr("A folder umu-launcher makes") : qsTr("Steam's folder")
            onCommitted: path => root.chosenPrefix = path

            SettingsButton {
                visible: root.chosenPrefix !== "" && !root.useExisting
                text: qsTr("Default")
                onClicked: root.chosenPrefix = ""
            }
            SettingsButton {
                visible: !root.useExisting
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
