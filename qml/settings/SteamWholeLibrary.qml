pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsCard {
    id: root

    readonly property var steam: Library.steam
    readonly property string auth: SteamLibrary.authState
    readonly property bool signedIn: auth === "signed_in"
    readonly property bool on: steam.wholeLibrary

    signal failed(string error)
    signal message(string text, var link)
    signal signInRequested()

    function setOn(value) {
        const error = Library.setSteamValue("whole_library", value)
        if (error !== "") {
            failed(error)
            return
        }
        if (value) {
            if (SteamLibrary.configured)
                SteamLibrary.syncNow()
        } else if (SteamLibrary.gameCount > 0) {
            message(qsTr("The games that aren't installed are gone from the library"), {
                text: qsTr("Undo"),
                isUndo: true,
                merge: "steam/whole_library",
                run: () => root.setOn(true)
            })
        }
    }

    function signOut() {
        SteamLibrary.signOut()
        message(qsTr("Signed out. Steam still lists the session until you remove it there."), {
            text: qsTr("Open Steam's list"),
            run: () => GameRunner.openUrl(SteamLibrary.devicesUrl())
        })
    }

    component Line: RowLayout {
        id: line
        property alias label: name.text
        property alias note: noteLabel.text
        property alias noteColor: noteLabel.color
        property alias labelColor: name.color
        property alias tag: tagChip.text
        property alias tagTint: tagChip.tint
        property alias tagFilled: tagChip.filled
        default property alias controls: controlRow.data

        Layout.fillWidth: true
        spacing: Theme.layout.spacing * 1.5

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing
                Label {
                    id: name
                    Layout.fillWidth: !tagChip.visible
                    Layout.minimumWidth: 0
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                    elide: Text.ElideRight
                }
                SettingTag {
                    id: tagChip
                    visible: text !== ""
                    tint: Theme.settingsWindow.optionRecommended
                }
                Item { Layout.fillWidth: tagChip.visible }
            }
            SettingsNote {
                id: noteLabel
                visible: text !== ""
                Layout.fillWidth: true
                linkColor: Theme.gameEditor.linkColor
                onLinkActivated: link => GameRunner.openUrl(link)
            }
        }
        RowLayout {
            id: controlRow
            spacing: Theme.layout.spacing
        }
    }

    component Way: Rectangle {
        id: way
        default property alias content: inner.data

        Layout.fillWidth: true
        implicitHeight: inner.implicitHeight + Theme.layout.spacing * 3
        radius: Theme.settingsWindow.rowRadius
        color: Theme.settingsWindow.optionBackground
        border.color: Theme.settingsWindow.cardBorder
        border.width: Theme.settingsWindow.cardBorderWidth

        ColumnLayout {
            id: inner
            anchors.fill: parent
            anchors.margins: Theme.layout.spacing * 1.5
            spacing: Theme.layout.spacing
        }
    }

    component Benefits: ColumnLayout {
        id: benefits
        property var items: []

        Layout.fillWidth: true
        spacing: 2

        Repeater {
            model: benefits.items
            RowLayout {
                id: benefit
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.layout.spacing / 2
                Label {
                    Layout.alignment: Qt.AlignTop
                    text: benefit.modelData.yes ? "✓" : "–"
                    color: benefit.modelData.yes ? Theme.settingsWindow.optionBenefit : Theme.controls.placeholderColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: benefit.modelData.text
                }
            }
        }
    }

    Line {
        label: qsTr("Show games that aren't installed")
        note: root.on ? ""
                      : qsTr("Off: only the games installed in Steam show up.")

        SettingsSwitch {
            checked: root.on
            onToggled: root.setOn(checked)
        }
    }

    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

    SettingsDivider {
        outset: true
        visible: Theme.settingsWindow.rowDividers && root.on
        Layout.topMargin: root.dividerGap
        Layout.bottomMargin: root.dividerGap
    }

    Way {
        visible: root.on

        Line {
            label: root.signedIn ? qsTr("Signed in as %1").arg(SteamLibrary.accountName)
                   : root.auth === "waiting" ? qsTr("Waiting for the Steam app")
                   : qsTr("Sign in with Steam")
            tag: qsTr("Recommended")
            tagTint: Theme.settingsWindow.optionRecommended
            note: root.signedIn
                  ? (!SteamLibrary.keyringAvailable ? qsTr("No keyring found: the sign-in lasts until Lattis quits.")
                     : SteamLibrary.keyringRefused ? qsTr("Your keyring refused the sign-in: it lasts only until Lattis quits.")
                     : qsTr("Kept in your keyring. Lattis never sees your password."))
                  : qsTr("Approve a QR code in the Steam app on your phone. Steam lists it as a browser session on your account, and Lattis never sees your password.")

            SettingsButton {
                visible: root.signedIn
                text: qsTr("Sign out")
                tip: qsTr("Forget the sign-in here; remove it from Steam's authorized devices to end it there too")
                onClicked: root.signOut()
            }
            SettingsButton {
                visible: !root.signedIn
                primary: true
                text: qsTr("Sign in with Steam")
                onClicked: root.signInRequested()
            }
        }
        Benefits {
            items: [
                { yes: true, text: qsTr("Your games and your Steam Family's") },
                { yes: true, text: qsTr("Works with a private profile") }
            ]
        }
        Line {
            visible: !root.signedIn && !SteamLibrary.keyringAvailable
            label: qsTr("No keyring found")
            note: qsTr("A sign-in lasts until Lattis quits, then you sign in again. Install GNOME Keyring or KWallet "
                       + "to keep it.")
        }
    }

    RowLayout {
        visible: root.on
        Layout.fillWidth: true
        spacing: Theme.layout.spacing
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.settingsWindow.rowDivider }
        SettingsNote { text: qsTr("or") }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.settingsWindow.rowDivider }
    }

    Way {
        visible: root.on

        Line {
            label: qsTr("Web API key")
            note: qsTr("For when you'd rather not sign in. <a href=\"%1\">Get a key</a>").arg(SteamLibrary.keyUrl())
        }
        KeyRow {
            id: keyRow
            field.fieldBackground: Theme.settingsWindow.cardBackground
            secret: true
            buttonWidth: showMetric.implicitWidth
            Component.onCompleted: field.text = SteamLibrary.webKey
            onFinished: {
                if (field.text.trim() === SteamLibrary.webKey)
                    return
                const error = SteamLibrary.setWebKey(field.text)
                if (error !== "")
                    root.failed(error)
            }
        }
        SettingsButton { id: showMetric; visible: false; text: qsTr("Show") }
        Benefits {
            items: [
                { yes: true, text: qsTr("Also shows which friends play a game; friends who hide their Game details are simply missing") },
                { yes: false, text: qsTr("Your own games only, not the Family's") },
                { yes: false, text: qsTr("Needs Game details set to public on your Steam profile") }
            ]
        }
    }

    Line {
        visible: root.on && SteamLibrary.messageKind !== ""
        label: SteamLibrary.message
        labelColor: Theme.controls.problemsText

        SettingsButton {
            visible: SteamLibrary.messageKind === "private"
            text: qsTr("Open privacy settings")
            onClicked: GameRunner.openUrl(SteamLibrary.privacyUrl())
        }
    }

    SettingsDivider {
        outset: true
        visible: Theme.settingsWindow.rowDividers && root.on
        Layout.topMargin: root.dividerGap
    }

    component Progress: ColumnLayout {
        id: progress
        property string text
        property int done
        property int total

        Layout.fillWidth: true
        spacing: Theme.layout.spacing / 2

        Label {
            Layout.fillWidth: true
            text: progress.text.arg(progress.done).arg(progress.total)
            color: Theme.onboarding.descriptionColor
            font.pixelSize: Theme.controls.labelFontSize
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Theme.gameEditor.progressHeight
            radius: Theme.gameEditor.progressRadius
            color: Theme.gameEditor.progressTrack
            clip: true

            Rectangle {
                height: parent.height
                radius: parent.radius
                color: Theme.gameEditor.progressFill
                width: progress.total > 0 ? parent.width * Math.min(1, progress.done / progress.total) : 0
                Behavior on width { enabled: Motion.on; MotionNumber { speed: "normal" } }
            }
        }
    }

    ColumnLayout {
        id: background
        readonly property bool art: SteamArtFetch.running
        readonly property bool lookup: ScanLookup.running

        visible: root.on && (art || lookup)
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Progress {
            visible: background.art
            text: qsTr("Fetching art: %1 of %2")
            done: SteamArtFetch.progressDone
            total: SteamArtFetch.progressTotal
        }
        Progress {
            visible: background.lookup
            text: qsTr("Looking up new games: %1 of %2")
            done: ScanLookup.progressDone
            total: ScanLookup.progressTotal
        }
    }

    SettingsDivider {
        outset: true
        visible: Theme.settingsWindow.rowDividers && root.on && (SteamArtFetch.running || ScanLookup.running)
    }

    Line {
        visible: root.on
        Layout.topMargin: root.dividerGap
        label: SteamLibrary.syncing ? qsTr("Syncing")
               : SteamLibrary.statusLine !== "" ? SteamLibrary.statusLine.split(" · ")[0]
               : SteamLibrary.configured ? qsTr("Not synced yet")
               : qsTr("Nothing to fetch with")
        note: SteamLibrary.configured ? ""
                                      : qsTr("Sign in or add a key, or nothing is fetched.")

        SettingsNote {
            visible: !SteamLibrary.syncing && SteamLibrary.statusLine.includes(" · ")
            text: SteamLibrary.statusLine.split(" · ").slice(1).join(" · ")
            wrapMode: Text.NoWrap
        }
        SettingsButton {
            text: qsTr("Sync now")
            enabled: SteamLibrary.configured && !SteamLibrary.syncing
            onClicked: SteamLibrary.syncNow()
        }
    }
}
