import QtQuick

// See docs/code/qml.md.
QtObject {
    id: root

    required property ArtEditor artEditor
    property var requests: ({})
    property var filled: ({})
    readonly property bool busy: Object.keys(requests).length > 0
    readonly property bool filledAny: Object.keys(filled).length > 0
    property var wanted: []
    property int steamApp: 0
    property string title

    signal steamAppFound(int appId)

    // steamGridDbId and appId are 0 when not known.
    function fill(steamGridDbId, appId, name) {
        cancel()
        steamApp = appId
        title = name
        const next = {}
        for (const kind of ["cover", "hero", "logo", "icon"]) {
            if (!free(kind))
                continue
            if (steamGridDbId > 0)
                next[Metadata.artChoices(steamGridDbId, kind, "", 0)] = { step: "choices", kind: kind }
            else
                want(kind)
        }
        askSteam(next)
        requests = next
    }

    // Steam has no icons.
    function want(kind) {
        if (kind !== "icon")
            wanted = wanted.concat(kind)
    }

    // Once, after every SteamGridDB list is in, for the kinds none of them had.
    function askSteam(next) {
        if (wanted.length === 0 || Object.values(next).some(r => r.step === "choices"))
            return
        if (steamApp > 0)
            next[Metadata.steamArt(steamApp)] = { step: "steam", kinds: wanted }
        else
            next[Metadata.findSteamApp(title)] = { step: "app", kinds: wanted }
        wanted = []
    }

    function cancel() {
        for (const id of Object.keys(requests))
            Metadata.cancel(Number(id))
        requests = {}
        wanted = []
    }

    // Takes back only the art still showing what was filled in; a picture chosen since stays.
    function undo() {
        cancel()
        for (const kind of Object.keys(filled)) {
            if (artEditor.pending[kind] === filled[kind])
                artEditor.unset(kind)
        }
        filled = {}
    }

    function reset() {
        cancel()
        filled = {}
    }

    // A slot the user emptied counts as taken.
    function free(kind) {
        return artEditor.pending[kind] === undefined && artEditor.shown(kind) === ""
    }

    function finished(id, result) {
        const request = requests[id]
        if (request === undefined)
            return
        const next = Object.assign({}, requests)
        delete next[id]
        const ok = result.error === ""
        const download = (url, kind) => next[Metadata.download(url, kind)] = { step: "download", kind: kind }
        switch (request.step) {
        case "choices":
            if (ok && result.images.length > 0) {
                if (free(request.kind))
                    download(result.images[0].url, request.kind)
            } else if (free(request.kind)) {
                want(request.kind)
            }
            break
        case "app":
            if (ok && result.steamAppId > 0) {
                steamAppFound(result.steamAppId)
                next[Metadata.steamArt(result.steamAppId)] = { step: "steam", kinds: request.kinds }
            }
            break
        case "steam":
            for (const image of ok ? result.images : []) {
                if (request.kinds.includes(image.kind) && free(image.kind))
                    download(image.url, image.kind)
            }
            break
        case "download":
            if (ok && free(request.kind)) {
                artEditor.set(request.kind, result.path)
                const done = Object.assign({}, filled)
                done[request.kind] = result.path
                filled = done
            }
            break
        }
        askSteam(next)
        // Assigned once, so `busy` doesn't drop between a request and the one that follows it.
        requests = next
    }

    readonly property Connections watch: Connections {
        target: Metadata
        function onFinished(request, result) {
            root.finished(request, result)
        }
    }
}
