#pragma once

#include "atomicwrite.h"
#include "problems.h"
#include "parsed.h"
#include "tomlsection.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMap>

#include <optional>
#include <sstream>
#include <variant>

// See docs/code/install.md.

// A file of records in the state dir, one table per id, every value written as text and an empty one left out.
template<typename T>
struct TomlRecords
{
    using Records = QMap<QString, T>;

    struct Field
    {
        const char *key;
        // A bool is "true" or left out; a number is left out at 0 or less; an optional bool is "true", "false" or
        // left out (unset).
        std::variant<QString T::*, bool T::*, qint64 T::*, std::optional<bool> T::*> member;
    };

    QString fileName; // names the file in parse()'s warnings
    const char *heading; // the comment at the top of the file
    QList<Field> fields;
    bool (*complete)(const T &); // a table that isn't is skipped

    Parsed<Records> parse(const QByteArray &bytes) const
    {
        Parsed<Records> out;
        toml::table root;
        if (!parseToml(bytes, fileName, &root, &out.warnings))
            return out;
        out.ok = true;
        for (auto &&[key, node] : root) {
            const toml::table *table = node.as_table();
            if (!table)
                continue;
            T record;
            for (const Field &field : fields) {
                const auto *s = (*table)[field.key].as_string();
                const QString text = s ? toQString(s->get()) : QString();
                if (const auto *member = std::get_if<QString T::*>(&field.member))
                    record.*(*member) = text;
                else if (const auto *flag = std::get_if<bool T::*>(&field.member))
                    record.*(*flag) = text == QLatin1String("true");
                else if (const auto *tri = std::get_if<std::optional<bool> T::*>(&field.member))
                    record.*(*tri) = text == QLatin1String("true")    ? std::optional<bool>(true)
                                     : text == QLatin1String("false") ? std::optional<bool>(false)
                                                                      : std::nullopt;
                else
                    record.*std::get<qint64 T::*>(field.member) = text.toLongLong();
            }
            if (complete(record))
                out.value.insert(toQString(key.str()), record);
        }
        return out;
    }

    // A missing or unreadable file is empty.
    Parsed<Records> read(const QString &path) const
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            Parsed<Records> none;
            none.ok = true;
            return none;
        }
        Parsed<Records> out = parse(file.readAll());
        for (QString &warning : out.warnings)
            warning.replace(fileName, path);
        return out;
    }

    bool write(const QString &path, const Records &records, QString *error) const
    {
        toml::table root;
        for (auto it = records.cbegin(); it != records.cend(); ++it) {
            toml::table values;
            const T &record = it.value();
            for (const Field &field : fields) {
                QString text;
                if (const auto *member = std::get_if<QString T::*>(&field.member))
                    text = record.*(*member);
                else if (const auto *flag = std::get_if<bool T::*>(&field.member))
                    text = record.*(*flag) ? QStringLiteral("true") : QString();
                else if (const auto *tri = std::get_if<std::optional<bool> T::*>(&field.member)) {
                    if (const auto value = record.*(*tri))
                        text = *value ? QStringLiteral("true") : QStringLiteral("false");
                } else if (const qint64 number = record.*std::get<qint64 T::*>(field.member); number > 0)
                    text = QString::number(number);
                if (!text.isEmpty())
                    values.insert(field.key, text.toStdString());
            }
            root.insert(it.key().toStdString(), std::move(values));
        }
        std::ostringstream out;
        out << heading << "\n\n" << toml::toml_formatter(root);

        if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
            *error = QStringLiteral("Couldn't make the folder for %1").arg(path);
            Problems::report(QStringLiteral("install"), path, *error);
            return false;
        }
        if (const QString failure = writeAtomically(path, QByteArray::fromStdString(out.str())); !failure.isEmpty()) {
            *error = QStringLiteral("Couldn't write %1: %2").arg(path, failure);
            Problems::report(QStringLiteral("install"), path, *error);
            return false;
        }
        Problems::report(QStringLiteral("install"), path, {});
        return true;
    }
};
