pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Label {
    Layout.fillWidth: true
    color: Theme.gameEditor.labelColor
    font.weight: Theme.font.strongWeight
    wrapMode: Text.WordWrap
}
