#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>
#include <utility>

// See docs/code/launch.md.

namespace LaunchOptions {
struct Word
{
    qsizetype begin = 0;
    qsizetype end = 0;
    QString text;
};

QList<Word> split(const QString &options, QChar *unclosed = nullptr);

QStringList words(const QString &options);

bool isAssignment(const QString &word);

inline const QString kPrefixAssignment = QStringLiteral("STEAM_COMPAT_DATA_PATH=");

// The words that set the prefix variable: those before %command%, or, without it, among the leading assignments.
QList<Word> prefixWords(const QString &options);

// The folder the prefix variable names: nullopt when unset, empty when only a shell could tell where it leads.
std::optional<QString> plainPrefix(const QString &options, const QString &home);

struct Parts
{
    QList<std::pair<QString, QString>> env;
    QStringList wrapper;
    QStringList args;
    QString problem;

    bool operator==(const Parts &) const = default;
};

Parts parse(const QString &options);
}
