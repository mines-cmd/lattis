pragma Singleton
import QtQuick

// See docs/code/qml.md.
QtObject {
    id: root

    signal offered(string text, var link)
    signal failed(string title, string error)

    // The writes live here, by name and id, because the row that made a change may be gone when it is undone.
    function write(where: string, id: string, key: string, value: var): string {
        switch (where) {
        case "steam": return Library.setSteamValue(key, value)
        case "heroic": return Library.setHeroicValue(key, value)
        case "emulator": return Library.setEmulatorValue(id, key, value)
        case "platform": return Library.setPlatformValue(id, key, value)
        case "launch": return GameRunner.setLaunchValue(key, value)
        }
        return ""
    }

    function save(label: string, where: string, id: string, key: string, previous: var, value: var): string {
        const error = write(where, id, key, value)
        if (error === "" && JSON.stringify(previous) !== JSON.stringify(value)) {
            offered(qsTr("%1 changed").arg(label), {
                text: qsTr("Undo"),
                isUndo: true,
                run: () => {
                    const undoError = root.write(where, id, key, previous)
                    if (undoError !== "")
                        root.failed(qsTr("Couldn't undo"), undoError)
                }
            })
        }
        return error
    }
}
