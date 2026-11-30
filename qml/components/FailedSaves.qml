pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
QtObject {
    id: root

    property var waiting: []

    // For a control that is changing, called before whoever saves the change: `then` runs afterwards if that save
    // failed, as the saved value didn't change and so nothing else would put it back.
    function watch(control, then) {
        waiting.push({ control: control, then: then, before: Problems.failedSaves() })
        // Not a function made here: Qt.callLater takes two from the same line for one, and would run only one.
        Qt.callLater(root.settle)
    }

    function settle() {
        const watched = waiting
        waiting = []
        const failed = Problems.failedSaves()
        for (const entry of watched)
            if (entry.control && entry.before !== failed)
                entry.then()
    }

    // watch(), reading `names` from their bindings again.
    function reread(control, names) {
        watch(control, () => {
            for (const name of names) {
                // Letting go of a property puts its binding back, which runs it.
                const hold = holder.createObject(root, { when: false, target: control, property: name,
                                                         value: control[name] })
                hold.when = true
                hold.when = false
                hold.destroy()
            }
        })
    }

    readonly property Component holder: Component {
        Binding { restoreMode: Binding.RestoreBindingOrValue }
    }
}
