#include "heroicsettings.h"

#include "suggestion.h"
#include "tomlsection.h"

Parsed<HeroicSettings> parseHeroicSettings(const QByteArray &bytes, const QString &displayPath,
                                           const QStringList &presetIds)
{
    const TomlSection section(bytes, displayPath, "heroic");
    Parsed<HeroicSettings> out{section.ok, {}, section.warnings};
    if (!section.table)
        return out;

    const QStringList known = {QStringLiteral("enabled"), QStringLiteral("path"), QStringLiteral("whole_library"),
                           QStringLiteral("check_updates"), QStringLiteral("epic_install_folder"),
                           QStringLiteral("epic_install_wine"), QStringLiteral("default_presets")};
    for (auto &&[k, node] : *section.table) {
        const QString key = toQString(k.str());
        if (key == u"enabled" || key == u"whole_library" || key == u"check_updates") {
            if (const auto *b = node.as_boolean())
                (key == u"enabled" ? out.value.enabled
                 : key == u"whole_library" ? out.value.wholeLibrary
                                           : out.value.checkUpdates) = b->get();
            else
                out.warnings.append(QStringLiteral("%1: %2 must be true or false").arg(section.where(node), key));
        } else if (key == u"path" || key == u"epic_install_folder" || key == u"epic_install_wine") {
            if (const auto *s = node.as_string())
                (key == u"path" ? out.value.path
                 : key == u"epic_install_folder" ? out.value.epicInstallFolder
                                                 : out.value.epicInstallWine) = toQString(s->get());
            else
                out.warnings.append(QStringLiteral("%1: %2 must be text in quotes").arg(section.where(node), key));
        } else if (key == u"default_presets") {
            const auto *array = node.as_array();
            if (!array || (!array->empty() && !array->is_homogeneous(toml::node_type::string))) {
                out.warnings.append(QStringLiteral("%1: default_presets must be a list of preset ids, like "
                                                   "[\"mangohud\"]")
                                        .arg(section.where(node)));
                continue;
            }
            for (const toml::node &item : *array) {
                const QString id = toQString(item.as_string()->get());
                if (!presetIds.contains(id))
                    out.warnings.append(QStringLiteral("%1: unknown preset %2%3")
                                            .arg(section.where(item), id, suggestion(id, presetIds)));
                else if (!out.value.defaultPresets.contains(id))
                    out.value.defaultPresets.append(id);
            }
        } else {
            out.warnings.append(
                QStringLiteral("%1: unknown key %2%3").arg(section.where(node), key, suggestion(key, known)));
        }
    }
    return out;
}
