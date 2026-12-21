pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A tab of GameEditor; the editor keeps the state and reads these controls.
ColumnLayout {
    id: root

    required property var editor
    property alias titleField: titleField
    property alias descriptionArea: descriptionArea
    property alias yearField: yearField
    property alias rating: rating
    property alias favoriteSwitch: favoriteSwitch
    property alias hoursField: hoursField
    property alias minutesField: minutesField
    property alias lastPlayedEditor: lastPlayedEditor
    property alias statusBox: statusBox
    property alias tagsEditor: tagsEditor

    Layout.fillWidth: true
    Layout.fillHeight: false // as tall as its cards; layouts fill by default
    Layout.alignment: Qt.AlignTop
    spacing: Theme.gameEditor.cardSpacing

    EditorCard {
        title: qsTr("About")
        actions: EditorTextAction {
            text: root.editor.lookupStatus.phase === "running" ? qsTr("Cancel lookup") : qsTr("Look up in IGDB")
            iconPath: Icons.search
            clickable: Metadata.hasIgdbKeys && titleField.text.trim() !== ""
            tip: qsTr("Fill in the title, description and year from IGDB, and add the tags that fit")
            disabledTip: Metadata.hasIgdbKeys ? "" : qsTr("Add your API keys in Settings → Metadata")
            onClicked: root.editor.lookUp()
        }

        EditorField {
            label: qsTr("Title")
            marked: root.editor.fromLookup("title", titleField.text)

            SettingsTextField {
                id: titleField
                Layout.fillWidth: true
                onAccepted: root.editor.save()
            }
        }

        EditorField {
            visible: root.editor.addingProgram
            label: qsTr("It's an installer")
            help: qsTr("Runs this file to install the game with Proton, then finds the game it installed. "
                       + "Lattis asks about files that look like installers; turn this on for one it didn't.")

            SettingsSwitch {
                checked: false
                onToggled: {
                    if (!checked)
                        return
                    root.editor.switchToInstaller()
                }
            }
        }

        EditorField {
            label: qsTr("Description")
            marked: root.editor.fromLookup("description", descriptionArea.text)

            // Not a ScrollView: it keeps the wheel even with nothing to scroll, and the page stays put.
            Flickable {
                id: descriptionBox
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.gameEditor.descriptionHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: SettingsScrollBar {
                    id: descriptionBar
                    thin: true
                    trackless: true
                    padding: Theme.layout.spacingSmall
                }

                // The Flickable's own wheel handling lets a mouse wheel scroll the page along with the text.
                MouseArea {
                    parent: descriptionBox
                    anchors.fill: parent
                    acceptedButtons: Qt.NoButton
                    // It lies over the text area, whose own cursor doesn't show through it.
                    cursorShape: Qt.IBeamCursor
                    onWheel: wheel => {
                        const end = descriptionBox.contentHeight - descriptionBox.height
                        if (end <= 0) {
                            wheel.accepted = false
                            return
                        }
                        const step = wheel.pixelDelta.y || wheel.angleDelta.y / 120
                            * Application.styleHints.wheelScrollLines * descriptionArea.cursorRectangle.height
                        descriptionBox.contentY = Math.max(0, Math.min(end, descriptionBox.contentY - step))
                    }
                }

                TextArea.flickable: TextArea {
                    id: descriptionArea
                    wrapMode: TextEdit.Wrap
                    rightPadding: descriptionBar.visible ? descriptionBar.width : leftPadding
                    selectByMouse: true
                    color: Theme.controls.inputText
                    placeholderText: qsTr("A paragraph or two about the game")
                    placeholderTextColor: Theme.controls.placeholderColor
                    // Tab moves on, as in the other fields, instead of typing a tab.
                    KeyNavigation.tab: yearField
                    KeyNavigation.backtab: titleField
                    HoverHandler { id: descriptionPointer }
                    ContextMenu.menu: TextContextMenu { field: descriptionArea; pointer: descriptionPointer }
                    background: Rectangle {
                        radius: Theme.controls.inputRadius
                        color: Theme.controls.inputBackground
                        border.color: descriptionArea.activeFocus ? Theme.controls.inputBorderFocus
                                                                  : Theme.controls.inputBorder
                        border.width: descriptionArea.activeFocus ? Theme.controls.inputBorderFocusWidth
                                                                  : Theme.controls.inputBorderWidth
                    }
                }
            }
        }
    }

    EditorCard {
        title: qsTr("Details")

        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: Theme.gameEditor.detailsColumnSpacing
            rowSpacing: Theme.gameEditor.rowSpacing

            EditorField {
                Layout.fillWidth: false
                label: qsTr("Year")
                marked: root.editor.fromLookup("year", yearField.text)

                SettingsTextField {
                    id: yearField
                    Layout.preferredWidth: Theme.gameEditor.shortFieldWidth
                    placeholderText: qsTr("Unknown")
                    validator: IntValidator { bottom: 1; top: 9999 }
                    onAccepted: root.editor.save()
                }
            }
            EditorField {
                Layout.fillWidth: false
                label: qsTr("Rating")
                labelTip: qsTr("Double-click the stars to clear the rating")
                marked: root.editor.fromLookup("rating", root.editor.ratingText(rating.value))
                    || (!root.editor.adding && root.editor.game.ratingSource === "igdb" && rating.value === root.editor.game.rating)

                RatingEditor {
                    id: rating
                    Layout.preferredHeight: yearField.implicitHeight
                }
            }
            EditorField {
                label: qsTr("Favorite")

                SettingsSwitch {
                    id: favoriteSwitch
                    Layout.preferredHeight: yearField.implicitHeight
                }
            }

            EditorField {
                Layout.fillWidth: false
                label: qsTr("Play time")
                marked: root.editor.onSteam
                markerText: qsTr("from Steam")

                RowLayout {
                    spacing: Theme.layout.spacing
                    enabled: !root.editor.onSteam
                    opacity: root.editor.onSteam ? Theme.gameEditor.readOnlyOpacity : 1

                    StepField {
                        id: hoursField
                        minDigits: 4
                        placeholderText: "0"
                        // The most that still fits play_minutes with 59 minutes.
                        validator: IntValidator { bottom: 0; top: 35791393 }
                        onStepped: direction => root.editor.setPlayMinutes(root.editor.playMinutes() + 60 * direction)
                        onEditingFinished: root.editor.setPlayMinutes(root.editor.playMinutes())
                        onAccepted: root.editor.save()
                    }
                    Label {
                        text: qsTr("h")
                        color: Theme.gameEditor.labelColor
                    }
                    StepField {
                        id: minutesField
                        Layout.leftMargin: Theme.layout.spacing
                        placeholderText: "00"
                        validator: IntValidator { bottom: 0; top: 59 }
                        onStepped: direction => root.editor.setPlayMinutes(root.editor.playMinutes() + direction)
                        onEditingFinished: root.editor.setPlayMinutes(root.editor.playMinutes())
                        onAccepted: root.editor.save()
                    }
                    Label {
                        text: qsTr("m")
                        color: Theme.gameEditor.labelColor
                    }
                }
            }
            EditorField {
                Layout.fillWidth: false
                label: qsTr("Last played")
                marked: root.editor.onSteam
                markerText: qsTr("from Steam")

                DateEditor {
                    id: lastPlayedEditor
                    enabled: !root.editor.onSteam
                    opacity: root.editor.onSteam ? Theme.gameEditor.readOnlyOpacity : 1
                    Layout.preferredHeight: yearField.implicitHeight
                    onAccepted: root.editor.save()
                }
            }
            EditorField {
                label: qsTr("Status")

                SettingsComboBox {
                    id: statusBox
                    Layout.preferredHeight: yearField.implicitHeight
                    Layout.fillWidth: true
                    model: root.editor.statuses.map(s => s.name)
                }
            }
        }
    }

    EditorCard {
        title: qsTr("Tags")

        TagsEditor {
            id: tagsEditor
            Layout.fillWidth: true
        }
    }
}
