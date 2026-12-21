pragma Singleton
import QtQuick

// What the notification center and the Release notes window show about an update beyond its versions. See
// docs/code/qml.md.
QtObject {
    // The picture of what the update is for: the emulator's icon, the mod manager's or the game's, as an image URL
    // ("" when it has none, and the caller draws its placeholder).
    function icon(u) {
        if (u.kind === "emulator")
            return Library.emulatorIcon(u.id)
        if (u.kind === "manager")
            return Library.modManagers.find(m => "mod-manager:" + m.id === u.gameId)?.icon ?? ""
        return Library.gameWithId(u.gameId).iconUrl ?? ""
    }

    // The label of a link to a release page, naming the site when it is a known one.
    function pageText(url) {
        const host = /^https?:\/\/(?:www\.)?([^/:]+)/i.exec(String(url ?? ""))?.[1].toLowerCase() ?? ""
        const site = { "github.com": "GitHub", "gitlab.com": "GitLab", "codeberg.org": "Codeberg",
                       "sourceforge.net": "SourceForge", "itch.io": "itch.io" }[host]
        return site ? qsTr("Open on %1").arg(site) : qsTr("Open release page")
    }
}
