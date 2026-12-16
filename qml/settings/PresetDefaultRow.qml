pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A preset's check box (on in new games) and its command chip. What a row adds after them (the Steam page's
// count and menu) goes in as its children. See docs/code/qml.md.
RowLayout {
    id: row

    required property var entry
    // The setting this row edits: [steam] "default_presets" (Steam), "default_proton_presets" or
    // "default_linux_presets", or "heroic_default_presets" for [heroic] default_presets.
    property string key: "default_presets"

    readonly property var ticked: key === "default_proton_presets" ? Library.steam.defaultProtonPresets
        : key === "default_linux_presets" ? Library.steam.defaultLinuxPresets
        : key === "heroic_default_presets" ? Library.heroic.defaultPresets
        : Library.steam.defaultPresets

    signal failed(string error)

    spacing: Theme.layout.spacing

    SettingsCheckBox {
        text: row.entry.name
        checked: row.ticked.includes(row.entry.id)
        onToggled: {
            const ids = row.ticked.filter(p => p !== row.entry.id)
            if (checked)
                ids.push(row.entry.id)
            // In the presets' order, so the file doesn't depend on the clicks'.
            const ordered = Library.steam.presets.map(p => p.id).filter(p => ids.includes(p))
            const error = row.key === "heroic_default_presets"
                ? Library.setHeroicValue("default_presets", ordered)
                : Library.setSteamValue(row.key, ordered)
            if (error !== "")
                row.failed(error)
        }
    }
    PresetCommandTag { adds: row.entry.adds }
}
