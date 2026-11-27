pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Label {
    color: Theme.controls.descriptionColor
    font.pixelSize: Theme.controls.descriptionFontSize
    wrapMode: Text.WordWrap

    HoverHandler {
        enabled: parent.hoveredLink !== ""
        cursorShape: Qt.PointingHandCursor
    }
}
