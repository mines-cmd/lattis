#pragma once

#include <QString>

// See docs/code/library.md.
namespace WinLnk {
struct Link
{
    QString target;     // the local path as Windows writes it ("C:\Games\Game\game.exe"); empty when the link has none
    QString workingDir; // empty when it has none
    QString arguments;

    bool valid() const { return !target.isEmpty(); }
};

// What a Windows shortcut (MS-SHLLINK) points at: LinkInfo's local base path. Network targets and
// shell items (an IDList alone) give no target. Bytes that aren't a link,
// or are cut short, give an invalid Link.
Link parse(const QByteArray &bytes);
Link read(const QString &path);
}
