pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A preset's check box (on in new games) and its command chip. What a row adds after them (the Steam page's
// count and menu) goes in as its children. See docs/code/qml.md.
RowLayout {
    id: row

    required property var entry

    signal failed(string error)

    spacing: Theme.layout.spacing

    SettingsCheckBox {
        text: row.entry.name
        checked: Library.steam.defaultPresets.includes(row.entry.id)
        onToggled: {
            const ids = Library.steam.defaultPresets.filter(p => p !== row.entry.id)
            if (checked)
                ids.push(row.entry.id)
            // In the presets' order, so the file doesn't depend on the clicks'.
            const error = Library.setSteamValue("default_presets",
                Library.steam.presets.map(p => p.id).filter(p => ids.includes(p)))
            if (error !== "")
                row.failed(error)
        }
    }
    PresetCommandTag { adds: row.entry.adds }
}
