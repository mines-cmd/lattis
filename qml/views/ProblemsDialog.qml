pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    signal message(string text, var link)

    carded: true
    size: "medium"
    title: qsTr("Problems")

    readonly property var problems: Problems.entries
    onProblemsChanged: if (problems.length === 0) close()

    ProblemsList {
        Layout.fillWidth: true
        inDialog: true
        problems: root.problems
        onMessage: (text, link) => root.message(text, link)
    }
}
