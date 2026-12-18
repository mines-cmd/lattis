#pragma once

#include "parsed.h"

#include <QMap>
#include <QSet>
#include <QString>

#include <optional>

// See docs/code/install.md.

struct InstallRecord
{
    QString route;
    QString file;
    QString tag;
    bool prerelease = false;
    QString sha256;
    QString assetId;
    QString assetDate;
    QString installed;
    QString desktop;
    QString icon;
    // The update version the user skipped (as the UI shows it); empty: none.
    QString skipped;
    // The user's channel choice; unset: the emulator definition's default (see InstallRecords::channelOf).
    std::optional<bool> prereleases;
    bool nightlies = false;

    bool operator==(const InstallRecord &) const = default;
};

// What Lattis knows about the installed build of an AppImage game (game-updates.toml, one table per game id).
struct GameUpdateRecord
{
    QString file;
    qint64 size = 0;
    QString sha256;
    QString assetId;
    QString assetDate;
    QString tag;
    QString checked;
    QString skipped;

    bool operator==(const GameUpdateRecord &) const = default;
};

// A newer release the last check found (found-updates.toml, one table per job id), so a restart doesn't need to ask again.
struct FoundUpdateRecord
{
    QString tag;
    QString date;
    QString notes;
    bool prerelease = false;
    QString assetId;
    QString assetName;
    QString assetUrl;
    qint64 size = 0;
    QString sha256;
    QString assetDate;
    QString url;

    bool operator==(const FoundUpdateRecord &) const = default;
};

namespace FoundUpdateRecords {
using Records = QMap<QString, FoundUpdateRecord>;

QString path(const QString &stateDir);
Parsed<Records> read(const QString &path);
bool write(const QString &path, const Records &records, QString *error);
}

namespace GameUpdateRecords {
using Records = QMap<QString, GameUpdateRecord>;

QString path(const QString &stateDir);
Parsed<Records> parse(const QByteArray &bytes);
Parsed<Records> read(const QString &path);
bool write(const QString &path, const Records &records, QString *error);
}

namespace InstallRecords {
using Records = QMap<QString, InstallRecord>;

QString path(const QString &stateDir);
Parsed<Records> parse(const QByteArray &bytes);
Parsed<Records> read(const QString &path);
bool write(const QString &path, const Records &records, QString *error);

// Which releases an emulator's update check takes: the record's choice if set, else the definition's default, else off.
// Nightlies (rolling releases) count only with pre-releases on, and are off unless the record says so.
struct Channel
{
    bool prereleases = false;
    bool nightlies = false;
};
Channel channelOf(const InstallRecord *record, bool definitionPrereleases);

// A file Gear Lever moved, or a Flatpak removed since, stops counting as installed by the app.
bool stillThere(const InstallRecord &record, const QSet<QString> &userFlatpaks);
}
