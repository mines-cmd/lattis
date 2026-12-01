pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // A message still showing when the dialog closed, with what is left of its time. `failure` is
    // its title where `text` is an error, else empty.
    signal messageHandedOver(string failure, string text, var link, int duration)

    property real messageUntil: 0
    property string messageFailure

    function report(failure, text, link) {
        messageFailure = failure
        messageUntil = Date.now() + (link ? toast.actionDuration : Theme.toast.duration)
        toast.show(text, link)
    }

    carded: true
    size: "medium"
    title: qsTr("Problems")

    readonly property var problems: Problems.entries
    onProblemsChanged: if (problems.length === 0) close()

    onClosed: {
        if (toast.open && messageUntil > Date.now())
            messageHandedOver(messageFailure, toast.text, toast.link, messageUntil - Date.now())
        toast.open = false
    }

    ProblemsList {
        Layout.fillWidth: true
        inDialog: true
        problems: root.problems
        onMessage: (text, link) => root.report("", text, link)
        onFailed: (title, error, link) => root.report(title, error, link)
    }

    // Room for the toast, so it covers no row.
    Item {
        visible: toast.visible
        Layout.preferredHeight: toast.implicitHeight
    }

    // The main window's toast sits under this dialog's scrim, where a click only closes the dialog.
    Toast {
        id: toast
        parent: root.background
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.gameEditor.padding
    }
}
