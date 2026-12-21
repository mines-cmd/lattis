pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

TextField {
    id: root

    property color fieldBackground: Theme.frost.enabled ? Theme.frost.control : Theme.controls.inputBackground
    property color textColor: Theme.controls.inputText
    property color placeholderColor: Theme.controls.placeholderColor
    property bool invalid: false
    // What a field that saves as it's left shows of the saved value, put back when the save fails.
    property var savedText

    // Called before a save; editingFinished does it for a field that saves on that.
    function watchSave() {
        if (savedText !== undefined)
            FailedSaves.watch(root, () => root.text = Qt.binding(() => root.savedText))
    }
    onEditingFinished: watchSave()

    property var lastSaved
    onSavedTextChanged: {
        // Not over what is being typed.
        if (lastSaved !== undefined && savedText !== lastSaved && (!activeFocus || text === lastSaved.toString()))
            text = savedText
        lastSaved = savedText
    }

    implicitHeight: Theme.controls.inputHeight
    selectByMouse: true
    readonly property bool masked: echoMode === TextInput.Password

    color: masked ? Theme.controls.secretDotColor : root.textColor
    passwordCharacter: "●"
    Binding { root.font.pixelSize: Theme.controls.secretDotSize; when: root.masked }
    Binding { root.font.letterSpacing: Theme.controls.secretDotSpacing; when: root.masked }
    placeholderTextColor: root.placeholderColor
    verticalAlignment: TextInput.AlignVCenter

    HoverHandler { id: fieldPointer }
    ContextMenu.menu: TextContextMenu { field: root; pointer: fieldPointer }

    background: Rectangle {
        radius: Theme.controls.inputRadius
        color: root.fieldBackground
        border.color: root.invalid ? Theme.controls.inputBorderInvalid
                      : root.activeFocus ? Theme.controls.inputBorderFocus : Theme.controls.inputBorder
        border.width: root.activeFocus || root.invalid ? Theme.controls.inputBorderFocusWidth : Theme.controls.inputBorderWidth

        Behavior on border.color { enabled: Motion.fades; MotionColor {} }
    }
}
