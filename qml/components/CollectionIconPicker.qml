pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
IconPicker {
    id: root

    property var collection: ({})
    signal failed(string title, string error)

    margins: Theme.layout.spacing
    columns: 5
    names: Icons.collectionIconNames
    current: Icons.collectionIconNames.includes(collection.icon) ? collection.icon : ""
    pathOf: name => Icons.forCollection(name)
    labelOf: name => Icons.collectionIconLabel(name)
    onPicked: name => {
        const error = Library.setCollectionIcon(collection.id, name)
        if (error !== "")
            root.failed(qsTr("Couldn't change the icon"), error)
    }
}
