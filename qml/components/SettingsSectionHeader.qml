pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

SettingsGroupHeading {
    // A muted note after the heading on its baseline (a size).
    property string trailingText

    Layout.topMargin: Theme.settingsWindow.sectionSpacing / 2
    Layout.bottomMargin: Theme.layout.spacing

    Label {
        visible: parent.trailingText !== ""
        x: parent.contentWidth + Theme.layout.spacing
        y: parent.baselineOffset - baselineOffset
        text: parent.trailingText
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
    }
}
