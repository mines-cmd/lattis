#include "steampresets.h"
#include "tomlsection.h"
#include "suggestion.h"
#include "tomlstring.h"

#include <QObject>
#include <QRegularExpression>

#include <algorithm>

#include <toml++/toml.hpp>

namespace {
const QString kCommand = QStringLiteral("%command%");

using LaunchOptions::isAssignment;
using LaunchOptions::kPrefixAssignment;
using LaunchOptions::prefixWords;
using LaunchOptions::split;
using LaunchOptions::Word;

bool isSpace(QChar c)
{
    return c == u' ' || c == u'\t' || c == u'\n' || c == u'\r';
}

QString quoteWord(const QString &word)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_\\-+=.,/:%@^]+$"));
    if (safe.match(word).hasMatch())
        return word;
    QString escaped = word;
    escaped.replace(u'\\', QStringLiteral("\\\\"))
        .replace(u'"', QStringLiteral("\\\""))
        .replace(u'$', QStringLiteral("\\$"))
        .replace(u'`', QStringLiteral("\\`"));
    return u'"' + escaped + u'"';
}

QString joinWords(const QStringList &words)
{
    QStringList quoted;
    for (const QString &w : words)
        quoted.append(quoteWord(w));
    return quoted.join(u' ');
}

struct Layout
{
    QList<Word> words;
    qsizetype command = -1;
    qsizetype envEnd = 0;   // the leading assignments are words[0, envEnd)

    explicit Layout(const QString &options)
        : words(split(options))
    {
        for (qsizetype i = 0; i < words.size(); ++i) {
            if (words.at(i).text == kCommand) {
                command = i;
                break;
            }
        }
        if (command >= 0) {
            while (envEnd < command && isAssignment(words.at(envEnd).text))
                ++envEnd;
        }
    }

    qsizetype find(const QStringList &sequence, qsizetype from, qsizetype to) const
    {
        for (qsizetype i = from; i + sequence.size() <= to; ++i) {
            bool match = true;
            for (qsizetype j = 0; j < sequence.size() && match; ++j)
                match = words.at(i + j).text == sequence.at(j);
            if (match)
                return i;
        }
        return -1;
    }

    qsizetype wrapperAt(const SteamPreset &preset) const
    {
        return command < 0 ? -1 : find(preset.wrapper, envEnd, command);
    }

    qsizetype argsAt(const SteamPreset &preset) const
    {
        return find(preset.args, command + 1, words.size());
    }

    qsizetype envAt(const QString &key, const QString &value) const
    {
        const QString assignment = key + u'=' + value;
        for (qsizetype i = 0; i < envEnd; ++i) {
            if (words.at(i).text == assignment)
                return i;
        }
        return -1;
    }
};

struct Edit
{
    qsizetype begin;
    qsizetype end;
    QString text;
    int order; // among edits at the same place: the lower one ends up first
};

QString apply(QString s, QList<Edit> edits)
{
    std::sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) {
        return a.begin != b.begin ? a.begin > b.begin : a.order > b.order;
    });
    for (const Edit &e : edits)
        s.replace(e.begin, e.end - e.begin, e.text);
    return s;
}

void removeWords(QString &s, qsizetype begin, qsizetype end, bool spaceBefore)
{
    if (spaceBefore && begin > 0 && isSpace(s.at(begin - 1))) {
        while (begin > 0 && isSpace(s.at(begin - 1)))
            --begin;
    } else if (end < s.size() && isSpace(s.at(end))) {
        while (end < s.size() && isSpace(s.at(end)))
            ++end;
    } else {
        while (begin > 0 && isSpace(s.at(begin - 1)))
            --begin;
    }
    s.remove(begin, end - begin);
}

bool isValidId(const QString &id)
{
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9_-]*$"));
    return re.match(id).hasMatch();
}

bool isValidEnvName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re.match(name).hasMatch();
}
}

QString SteamPreset::describe() const
{
    return LaunchOptions::turnOn({}, *this);
}

bool SteamPreset::protonOnly() const
{
    return !env.isEmpty() && wrapper.isEmpty() && args.isEmpty()
        && std::all_of(env.cbegin(), env.cend(), [](const auto &pair) { return pair.first.startsWith(QLatin1String("PROTON_")); });
}

