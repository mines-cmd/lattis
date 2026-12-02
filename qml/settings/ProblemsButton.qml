pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // Whose problems this page's button counts (Problems' sources).
    property var sources: []
    // Only those whose message names this, such as one of the library's files.
    property string about: ""
    readonly property var problems: Problems.entries.filter(
        p => p.sources.some(s => sources.includes(s)) && p.message.includes(about))

    signal message(string text, var link)
    signal failed(string title, string error, var link)

    function open() { problemsPopup.open() }

    objectName: "problemsButton"

    onProblemsChanged: if (problems.length === 0) problemsPopup.close()

    visible: problems.length > 0
    Layout.preferredWidth: problemsLabel.implicitWidth + 20
    Layout.preferredHeight: Theme.settingsWindow.toolbarHeight
    radius: Theme.controls.inputRadius
    color: Theme.controls.problemsBackground

    Label {
        id: problemsLabel
        anchors.centerIn: parent
        text: qsTr("%n problem(s)", "", root.problems.length)
        color: Theme.controls.problemsText
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: problemsPopup.visible = !problemsPopup.visible
    }

    MotionPopup {
        id: problemsPopup
        y: parent.height + 4
        x: parent.width - width
        width: Theme.settingsWindow.problemsWidth
        padding: Theme.layout.spacing
        background: PopoverBackground {}
        contentItem: ProblemsList {
            problems: root.problems
            onMessage: (text, link) => root.message(text, link)
            onFailed: (title, error, link) => root.failed(title, error, link)
        }
    }
}
