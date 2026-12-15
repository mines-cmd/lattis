#pragma once

#include "parsed.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

struct HeroicSettings
{
    bool enabled = true;
    QString path;
    // Off lists only the installed games; see docs/code/library.md.
    bool wholeLibrary = true;
    // Once a day, `legendary list-installed --check-updates` asks Epic for new builds.
    bool checkUpdates = true;
    // The presets new Epic games start with (ids of the shared [presets.*]); nothing applies them yet.
    QStringList defaultPresets;
    // The folder the last Epic install in Lattis went into; empty until one is picked (Heroic's default then).
    QString epicInstallFolder;
    // The `bin` of the Wine the last Epic install in Lattis picked; empty until one is (the game's default then).
    QString epicInstallWine;

    bool operator==(const HeroicSettings &) const = default;
};

// `presetIds` are the ids of the shared presets (SteamSettings::presetIds()); default_presets names are checked
// against them, unknown ones warn and drop.
Parsed<HeroicSettings> parseHeroicSettings(const QByteArray &bytes, const QString &displayPath,
                                           const QStringList &presetIds = {});