bool SteamPreset::worksInFlatpak() const
{
    return !protonOnly() && (wrapper.isEmpty() || wrapper == QStringList{QStringLiteral("gamemoderun")});
}

QString steamPresetWords(const QStringList &words)
{
    return joinWords(words);
}

QString steamPresetEnvText(const SteamPreset &preset)
{
    QStringList lines;
    for (const auto &[name, value] : preset.env)
        lines.append(name + u'=' + value);
    return lines.join(u'\n');
}

QList<std::pair<QString, QString>> steamPresetToml(const SteamPreset &preset)
{
    const auto array = [](const QStringList &words) {
        QStringList quoted;
        for (const QString &w : words)
            quoted.append(tomlQuote(w));
        return u'[' + quoted.join(QStringLiteral(", ")) + u']';
    };
    QList<std::pair<QString, QString>> out{{QStringLiteral("name"), tomlQuote(preset.name)}};
    if (!preset.note.isEmpty())
        out.append({QStringLiteral("note"), tomlQuote(preset.note)});
    if (!preset.env.isEmpty()) {
        QStringList pairs;
        for (const auto &[name, value] : preset.env)
            pairs.append(name + QStringLiteral(" = ") + tomlQuote(value));
        out.append({QStringLiteral("env"), QStringLiteral("{ ") + pairs.join(QStringLiteral(", ")) + QStringLiteral(" }")});
    }
    if (!preset.wrapper.isEmpty())
        out.append({QStringLiteral("wrapper"), array(preset.wrapper)});
    if (!preset.args.isEmpty())
        out.append({QStringLiteral("args"), array(preset.args)});
    return out;
}

namespace {
QString idFromName(const QString &name, const QList<SteamPreset> &existing)
{
    static const QRegularExpression other(QStringLiteral("[^a-z0-9]+"));
    QString base = name.toLower().replace(other, QStringLiteral("-"));
    while (base.startsWith(u'-'))
        base.remove(0, 1);
    while (base.endsWith(u'-'))
        base.chop(1);
    if (base.isEmpty())
        base = QStringLiteral("preset");
    const auto taken = [&](const QString &id) {
        return std::any_of(existing.cbegin(), existing.cend(), [&](const SteamPreset &p) { return p.id == id; });
    };
    QString id = base;
    for (int n = 2; taken(id); ++n)
        id = base + u'-' + QString::number(n);
    return id;
}

QStringList checkedWords(const QString &text, QString *error)
{
    QChar unclosed;
    LaunchOptions::split(text, &unclosed);
    if (!unclosed.isNull())
        *error = QObject::tr("A %1 is never closed").arg(unclosed);
    return LaunchOptions::words(text);
}
}

SteamPresetCheck checkSteamPreset(const SteamPresetDraft &draft, const QList<SteamPreset> &existing, const QString &editing)
{
    SteamPresetCheck out;
    out.preset.id = editing.isEmpty() ? QString() : editing;
    out.preset.name = draft.name.trimmed();
    out.preset.note = draft.note.trimmed();
    for (const SteamPreset &p : existing) {
        if (p.id == editing)
            out.preset.builtIn = p.builtIn;
        else if (!out.preset.name.isEmpty() && p.name.compare(out.preset.name, Qt::CaseInsensitive) == 0)
            out.nameError = QObject::tr("A preset with this name exists");
    }
    if (editing.isEmpty())
        out.preset.id = idFromName(out.preset.name, existing);

    const QStringList lines = draft.env.split(u'\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty())
            continue;
        const qsizetype eq = line.indexOf(u'=');
        const QString name = eq < 0 ? QString() : line.first(eq).trimmed();
        if (!isValidEnvName(name)) {
            if (out.envError.isEmpty())
                out.envError = QObject::tr("Line %1 needs NAME=value").arg(i + 1);
            continue;
        }
        out.preset.env.append({name, line.sliced(eq + 1).trimmed()});
    }
    out.preset.wrapper = checkedWords(draft.wrapper, &out.wrapperError);
    out.preset.args = checkedWords(draft.args, &out.argsError);
    return out;
}

const SteamPreset *SteamSettings::preset(const QString &id) const
{
    for (const SteamPreset &p : presets) {
        if (p.id == id)
            return &p;
    }
    return nullptr;
}

QStringList SteamSettings::presetIds() const
{
    QStringList ids;
    for (const SteamPreset &p : presets)
        ids.append(p.id);
    return ids;
}

