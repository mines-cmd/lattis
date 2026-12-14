#pragma once

#include "launchoptions.h"
#include "parsed.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <utility>

inline const QString kDefaultInstallFolder = QStringLiteral("~/Games");

// See docs/code/steam.md.
struct SteamPreset
{
    QString id;
    QString name;
    QString note;
    QList<std::pair<QString, QString>> env;
    QStringList wrapper;
    QStringList args;
    bool builtIn = false;

    bool isEmpty() const { return env.isEmpty() && wrapper.isEmpty() && args.isEmpty(); }
    QString describe() const;
    bool protonOnly() const;
    // A wrapper runs outside a Flatpak's sandbox: of those, only GameMode's reaches the game.
    bool worksInFlatpak() const;

    bool operator==(const SteamPreset &) const = default;
};

struct SteamSettings
{
    bool enabled = true;
    QString path;
    QString user;
    // Off removes the games the Web API brought that are not installed; see docs/code/steam.md.
    bool wholeLibrary = true;
    // Friends' play for the game page; fetched only with a Web API key set.
    bool friendsActivity = true;
    QStringList defaultPresets;
    // The compatibility tool new Proton games start with; empty = the one Steam uses for other
    // titles (CompatToolMapping "0"), else proton_experimental
    QString defaultProton;
    // What new Proton games run with: "umu" for umu-launcher, else Steam.
    QString defaultRunWith;
    // Where new Proton games get a prefix folder each, as written (a full path or ~/…); empty = Steam's.
    QString prefixFolder;
    // Where games installed from an installer go, each in a folder named after its title, as written; empty = the
    // default, kDefaultInstallFolder.
    QString installFolder;
    QList<SteamPreset> presets;

    const SteamPreset *preset(const QString &id) const;
    QStringList presetIds() const;

    bool operator==(const SteamSettings &) const = default;
};

QList<SteamPreset> builtInSteamPresets();

Parsed<SteamSettings> parseSteamSettings(const QByteArray &bytes, const QString &displayPath);

namespace LaunchOptions {
bool isOn(const QString &options, const SteamPreset &preset);
QString turnOn(const QString &options, const SteamPreset &preset);
QString turnOff(const QString &options, const SteamPreset &preset);

// STEAM_COMPAT_DATA_PATH, which picks a shortcut's Wine prefix.
// The options with it in front; unchanged for an empty folder.
QString withPrefix(const QString &options, const QString &folder);
// Without the variable, wherever it stands before %command%; with `only`, just where it names that folder.
// Options it doesn't stand in come back as they are.
QString withoutPrefix(const QString &options, const QString &only = {});
// The folder it names, the last one winning as in a shell; empty when it isn't there.
QString prefixIn(const QString &options);
bool setsPrefix(const QString &options);
}
