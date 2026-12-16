#include "modmanagers.h"
#include "tomlstring.h"
#include "gamefile.h"
#include "libraryfiles.h"
#include "releasesource.h"
#include "suggestion.h"
#include "tomlsection.h"

#include <toml++/toml.hpp>

namespace ModManagers {
namespace {
struct Key
{
    const char *name;
    bool list;
};

constexpr Key kKeys[] = {
    {"name", false}, {"exe", false},    {"start_dir", false}, {"launch_options", false},
    {"games", true}, {"prefix", false}, {"proton", false},    {"shortcut", false},
    {"in_steam", false}, {"prefix_dir", false}, {"update_source", false},
    {"update_asset", false}, {"update_prereleases", false},
};

bool isBool(const QString &key)
{
    return key == QLatin1String("in_steam") || key == QLatin1String("update_prereleases");
}

const Key *find(const QString &key)
{
    for (const Key &k : kKeys) {
        if (key == QLatin1String(k.name))
            return &k;
    }
    return nullptr;
}

}

QStringList keys()
{
    QStringList out;
    for (const Key &k : kKeys)
        out.append(QLatin1String(k.name));
    return out;
}

QVariant validate(const QString &key, const QVariant &value, QString *error)
{
    const Key *k = find(key);
    if (!k) {
        *error = QStringLiteral("unknown key %1%2").arg(key, suggestion(key, keys()));
        return {};
    }
    if (isBool(key)) {
        if (value.typeId() != QMetaType::Bool) {
            *error = QStringLiteral("%1 must be true or false").arg(key);
            return {};
        }
        return value.toBool();
    }
    if (key == QLatin1String("shortcut")) {
        bool ok = false;
        const qlonglong n = value.toLongLong(&ok);
        if (!ok || n < 1 || n > 4294967295LL) {
            *error = QStringLiteral("shortcut must be a whole number from 1 to 4294967295");
            return {};
        }
        return n;
    }
    if (k->list) {
        if (value.typeId() != QMetaType::QStringList) {
            *error = QStringLiteral("%1 must be a list of names in quotes").arg(key);
            return {};
        }
        return value.toStringList();
    }
    if (value.typeId() != QMetaType::QString) {
        *error = QStringLiteral("%1 must be text in quotes").arg(key);
        return {};
    }
    const QString text = value.toString();
    if (key == QLatin1String("prefix") && text != QLatin1String("game") && text != QLatin1String("own")) {
        *error = QStringLiteral("prefix must be one of \"game\", \"own\"");
        return {};
    }
    if (key == QLatin1String("update_source") && !text.isEmpty()) {
        QString problem;
        if (!ReleaseSources::parse(text, &problem)) {
            *error = QStringLiteral("update_source") + problem.mid(QStringLiteral("release").size());
            return {};
        }
    }
    if (key == QLatin1String("prefix_dir") && !text.isEmpty()) {
        if (text != u'~' && !text.startsWith(u'/') && !text.startsWith(QLatin1String("~/"))) {
            *error = QStringLiteral("prefix_dir must be a full path, or start with ~/");
            return {};
        }
        if (text.contains(u'\n') || text.contains(u'\r')) {
            *error = QStringLiteral("prefix_dir can't have a line break in it");
            return {};
        }
    }
    return text;
}

QString format(const QString &key, const QVariant &value)
{
    if (key == QLatin1String("shortcut"))
        return QString::number(value.toLongLong());
    if (isBool(key))
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (find(key)->list) {
        QStringList items;
        for (const QString &item : value.toStringList())
            items.append(tomlQuote(item));
        return QStringLiteral("[") + items.join(QLatin1String(", ")) + u']';
    }
    return tomlQuote(value.toString());
}

void apply(ModManager &m, const QString &key, const QVariant &value)
{
    if (key == QLatin1String("name"))
        m.name = value.toString();
    else if (key == QLatin1String("exe"))
        m.exe = value.toString();
    else if (key == QLatin1String("start_dir"))
        m.startDir = value.toString();
    else if (key == QLatin1String("launch_options"))
        m.launchOptions = value.toString();
    else if (key == QLatin1String("games"))
        m.games = value.toStringList();
    else if (key == QLatin1String("prefix"))
        m.prefix = value.toString();
    else if (key == QLatin1String("prefix_dir"))
        m.prefixDir = value.toString();
    else if (key == QLatin1String("proton"))
        m.proton = value.toString();
    else if (key == QLatin1String("shortcut"))
        m.shortcut = quint32(value.toLongLong());
    else if (key == QLatin1String("in_steam"))
        m.inSteam = value.toBool();
    else if (key == QLatin1String("update_source"))
        m.updateSource = value.toString();
    else if (key == QLatin1String("update_asset"))
        m.updateAsset = value.toString();
    else if (key == QLatin1String("update_prereleases"))
        m.updatePrereleases = value.toBool();
}

Parsed<ModManager> parse(const QByteArray &bytes, const QString &displayPath)
{
    Parsed<ModManager> out;
    toml::table table;
    if (!parseToml(bytes, displayPath, &table, &out.warnings))
        return out;
    out.ok = true;

    for (auto &&[k, node] : table) {
        const QString key = toQString(k.str());
        const QString where = tomlWhere(displayPath, node);
        const Key *known = find(key);
        if (!known) {
            out.warnings.append(QStringLiteral("%1: unknown key %2%3").arg(where, key, suggestion(key, keys())));
            continue;
        }
        QVariant value;
        if (known->list) {
            if (const auto *array = node.as_array()) {
                QStringList list;
                bool allText = true;
                for (const toml::node &item : *array) {
                    const auto *s = item.as_string();
                    allText = allText && s;
                    if (s)
                        list.append(toQString(s->get()));
                }
                if (allText)
                    value = list;
            }
        } else if (key == QLatin1String("shortcut")) {
            if (const auto *i = node.as_integer())
                value = qlonglong(i->get());
        } else if (isBool(key)) {
            if (const auto *b = node.as_boolean())
                value = b->get();
        } else if (const auto *s = node.as_string()) {
            value = toQString(s->get());
        }
        QString error;
        if (value.isValid())
            value = validate(key, value, &error);
        else
            error = key == QLatin1String("shortcut")
                ? QStringLiteral("shortcut must be a whole number from 1 to 4294967295")
            : isBool(key) ? QStringLiteral("%1 must be true or false").arg(key)
                : known->list ? QStringLiteral("%1 must be a list of names in quotes, like [\"steam-489830\"]").arg(key)
                              : QStringLiteral("%1 must be text in quotes").arg(key);
        if (!value.isValid()) {
            out.warnings.append(QStringLiteral("%1: %2").arg(where, error));
            continue;
        }
        apply(out.value, key, value);
    }
    if (out.value.updatePrereleases && out.value.updateSource.startsWith(QLatin1String("gitlab:"))) {
        out.warnings.append(QStringLiteral("%1: update_prereleases works for github: releases only; ignored").arg(displayPath));
        out.value.updatePrereleases = false;
    }
    if (out.value.name.isEmpty())
        out.warnings.append(QStringLiteral("%1: name is missing; using the file name").arg(displayPath));
    return out;
}

QString formatNew(const ModManager &m)
{
    QString text = QStringLiteral(
        "# A mod manager. It's opened from the pages of the games in `games` and from Settings → Mod managers.\n");
    const auto add = [&](const char *key, const QVariant &value) {
        text += QLatin1String(key) + QStringLiteral(" = ") + format(QLatin1String(key), value) + u'\n';
    };
    add("name", m.name);
    add("exe", m.exe);
    if (!m.startDir.isEmpty())
        add("start_dir", m.startDir);
    if (!m.launchOptions.isEmpty())
        add("launch_options", m.launchOptions);
    add("games", m.games);
    if (!m.updateSource.isEmpty())
        add("update_source", m.updateSource);
    if (!m.updateAsset.isEmpty())
        add("update_asset", m.updateAsset);
    if (m.updatePrereleases)
        add("update_prereleases", true);
    if (m.isProton()) {
        if (!m.prefix.isEmpty())
            add("prefix", m.prefix);
        if (!m.prefixDir.isEmpty())
            add("prefix_dir", m.prefixDir);
        if (!m.proton.isEmpty())
            add("proton", m.proton);
        if (m.shortcut > 0)
            add("shortcut", qlonglong(m.shortcut));
        if (!m.inSteam)
            add("in_steam", false);
    }
    return text;
}

bool linkable(const QString &platform)
{
    return platform == kSteamPlatform || platform == kEpicPlatform || runsProgram(platform);
}

QList<LinkedGame> linkedGames(const ModManager &manager, const std::function<const Game *(const QString &)> &find)
{
    QList<LinkedGame> out;
    for (const QString &id : manager.games) {
        const Game *game = find(id);
        LinkedGame linked{id, game ? game->title : id, true};
        linked.missing = !game || game->hidden || !game->installed || !linkable(game->platform);
        out.append(linked);
    }
    return out;
}
}
