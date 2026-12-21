pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SignInDialog {
    id: root

    title: qsTr("Sign in to GitHub")

    readonly property int auth: GitHubAuth.status
    readonly property string code: GitHubAuth.userCode
    readonly property bool waiting: auth === GitHubAuth.Waiting && code !== ""
    readonly property bool expired: auth === GitHubAuth.CodeExpired
    readonly property bool failed: auth === GitHubAuth.SignedOut && GitHubAuth.error !== ""
    property int lastAuth: GitHubAuth.SignedOut

    signal copied()

    function ask() {
        GitHubAuth.startSignIn()
        lastAuth = GitHubAuth.status
        open()
    }

    problem: expired || failed
    showsAbove: !problem
    message: expired ? qsTr("The code ran out.")
           : failed ? GitHubAuth.error
           : qsTr("Enter this code on GitHub to sign in. Lattis asks for no access to your repositories.")
    actionText: expired ? qsTr("Get a new code") : failed ? qsTr("Try again") : waiting ? qsTr("Open GitHub") : ""
    onAction: {
        if (waiting)
            GameRunner.openUrl(GitHubAuth.verificationUrl)
        else
            GitHubAuth.startSignIn()
    }
    onClosed: GitHubAuth.cancel()

    onAuthChanged: {
        const before = lastAuth
        lastAuth = auth
        // Signed out from Waiting with no error: declined on GitHub.
        if (opened && (auth === GitHubAuth.SignedIn
                       || (before === GitHubAuth.Waiting && auth === GitHubAuth.SignedOut && GitHubAuth.error === "")))
            close()
    }

    // The same height with and without a code, so the dialog doesn't jump.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: Number.POSITIVE_INFINITY
        Layout.minimumHeight: codeLabel.implicitHeight + copyButton.implicitHeight + spacing
        spacing: Theme.layout.spacing

        PlainLabel {
            id: codeLabel
            visible: root.code !== ""
            Layout.alignment: Qt.AlignHCenter
            text: root.code
            color: Theme.gameEditor.headingColor
            font.family: Theme.font.monoFamily
            font.pixelSize: Theme.gameEditor.signInCodeSize
            font.weight: Theme.font.strongWeight
        }
        SettingsButton {
            id: copyButton
            visible: root.code !== ""
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Copy")
            onClicked: {
                GameRunner.copyText(root.code)
                root.copied()
            }
        }
        Spinner {
            visible: root.code === "" && !root.expired && !root.failed
            Layout.alignment: Qt.AlignCenter
        }
    }

    RowLayout {
        // Kept while asking for a code so the message below stays put.
        opacity: root.waiting ? 1 : 0
        Layout.alignment: Qt.AlignHCenter
        spacing: Theme.layout.spacing

        Spinner { visible: root.waiting }
        Muted { text: qsTr("Waiting for GitHub") }
    }
}
