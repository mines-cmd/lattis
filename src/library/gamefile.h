#pragma once

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QVariant>

#include <span>

// See docs/code/library.md.
namespace GameFields {
enum class Type { String, Integer, Float, Bool, StringList, DateTime, Date, Choice };

struct Field
{
    const char *key;
    Type type;
    double min;
    double max;
    const char *defaultText;
    const char *description;
    const char *choices = nullptr;
};

std::span<const Field> all();
const Field *find(const QString &key);
QStringList keys();
QString typeName(Type type);
QStringList choices(const Field &field);
}

struct GameFile
{
    QString title;
    QString platform;
    QString rom;
    int romLine = 0;
    QString description;
    int year = 0;
    double rating = -1;
    QString ratingSource; // igdb = the rating came from a lookup; empty = yours
    QStringList tags;
    bool favorite = false;
    QString status;
    double logoScale = 1;
    QString logoPosition;
    double logoOffsetX = 0;
    double logoOffsetY = 0;
    QString logoScrim;
    QString logoScrimSide;
    double logoScrimStrength = 1;
    int igdb = -1; // 0 = not on IGDB, -1 = not set
    int steamgriddb = -1; // 0 = not on it, -1 = not set
    int steamApp = -1; // 0 or -1 = not known
    QStringList unavailable;
    int playMinutes = 0;
    QDateTime lastPlayed;
    QDate added;
    QDate fileDate; // the file's birth time, used while `added` is missing; never written
    bool hidden = false;
    QString emulator;
    QStringList args;
    QString launchOptions;
    // Steam games: empty = Steam's default; Proton games: empty = none (runs natively)
    QString proton;
    // As written, with ~; GamePrefix::customFolder() resolves them.
    QString prefixDir;
    QString prefixMade;
    QString runWith; // Proton games: empty or "steam" = Steam, "umu" = umu-launcher
    int steamMinutes = -1; // -1 = not set
    QStringList skipSteamArt;
    QString flatpak; // a Linux game run from Flatpak: its app id, and then exe, startDir and installDir are empty
    QString exe;
    QString startDir;
    QString installDir;
    QString installer; // a Proton game's installer, as written, with ~
    QString installState; // "installing" until the installed program is picked; empty otherwise
    QStringList mediaFolders;
    QString updateSource;
    QString updateAsset;
    bool updatePrereleases = false;
    QStringList savePaths;
    QString savesGame;
    int autoBackup = -1; // -1 = follow the platform, 0 = off, 1 = on
    bool noSaves = false; // the game has no saves: no backup looks for them and the overview doesn't count it
    qint64 shortcut = 0;
    bool installed = true;
    QString sameAs;

    bool operator==(const GameFile &) const = default;
};

struct ParsedGameFile
{
    bool ok = false;
    GameFile game;
    QStringList warnings;
};

ParsedGameFile parseGameFile(const QByteArray &bytes, const QString &displayPath);

namespace GameFields {
QVariant validate(const QString &key, const QVariant &value, QString *error);

bool isCleared(const QString &key, const QVariant &value);

void apply(GameFile &game, const QString &key, const QVariant &value);

QString format(const QString &key, const QVariant &value);
}

QString tomlString(const QString &text);
