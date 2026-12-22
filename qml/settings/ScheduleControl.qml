pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One kind's interval on the Backup card: a list of presets, and a days field beside it for Custom.
RowLayout {
    id: root
    spacing: Theme.layout.spacing

    // "library" or "saves".
    required property string kind
    // The interval now, in days (0 is Off).
    required property int days
    // The page's error line takes what couldn't be saved.
    signal failed(string error)

    // Off, then the presets, then Custom: the same order as Schedule::presets().
    readonly property var presets: [1, 3, 7, 14, 30]
    readonly property var names: [qsTr("Off"), qsTr("Every day"), qsTr("Every 3 days"), qsTr("Every week"),
                                  qsTr("Every 2 weeks"), qsTr("Every month"), qsTr("Custom…")]
    // Picking Custom keeps it shown as Custom, even at 7 days, until another choice or a number that is a preset.
    property bool custom: false
    readonly property int presetIndex: days === 0 ? 0 : presets.indexOf(days) + 1
    readonly property bool showsCustom: custom || (days > 0 && presetIndex === 0)
    // What Custom starts from: the last number typed, else 7.
    property int lastCustom: 7

    function set(value) {
        const error = Backups.setScheduleDays(kind, value)
        if (error !== "")
            failed(error)
    }

    SettingsComboBox {
        id: combo
        Layout.preferredWidth: Theme.settingsWindow.toolbarHeight * 4
        model: root.names
        currentIndex: root.showsCustom ? root.names.length - 1 : root.presetIndex
        onActivated: index => {
            if (index === root.names.length - 1) {
                root.custom = true
                const start = root.days > 0 && root.presetIndex === 0 ? root.days : root.lastCustom
                root.set(start)
            } else {
                root.custom = false
                root.set(index === 0 ? 0 : root.presets[index - 1])
            }
        }
    }

    PlainLabel {
        visible: root.showsCustom
        text: qsTr("Every")
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
    }
    SettingsTextField {
        id: daysField
        visible: root.showsCustom
        Layout.preferredWidth: Theme.settingsWindow.toolbarHeight + 12
        implicitHeight: Theme.controls.inputHeight
        horizontalAlignment: TextInput.AlignHCenter
        validator: IntValidator { bottom: 1; top: 365 }
        text: root.days
        onEditingFinished: {
            const value = parseInt(text)
            if (isNaN(value) || value < 1) {
                text = Qt.binding(() => root.days)
                return
            }
            if (value !== root.days) {
                root.lastCustom = value
                root.set(value)
            }
            // A number that is a preset comes back as the preset.
            if (root.presets.includes(value))
                root.custom = false
            text = Qt.binding(() => root.days)
        }
    }
    PlainLabel {
        visible: root.showsCustom
        text: qsTr("days")
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
    }
}