QList<SteamPreset> builtInSteamPresets()
{
    SteamPreset mangohud;
    mangohud.id = QStringLiteral("mangohud");
    mangohud.name = QStringLiteral("MangoHud");
    mangohud.note = QStringLiteral("Shows frame rate, frame times and temperatures. Needs MangoHud installed.");
    mangohud.wrapper = {QStringLiteral("mangohud")};
    mangohud.builtIn = true;

    SteamPreset gamemode;
    gamemode.id = QStringLiteral("gamemode");
    gamemode.name = QStringLiteral("GameMode");
    gamemode.note = QStringLiteral("Asks Feral GameMode to tune the system while the game runs. Needs GameMode installed.");
    gamemode.wrapper = {QStringLiteral("gamemoderun")};
    gamemode.builtIn = true;

    // Valve's Proton (Experimental, as of Proton 10) has no Wayland driver and ignores it.
    SteamPreset wayland;
    wayland.id = QStringLiteral("wayland");
    wayland.name = QStringLiteral("Wayland");
    wayland.note = QStringLiteral("Runs the game as a Wayland window instead of through Xwayland. Needs GE-Proton.");
    wayland.env = {{QStringLiteral("PROTON_ENABLE_WAYLAND"), QStringLiteral("1")}};
    wayland.builtIn = true;

    return {mangohud, gamemode, wayland};
}

