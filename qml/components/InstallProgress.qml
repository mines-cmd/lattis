pragma ComponentBehavior: Bound
import QtQuick

// An emulator install's bar, and other jobs': filled to `progress` (0 to 1), or a part sliding across while it's unknown (-1).
Rectangle {
    id: track

    property real progress: -1
    readonly property bool unknown: progress < 0
    property color fillColor: Theme.settingsWindow.installProgressFill
    // Where readings come at a steady pace: how long the fill takes to reach each, in ms, at a constant speed.
    // Below 0, a change eases to its place like any other.
    property int tickDuration: -1
    property int slideDuration: Theme.settingsWindow.installProgressSlideDuration

    implicitHeight: Theme.settingsWindow.installProgressHeight
    radius: Theme.settingsWindow.installProgressRadius
    color: Theme.settingsWindow.installProgressTrack
    clip: true

    Rectangle {
        id: fill
        height: parent.height
        radius: parent.radius
        color: track.fillColor
        width: track.unknown ? track.width / 3 : track.width * Math.min(1, track.progress)
        // Without motion the unknown part can't slide, so it fills the bar faintly instead.
        opacity: track.unknown && !Motion.on ? 0.5 : 1

        Binding on width {
            when: track.unknown && !Motion.on
            value: track.width
        }

        Behavior on width {
            enabled: Motion.on && !track.unknown
            MotionNumber {
                linear: track.tickDuration >= 0
                duration: track.tickDuration >= 0 ? Motion.duration(track.tickDuration)
                                                  : Motion.duration(Motion.speedMs(speed))
            }
        }

        NumberAnimation on x {
            running: track.unknown && Motion.on && track.visible
            loops: Animation.Infinite
            from: -track.width / 3
            to: track.width
            duration: Motion.duration(track.slideDuration)
            onRunningChanged: if (!running) fill.x = 0
        }
    }
}
