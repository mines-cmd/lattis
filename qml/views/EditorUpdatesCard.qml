pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Properties → Launch, for a Linux game run from an AppImage, and the mod manager dialog for an AppImage manager.
// The typed values live in the host (GameEditor or ModManagerDialog), which saves them; this is loaded only for an
// AppImage, so the Installer isn't made for any other. The host has updId, updTitle, updManager, updEmbedded,
// updCanInstall, exeShown, the upd* fields, useEmbeddedSource(), save() and dialogOpened.
EditorCard {
    id: card

    required property var editor
    readonly property var info: Installer.games[editor.updId] ?? ({})
    readonly property string jobState: info.state ?? "idle"
    readonly property bool working: jobState === "checking" || jobState === "downloading" || jobState === "extracting"
                                    || jobState === "installing"
    readonly property bool gitlab: editor.updSource.startsWith("gitlab:")
    readonly property bool canCheck: editor.updSource.trim() !== "" && editor.updAsset.trim() !== "" && !working
    // The last check's answer holds for the fields it was asked with, not for ones edited since.
    readonly property bool statusFresh: !editor.updDirty || editor.updCheckedWith === editor.updKey
    readonly property string updateVersion: statusFresh ? (info.updateVersion ?? "") : ""
    readonly property bool skipped: updateVersion !== "" && (info.skipped ?? false)

    function check() {
        editor.updCheckedWith = editor.updKey
        Installer.checkGameWith(editor.updId, editor.exeShown, editor.updTitle, editor.updSource, editor.updAsset,
                                editor.updPre, editor.updManager)
    }

    function update() {
        Installer.setGameSource(editor.updId, editor.exeShown, editor.updTitle, editor.updSource, editor.updAsset,
                                editor.updPre, editor.updManager)
        if (editor.updDirty || editor.updReset) {
            editor.save()
            if (editor.dialogOpened) // it said why it didn't save
                return
        }
        Installer.updateGame(editor.updId)
    }

    function statusText() {
        if (!statusFresh)
            return ""
        if (jobState === "checking")
            return qsTr("Checking…")
        if (jobState === "downloading" || jobState === "extracting" || jobState === "installing")
            return info.progress >= 0 && jobState === "downloading"
                   ? qsTr("Updating · %1%").arg(Math.round(info.progress * 100)) : qsTr("Updating")
        if (jobState === "failed")
            return info.error ?? ""
        if (updateVersion !== "" && skipped)
            return qsTr("Update skipped: %1").arg(updateVersion)
        if (updateVersion !== "")
            return qsTr("Update available: %1").arg(updateVersion)
        if (info.upToDate ?? false)
            return (info.version ?? "") !== "" ? qsTr("Up to date · %1").arg(info.version) : qsTr("Up to date")
        return ""
    }

    title: qsTr("Updates")

    EditorHint {
        open: card.editor.updFromAppImage
        text: qsTr("From the AppImage")
    }

    EditorField {
        label: qsTr("Source")
        help: qsTr("Where its releases are: github:owner/repo or gitlab:host/group/project. "
                   + "Paste the repository's address and it is turned into one.")
        actions: EditorTextAction {
            visible: card.editor.updCanUseEmbedded
            text: qsTr("Use the AppImage's")
            iconPath: Icons.undo
            tip: qsTr("Go back to the update information inside the AppImage")
            onClicked: card.editor.useEmbeddedSource()
        }

        SettingsTextField {
            id: sourceField
            Layout.fillWidth: true
            placeholderText: qsTr("github:owner/repo")
            text: card.editor.updSource
            onTextChanged: if (!activeFocus) shownLength = text.length
            property int shownLength: 0
            // A paste lands in one edit; typing a URL by hand is turned into a source only when the field is left.
            function useAddress(onlyIfPasted) {
                const pasted = Installer.sourceFromText(text)
                const convert = pasted !== "" && (!onlyIfPasted || Math.abs(text.length - shownLength) > 1)
                // Through the editor's value, so the field keeps following it ("Use the AppImage's").
                card.editor.updSource = convert ? pasted : text
                shownLength = convert ? pasted.length : text.length
            }
            onTextEdited: {
                card.editor.updReset = false
                useAddress(true)
            }
            onEditingFinished: useAddress(false)
            onAccepted: card.check()
        }
    }

    EditorField {
        label: qsTr("Release file name")
        help: qsTr("The AppImage to take from a release. * matches any text and ? one character; "
                   + "separate several patterns with ;")

        SettingsTextField {
            Layout.fillWidth: true
            placeholderText: qsTr("Game-*-x86_64.AppImage")
            text: card.editor.updAsset
            onTextEdited: {
                card.editor.updAsset = text
                card.editor.updReset = false
            }
            onAccepted: card.check()
        }
        EditorHint {
            readonly property bool noMatch: card.statusFresh && (card.info.matched ?? false)
                                            && (card.info.match ?? "") === ""
            open: card.statusFresh && (card.info.match ?? "") !== "" || noMatch
            color: noMatch ? Theme.gameEditor.warningColor : Theme.gameEditor.hintColor
            text: noMatch ? qsTr("No file in the latest release matches")
                          : qsTr("Matches %1").arg(card.info.match ?? "")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            Layout.fillWidth: true
            text: qsTr("Allow pre-releases")
            color: Theme.gameEditor.labelColor
            elide: Text.ElideRight
            opacity: card.gitlab ? 0.45 : 1

            ToolTip.visible: hover.hovered
            ToolTip.delay: Theme.tooltip.delay
            ToolTip.text: card.gitlab ? qsTr("Only for GitHub releases")
                                      : qsTr("Take the newest release that has the file, even a pre-release")
            HoverHandler { id: hover }
        }
        SettingsSwitch {
            enabled: !card.gitlab
            checked: card.editor.updPre && !card.gitlab
            onToggled: {
                card.editor.updPre = checked
                card.editor.updReset = false
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: card.statusText()
            color: card.jobState === "failed" && card.statusFresh ? Theme.gameEditor.warningColor
                                                               : Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            wrapMode: Text.WordWrap
        }
        Item {
            Layout.fillWidth: true
            visible: card.statusText() === ""
        }
        SettingsButton {
            visible: card.statusFresh && card.jobState === "failed" && (card.info.unchecked ?? false)
                     && card.editor.updCanInstall
            text: qsTr("Install anyway")
            primary: true
            tip: qsTr("Downloads the new AppImage without checking it, this once; the old file goes to the trash")
            onClicked: Installer.installAnyway("game:" + card.editor.updId)
        }
        SettingsButton {
            visible: card.updateVersion !== "" && !card.working
            text: card.skipped ? qsTr("Unskip") : qsTr("Skip this version")
            tip: card.skipped ? qsTr("Show it as an update again")
                              : qsTr("Hide this version from the badge and the notice until a newer one comes out")
            onClicked: card.skipped ? Installer.unskipUpdate("game:" + card.editor.updId)
                                    : Installer.skipUpdate("game:" + card.editor.updId)
        }
        SettingsButton {
            visible: card.updateVersion !== "" && !card.working && !(card.info.unchecked ?? false) && card.editor.updCanInstall
            text: card.skipped ? qsTr("Update anyway") : qsTr("Update")
            primary: true
            tip: qsTr("Downloads the new AppImage over this one; the old file goes to the trash")
            onClicked: card.update()
        }
        SettingsButton {
            text: qsTr("Check now")
            enabled: card.canCheck
            tip: qsTr("Looks for a newer release with what is typed here, before Save")
            onClicked: card.check()
        }
    }

    EditorHint {
        open: card.editor.updSource.trim() === "" && card.editor.updAsset.trim() === ""
        text: qsTr("Add its GitHub or GitLab repository to get its updates")
    }
}