Parsed<SteamSettings> parseSteamSettings(const QByteArray &bytes, const QString &displayPath)
{
    const TomlSection section(bytes, displayPath, "steam");
    Parsed<SteamSettings> out{section.ok, {}, section.warnings};
    out.value.presets = builtInSteamPresets();

    const auto wordList = [&](const TomlSection &from, const toml::node &node, const QString &name, QStringList *words) {
        if (const auto *s = node.as_string()) {
            *words = LaunchOptions::words(toQString(s->get()));
            return true;
        }
        const auto *array = node.as_array();
        if (!array || !array->is_homogeneous(toml::node_type::string) || array->empty()) {
            out.warnings.append(QStringLiteral("%1: %2 must be a list of words, like [\"gamescope\", \"-f\", \"--\"]")
                                    .arg(from.where(node), name));
            return false;
        }
        words->clear();
        for (const toml::node &w : *array)
            words->append(toQString(w.as_string()->get()));
        return true;
    };

    // `from` is the file's section the presets table is in, `prefix` its name for the messages.
    const auto readPresets = [&](const TomlSection &from, const toml::node *node, const QString &prefix) {
        if (!node)
            return;
        const toml::table *presets = node->as_table();
        if (!presets)
            out.warnings.append(QStringLiteral("%1: presets must be [%2.<id>] sections").arg(from.where(*node), prefix));
        static const toml::table kNone;
        for (auto &&[k, presetNode] : presets ? *presets : kNone) {
            const QString id = toQString(k.str());
            const toml::table *def = presetNode.as_table();
            if (!def) {
                out.warnings.append(QStringLiteral("%1: preset %2 must be a [%3.%2] section")
                                        .arg(from.where(presetNode), id, prefix));
                continue;
            }
            if (!isValidId(id)) {
                out.warnings.append(QStringLiteral("%1: preset id %2 must be lowercase letters, digits, - and _")
                                        .arg(from.where(presetNode), id));
                continue;
            }
            SteamPreset *existing = nullptr;
            for (SteamPreset &p : out.value.presets) {
                if (p.id == id)
                    existing = &p;
            }
            SteamPreset preset = existing ? *existing : SteamPreset();
            preset.id = id;
            const QStringList known = {QStringLiteral("name"), QStringLiteral("note"), QStringLiteral("env"),
                                       QStringLiteral("wrapper"), QStringLiteral("args")};
            for (auto &&[fk, value] : *def) {
                const QString key = toQString(fk.str());
                if (key == u"name") {
                    const auto *s = value.as_string();
                    if (s && !s->get().empty())
                        preset.name = toQString(s->get());
                    else
                        out.warnings.append(QStringLiteral("%1: name must be text").arg(from.where(value)));
                } else if (key == u"note") {
                    const auto *s = value.as_string();
                    if (s)
                        preset.note = toQString(s->get());
                    else
                        out.warnings.append(QStringLiteral("%1: note must be text").arg(from.where(value)));
                } else if (key == u"env") {
                    const toml::table *env = value.as_table();
                    if (!env) {
                        out.warnings.append(
                            QStringLiteral("%1: env must be a table of variables, like { DXVK_HDR = \"1\" }")
                                .arg(from.where(value)));
                        continue;
                    }
                    preset.env.clear();
                    for (auto &&[ek, ev] : *env) {
                        const QString name = toQString(ek.str());
                        const auto *s = ev.as_string();
                        if (!isValidEnvName(name))
                            out.warnings.append(QStringLiteral("%1: %2 isn't a variable name").arg(from.where(ev), name));
                        else if (!s)
                            out.warnings.append(QStringLiteral("%1: %2 must be text, like \"1\"").arg(from.where(ev), name));
                        else
                            preset.env.append({name, toQString(s->get())});
                    }
                } else if (key == u"wrapper") {
                    wordList(from, value, key, &preset.wrapper);
                } else if (key == u"args") {
                    wordList(from, value, key, &preset.args);
                } else {
                    out.warnings.append(
                        QStringLiteral("%1: unknown key %2%3").arg(from.where(value), key, suggestion(key, known)));
                }
            }
            if (preset.isEmpty()) {
                out.warnings.append(QStringLiteral("%1: preset %2 adds nothing: give it env, wrapper or args")
                                        .arg(from.where(presetNode), id));
                continue;
            }
            if (preset.name.isEmpty())
                preset.name = id;
            if (existing)
                *existing = preset;
            else
                out.value.presets.append(preset);
        }
    };

    // The presets first: default_presets refers to them. [steam.presets.*] is what they were called before
    // Epic games shared them; [presets.*] is read after it and wins.
    const TomlSection shared(bytes, displayPath, "presets");
    if (section.table)
        readPresets(section, section.table->get("presets"), QStringLiteral("steam.presets"));
    if (shared.table)
        readPresets(shared, shared.table, QStringLiteral("presets"));
    if (!section.table)
        return out;
    const toml::table *table = section.table;

    const QStringList known = {QStringLiteral("enabled"), QStringLiteral("path"), QStringLiteral("user"),
                               QStringLiteral("default_presets"), QStringLiteral("default_proton_presets"), QStringLiteral("default_linux_presets"), QStringLiteral("default_proton"),QStringLiteral("default_run_with"), QStringLiteral("whole_library"),
                               QStringLiteral("friends_activity"), QStringLiteral("friend_messages"), QStringLiteral("message_text"), QStringLiteral("prefix_folder"), QStringLiteral("install_folder"), QStringLiteral("presets")};
    bool protonGiven = false, linuxGiven = false;
    for (auto &&[k, node] : *table) {
        const QString key = toQString(k.str());
        if (key == u"presets") {
            continue;
        } else if (key == u"enabled") {
            if (const auto *b = node.as_boolean())
                out.value.enabled = b->get();
            else
                out.warnings.append(QStringLiteral("%1: enabled must be true or false").arg(section.where(node)));
        } else if (key == u"whole_library") {
            if (const auto *b = node.as_boolean())
                out.value.wholeLibrary = b->get();
            else
                out.warnings.append(QStringLiteral("%1: whole_library must be true or false").arg(section.where(node)));
        } else if (key == u"friends_activity") {
            if (const auto *b = node.as_boolean())
                out.value.friendsActivity = b->get();
            else
                out.warnings.append(QStringLiteral("%1: friends_activity must be true or false").arg(section.where(node)));
        } else if (key == u"friend_messages") {
            if (const auto *b = node.as_boolean())
                out.value.friendMessages = b->get();
            else
                out.warnings.append(QStringLiteral("%1: friend_messages must be true or false").arg(section.where(node)));
        } else if (key == u"message_text") {
            if (const auto *b = node.as_boolean())
                out.value.messageText = b->get();
            else
                out.warnings.append(QStringLiteral("%1: message_text must be true or false").arg(section.where(node)));
        } else if (key == u"path") {
            if (const auto *s = node.as_string())
                out.value.path = toQString(s->get());
            else
                out.warnings.append(QStringLiteral("%1: path must be a folder, like \"~/.local/share/Steam\"")
                                        .arg(section.where(node)));
        } else if (key == u"user") {
            if (const auto *i = node.as_integer(); i && i->get() > 0)
                out.value.user = QString::number(i->get());
            else if (const auto *s = node.as_string(); s && !s->get().empty())
                out.value.user = toQString(s->get());
            else
                out.warnings.append(QStringLiteral("%1: user must be an account id, the number of a folder in "
                                                   "Steam's userdata")
                                        .arg(section.where(node)));
        } else if (key == u"default_proton") {
            if (const auto *s = node.as_string())
                out.value.defaultProton = toQString(s->get());
            else
                out.warnings.append(QStringLiteral("%1: default_proton must be a compatibility tool's internal name, "
                                                   "like \"proton_experimental\"")
                                        .arg(section.where(node)));
        } else if (key == u"default_run_with") {
            const auto *s = node.as_string();
            if (s && (s->get() == "steam" || s->get() == "umu"))
                out.value.defaultRunWith = toQString(s->get());
            else
                out.warnings.append(QStringLiteral("%1: default_run_with must be \"steam\" or \"umu\"")
                                        .arg(section.where(node)));
        } else if (key == u"prefix_folder") {
            const auto *s = node.as_string();
            const QString folder = s ? toQString(s->get()) : QString();
            if (s && (folder.isEmpty() || folder == u'~' || folder.startsWith(u'/') || folder.startsWith(u"~/")))
                out.value.prefixFolder = folder;
            else
                out.warnings.append(QStringLiteral("%1: prefix_folder must be a folder's full path, like "
                                                   "\"~/Games/prefixes\"")
                                        .arg(section.where(node)));
        } else if (key == u"install_folder") {
            const auto *s = node.as_string();
            const QString folder = s ? toQString(s->get()) : QString();
            if (s && (folder.isEmpty() || folder == u'~' || folder.startsWith(u'/') || folder.startsWith(u"~/")))
                out.value.installFolder = folder;
            else
                out.warnings.append(QStringLiteral("%1: install_folder must be a folder's full path, like "
                                                   "\"~/Games\"")
                                        .arg(section.where(node)));
        } else if (key == u"default_presets" || key == u"default_proton_presets" || key == u"default_linux_presets") {
            const auto *array = node.as_array();
            if (!array || (!array->empty() && !array->is_homogeneous(toml::node_type::string))) {
                out.warnings.append(QStringLiteral("%1: %2 must be a list of preset ids, like [\"mangohud\"]")
                                        .arg(section.where(node), key));
                continue;
            }
            QStringList &list = key == u"default_presets" ? out.value.defaultPresets
                : key == u"default_proton_presets"        ? out.value.defaultProtonPresets
                                                          : out.value.defaultLinuxPresets;
            if (key == u"default_proton_presets")
                protonGiven = true;
            else if (key == u"default_linux_presets")
                linuxGiven = true;
            const QStringList ids = out.value.presetIds();
            for (const toml::node &item : *array) {
                const QString id = toQString(item.as_string()->get());
                if (!ids.contains(id))
                    out.warnings.append(
                        QStringLiteral("%1: unknown preset %2%3").arg(section.where(item), id, suggestion(id, ids)));
                else if (!list.contains(id))
                    list.append(id);
            }
        } else {
            out.warnings.append(QStringLiteral("%1: unknown key %2%3").arg(section.where(node), key, suggestion(key, known)));
        }
    }
    out.value.protonPresetsInFile = protonGiven;
    out.value.linuxPresetsInFile = linuxGiven;
    if (!protonGiven)
        out.value.defaultProtonPresets = out.value.defaultPresets;
    if (!linuxGiven)
        out.value.defaultLinuxPresets = out.value.defaultPresets;
    return out;
}

