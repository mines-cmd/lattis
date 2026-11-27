#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <toml++/toml.hpp>

inline QString toQString(std::string_view s)
{
    return QString::fromUtf8(s.data(), qsizetype(s.size()));
}

// "<displayPath>:<line>", to start a warning about `node`.
inline QString tomlWhere(const QString &displayPath, const toml::node &node)
{
    return QStringLiteral("%1:%2").arg(displayPath).arg(node.source().begin.line);
}

// Parses a whole file into `table`. A syntax error gives false, leaves `table` alone and adds
// "<displayPath>:<line>: <reason>" to `warnings`.
inline bool parseToml(const QByteArray &bytes, const QString &displayPath, toml::table *table, QStringList *warnings)
{
    try {
        *table = toml::parse(std::string_view(bytes.constData(), size_t(bytes.size())));
        return true;
    } catch (const toml::parse_error &e) {
        warnings->append(
            QStringLiteral("%1:%2: %3").arg(displayPath).arg(e.source().begin.line).arg(toQString(e.description())));
        return false;
    }
}

// See docs/code/core.md.
class TomlSection
{
public:
    TomlSection(const QByteArray &bytes, const QString &displayPath, std::string_view name);
    // `table` points into the parsed file this object holds.
    TomlSection(const TomlSection &) = delete;
    TomlSection &operator=(const TomlSection &) = delete;

    QString where(const toml::node &node) const;

    bool ok = false;
    QStringList warnings;
    const toml::table *table = nullptr;

private:
    toml::table m_root;
    QString m_displayPath;
};
