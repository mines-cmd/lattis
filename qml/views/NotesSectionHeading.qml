import QtQuick
import QtQuick.Controls.Basic

// A section's heading in the Release notes window ("Lattis", "Other updates · 3"), set like the notification center's.
// See docs/code/qml.md.
PlainLabel {
    required property string heading
    property int count: -1

    leftPadding: Theme.notifications.sectionPadding / 2
    bottomPadding: Theme.layout.spacingSmall
    text: {
        const t = count >= 0 ? qsTr("%1 · %2").arg(heading).arg(count) : heading
        return Theme.font.labelUppercase ? t.toUpperCase() : t
    }
    color: Theme.notifications.sectionText
    font.pixelSize: Theme.notifications.sectionSize
    font.weight: Theme.font.emphasisWeight
    font.letterSpacing: Theme.font.labelLetterSpacing
}
