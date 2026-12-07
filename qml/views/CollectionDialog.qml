pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: false
    size: "small"
    footerVisible: false

    // "new" makes a collection holding `ids` (none from the collections popup), "save" one from the
    // filters now on, "edit" changes `collectionId`.
    property string mode: "new"
    property var ids: []
    property string collectionId
    signal failed(string title, string error)

    // The form outlives the dialog, so it is loaded before open() or the last collection shows for a frame.
    function prepare() { form.load() }

    function finish(error) {
        close()
        if (error !== "")
            failed(mode === "edit" ? qsTr("Couldn't save the collection") : qsTr("Couldn't make the collection"), error)
    }

    width: Math.min(Theme.collections.editWidth, parent.width - 2 * Theme.gameEditor.padding)
    height: Math.min(implicitHeight, parent.height * Theme.gameEditor.maxHeight)

    onOpened: form.load()

    CollectionEditForm {
        id: form
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: implicitHeight
        collectionId: root.mode === "edit" ? root.collectionId : ""
        ids: root.ids
        fromFilters: root.mode === "save"
        onFinished: error => root.finish(error)
        onCancelled: root.close()
    }
}
