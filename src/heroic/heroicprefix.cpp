#include "heroicprefix.h"

#include "heroicsaves.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>

namespace HeroicPrefixes {

HeroicPrefix read(const QString &root, const QString &appName, bool flatpak)
{
    HeroicPrefix out;
    out.flatpak = flatpak;

    const HeroicSavesInfo saves = HeroicSaves::read(root, appName, QString());
    out.path = saves.prefix;
    out.native = saves.native;
    out.exists = !out.path.isEmpty() && QFileInfo(out.path).isDir();
    const QString shared = HeroicGameConfig::sharedPrefix(root);
    out.sharedDefault = !out.path.isEmpty() && !shared.isEmpty() && out.path == QDir::cleanPath(shared);

    HeroicGameSettings settings;
    if (!HeroicGameConfig::read(root, appName, settings))
        return out;
    out.wine = settings.wine;
    out.proton = settings.wine.type == QLatin1String("proton");
    out.esync = settings.esync;
    out.fsync = settings.fsync;
    for (const QJsonValue &entry : settings.environment) {
        const QJsonObject o = entry.toObject();
        const QString key = o.value(QStringLiteral("key")).toString().trimmed();
        if (!key.isEmpty())
            out.environment.append({key, o.value(QStringLiteral("value")).toString()});
    }
    return out;
}
}
