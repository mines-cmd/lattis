pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
RowLayout {
    id: root

    property var stages: []
    // The one under way; the ones before it are done.
    property int current: 0

    spacing: Theme.gameEditor.stageGap

    Repeater {
        model: root.stages

        ColumnLayout {
            id: stage
            required property int index
            required property string modelData
            readonly property bool reached: index <= root.current

            Layout.fillWidth: true
            spacing: Theme.layout.spacingSmall

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Theme.gameEditor.stageBarHeight
                radius: height / 2
                color: stage.reached ? Theme.accent : Theme.settingsWindow.installProgressTrack

                Behavior on color {
                    enabled: Motion.fades
                    ColorAnimation {
                        duration: Motion.fadeDuration(Theme.gameEditor.stageColorDuration)
                        easing.type: Motion.easingType
                        easing.bezierCurve: Motion.easingCurve
                    }
                }
            }
            Label {
                text: stage.modelData
                color: stage.index === root.current ? Theme.gameEditor.headingColor : Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
        }
    }
}
