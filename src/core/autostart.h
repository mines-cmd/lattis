#pragma once

#include <QString>

// See docs/code/core.md.
namespace Autostart {
struct Entry
{
    bool exists = false;
    bool ours = false;
    bool enabled = true;
    QString exec;
    QString icon;
};

QString entryFile(const QString &folder);
QString entryExec(const QString &program, const QString &dataDir = {});
// The LATTIS_DATA an entry's Exec line sets ("env LATTIS_DATA=<dir> <program>"), or empty.
QString execDataDir(const QString &exec);
Entry readEntry(const QString &folder);
QString writeEntry(const QString &folder, const QString &program, const QString &dataDir = {},
                   const QString &icon = {});
QString removeEntry(const QString &folder);
QString autostartFolder();
QString currentProgram();
}
