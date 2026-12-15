#pragma once

#include "backupplan.h"
#include "savesbackup.h"
#include "savesbackupindex.h"

class Library;

namespace SavesBackup {
// The backup input for a game that just closed, or nothing when automatic backup is off for it
// or it can't be backed up. A ROM game's input is its emulator's save places, shared by every game
// that emulator runs.
// Whether any platform or game has automatic backup on (what the daily manifest check waits for).
bool anyOn(const Library &library);

// Every Steam, Proton and Linux game's copies for the finder, whatever its automatic setting (the
// menu's Back up saves takes them all); copies of one game come as one entry.
QList<BackupPlan::GameQueries> queriesFor(const Library &library);

// The folder automatic backups go into (`[backup] auto_folder`, the default when unset), with `~` resolved.
QString autoFolder(const Library &library, const QString &dataDir);

// `ignoreChoice` is the game page's Back up now: the automatic setting doesn't matter to it.
std::optional<Input> inputFor(const Library &library, const QString &gameId, const QString &dataDir,
                              const QString &appVersion, bool ignoreChoice = false);

// What the library says about each backup key it knows: a game (its group's main copy, a ROM game with saves of its
// own) or an emulator with how many of its games the library has. A key not in it belongs to no one the library knows.
QHash<QString, SavesBackupIndex::Owner> owners(const Library &library);

// The overview's Back up now: the input of every installed game that has been played, whatever its automatic
// setting, one per backup key.
QList<Input> inputsForPlayed(const Library &library, const QString &dataDir, const QString &appVersion);
}
