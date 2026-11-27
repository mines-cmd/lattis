pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    property string section
    property string key
    property var value
    property var choices

    readonly property var remaining: (root.choices && root.value) ? root.choices.filter(c => root.value.indexOf(c) === -1) : []

    spacing: Theme.layout.spacingSmall

    function commit(list) { Theme.setValue(root.section, root.key, list) }
    function move(i, delta) {
        const list = root.value.slice()
        const j = i + delta
        if (j < 0 || j >= list.length)
            return
        const tmp = list[i]
        list[i] = list[j]
        list[j] = tmp
        commit(list)
    }
    function removeAt(i) {
        const list = root.value.slice()
        list.splice(i, 1)
        commit(list)
    }
    function add(name) {
        commit(root.value.concat([name]))
    }

    Repeater {
        model: root.value

        RowLayout {
            id: entry
            required property string modelData
            required property int index
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: entry.modelData
                color: Theme.controls.inputText
            }
            IconButton {
                implicitWidth: Theme.settingsWindow.listButtonSize; implicitHeight: Theme.settingsWindow.listButtonSize
                iconSize: Theme.settingsWindow.listIconSize
                icon: Icons.chevronRight
                rotation: -90
                enabled: entry.index > 0
                opacity: enabled ? 1 : 0.3
                onClicked: root.move(entry.index, -1)
            }
            IconButton {
                implicitWidth: Theme.settingsWindow.listButtonSize; implicitHeight: Theme.settingsWindow.listButtonSize
                iconSize: Theme.settingsWindow.listIconSize
                icon: Icons.chevronRight
                rotation: 90
                enabled: entry.index < root.value.length - 1
                opacity: enabled ? 1 : 0.3
                onClicked: root.move(entry.index, 1)
            }
            IconButton {
                implicitWidth: Theme.settingsWindow.listButtonSize; implicitHeight: Theme.settingsWindow.listButtonSize
                iconSize: Theme.settingsWindow.listIconSize
                icon: Icons.close
                onClicked: root.removeAt(entry.index)
            }
        }
    }

    SettingsComboBox {
        visible: root.remaining.length > 0
        Layout.preferredWidth: 180
        model: root.remaining
        displayText: qsTr("Add")
        onActivated: { root.add(currentText); currentIndex = -1 }
    }
}
