pragma ComponentBehavior: Bound
import QtQuick

SettingsButton {
    implicitHeight: Theme.controls.inputHeight - 8
    leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
    rightPadding: leftPadding
}
