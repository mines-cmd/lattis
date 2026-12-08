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

    function resetLink(token: var): var {
        return {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const error = Theme.undoReset(token)
                if (error !== "")
                    root.failed(qsTr("Couldn't undo"), error)
                return error === ""
            }
        }
    }

    function save(label: string, where: string, id: string, key: string, previous: var, value: var): string {
        const error = write(where, id, key, value)
        if (error === "" && JSON.stringify(previous) !== JSON.stringify(value)) {
            const left = JSON.stringify(Library.writtenValue(where, id, key))
            offered(qsTr("%1 changed").arg(label), {
                text: qsTr("Undo"),
                isUndo: true,
                // Saving the same setting again replaces its toast: a field that saves while it's typed in.
                merge: [where, id, key].join("/"),
                run: () => {
                    const changed = JSON.stringify(Library.writtenValue(where, id, key)) !== left
                    const undoError = changed
                        ? qsTr("%1 has changed since, so it was left as it is").arg(label)
                        : root.write(where, id, key, previous)
                    if (undoError === "")
                        return true
                    root.failed(qsTr("Couldn't undo"), undoError)
                    return false
                }
            })
        }
        return error
    }
}
