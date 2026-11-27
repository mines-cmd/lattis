import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: root

    property var problems: []

    signal message(string text, var link)

    function open() { problemsPopup.open() }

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
        width: 420
        padding: Theme.layout.spacing
        background: PopoverBackground { fill: Theme.controls.problemsBackground }
        contentItem: ProblemsList {
            problems: root.problems
            onMessage: (text, link) => root.message(text, link)
        }
    }
}
