#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <utility>

class QJSEngine;
class QQmlEngine;

// See docs/code/core.md.
class Problems : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool serious READ serious NOTIFY changed)

public:
    struct Problem
    {
        QString source;
        QString message;
        QString file;
        // Lights the app menu's dot.
        bool serious = false;

        bool operator==(const Problem &) const = default;
    };

    // report() and setLoaded() may be called from any thread.
    static Problems *instance();
    static Problems *create(QQmlEngine *, QJSEngine *);

    // What `source` found the last time it read its files, in place of what it found before. A message that
    // starts "file.toml:3:" names that file under `dataDir`; the others are about `file`. `serious` holds those of
    // `messages` that light the dot: a whole file that can't be read or parsed, a library that can't be created or
    // upgraded, a Flatpak emulator that can't read a ROM folder. Everything else (an ignored line, a skipped entry,
    // a notice, something not installed or not found) is only listed.
    static void setLoaded(const QString &source, const QStringList &messages, const QStringList &serious,
                          const QString &dataDir, const QString &file = {});
    // How a write of `file` went. An empty `message` means it worked, and takes off what `source` said about
    // that file before; a message stays until then, whatever is read in the meantime. A failure lights the dot.
    static void report(const QString &source, const QString &file, const QString &message);
    // report() for a writer whose `error` is only the reason; gives `error` back.
    static QString saved(const QString &source, const QString &file, const QString &error);
    // saved() for a writer whose caller shows the result as it is: gives back the message, which names the file.
    static QString savedMessage(const QString &source, const QString &file, const QString &error);
    // A save turned down on purpose (a read-only library): nothing to list, but the change didn't happen.
    static void refused();
    // How many saves failed or were refused so far. A control reads it around a change to tell whether it was
    // saved.
    Q_INVOKABLE int failedSaves() const { return m_failedSaves; }
    // The existing file a "file.toml:3: ..." message names, relative to `dataDir`, or an empty string.
    static QString fileNamed(const QString &dataDir, const QString &message);

    // Failed writes first, the newest of them first, then what each source loaded.
    QList<Problem> all() const;
    // all() with one entry per message ({message, text, path, line, file, sources, dismissable}): several readers
    // of one broken file say the same thing. `file` is empty unless it is an existing .toml or .json file, the kinds
    // safe to open. A message that starts "file.toml:3: " is split into `path`, `line` and the `text` after them;
    // any other is all `text`. `serious` marks the ones seriousCount() counts, which the notification center lists
    // under Needs you.
    QVariantList entries() const;
    int count() const;
    // Whether any problem lights the dot.
    bool serious() const;
    // How many of count() are serious: the ones that need the user.
    int seriousCount() const;
    // Takes a `dismissable` entry off the list: one that only failed writes say.
    Q_INVOKABLE void dismiss(const QString &message);
    void clear();

signals:
    void changed();

private:
    Problems() = default;
    // Whether only failed writes say this: what a read found would be back with the next read.
    bool dismissable(const QString &message) const;

    QList<Problem> m_failed;
    QList<std::pair<QString, QList<Problem>>> m_loaded;
    int m_failedSaves = 0;
};
