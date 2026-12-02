pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    liftsToasts: false

    // Every toast still up when the dialog closed, as `ToastStack.push` takes them, with what is
    // left of each one's time.
    signal toastsHandedOver(var toasts)

    // `failure` is the title where `text` is an error, else empty.
    function report(failure, text, link) {
        if (failure !== "")
            toast.fail(failure, text, link)
        else
            toast.show(text, link)
    }

    carded: true
    size: "medium"
    title: qsTr("Problems")

    readonly property var problems: Problems.entries
    onProblemsChanged: if (problems.length === 0) close()

    onClosed: {
        const left = toast.handOver()
        if (left.length > 0)
            toastsHandedOver(left)
        toast.dismiss()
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
    ToastStack {
        id: toast
        liftable: false
        parent: root.background
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.gameEditor.padding
    }
}
