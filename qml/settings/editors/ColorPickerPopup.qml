pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

MotionPopup {
    id: root

    signal colorPicked(color c)
    signal referencePicked(string reference, color c)
    signal removeRequested()

    property bool removable: false
    // A field to type the code in, for lists whose swatches don't carry one.
    property bool showCode: false

    property real hue: 0
    property real sat: 1
    property real val: 1
    property real alpha: 1
    property bool settingFromColor: false
    property var themeColors: []
    property string reference: ""
    property string excludedName: "" // a palette color can't reference itself

    function setFromColor(c) {
        settingFromColor = true
        // A gray has no hue (-1); keep the strip where it was.
        if (c.hsvHue >= 0)
            hue = c.hsvHue
        sat = c.hsvSaturation
        val = c.hsvValue
        alpha = c.a
        settingFromColor = false
    }

    function openFor(anchorItem, initial, raw) {
        if (opened) {
            close()
            return
        }
        setFromColor(initial)
        reference = (typeof raw === "string" && raw.startsWith("@")) ? raw : ""
        themeColors = Theme.paletteColors().filter(t => t.name !== excludedName).slice(0, Theme.colorPicker.themeColumns
                                                     * Theme.colorPicker.themeRows)
        parent = anchorItem
        placing = true
        place()
        open()
    }

    // The height is only final once the layout has caught up with what openFor() just changed
    // (the theme colors, the code field), so the placement is redone until the popup has opened.
    property bool placing: false
    onImplicitHeightChanged: if (placing) place()
    onOpened: placing = false
    onClosed: placing = false

    function place() {
        // Line up with the swatch's right edge (editors sit on the right), and open above it
        // when there's no room below. `margins` then keeps it inside the window regardless.
        // Whole pixels, or the outline blurs unevenly.
        x = Math.round(parent.width - width)
        const below = parent.mapToItem(null, 0, parent.height).y + 4
        const fitsBelow = below + implicitHeight + margins <= parent.Window.height
        y = Math.round(fitsBelow ? parent.height + 4 : -implicitHeight - 4)
    }

    function currentColor() {
        return Qt.hsva(hue, sat, val, alpha)
    }

    readonly property string code: {
        const c = Qt.hsva(hue, sat, val, alpha)
        const toHex = n => Math.round(n * 255).toString(16).padStart(2, "0")
        return "#" + toHex(c.r) + toHex(c.g) + toHex(c.b) + (c.a < 1 ? toHex(c.a) : "")
    }

    function pickFromStrips() {
        if (settingFromColor)
            return
        reference = ""
        colorPicked(currentColor())
    }

    onHueChanged: pickFromStrips()
    onSatChanged: pickFromStrips()
    onValChanged: pickFromStrips()
    onAlphaChanged: pickFromStrips()

    padding: Theme.colorPicker.padding
    margins: Theme.layout.spacing
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    background: PopoverBackground {
        fill: Theme.colorPicker.background
        borderColor: Theme.colorPicker.border
        borderWidth: Theme.colorPicker.borderWidth
    }

    component Marker: Rectangle {
        color: "transparent"
        border.color: Theme.colorPicker.markerOutline
        border.width: Theme.layout.hairlineWidth
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            color: "transparent"
            radius: Math.max(0, parent.radius - 1)
            border.color: Theme.colorPicker.marker
            border.width: 2  // ui-lint: allow the marker's inner ring must stay visible on any picked color
        }
    }

    component Checker: Canvas {
        property real radius: 0
        readonly property var look: [Theme.colorPicker.checkerSize, Theme.colorPicker.checkerLight,
                                     Theme.colorPicker.checkerDark, radius]
        onLookChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.beginPath()
            ctx.roundedRect(0, 0, width, height, radius, radius)
            ctx.clip()
            const size = Theme.colorPicker.checkerSize
            for (let y = 0; y < height; y += size) {
                for (let x = 0; x < width; x += size) {
                    ctx.fillStyle = ((x + y) / size) % 2 === 0 ? Theme.colorPicker.checkerLight
                                                               : Theme.colorPicker.checkerDark
                    ctx.fillRect(x, y, size, size)
                }
            }
        }
    }

    component StripMarker: Marker {
        required property Item strip
        required property real position
        x: -3
        y: position * strip.height - height / 2
        width: strip.width + 6
        height: 7
        radius: 2  // ui-lint: allow marker geometry on a 7 px strip handle, not a corner style
    }

    component StripArea: MouseArea {
        signal picked(real position)
        anchors.fill: parent
        preventStealing: true
        onPressed: mouse => picked(Math.max(0, Math.min(1, mouse.y / height)))
        onPositionChanged: mouse => { if (pressed) picked(Math.max(0, Math.min(1, mouse.y / height))) }
    }

    ColumnLayout {
        width: parent.width
        spacing: Theme.controls.controlSpacing

        RowLayout {
            id: pickerRow
            spacing: Theme.controls.controlSpacing

            Item {
                id: svSquare
                Layout.preferredWidth: Theme.colorPicker.size
                Layout.preferredHeight: Theme.colorPicker.size

                Rectangle {
                    anchors.fill: parent
                    color: Qt.hsva(root.hue, 1, 1, 1)
                }
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: "#ffffffff" }  // ui-lint: allow the saturation/value masks are the picker's math, not styling
                        GradientStop { position: 1; color: "#00ffffff" }  // ui-lint: allow the saturation/value masks are the picker's math, not styling
                    }
                }
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: "#00000000" }  // ui-lint: allow the saturation/value masks are the picker's math, not styling
                        GradientStop { position: 1; color: "#ff000000" }  // ui-lint: allow the saturation/value masks are the picker's math, not styling
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    preventStealing: true
                    onPositionChanged: mouse => { if (pressed) update(mouse) }
                    onPressed: mouse => update(mouse)
                    function update(mouse) {
                        root.sat = Math.max(0, Math.min(1, mouse.x / width))
                        root.val = 1 - Math.max(0, Math.min(1, mouse.y / height))
                    }
                }
                Marker {
                    x: root.sat * svSquare.width - width / 2
                    y: (1 - root.val) * svSquare.height - height / 2
                    width: 12; height: 12; radius: 6  // ui-lint: allow half of the 12 px marker: a circle
                }
            }

            // Hue runs from 360° at the top to 0° at the bottom, as in Photoshop.
            Item {
                id: hueStrip
                Layout.preferredWidth: Theme.colorPicker.stripWidth
                Layout.preferredHeight: Theme.colorPicker.size

                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0 / 6; color: Qt.hsva(6 / 6, 1, 1, 1) }
                        GradientStop { position: 1 / 6; color: Qt.hsva(5 / 6, 1, 1, 1) }
                        GradientStop { position: 2 / 6; color: Qt.hsva(4 / 6, 1, 1, 1) }
                        GradientStop { position: 3 / 6; color: Qt.hsva(3 / 6, 1, 1, 1) }
                        GradientStop { position: 4 / 6; color: Qt.hsva(2 / 6, 1, 1, 1) }
                        GradientStop { position: 5 / 6; color: Qt.hsva(1 / 6, 1, 1, 1) }
                        GradientStop { position: 6 / 6; color: Qt.hsva(0 / 6, 1, 1, 1) }
                    }
                }
                StripArea { onPicked: position => root.hue = 1 - position }
                StripMarker { strip: hueStrip; position: 1 - root.hue }
            }

            Item {
                id: alphaStrip
                Layout.preferredWidth: Theme.colorPicker.stripWidth
                Layout.preferredHeight: Theme.colorPicker.size

                Checker { anchors.fill: parent }
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: Qt.hsva(root.hue, root.sat, root.val, 1) }
                        GradientStop { position: 1; color: Qt.hsva(root.hue, root.sat, root.val, 0) }
                    }
                }
                StripArea { onPicked: position => root.alpha = 1 - position }
                StripMarker { strip: alphaStrip; position: 1 - root.alpha }
            }
        }

        SettingsTextField {
            id: codeField
            visible: root.showCode
            Layout.fillWidth: true
            horizontalAlignment: TextInput.AlignHCenter
            font.family: Theme.font.monoFamily
            // The field may hold the focus without being typed in, so only a typed-in text stops
            // it following the strips; and a field nobody typed in never applies its text.
            property bool typed: false
            Binding on text { when: !codeField.typed; value: root.code }

            onTextEdited: typed = true
            onEditingFinished: {
                if (!typed)
                    return
                typed = false
                const t = text.trim().toLowerCase()
                if (t === root.code)
                    return
                if (/^#([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/.test(t)) {
                    const c = Qt.color(t)
                    root.setFromColor(c)
                    root.reference = ""
                    root.colorPicked(c)
                } else {
                    text = root.code
                }
            }
        }

        Grid {
            id: themeGrid
            readonly property real cell: Math.floor((pickerRow.implicitWidth - (columns - 1) * spacing) / columns)
            visible: root.themeColors.length > 0
            Layout.topMargin: Theme.layout.spacingSmall
            columns: Theme.colorPicker.themeColumns
            spacing: Theme.layout.spacingSmall

            Repeater {
                model: root.themeColors

                Item {
                    id: themeSwatch
                    required property var modelData
                    readonly property bool picked: root.reference === "@" + modelData.name
                    width: themeGrid.cell
                    height: themeGrid.cell

                    Checker {
                        anchors.fill: parent
                        radius: Theme.colorPicker.swatchRadius
                    }
                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.colorPicker.swatchRadius
                        color: themeSwatch.modelData.color
                        border.color: Theme.colorPicker.swatchBorder
                        border.width: Theme.colorPicker.swatchBorderWidth
                    }
                    Marker {
                        visible: opacity > 0
                        opacity: themeSwatch.picked ? 1 : 0
                        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                        anchors.fill: parent
                        anchors.margins: -2
                        radius: Theme.colorPicker.swatchRadius + 2
                    }
                    MouseArea {
                        id: swatchMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.setFromColor(themeSwatch.modelData.color)
                            root.reference = "@" + themeSwatch.modelData.name
                            root.referencePicked(root.reference, themeSwatch.modelData.color)
                        }
                    }
                    ToolTip.visible: swatchMouse.containsMouse
                    ToolTip.delay: Theme.tooltip.delay
                    ToolTip.text: "@" + modelData.name
                }
            }
        }

        SettingsButton {
            visible: root.removable
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacingSmall
            danger: true
            iconPath: Icons.close
            text: qsTr("Remove color")
            onClicked: {
                root.close()
                root.removeRequested()
            }
        }
    }
}
