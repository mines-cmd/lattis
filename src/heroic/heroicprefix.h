#pragma once

#include "heroicgameconfig.h"

#include <QList>
#include <QPair>
#include <QString>

// See docs/code/heroic.md.
struct HeroicPrefix
{
    // The game's Wine prefix, absolute and cleaned; empty when neither its config nor Heroic's defaults name one.
    QString path;
    bool exists = false;
    // The prefix Heroic gives the games that have none of their own.
    bool sharedDefault = false;
    HeroicWine wine;
    bool proton = false;
    // installed.json says the game is a native Linux build.
    bool native = false;
    bool flatpak = false;
    // `enviromentOptions` as KEY, VALUE pairs in Heroic's order, and the Esync/Fsync switches.
    QList<QPair<QString, QString>> environment;
    bool esync = false;
    bool fsync = false;

    // A native build has no prefix, and a Flatpak Heroic's builds run inside its sandbox.
    bool shareable() const { return !native && !flatpak && !path.isEmpty(); }

    bool operator==(const HeroicPrefix &) const = default;
};

namespace HeroicPrefixes {
// Pure reads of Heroic's files; `root` is Heroic's config folder.
HeroicPrefix read(const QString &root, const QString &appName, bool flatpak);
}
