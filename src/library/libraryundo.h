#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>

// See docs/code/library.md.
class LibraryUndo : public QObject
{
    Q_OBJECT

public:
    explicit LibraryUndo(QObject *parent = nullptr);
    ~LibraryUndo() override;

    // An empty undo folder turns Undo off: nothing is kept and commit() returns 0.
    void setFolders(const QString &dataDir, const QString &undoDir);
    bool enabled() const { return !m_undoDir.isEmpty(); }
    void setLifetime(int ms) { m_lifetime = ms; }
    // What a refusal calls a kept path; where it gives nothing, the file's own name.
    void setNamer(std::function<QString(const QString &relative)> namer) { m_namer = std::move(namer); }

    void start(const QString &subject = {});
    bool pending() const { return m_recording; }
    QString subject() const { return m_subject; }
    // `relative` (a file or a folder under the data dir) as it is now. Only the first call
    // for a path counts, so a recording that spans several steps keeps the original.
    void keepCopy(const QString &relative);
    void keepMove(const QString &relative);
    // Keeps the pending entry as the newest, dropping `replaces` and the oldest past the limit.
    // 0 when Undo is off or nothing it kept differs from what's there now.
    quint64 commit(quint64 replaces = 0);
    void discard();
    // Puts the pending entry back without keeping it; returns the paths written.
    QStringList rollBack(QString *error);

    bool valid(quint64 token) const { return indexOf(token) >= 0; }
    // Writes nothing when any of the entry's files is no longer as its change left it.
    QStringList restore(quint64 token, QString *error);

    void clearLeftovers();
    void clear();

signals:
    // That entry is gone: pushed out, restored, cleared or expired. Not sent on destruction.
    void dropped(quint64 token);

private:
    struct Item
    {
        QString relative;
        bool existed = false;
        bool moved = false;
        QString name;
        // What the change left there: empty when nothing, else a hash.
        QByteArray after;
    };
    struct Entry
    {
        quint64 token = 0;
        QList<Item> items;
        QTimer *timer = nullptr;
    };
    static constexpr int kMaxEntries = 10;

    void keep(const QString &relative, bool move);
    QString folderOf(quint64 n) const;
    qsizetype indexOf(quint64 token) const;
    bool changedByPending(const Item &item) const;
    QStringList putBack(const QList<Item> &items, quint64 number, QList<Item> *failed, QString *error) const;
    QString refusal(qsizetype entry) const;
    void endRecording();
    void drop(quint64 token);

    QString m_dataDir;
    QString m_undoDir;
    int m_lifetime = 60000;
    quint64 m_counter = 0;
    // Oldest first.
    QList<Entry> m_entries;
    std::function<QString(const QString &)> m_namer;
    QString m_subject;

    bool m_recording = false;
    quint64 m_pendingNumber = 0;
    QList<Item> m_pending;
};
