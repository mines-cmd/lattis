pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("How the launcher starts and behaves while a game runs, your data folder, and About.")

    // general/notifications is where the notification center's settings button goes; the others are for screenshots
    // (LATTIS_OPEN_SETTINGS=general/app_icon, general/data_folder, general/troubleshooting, general/report_toast, general/updates).
    function reveal(item) {
        const target = item === "app_icon" ? appIconField : item === "data_folder" ? dataFolderField
                     : item === "troubleshooting" || item === "report_toast" ? troubleshootingCard
                     : item === "updates" ? updateRow
                     : item === "notifications" ? notificationsRow
                     : item === "github" || item === "github_signin" ? githubRow : null
        if (target === null)
            return
        const flick = root.flickable
        const y = target.mapToItem(root.contentColumn, 0, 0).y
        flick.contentY = Math.max(0, Math.min(y - flick.height / 2, flick.contentHeight - flick.height))
        if (target === appIconField)
            appIconField.popup.open()
        if (item === "github_signin")
            Qt.callLater(openGitHubSignIn)
        if (item === "report_toast")
            reportToast()
    }

    function reportToast() {
        root.message(qsTr("Report saved, path copied"), {
            text: qsTr("Open issue page"),
            run: () => GameRunner.openUrl(GameRunner.issueUrl)
        })
    }

    readonly property bool githubSignedIn: GitHubAuth.status === GitHubAuth.SignedIn

    function openGitHubSignIn() {
        githubSignIn.active = true
        const popup = githubSignIn.item as GitHubSignInPopup
        popup.ask()
    }

    extras: [
        Loader {
            id: githubSignIn
            active: false
            sourceComponent: GitHubSignInPopup { onCopied: root.message(qsTr("Copied"), null) }
        }
    ]

    Component.onCompleted: General.reload()
    onVisibleChanged: if (visible) General.reload()

    signal runSetupGuide()
    signal openUpdate()
    signal message(string text, var link)

    // Asked of the button's list: its own `visible` is false whenever this row's is.
    toolbarShown: error.text !== "" || problemsButton.problems.length > 0
    toolbarHeight: -1
    toolbar: [
        // Stays in the row while empty, to hold the button at the right.
        PlainLabel {
            id: error
            Layout.fillWidth: true
            color: Theme.controls.problemsText
            font.pixelSize: Theme.controls.descriptionFontSize
            wrapMode: Text.Wrap
        },
        ProblemsButton {
            id: problemsButton
            sources: ["general", "game_page", "launch"]
        }
    ]

    SettingsSectionHeader { text: qsTr("Startup") }
    SettingsCard {
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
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
        SettingsLabeledRow {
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
        SettingsLabeledRow {
            label: qsTr("Date format")
            note: qsTr("How dates are written everywhere in Lattis. Automatic follows your language's order.")
            SettingsComboBox {
                readonly property var styles: General.dateFormats()
                model: styles.map(s => s === "auto" ? qsTr("Automatic (%1)").arg(General.datePreview(s)) : General.datePreview(s))
                currentIndex: Math.max(0, styles.indexOf(General.dateFormat))
                onActivated: {
                    const err = General.setDateFormat(styles[currentIndex])
                    error.text = err
                }
            }
        }
        SettingsLabeledRow {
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

    SettingsSectionHeader { text: qsTr("Window") }
    SettingsCard {
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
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
        SettingsLabeledRow {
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
        SettingsLabeledRow {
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
        SettingsLabeledRow {
            id: notificationsRow
            label: qsTr("Notifications")
            note: qsTr("Where the bell shows. Only one place at a time.")
            SegmentedToggle {
                accessibleName: qsTr("Notifications")
                choices: [{ id: "auto", text: qsTr("Automatic") },
                          { id: "toolbar", text: qsTr("Toolbar") },
                          { id: "rail", text: qsTr("Rail") },
                          { id: "logo", text: qsTr("Logo menu") }]
                current: General.notificationsPlace
                onPicked: id => {
                    const err = General.setNotificationsPlace(id)
                    error.text = err
                }
            }
        }
        SettingsStrip {
            visible: General.bellPlaceNote !== ""
            outlined: false
            iconPath: Icons.alertTriangleLine
            text: General.bellPlaceNote
        }
        SettingsLabeledRow {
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

    SettingsSectionHeader { text: qsTr("Motion") }
    SettingsCard {
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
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

    SettingsSectionHeader { text: qsTr("While a game runs") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Play time and last played are recorded while the launcher runs.")
    }
    SettingsCard {
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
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
        SettingsLabeledRow {
            label: qsTr("Minimum session length")
            note: qsTr("Shorter sessions change neither play time nor last played.")
            SettingsTextField {
                id: sessionField
                implicitWidth: 80
                implicitHeight: Theme.controls.inputHeight
                rightPadding: unit.width + 2 * Theme.layout.spacing
                text: GameRunner.minSessionSeconds.toString()
                savedText: GameRunner.minSessionSeconds.toString()
                horizontalAlignment: TextInput.AlignRight
                inputMethodHints: Qt.ImhDigitsOnly
                property string before
                onActiveFocusChanged: if (activeFocus) before = GameRunner.minSessionSeconds.toString()
                onTextChanged: if (activeFocus) saveTimer.restart()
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

    SettingsSectionHeader { text: qsTr("Library") }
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
                onCopied: root.message(qsTr("Copied"), null)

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
        SettingsLabeledRow {
            label: qsTr("Setup guide")
            note: qsTr("Steam, emulators and ROM folders, game info keys, and the theme, step by step.")
            SettingsButton {
                text: qsTr("Run setup guide")
                onClicked: root.runSetupGuide()
            }
        }
    }

    SettingsSectionHeader { visible: General.isAppImage; text: qsTr("AppImage") }
    SettingsCard {
        visible: General.isAppImage
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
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
        SettingsLabeledRow {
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

    SettingsSectionHeader { text: qsTr("Updates") }
    SettingsCard {
        spacing: Theme.layout.spacing * 2
        SettingsLabeledRow {
            label: qsTr("Check for updates")
            note: AppUpdate.available
                ? qsTr("Once a day Lattis asks api.github.com for its latest release and those of the emulators it installed.") + " "
                  + (root.githubSignedIn ? qsTr("Those requests carry your GitHub sign-in token. Nothing else is sent.")
                                         : qsTr("Nothing else is sent."))
                : qsTr("Once a day Lattis asks for the latest releases of the emulators it installed. Only a release AppImage checks for its own.")
                  + (root.githubSignedIn ? " " + qsTr("Requests to GitHub carry your sign-in token.") : "")
            SettingsSwitch {
                checked: General.checkForUpdates
                onToggled: {
                    const err = General.setCheckForUpdates(checked)
                    error.text = err
                }
            }
        }
        SettingsLabeledRow {
            id: updateRow
            visible: AppUpdate.available
            label: AppUpdate.state === "checking" ? qsTr("Checking")
                 : AppUpdate.state === "downloading" ? qsTr("Downloading Lattis %1").arg(AppUpdate.latestVersion)
                 : AppUpdate.state === "ready" ? qsTr("Lattis %1 is ready").arg(AppUpdate.latestVersion)
                 : AppUpdate.state === "failed" ? AppUpdate.error
                 : AppUpdate.hasUpdate ? qsTr("Update available") + " <font color=\"" + Theme.palette.textMuted + "\">"
                                       + Qt.application.version + " → " + AppUpdate.latestVersion + "</font>"
                 : qsTr("Lattis %1 is up to date").arg(Qt.application.version)
            labelFormat: AppUpdate.state === "failed" ? Text.PlainText : Text.StyledText
            note: AppUpdate.hasUpdate && AppUpdate.skipped ? qsTr("Skipped") : ""
            SettingsButton {
                visible: AppUpdate.hasUpdate && AppUpdate.skipped
                text: qsTr("Unskip")
                tip: qsTr("Show this version as an update again")
                onClicked: AppUpdate.unskip()
            }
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
        SettingsLabeledRow {
            id: githubRow
            readonly property string keyringNote: !GitHubAuth.keyringAvailable
                ? qsTr("No keyring found: the sign-in lasts until Lattis quits.")
                : GitHubAuth.keyringRefused ? qsTr("Your keyring refused the sign-in: it lasts only until Lattis quits.") : ""
            label: qsTr("GitHub")
            status: !root.githubSignedIn ? ""
                  : GitHubAuth.login !== "" ? qsTr("Signed in as %1").arg(GitHubAuth.login) : qsTr("Signed in")
            note: (root.githubSignedIn
                   ? qsTr("GitHub allows 5,000 release checks an hour. Signing out forgets the sign-in here; <a href=\"%1\">revoke it on GitHub</a> too.")
                         .arg("https://github.com/settings/applications")
                   : qsTr("Optional. Signing in raises GitHub's limit on release checks from 60 to 5,000 an hour."))
                  + (keyringNote !== "" ? " " + keyringNote : "")
            onLinkActivated: link => GameRunner.openUrl(link)
            SettingsButton {
                text: root.githubSignedIn ? qsTr("Sign out") : qsTr("Sign in")
                onClicked: root.githubSignedIn ? GitHubAuth.signOut() : root.openGitHubSignIn()
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Troubleshooting") }
    SettingsCard {
        id: troubleshootingCard
        property int openTicket: 0
        property int copyTicket: 0
        property bool reporting: false
        SettingsLabeledRow {
            label: qsTr("Logs")
            note: qsTr("What Lattis and your games printed, one file per start. Attach the newest to a bug report.")
            // Both wait for the secrets in the game output to be masked.
            SettingsButton {
                text: qsTr("Open folder")
                enabled: troubleshootingCard.openTicket === 0
                onClicked: troubleshootingCard.openTicket = GameRunner.scrubLogs()
            }
            SettingsButton {
                text: qsTr("Copy path")
                enabled: General.logFile !== "" && troubleshootingCard.copyTicket === 0
                onClicked: troubleshootingCard.copyTicket = GameRunner.scrubLogs()
            }
        }
        SettingsLabeledRow {
            label: qsTr("Report")
            note: qsTr("Packs this run's log, the run before it and your games' output into one zip, with your home folder hidden and passwords and tokens masked. Attach it to a bug report.")
            SettingsButton {
                text: qsTr("Copy report")
                enabled: General.logFile !== "" && !troubleshootingCard.reporting
                onClicked: {
                    troubleshootingCard.reporting = true
                    GameRunner.makeReport("")
                }
            }
        }
        SettingsLabeledRow {
            label: qsTr("Detailed logs")
            note: General.verboseFlag
                  ? qsTr("On for this run, because Lattis was started with --verbose.")
                  : qsTr("Adds debug lines to the log, to help find a bug. Applies at once, and turns itself off after 24 hours.")
            SettingsSwitch {
                checked: General.verboseLogs
                enabled: !General.verboseFlag
                onToggled: {
                    error.text = General.setVerboseLogs(checked)
                    if (error.text === "")
                        root.message(checked ? qsTr("Detailed logs on for 24 hours") : qsTr("Detailed logs off"), null)
                }
            }
        }
    }
    Connections {
        target: GameRunner
        function onReportMade(log, path, problem) {
            if (log !== "")
                return
            troubleshootingCard.reporting = false
            error.text = problem
            if (problem !== "")
                return
            GameRunner.copyText(path)
            GameRunner.revealPath(path)
            root.reportToast()
        }
        function onLogsScrubbed(ticket) {
            if (ticket === troubleshootingCard.openTicket) {
                troubleshootingCard.openTicket = 0
                error.text = GameRunner.openPath(General.logDir)
            } else if (ticket === troubleshootingCard.copyTicket) {
                troubleshootingCard.copyTicket = 0
                GameRunner.copyText(General.logFile)
                root.message(qsTr("Copied"), null)
            }
        }
    }

    SettingsSectionHeader { text: qsTr("About") }
    SettingsCard {
        AboutContent {
            Layout.fillWidth: true
            logoHeight: Theme.about.pageLogoHeight
            backgroundColor: Theme.settingsWindow.cardBackground
            labelColor: Theme.controls.labelColor
            footerInset: Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
            footerBottomInset: Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
        }
    }

    Item { Layout.preferredHeight: Theme.settingsWindow.sectionSpacing / 2 }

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
        // Writing what is saved already would take the failed save of another value off Problems.
        if (val === GameRunner.minSessionSeconds)
            return
        sessionField.watchSave()
        // The value from before the field was entered: typing saves along the way.
        const err = SettingUndo.save(qsTr("Minimum session length"), "launch", "", "min_session_seconds",
                                     sessionField.before, val.toString())
        error.text = err
    }
}
