#pragma once

#include "savesbackup.h"
#include "savesbackupindex.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>
#include <memory>
#include <optional>

class QQmlEngine;
class QJSEngine;

// See docs/code/saves.md.
class GameSaves : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap last READ last NOTIFY lastChanged)
    Q_PROPERTY(QVariantMap backupList READ backupList NOTIFY backupListChanged)
    Q_PROPERTY(bool working READ working NOTIFY workingChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
    struct Setup
    {
        // The backup input for a game, whatever its automatic setting; nothing for a game that can't be backed up.
        std::function<std::optional<SavesBackup::Input>(const QString &gameId)> input;
        // The inputs of every played, installed game, for the overview's Back up now.
        std::function<QList<SavesBackup::Input>()> playedInputs;
        // Writes `saves_game` (empty clears it); returns an error or nothing.
        std::function<QString(const QString &gameId, const QString &name)> choose;
        // Where remove() sends a backup, saying where it went; empty = the system trash.
        std::function<bool(const QString &path, QString *error, QString *movedTo)> trash;
        // The backup folder (empty: unknown) and what the library says about each key in it, for loadAll().
        std::function<QString()> folder;
        std::function<QHash<QString, SavesBackupIndex::Owner>()> owners;
    };
    // Called once at startup; nothing is read until QML uses it.
    static void setup(const Setup &setup) { s_setup = setup; }
    static GameSaves *instance();
    static GameSaves *create(QQmlEngine *, QJSEngine *) { return instance(); }

    struct Loaded
    {
        QVariantMap state;
        std::shared_ptr<const SavesIndex> index;
    };
    // What a game's page shows; blocks (reads the index and the disk), so it runs on a worker thread.
    static Loaded read(const SavesBackup::Input &input, std::shared_ptr<const SavesIndex> index);
    // Loads `*index` when it's empty; blocks.
    static SavesFinder::Found find(const SavesBackup::Input &input, std::shared_ptr<const SavesIndex> *index);

    explicit GameSaves(const Setup &setup, QObject *parent = nullptr);
    ~GameSaves() override;

    QVariantMap state() const { return m_state; }
    QVariantMap last() const { return m_last; }
    QVariantMap backupList() const { return m_backupList; }
    bool working() const { return m_working; }
    QString message() const { return m_message; }

    // load() for a game the editor just showed: a backup's message belongs to the game it was made for.
    Q_INVOKABLE void open(const QString &gameId);
    Q_INVOKABLE void load(const QString &gameId);
    // Only the newest backup (`requested`, `when`, `size`, `name`), for the page's chip: no index is read.
    Q_INVOKABLE void loadLast(const QString &gameId);
    // What loadLast() last found for the game, or `pending` when it was never read.
    Q_INVOKABLE QVariantMap lastFor(const QString &gameId) const;
    // The game's saves as a backup would find them now, absolute; `done` runs on this thread.
    void findPaths(const QString &gameId, std::function<void(const QStringList &paths)> done);
    // Reads `last` again for the game it was last read for; for a backup made while its page is open.
    void refreshLast();
    // Empty `name` clears it; returns an error or nothing. Reloads.
    Q_INVOKABLE QString rename(const QString &gameId, const QString &archive, const QString &name);
    // Moves one of the game's backups (and its name) to the trash; returns an error or nothing. Reloads.
    Q_INVOKABLE QString remove(const QString &gameId, const QString &archive);
    // Takes a remove()d backup back out of the trash, with its name; returns an error or nothing. Reloads.
    Q_INVOKABLE QString undoRemove(const QString &gameId, const QString &archive);
    // Moves every backup but the newest and the named ones to the trash; returns the first error or nothing
    // (the ones that did move stay moved). Reloads once.
    Q_INVOKABLE QString removeOlder(const QString &gameId);
    // Moves every backup, named ones too, to the trash; returns the first error or nothing. Reloads once.
    Q_INVOKABLE QString removeAll(const QString &gameId);
    // undoRemove() for several at once, reloading once; returns the first error or nothing.
    Q_INVOKABLE QString undoRemoveMany(const QString &gameId, const QStringList &archives);
    // Every key in the backup folder, for the Library overview's Save backups card: lists the folder on a worker
    // thread into `backupList` (`keys` sorted by `order`: "size" (default), "last" or "title"; `totals`, `folder`,
    // `loading`), and keeps it current (a backup, rename, delete or restore reads it again) until closeAll().
    Q_INVOKABLE void loadAll(const QString &order = QString());
    // Sorts the list read last by another order without reading the folder again.
    Q_INVOKABLE void sortAll(const QString &order);
    // The card folded: forgets the list, and stops reading the folder when something changes.
    Q_INVOKABLE void closeAll();
    // Something changed in the backup folder: reads the list again when it's open and says so for the tiles.
    Q_INVOKABLE void refreshAll();
    Q_INVOKABLE void backUpNow(const QString &gameId);
    Q_INVOKABLE void backUpAll();
    Q_INVOKABLE QVariantList search(const QString &text) const;
    Q_INVOKABLE QString choose(const QString &gameId, const QString &name);

signals:
    void stateChanged();
    void lastChanged();
    void backupListChanged();
    // The backup folder changed (not for a list that was merely read again): the overview's tiles are out of date.
    void backupsChanged();
    void workingChanged();
    void messageChanged();
    // `title` names the failure where some games couldn't be backed up; empty otherwise. `written`: at
    // least one archive was made.
    void backedUpAll(const QString &title, bool written = false);
    // A backUpNow finished (or couldn't start): `text` says what came of it, whether or not the editor shows the game.
    // `title` is as backedUpAll()'s.
    // `written`: an archive was made (not "unchanged" or "nothing found"), which the notification center keeps under Recent.
    void backedUp(const QString &gameId, const QString &text, const QString &title, bool written = false);

private:
    void setMessage(const QString &text);
    bool locate(const QString &gameId, QString *folder, QString *id) const;
    void readAll();
    void publishAll();
    QString trashOne(const QString &archive);
    QString restoreOne(const QString &archive);
    QString removeMany(const QString &gameId, bool keepNewestAndNamed);
    void reloaded(const QString &gameId);

    inline static Setup s_setup;
    Setup m_setup;
    std::shared_ptr<const SavesIndex> m_index;
    mutable QStringList m_folded;
    mutable const SavesIndex *m_foldedFor = nullptr;
    QVariantMap m_state;
    QVariantMap m_last;
    QHash<QString, QVariantMap> m_lasts;
    QVariantMap m_backupList;
    SavesBackupIndex::Listing m_listing;
    QString m_listOrder;
    bool m_listOpen = false;
    bool m_listLoading = false;
    int m_listToken = 0;
    QString m_lastGame;
    int m_lastToken = 0;
    struct Removed
    {
        QString movedTo;
        QByteArray name;
        bool named = false;
    };
    QHash<QString, Removed> m_removed;
    QString m_message;
    QString m_openGame;
    bool m_working = false;
    int m_token = 0;
};
