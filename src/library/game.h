#pragma once

#include "gameupdate.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QUrl>

inline const QString kSteamPlatform = QStringLiteral("steam");
inline const QString kEpicPlatform = QStringLiteral("epic");
inline const QString kProtonPlatform = QStringLiteral("proton");
inline const QString kLinuxPlatform = QStringLiteral("linux");

// Which launcher has edits waiting for it to close, so the badge and banner can say so.
enum class PendingLauncher { None, Steam, Heroic };

struct GameTag
{
    QString name;
    int color = 0;
};

// See docs/code/library.md.
struct Game
{
    QString launcher() const
    {
        if (platform == kSteamPlatform || platform == kProtonPlatform)
            return QStringLiteral("steam");
        if (platform == kEpicPlatform)
            return QStringLiteral("heroic");
        return {};
    }


    QString id;
    QString title;
    QString platform;
    QString platformName;
    QString description;
    int year = 0;
    int playMinutes = 0;
    QDateTime lastPlayed;
    QDate added;
    // Steam's acquired time, which orders games added the same day as Steam does; 0 for the others.
    qint64 addedTime = 0;
    double rating = -1; // 0-5, -1 = unknown
    bool ratingFromIgdb = false;
    qint64 steamAppId = 0; // steam_app: the Steam app id a lookup found for a game not from Steam; 0 = none
    bool favorite = false;
    QString status;
    double logoScale = 1;
    QString logoPosition;
    double logoOffsetX = 0;
    double logoOffsetY = 0;
    QString logoScrim;
    QString logoScrimSide;
    double logoScrimStrength = 1;
    bool hidden = false;
    QList<GameTag> tags;

    QString emulator;
    QStringList args;

    QString launchOptions;
    QString proton;

    bool rom = false;
    bool romKey = false;
    QString romPath;

    // Not in the file: sources fill these in.
    qint64 sizeBytes = 0;
    bool installed = true;
    PendingLauncher pendingEdits = PendingLauncher::None;

    GameUpdate update = GameUpdate::None;
    qint64 updateBytes = 0;
    int updatePercent = -1; // -1: unknown
    bool verifying = false; // an Epic repair is what Downloading or Queued stands for

    QString installDir;
    // "owned" or "family" for a Steam game the Web API listed, else empty; sharedBy is the lenders' names.
    QString steamOwnership;
    QStringList sharedBy;
    int steamPlayMinutes = -1; // -1: Steam has none (never played on this account)
    QDateTime steamLastPlayed;

    // A Linux game run from Flatpak: its app id; exe and installDir are then empty.
    QString flatpak;
    QString exe;
    quint32 shortcut = 0;
    bool uninstalled = false;
    // A Proton game's chosen prefix folder, absolute; empty = Steam's. prefixMade: Lattis created it.
    QString prefixDir;
    bool prefixMade = false;
    // A Proton game that umu-launcher runs (run_with): no shortcut in Steam, so `shortcut` isn't "in Steam".
    bool umu = false;
    // A Proton game whose installer is running or hasn't had its program picked yet (install_state); `installed`
    // is false for it. installer is the installer's absolute path.
    bool installing = false;
    // An installing game that was in the library before: cancelling the install keeps it.
    bool reinstalling = false;
    QString installer;

    // Copies of the same game (same_as): the group's main copy, the others in it, and its totals.
    QString groupId;
    QStringList linked;
    int groupPlayMinutes = 0;
    QDateTime groupLastPlayed;

    QUrl heroUrl;
    QUrl logoUrl;
    QUrl iconUrl;
    QUrl coverUrl;
    // kind ("hero", "logo", "icon", "cover") -> id of the linked copy whose art fills an empty slot.
    QHash<QString, QString> artFrom;
};
