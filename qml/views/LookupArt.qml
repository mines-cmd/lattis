import QtQuick

// See docs/code/qml.md.
QtObject {
    id: root

    required property ArtEditor artEditor
    property var requests: ({})
    property var filled: ({})
    readonly property bool busy: Object.keys(requests).length > 0
    readonly property bool filledAny: Object.keys(filled).length > 0

    function fill(steamGridDbId) {
        for (const kind of ["cover", "hero", "logo", "icon"]) {
            if (free(kind))
                track(Metadata.artChoices(steamGridDbId, kind, "", 0), { kind: kind, listing: true })
        }
    }

    function cancel() {
        for (const id of Object.keys(requests))
            Metadata.cancel(Number(id))
        requests = {}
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

    function track(id, request) {
        const next = Object.assign({}, requests)
        next[id] = request
        requests = next
    }

    function finished(id, result) {
        const request = requests[id]
        if (request === undefined)
            return
        const next = Object.assign({}, requests)
        delete next[id]
        if (result.error === "" && free(request.kind)) {
            if (!request.listing) {
                artEditor.set(request.kind, result.path)
                const done = Object.assign({}, filled)
                done[request.kind] = result.path
                filled = done
            } else if (result.images.length > 0) {
                next[Metadata.download(result.images[0].url, request.kind)] = { kind: request.kind, listing: false }
            }
        }
        // Assigned once, so `busy` doesn't drop between a listing and its download.
        requests = next
    }

    readonly property Connections watch: Connections {
        target: Metadata
        function onFinished(request, result) {
            root.finished(request, result)
        }
    }
}
