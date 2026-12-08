pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: true
    size: "medium"
    title: qsTr("Add a game")
    closeDips: true
    sectionSpacing: Theme.layout.spacing

    // Library.installedApps() as it was when the dialog opened.
    property var apps: []
    property string view: "games"
    signal appPicked(var app)
    signal fileRequested()

    readonly property string query: search.text.trim()
    readonly property var games: apps.filter(a => a.game)
    readonly property var matches: query === "" ? apps : apps.filter(a => matchesQuery(a))
    readonly property var shown: view === "games" ? matches.filter(a => a.game) : matches
    readonly property var rows: shown.map(a => ({
        title: a.title, detail: a.detail, iconUrl: a.iconUrl, done: a.existing !== "",
        tag: a.existing !== "" ? qsTr("In your library") : a.kind === "flatpak" ? "Flatpak" : "AppImage"
    }))

    function matchesQuery(app) {
        const needle = query.toLowerCase()
        return app.title.toLowerCase().includes(needle) || app.detail.toLowerCase().includes(needle)
    }

    function openWith(found) {
        view = found.some(a => a.game) ? "games" : "all"
        apps = found
        open()
    }

    function pick(index) {
        const app = shown[index]
        close()
        appPicked(app)
    }

    function chooseFile() {
        close()
        fileRequested()
    }

    function flipView() {
        view = view === "games" ? "all" : "games"
    }

    // The screenshot hook (LATTIS_ADD_DIALOG).
    function stepForScreenshot(step) {
        const [name, value] = step.split("=")
        switch (name) {
        case "search": search.text = value; break
        case "view": view = value; break
        case "down": list.move(parseInt(value)); break
        case "focus": list.focusList(); break
        case "pick": list.pickCurrent(); break
        }
    }

    // Typing anywhere in the dialog searches.
    function typed(event) {
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
                || event.text.trim().length !== 1 || event.text.charCodeAt(0) < 32 || search.activeFocus)
            return
        search.forceActiveFocus()
        search.insert(search.length, event.text)
        event.accepted = true
    }

    function takesEscape(event) {
        if (event.key === Qt.Key_Escape && search.text !== "")
            event.accepted = true
    }

    function escapePressed(event) {
        event.accepted = search.text !== ""
        if (event.accepted) {
            search.clear()
            search.forceActiveFocus()
        }
    }

    // Not from the list, if the keys got there while the dialog was still growing.
    onOpened: if (!list.listFocused) search.forceActiveFocus()

    ColumnLayout {
        Layout.fillWidth: true
        // With the title row's own spacing, the room the footer gets above it.
        Layout.topMargin: Theme.layout.spacingSmall + 2
        Layout.bottomMargin: Theme.layout.spacingSmall
        spacing: Theme.layout.spacing

        Keys.onPressed: event => root.typed(event)
        Keys.onShortcutOverride: event => root.takesEscape(event)
        Keys.onEscapePressed: event => root.escapePressed(event)

        Shortcut {
            sequence: "Ctrl+O"
            enabled: root.opened
            onActivated: root.chooseFile()
        }
        Shortcut {
            sequences: ["Ctrl+Tab", "Ctrl+Shift+Tab"]
            enabled: root.opened
            onActivated: root.flipView()
        }

        SettingsSearchField {
            id: search
            Layout.fillWidth: true
            implicitHeight: Theme.gameEditor.appSearchHeight
            clearHoverBackground: Theme.controls.buttonHoverBackground
            placeholderText: qsTr("Search installed apps…")
            Keys.onUpPressed: list.move(-1)
            Keys.onDownPressed: list.move(1)
            Keys.onReturnPressed: list.pickCurrent()
            Keys.onEnterPressed: list.pickCurrent()
        }

        RowLayout {
            Layout.fillWidth: true

            SegmentedToggle {
                implicitHeight: Theme.controls.inputHeight
                radius: Theme.controls.inputRadius
                inset: Theme.layout.spacingSmall - 1
                labelPadding: 2 * Theme.layout.spacing - 2
                trackColor: Theme.controls.inputBackground
                outlined: false
                slides: true
                accessibleName: qsTr("Which apps are listed")
                choices: [{ id: "games", text: qsTr("Games") }, { id: "all", text: qsTr("All apps") }]
                current: root.view
                onPicked: id => root.view = id
            }
            Item { Layout.fillWidth: true }
            Label {
                readonly property string total: root.apps.length === 1 ? qsTr("1 app")
                                                                       : qsTr("%1 apps").arg(root.apps.length)
                text: root.view !== "games" ? total
                      : root.apps.length === 1 ? qsTr("%1 of 1 app").arg(root.games.length)
                      : qsTr("%1 of %2 apps").arg(root.games.length).arg(root.apps.length)
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.font.smallSize
                font.features: { "tnum": 1 }
            }
        }

        DialogCard {
            Layout.fillWidth: true
            implicitHeight: list.implicitHeight

            PickList {
                id: list
                anchors.fill: parent
                model: root.rows
                query: root.query
                detailed: true
                keyboard: true
                fixedHeight: true
                rowHeight: Theme.gameEditor.appRowHeight
                padding: Theme.layout.spacingSmall
                rowRadius: Theme.controls.inputRadius
                rowHighlight: Theme.gameEditor.appRowHighlight
                rowPressed: Theme.gameEditor.appRowPressed
                titleColor: Theme.controls.labelColor
                onPicked: index => root.pick(index)

                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width
                    spacing: Theme.layout.spacing + 2

                    readonly property bool searching: root.query !== ""
                    readonly property bool elsewhere: searching && root.view === "games" && root.matches.length > 0

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: parent.searching ? qsTr("No apps match") : qsTr("No games among your apps")
                        color: Qt.alpha(Theme.controls.labelColor, Theme.gameEditor.appLabelOpacity)
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        visible: !parent.searching
                        text: root.apps.length === 1 ? qsTr("1 other app is installed.")
                                                     : qsTr("%1 other apps are installed.").arg(root.apps.length)
                        color: Theme.gameEditor.hintColor
                    }
                    TextLink {
                        Layout.alignment: Qt.AlignHCenter
                        text: !parent.searching ? qsTr("Show all apps")
                              : parent.elsewhere ? qsTr("Look in All apps") : qsTr("Choose a file…")
                        textColor: Qt.lighter(Theme.segmented.checkedText, Theme.segmented.lightBrightness)
                        hoverColor: textColor
                        underlined: hovered
                        underlineColor: textColor
                        Keys.onPressed: event => root.typed(event)
                        onClicked: {
                            if (parent.searching && !parent.elsewhere) {
                                root.chooseFile()
                                return
                            }
                            root.view = "all"
                            search.forceActiveFocus()
                        }
                    }
                }
            }
        }
    }

    footerStart: [
        SettingsButton {
            text: qsTr("Choose a file…")
            iconPath: Icons.folder
            font.weight: Theme.gameEditor.appTitleWeight
            Keys.onPressed: event => root.typed(event)
            onClicked: root.chooseFile()
        }
    ]
    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            font.weight: Theme.gameEditor.appTitleWeight
            Keys.onPressed: event => root.typed(event)
            onClicked: root.close()
        }
    ]
}
