pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    // What the page scrolls. A Loader or another item that isn't part of that column goes in `extras`.
    default property alias content: column.data
    property alias contentSpacing: column.spacing
    // The row above the error line: search, buttons, ProblemsButton. Empty, there is no row.
    property alias toolbar: toolbarRow.data
    property bool toolbarShown: toolbarRow.children.length > 0
    // -1: as tall as its items.
    property real toolbarHeight: Theme.settingsWindow.toolbarHeight
    property alias errorText: error.text
    property alias errorFormat: error.textFormat
    // A page built on a ListView sets `scrolls: false` and puts its list in `below`, where the
    // scrolling column would be.
    property bool scrolls: true
    property alias below: frame.data
    // Between the scrolling column and the scroll bar.
    property real scrollGap: Theme.layout.spacing
    property alias extras: root.data
    readonly property alias flickable: flick
    readonly property alias contentColumn: column

    property string currentSection
    function jumpTo(section) {}
    function jumpBy(step) {}
    function focusSearch() {}
    function clearSearch() { return false }

    ColumnLayout {
        id: frame
        anchors.fill: parent
        anchors.margins: Theme.settingsWindow.contentPadding
        spacing: Theme.layout.spacing

        RowLayout {
            id: toolbarRow
            visible: root.toolbarShown
            Layout.fillWidth: true
            Layout.preferredHeight: root.toolbarHeight
            spacing: Theme.layout.spacing
        }

        Label {
            id: error
            visible: text !== ""
            Layout.fillWidth: true
            color: Theme.controls.problemsText
            font.pixelSize: Theme.controls.descriptionFontSize
            wrapMode: Text.WordWrap
        }

        Flickable {
            id: flick
            visible: root.scrolls
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: column.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: SettingsScrollBar { id: scrollBar }

            ColumnLayout {
                id: column
                width: flick.width - scrollBar.width - root.scrollGap
                spacing: 0
            }
        }
    }
}
