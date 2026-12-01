pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
SettingsMenu {
    id: root

    property var media: ({})
    // Set by the Gallery, whose items belong to a game: adds Go to game.
    property string gameId

    signal failed(string title, string error)
    signal gameRequested(string id)

    atPointer: true

    readonly property bool favorite: Library.mediaFavoriteRevision >= 0 && Library.isMediaFavorite(media.path ?? "")

    SettingsMenuItem {
        text: root.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        onTriggered: {
            const problem = Library.setMediaFavorite(root.media.path, !root.favorite)
            if (problem)
                root.failed(qsTr("Couldn't update favorites"), problem)
        }
    }
    SettingsMenuItem {
        text: qsTr("Show in folder")
        onTriggered: {
            if (!Library.showClipFolder(root.media.folder))
                root.failed(qsTr("Couldn't open the folder"), qsTr("Couldn't open %1").arg(root.media.folder))
        }
    }
    SettingsMenuItem {
        want: root.gameId !== ""
        text: qsTr("Go to game")
        onTriggered: Qt.callLater(() => root.gameRequested(root.gameId))
    }
}