namespace LaunchOptions {
QString withPrefix(const QString &options, const QString &folder)
{
    if (folder.isEmpty())
        return options;
    // Steam hands the options to a shell, so what it expands inside double quotes is escaped.
    QString escaped = folder;
    escaped.replace(u'\\', QStringLiteral("\\\\"))
        .replace(u'"', QStringLiteral("\\\""))
        .replace(u'$', QStringLiteral("\\$"))
        .replace(u'`', QStringLiteral("\\`"));
    const QString env = kPrefixAssignment + u'"' + escaped + u'"';
    const QString rest = options.trimmed();
    if (rest.contains(kCommand))
        return env + u' ' + rest;
    return rest.isEmpty() ? env + u' ' + kCommand : env + u' ' + kCommand + u' ' + rest;
}

QString withoutPrefix(const QString &options, const QString &only)
{
    QString out = options;
    bool removed = false;
    const QList<Word> found = prefixWords(options);
    for (auto it = found.crbegin(); it != found.crend(); ++it) {
        if (!only.isEmpty() && it->text.mid(kPrefixAssignment.size()) != only)
            continue;
        removeWords(out, it->begin, it->end, false);
        removed = true;
    }
    if (!removed)
        return options;
    out = out.trimmed();
    // "%command% -x" and "-x" mean the same to Steam.
    if (out == kCommand)
        return {};
    if (out.startsWith(kCommand + u' '))
        return out.mid(kCommand.size() + 1).trimmed();
    return out;
}

QString prefixIn(const QString &options)
{
    const QList<Word> found = prefixWords(options);
    return found.isEmpty() ? QString() : found.last().text.mid(kPrefixAssignment.size());
}

bool setsPrefix(const QString &options)
{
    return !prefixWords(options).isEmpty();
}

bool isOn(const QString &options, const SteamPreset &preset)
{
    if (preset.isEmpty())
        return false;
    const Layout layout(options);
    if ((!preset.env.isEmpty() || !preset.wrapper.isEmpty()) && layout.command < 0)
        return false;
    for (const auto &[key, value] : preset.env) {
        if (layout.envAt(key, value) < 0)
            return false;
    }
    if (!preset.wrapper.isEmpty() && layout.wrapperAt(preset) < 0)
        return false;
    return preset.args.isEmpty() || layout.argsAt(preset) >= 0;
}

QString turnOn(const QString &options, const SteamPreset &preset)
{
    if (preset.isEmpty() || isOn(options, preset))
        return options;
    QString s = options;
    if (Layout(s).command < 0)
        s = s.trimmed().isEmpty() ? kCommand : kCommand + u' ' + s;

    const Layout layout(s);
    const Word &command = layout.words.at(layout.command);
    QList<Edit> edits;
    QStringList added;
    for (const auto &[key, value] : preset.env) {
        if (layout.envAt(key, value) >= 0)
            continue;
        const QString assignment = key + u'=' + quoteWord(value);
        bool replaced = false;
        for (qsizetype i = 0; i < layout.envEnd && !replaced; ++i) {
            const Word &w = layout.words.at(i);
            if (w.text.startsWith(key + u'=')) {
                edits.append({w.begin, w.end, assignment, 0});
                replaced = true;
            }
        }
        if (!replaced)
            added.append(assignment);
    }
    if (!added.isEmpty())
        edits.append({0, 0, added.join(u' ') + u' ', 0});
    if (!preset.wrapper.isEmpty() && layout.wrapperAt(preset) < 0)
        edits.append({command.begin, command.begin, joinWords(preset.wrapper) + u' ', 1});
    if (!preset.args.isEmpty() && layout.argsAt(preset) < 0)
        edits.append({command.end, command.end, u' ' + joinWords(preset.args), 2});
    return apply(s, edits);
}

QString turnOff(const QString &options, const SteamPreset &preset)
{
    const Layout layout(options);
    struct Range
    {
        qsizetype begin;
        qsizetype end;
        bool spaceBefore;
    };
    QList<Range> ranges;
    for (const auto &[key, value] : preset.env) {
        const qsizetype i = layout.envAt(key, value);
        if (i >= 0)
            ranges.append({layout.words.at(i).begin, layout.words.at(i).end, false});
    }
    const auto addSequence = [&](qsizetype at, qsizetype size, bool spaceBefore) {
        if (at >= 0 && size > 0)
            ranges.append({layout.words.at(at).begin, layout.words.at(at + size - 1).end, spaceBefore});
    };
    if (!preset.wrapper.isEmpty())
        addSequence(layout.wrapperAt(preset), preset.wrapper.size(), false);
    if (!preset.args.isEmpty())
        addSequence(layout.argsAt(preset), preset.args.size(), true);
    if (ranges.isEmpty())
        return options;

    std::sort(ranges.begin(), ranges.end(), [](const Range &a, const Range &b) { return a.begin > b.begin; });
    QString s = options;
    for (const Range &r : ranges)
        removeWords(s, r.begin, r.end, r.spaceBefore);

    const Layout left(s);
    if (left.command == 0)
        removeWords(s, left.words.at(0).begin, left.words.at(0).end, false);
    return s;
}
}
