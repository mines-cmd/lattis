pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    readonly property string description: qsTr("How the launcher starts and behaves while a game runs, your data folder, and About.")

    readonly property string currentSection: ""
    function jumpTo(section) {}
    function jumpBy(step) {}
    function focusSearch() {}
    function clearSearch() { return false }
    // For screenshots (LATTIS_OPEN_SETTINGS=general/app_icon, general/data_folder).
    function reveal(item) {
        const target = item === "app_icon" ? appIconField : item === "data_folder" ? dataFolderField : null
        if (target === null)
            return
        const y = target.mapToItem(content, 0, 0).y
        flick.contentY = Math.max(0, Math.min(y - flick.height / 2, flick.contentHeight - flick.height))
        if (target === appIconField)
            appIconField.popup.open()
    }

    Component.onCompleted: General.reload()
    onVisibleChanged: if (visible) General.reload()

    signal runSetupGuide()
    signal openUpdate()
    signal message(string text)

    component LabeledRow: RowLayout {
        property alias label: name.text
        property alias note: noteLabel.text
        property alias labelFormat: name.textFormat

        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                id: name
                Layout.fillWidth: true
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
                wrapMode: Text.WordWrap
            }
            SettingsNote {
                id: noteLabel
                Layout.fillWidth: true
                visible: text !== ""
            }
        }
    }

    component SectionHeader: Label {
        Layout.topMargin: Theme.settingsWindow.sectionSpacing / 2
        Layout.bottomMargin: Theme.layout.spacing
        color: Theme.settingsWindow.sectionHeaderColor
        font.pixelSize: Theme.settingsWindow.sectionHeaderFontSize
        font.weight: Theme.font.strongWeight
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.settingsWindow.contentPadding
        spacing: Theme.layout.spacing

        RowLayout {
            // Asked of the button's list: its own `visible` is false whenever this row's is.
            visible: error.text !== "" || problemsButton.problems.length > 0
            spacing: Theme.layout.spacing

            // Stays in the row while empty, to hold the button at the right.
            PlainLabel {
                id: error
                Layout.fillWidth: true
                color: Theme.controls.problemsText
                font.pixelSize: Theme.controls.descriptionFontSize
                wrapMode: Text.Wrap
            }
            ProblemsButton {
                id: problemsButton
                sources: ["general", "game_page", "launch"]
            }
        }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: content.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: SettingsScrollBar { id: scrollBar }

            ColumnLayout {
                id: content
                width: flick.width - scrollBar.width - Theme.layout.spacing
                spacing: 0

                SectionHeader { text: qsTr("Startup") }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Start in fullscreen")
                        note: Actions.keys.toggle_fullscreen.length > 0
                              ? qsTr("%1 leaves fullscreen.").arg(Actions.label(Actions.keys.toggle_fullscreen)) : ""
                        SettingsSwitch {
                            checked: General.startFullscreen
                            onToggled: {
                                const err = General.setStartFullscreen(checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Use system locale")
                        note: qsTr("Turn off to show month names, weekdays, dates and numbers in English. Applies at the next start.")
                        SettingsSwitch {
                            checked: General.systemLocale
                            onToggled: {
                                const err = General.setSystemLocale(checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Start at login")
                        note: General.startAtLogin && !General.startAtLoginOurs
                              ? qsTr("Lattis didn't create this login entry; turning this off removes it.")
                              : qsTr("Opens Lattis when you log in.")
                        SettingsSwitch {
                            checked: General.startAtLogin
                            onToggled: {
                                const err = General.setStartAtLogin(checked)
                                error.text = err
                            }
                        }
                    }
                }

                SectionHeader { text: qsTr("Window") }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Library view")
                        note: qsTr("List view shows the list beside the game's page; Grid view shows covers with the game's details in a side panel.")
                        SegmentedToggle {
                            accessibleName: qsTr("Library view")
                            choices: [{ id: "list", text: qsTr("List") },
                                      { id: "grid", text: qsTr("Grid") }]
                            current: General.view
                            onPicked: id => {
                                const err = General.setView(id)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Show toolbar")
                        note: qsTr("Add game, statistics, gallery and settings above the game's page. Right-click it to choose the buttons.")
                        SettingsSwitch {
                            checked: General.toolbar
                            onToggled: {
                                const err = General.setToolbar(checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Show rail")
                        note: qsTr("The column of platforms and buttons on the left. When it's hidden, the filter panel lists the platforms.")
                        SettingsSwitch {
                            checked: !General.railHidden
                            onToggled: {
                                const err = General.setRailHidden(!checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("App icon")
                        note: General.appIconManagedBy !== ""
                              ? qsTr("The icon on the window. %1 manages your applications menu entry, so the icon there stays as it set it.").arg(General.appIconManagedBy)
                              : qsTr("The icon in your applications menu and on the window.")
                        AppIconField {
                            id: appIconField
                            onSaved: err => error.text = err
                        }
                    }
                }

                SectionHeader { text: qsTr("Motion") }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Reduce motion")
                        note: qsTr("Turns off animations whatever the style says.")
                        SettingsSwitch {
                            checked: General.reduceMotion
                            onToggled: {
                                const err = General.setReduceMotion(checked)
                                error.text = err
                            }
                        }
                    }
                }

                SectionHeader { text: qsTr("While a game runs") }
                SettingsNote {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Theme.layout.spacing
                    text: qsTr("Play time and last played are recorded while the launcher runs.")
                }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Launcher window")
                        note: !WindowState.canMinimize && GameRunner.minimizeWhileRunning
                              ? qsTr("This desktop can't minimize windows, so the launcher stays open.") : ""
                        SettingsComboBox {
                            model: [qsTr("Keep the launcher open"), qsTr("Minimize the launcher")]
                            currentIndex: GameRunner.minimizeWhileRunning ? 1 : 0
                            onActivated: {
                                const value = currentIndex === 1 ? "minimize" : "stay"
                                const err = GameRunner.setLaunchValue("while_running", value)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Minimum session length")
                        note: qsTr("Shorter sessions change neither play time nor last played.")
                        SettingsTextField {
                            id: sessionField
                            implicitWidth: 80
                            implicitHeight: Theme.controls.inputHeight
                            rightPadding: unit.width + 2 * Theme.layout.spacing
                            text: GameRunner.minSessionSeconds.toString()
                            horizontalAlignment: TextInput.AlignRight
                            inputMethodHints: Qt.ImhDigitsOnly
                            onTextChanged: saveTimer.restart()
                            onEditingFinished: { saveTimer.stop(); root.saveSession() }

                            Label {
                                id: unit
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.layout.spacing
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("s")
                                color: Theme.controls.descriptionColor
                                font.pixelSize: sessionField.font.pixelSize
                            }
                        }
                    }
                }

                SectionHeader { text: qsTr("Library") }
                SettingsNote {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Theme.layout.spacing
                    text: qsTr("Your games, art, themes and settings live in the data folder; Back up library saves it.")
                }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacing / 2
                        Label {
                            text: qsTr("Data folder")
                            color: Theme.controls.labelColor
                            font.pixelSize: Theme.controls.labelFontSize
                        }
                        PathField {
                            id: dataFolderField
                            Layout.fillWidth: true
                            path: General.dataDir
                            onCopied: root.message(qsTr("Copied"))

                            SettingsButton {
                                text: qsTr("Open")
                                tip: qsTr("Open the data folder in the file manager")
                                onClicked: error.text = GameRunner.openDataFolder()
                            }
                        }
                        SettingsNote {
                            Layout.fillWidth: true
                            visible: General.dataDirFromEnv
                            text: qsTr("Set by the LATTIS_DATA environment variable.")
                        }
                    }
                    LabeledRow {
                        label: qsTr("Setup guide")
                        note: qsTr("Steam, emulators and ROM folders, game info keys, and the theme, step by step.")
                        SettingsButton {
                            text: qsTr("Run setup guide")
                            onClicked: root.runSetupGuide()
                        }
                    }
                }

                SectionHeader { visible: General.isAppImage; text: qsTr("AppImage") }
                SettingsCard {
                    visible: General.isAppImage
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Applications menu entry")
                        note: qsTr("Adds Lattis to your applications menu when it runs from an AppImage, and keeps the entry pointing at the file.")
                        SettingsSwitch {
                            checked: General.appMenuEntry
                            onToggled: {
                                const err = General.setAppMenuEntry(checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        label: qsTr("Move to %1").arg(AppLocation.folder)
                        note: AppLocation.inFolder ? qsTr("Lattis is already in this folder.")
                            : AppLocation.blocker !== "" ? AppLocation.blocker
                            : qsTr("Moves the AppImage there. The menu entry and Start at login follow it; a Steam shortcut to Lattis would need the new path.")
                        SettingsButton {
                            visible: AppLocation.canMove
                            text: qsTr("Move")
                            onClicked: {
                                const err = AppLocation.move()
                                error.text = err
                            }
                        }
                    }
                }

                SectionHeader { text: qsTr("Updates") }
                SettingsCard {
                    spacing: Theme.layout.spacing * 2
                    LabeledRow {
                        label: qsTr("Check for updates")
                        note: AppUpdate.available
                            ? qsTr("Once a day Lattis asks api.github.com for its latest release and those of the emulators it installed. Nothing else is sent.")
                            : qsTr("Once a day Lattis asks for the latest releases of the emulators it installed. Only a release AppImage checks for its own.")
                        SettingsSwitch {
                            checked: General.checkForUpdates
                            onToggled: {
                                const err = General.setCheckForUpdates(checked)
                                error.text = err
                            }
                        }
                    }
                    LabeledRow {
                        visible: AppUpdate.available
                        label: AppUpdate.state === "checking" ? qsTr("Checking")
                             : AppUpdate.state === "downloading" ? qsTr("Downloading Lattis %1").arg(AppUpdate.latestVersion)
                             : AppUpdate.state === "ready" ? qsTr("Lattis %1 is ready").arg(AppUpdate.latestVersion)
                             : AppUpdate.state === "failed" ? AppUpdate.error
                             : AppUpdate.hasUpdate ? qsTr("Update available") + " <font color=\"" + Theme.palette.textMuted + "\">"
                                                   + Qt.application.version + " → " + AppUpdate.latestVersion + "</font>"
                             : qsTr("Lattis %1 is up to date").arg(Qt.application.version)
                        labelFormat: AppUpdate.state === "failed" ? Text.PlainText : Text.StyledText
                        note: AppUpdate.hasUpdate && AppUpdate.skipped ? qsTr("You skipped this version.") : ""
                        SettingsButton {
                            visible: AppUpdate.hasUpdate && AppUpdate.canReplace
                            text: qsTr("Release page")
                            onClicked: GameRunner.openUrl(AppUpdate.releasePage)
                        }
                        SettingsButton {
                            visible: AppUpdate.hasUpdate || AppUpdate.state === "ready"
                            text: AppUpdate.state === "ready" ? qsTr("Restart")
                                : AppUpdate.state === "downloading" ? qsTr("Progress")
                                : AppUpdate.canReplace ? qsTr("Update") : qsTr("Open release page")
                            primary: true
                            onClicked: root.openUpdate()
                        }
                        SettingsButton {
                            visible: !AppUpdate.hasUpdate && AppUpdate.state !== "ready"
                            enabled: AppUpdate.state !== "checking"
                            text: qsTr("Check now")
                            onClicked: AppUpdate.check()
                        }
                    }
                }

                SectionHeader { text: qsTr("About") }
                SettingsCard {
                    AboutContent {
                        showUpdate: false
                        Layout.fillWidth: true
                        logoHeight: Theme.about.pageLogoHeight
                        backgroundColor: Theme.settingsWindow.cardBackground
                        labelColor: Theme.controls.labelColor
                        footerInset: Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
                        footerBottomInset: Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
                    }
                }

                Item { Layout.preferredHeight: Theme.settingsWindow.sectionSpacing / 2 }
            }
        }
    }

    Timer {
        id: saveTimer
        interval: 500
        onTriggered: root.saveSession()
    }

    function saveSession() {
        const val = parseInt(sessionField.text)
        if (isNaN(val) || val < 0 || val > 3600) {
            sessionField.text = GameRunner.minSessionSeconds.toString()
            return
        }
        const err = GameRunner.setLaunchValue("min_session_seconds", val.toString())
        error.text = err
    }
}
