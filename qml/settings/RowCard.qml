pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Surface {
    id: card

    default property alias rows: column.data
    property bool panel: false
    property int padding: Theme.settingsWindow.cardPadding

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + padding * 2
    radius: Theme.settingsWindow.cardRadius
    fill: panel ? Theme.onboarding.panelBackground : Theme.settingsWindow.cardBackground
    fillEnd: panel ? Theme.onboarding.panelBackgroundEnd : Theme.settingsWindow.cardBackground
    direction: Theme.onboarding.gradientDirection
    border.color: panel ? Theme.onboarding.panelBorder : Theme.settingsWindow.cardBorder
    border.width: panel ? 1 : Theme.settingsWindow.cardBorderWidth

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: card.padding
        spacing: 0
    }
}
