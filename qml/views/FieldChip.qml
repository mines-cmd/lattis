pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
StatChip {
    id: root

    required property string name
    required property GameFields fields
    property bool leaving: false
    property bool carded: false
    // A cell of a strip that draws the card itself.
    property bool inStrip: false

    readonly property var field: fields.all[name]
    readonly property bool opensHistory: field.history ?? false
    readonly property bool opensUrl: (field.action ?? "") === "url"
    readonly property bool opensUpdate: (field.action ?? "") === "update"
    readonly property bool unskips: (field.action ?? "") === "unskip"
    readonly property bool startsEpicUpdate: (field.action ?? "") === "epic_update"

    signal historyRequested()

    Frost {
        active: root.carded && source !== null
        radius: root.radius
        fill: root.fill
        borderWidth: root.border.width
    }

    fill: inStrip ? "transparent" : carded ? Theme.grid.chipBackground : Theme.statChip.background
    fillEnd: inStrip ? "transparent" : carded ? Theme.grid.chipBackground : Theme.statChip.backgroundEnd
    border.color: attention ? (attentionColor ?? Theme.notice.border) : carded ? Theme.grid.chipBorder : Theme.statChip.border
    border.width: attention ? Theme.notice.borderWidth : inStrip ? 0 : carded ? Theme.grid.chipBorderWidth : Theme.statChip.borderWidth
    valueFirst: inStrip
    showIcon: inStrip ? Theme.grid.stripIcons : Theme.statChip.showIcons
    iconSize: inStrip ? Theme.grid.stripIconSize : Theme.statChip.iconSize
    valueFontSize: inStrip ? Theme.grid.stripValueFontSize : Theme.font.size
    labelFontSize: inStrip ? Theme.grid.stripLabelFontSize : Theme.statChip.labelFontSize
    uppercaseLabels: inStrip ? Theme.grid.stripUppercaseLabels : Theme.statChip.uppercaseLabels
    valueColor: inStrip ? Theme.grid.stripValueColor : (field.muted ?? false) ? Theme.statChip.labelColor : Theme.statChip.valueColor
    labelColor: inStrip ? Theme.grid.stripLabelColor : Theme.statChip.labelColor
    hoverValueColor: inStrip ? Theme.grid.stripHoverValueColor : Theme.statChip.hoverValueColor
    hoverLabelColor: inStrip ? Theme.grid.stripHoverLabelColor : Theme.statChip.hoverLabelColor
    attention: field.attention ?? false
    attentionColor: field.attentionColor
    iconTint: field.iconTint
    icon: General.chipsWithoutIcon.includes(name) ? "" : field.icon
    label: field.chipLabel ?? field.label
    value: field.chipValue ?? field.value
    clickable: !leaving && (opensHistory || opensUrl || opensUpdate || unskips || startsEpicUpdate || (field.filterPlatform ?? "") !== "")
    tip: clickable ? field.tip ?? "" : ""
    tipStars: field.stars ?? -1
    ToolTip.visible: hovered && (field.hoverTip ?? "") !== ""
    ToolTip.text: field.hoverTip ?? ""
    ToolTip.delay: 500
    onClicked: {
        if (opensHistory)
            historyRequested()
        else if (opensUrl)
            GameRunner.openUrl(field.url)
        else if (opensUpdate)
            Installer.review(fields.game.id)
        else if (unskips)
            Installer.unskipUpdate("game:" + fields.game.id)
        else if (startsEpicUpdate)
            GameRunner.update(fields.game.id)
        else
            Library.showPlatform(field.filterPlatform)
    }
}
