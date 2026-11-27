#include "tomlsection.h"

TomlSection::TomlSection(const QByteArray &bytes, const QString &displayPath, std::string_view name)
    : m_displayPath(displayPath)
{
    if (!parseToml(bytes, displayPath, &m_root, &warnings))
        return;
    ok = true;

    const toml::node *section = m_root.get(name);
    if (!section)
        return;
    table = section->as_table();
    if (!table)
        warnings.append(QStringLiteral("%1: %2 must be a [%2] section").arg(where(*section), toQString(name)));
}

QString TomlSection::where(const toml::node &node) const
{
    return tomlWhere(m_displayPath, node);
}
