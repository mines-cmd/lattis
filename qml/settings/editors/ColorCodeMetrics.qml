pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
FontMetrics {
    id: metrics

    font.family: Theme.font.family !== "" ? Theme.font.family : Application.font.family

    // `font` is named so that a change of font works this out again; advanceWidth() alone wouldn't.
    readonly property real codeWidth: metrics.font.pixelSize > 0
        ? Math.ceil(metrics.advanceWidth("#")
                    + 8 * Math.max(...Array.from("0123456789abcdef", digit => metrics.advanceWidth(digit))))
        : 0
}
