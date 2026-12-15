pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Rectangle {
    property bool outset: false

    visible: Theme.settingsWindow.rowDividers
    Layout.fillWidth: true
    Layout.leftMargin: outset ? -(Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding) : 0
    Layout.rightMargin: outset ? -(Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding) : 0
    implicitHeight: 1
    color: Theme.settingsWindow.rowDivider
}
