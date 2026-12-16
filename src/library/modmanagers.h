#pragma once

#include "game.h"
#include "parsed.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <functional>

// Whether Windows mod managers run with umu-launcher. Unused: umu isn't looked for and they go through Steam.
enum class ManagerUmu : quint8 { Unused, Found, Missing };

// See docs/code/library.md.
struct ModManager
{
    QString id;
    QString name;
    QString exe;
    QString startDir;
    QString launchOptions;
    QStringList games;
    // "game" or "own"; Proton managers only. Empty = decided by the games linked.
    QString prefix;
    // Its own prefix folder when umu runs it, as written; Steam's shortcut uses compatdata instead.
    QString prefixDir{};
    QString proton;
    quint32 shortcut = 0;
    // False once the shortcut was deleted in Steam; the sync stops adding it back.
    bool inSteam = true;
    // Where an AppImage's releases are ("github:owner/repo"), the file name to take from one, and whether
    // pre-releases count; as a Linux game's update_* keys. With no source, the AppImage's own is used.
    QString updateSource;
    QString updateAsset;
    bool updatePrereleases = false;

    // A Windows program runs through Proton as a Steam shortcut; anything else is run directly.
    bool isProton() const { return exe.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive); }

    bool operator==(const ModManager &) const = default;
};

namespace ModManagers {
inline const QString kFolder = QStringLiteral("library/mod-managers/");
// A manager's key where it shares an id space with games: the Steam sync, the launcher's running list.
inline const QString kKeyPrefix = QStringLiteral("mod-manager:");

QStringList keys();
// Returns an invalid QVariant and sets `error` for a value the key doesn't accept.
QVariant validate(const QString &key, const QVariant &value, QString *error);
QString format(const QString &key, const QVariant &value);
void apply(ModManager &manager, const QString &key, const QVariant &value);

Parsed<ModManager> parse(const QByteArray &bytes, const QString &displayPath);

// A new manager's file: a comment on top, then the keys it has.
QString formatNew(const ModManager &manager);

// Only these platforms can be linked: the launcher knows their prefix (Steam, Epic) or runs them itself.
bool linkable(const QString &platform);

struct LinkedGame
{
    QString id;
    QString title;
    // Not in the library, hidden, not installed, or on a platform that can't be linked.
    bool missing = false;
};

QList<LinkedGame> linkedGames(const ModManager &manager, const std::function<const Game *(const QString &)> &find);
}
