#include "gamesaves.h"
#include "protonsaves.h"
#include "backupplan.h"
#include "dateformat.h"
#include "movedaside.h"
#include "paths.h"
#include "savesmanifest.h"
#include "searchtext.h"

#include <QSaveFile>
#include <QDir>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <array>

namespace {
constexpr int kMostResults = 30;

QString matchName(SavesFinder::Match match)
{
    switch (match) {
    case SavesFinder::Match::None: return {};
    case SavesFinder::Match::SteamId: return QStringLiteral("steam");
    case SavesFinder::Match::Title: return QStringLiteral("title");
    case SavesFinder::Match::Chosen: return QStringLiteral("chosen");
    case SavesFinder::Match::Epic: return QStringLiteral("epic");
    }
    return {};
}

QString whenText(const QDateTime &when)
{
    const QDate today = QDate::currentDate();
    const QString day = when.date() == today ? QObject::tr("Today")
                      : when.date() == today.addDays(-1) ? QObject::tr("Yesterday")
                      : DateFormat::shortDate(when.date());
    return QStringLiteral("%1, %2").arg(day, DateFormat::shortTime(when.time()));
}

QString whenText(const QString &archive)
{
    const QString stamp = QFileInfo(archive).fileName().left(17);
    const QDateTime when = QDateTime::fromString(stamp, QStringLiteral("yyyy-MM-dd-HHmmss"));
    return when.isValid() ? whenText(when) : QFileInfo(archive).fileName();
}

QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(qMax<qint64>(bytes, 0), 1, QLocale::DataSizeTraditionalFormat);
}
}

GameSaves *GameSaves::instance()
{
    static GameSaves *s_instance = nullptr;
    if (!s_instance) {
        s_instance = new GameSaves(s_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    }
    return s_instance;
}

GameSaves::GameSaves(const Setup &setup, QObject *parent) : QObject(parent), m_setup(setup) {}

GameSaves::~GameSaves() = default;

SavesFinder::Found GameSaves::find(const SavesBackup::Input &input, std::shared_ptr<const SavesIndex> *index)
{
    if (!input.emulatorId.isEmpty()) {
        SavesFinder::Found found;
        found.paths = input.emulatorPaths;
        return found;
    }
    if (!*index) {
        if (std::optional<SavesIndex> loaded = SavesManifest::loadIndex(input.manifestDir))
            *index = std::make_shared<const SavesIndex>(std::move(*loaded));
    }
    const SavesIndex none;
    const SavesFinder::Matcher matcher(*index ? **index : none);
    return SavesFinder::find(matcher, input.copies, input.env);
}

GameSaves::Loaded GameSaves::read(const SavesBackup::Input &input, std::shared_ptr<const SavesIndex> index)
{
    Loaded out;
    out.index = std::move(index);
    const bool emulator = !input.emulatorId.isEmpty();
    const SavesFinder::Found found = find(input, &out.index);

    const QString home = input.env.home;
    QVariantList paths;
    for (const QString &path : found.paths)
        paths.append(Paths::tilde(path, home));
    const bool fallback = found.paths.isEmpty() && !input.protonPrefix.isEmpty();
    QString leftOut;
    if (fallback) {
        paths.append(Paths::tilde(input.protonPrefix, home));
        if (const auto prefix = ProtonSaves::Prefix::read(input.protonPrefix, input.installDirs))
            leftOut = ProtonSaves::leftOutText(ProtonSaves::leftOut(*prefix));
    }

    const QString id = SavesBackup::backupKey(input);
    QVariantList backups;
    for (const QString &archive : SavesBackup::backups(input.options.folder, id)) {
        backups.append(QVariantMap{{QStringLiteral("path"), archive},
                                   {QStringLiteral("when"), whenText(archive)},
                                   {QStringLiteral("name"), SavesBackup::backupName(archive)},
                                   {QStringLiteral("size"), sizeText(QFileInfo(archive).size())},
                                   {QStringLiteral("bytes"), QFileInfo(archive).size()}});
    }
    out.state = {
        {QStringLiteral("id"), id},
        {QStringLiteral("eligible"), true},
        {QStringLiteral("emulator"), emulator ? input.title : QString()},
        {QStringLiteral("title"), input.title},
        {QStringLiteral("hasManifest"), out.index && !out.index->games.isEmpty()},
        {QStringLiteral("matched"), found.matched},
        {QStringLiteral("match"), matchName(found.match)},
        {QStringLiteral("paths"), paths},
        {QStringLiteral("cloudSync"), found.cloudSync},
        {QStringLiteral("fallback"), fallback},
        {QStringLiteral("leftOut"), leftOut},
        {QStringLiteral("notCovered"), found.paths.isEmpty() ? input.notCovered : QString()},
        {QStringLiteral("backups"), backups},
        {QStringLiteral("folder"), Paths::tilde(input.options.folder + u'/' + id, home)},
        {QStringLiteral("keep"), input.options.keep},
    };
    return out;
}

// A game's backups through the library, else the folder of that name in the backup folder: a key whose game is gone
// (or an emulator's) still has archives to rename and delete. True for a game; `id` stays empty when there is neither.
bool GameSaves::locate(const QString &gameId, QString *folder, QString *id) const
{
    const std::optional<SavesBackup::Input> input = m_setup.input ? m_setup.input(gameId) : std::nullopt;
    if (input) {
        if (folder)
            *folder = input->options.folder;
        if (id)
            *id = SavesBackup::backupKey(*input);
        return true;
    }
    const QString root = m_setup.folder ? m_setup.folder() : QString();
    if (root.isEmpty() || gameId.isEmpty() || gameId.contains(u'/') || gameId.startsWith(u'.'))
        return false;
    if (!QFileInfo(root + u'/' + gameId).isDir())
        return false;
    if (folder)
        *folder = root;
    if (id)
        *id = gameId;
    return false;
}

void GameSaves::open(const QString &gameId)
{
    m_openGame = gameId;
    setMessage({});
    load(gameId);
}

void GameSaves::load(const QString &gameId)
{
    const int token = ++m_token;
    const std::optional<SavesBackup::Input> input = m_setup.input ? m_setup.input(gameId) : std::nullopt;
    if (!input) {
        m_state = {{QStringLiteral("requested"), gameId}, {QStringLiteral("eligible"), false}};
        emit stateChanged();
        return;
    }
    auto *watcher = new QFutureWatcher<Loaded>(this);
    connect(watcher, &QFutureWatcher<Loaded>::finished, this, [this, watcher, token, gameId] {
        Loaded loaded = watcher->result();
        watcher->deleteLater();
        if (loaded.index)
            m_index = loaded.index;
        if (token != m_token)
            return;
        loaded.state.insert(QStringLiteral("requested"), gameId);
        m_state = loaded.state;
        emit stateChanged();
    });
    watcher->setFuture(QtConcurrent::run([in = *input, index = m_index] { return read(in, index); }));
}

void GameSaves::findPaths(const QString &gameId, std::function<void(const QStringList &paths)> done)
{
    const std::optional<SavesBackup::Input> input = m_setup.input ? m_setup.input(gameId) : std::nullopt;
    if (!input) {
        done({});
        return;
    }
    struct Result
    {
        QStringList paths;
        std::shared_ptr<const SavesIndex> index;
    };
    auto *watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, done = std::move(done)] {
        const Result result = watcher->result();
        watcher->deleteLater();
        if (result.index)
            m_index = result.index;
        done(result.paths);
    });
    watcher->setFuture(QtConcurrent::run([in = *input, index = m_index]() mutable {
        const SavesFinder::Found found = find(in, &index);
        return Result{found.paths, index};
    }));
}

void GameSaves::loadLast(const QString &gameId)
{
    const int token = ++m_lastToken;
    m_lastGame = gameId;
    const std::optional<SavesBackup::Input> input = m_setup.input ? m_setup.input(gameId) : std::nullopt;
    auto set = [this, gameId](QVariantMap last) {
        last.insert(QStringLiteral("requested"), gameId);
        m_lasts.insert(gameId, last);
        if (last == m_last)
            return;
        m_last = last;
        emit lastChanged();
    };
    if (!input) {
        set({});
        return;
    }
    if (m_lasts.contains(gameId))
        set(m_lasts.value(gameId));
    const QString id = SavesBackup::backupKey(*input);
    auto *watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher, token, set] {
        const QVariantMap last = watcher->result();
        watcher->deleteLater();
        if (token == m_lastToken)
            set(last);
    });
    watcher->setFuture(QtConcurrent::run([folder = input->options.folder, id] {
        const QStringList all = SavesBackup::backups(folder, id);
        if (all.isEmpty())
            return QVariantMap();
        return QVariantMap{{QStringLiteral("when"), whenText(all.first())},
                           {QStringLiteral("size"), sizeText(QFileInfo(all.first()).size())},
                           {QStringLiteral("name"), SavesBackup::backupName(all.first())}};
    }));
}

void GameSaves::refreshLast()
{
    const QString id = m_lastGame;
    if (!id.isEmpty())
        loadLast(id);
}

QVariantMap GameSaves::lastFor(const QString &gameId) const
{
    return m_lasts.value(gameId, {{QStringLiteral("pending"), true}});
}

void GameSaves::loadAll(const QString &order)
{
    m_listOpen = true;
    m_listOrder = order;
    readAll();
}

void GameSaves::sortAll(const QString &order)
{
    m_listOrder = order;
    if (m_listOpen && !m_listLoading)
        publishAll();
}

void GameSaves::closeAll()
{
    m_listOpen = false;
    m_listLoading = false;
    ++m_listToken;
    m_listing = {};
    m_backupList.clear();
    emit backupListChanged();
}

void GameSaves::refreshAll()
{
    if (m_listOpen)
        readAll();
    emit backupsChanged();
}

void GameSaves::readAll()
{
    const int token = ++m_listToken;
    const QString folder = m_setup.folder ? m_setup.folder() : QString();
    auto owners = m_setup.owners ? m_setup.owners() : QHash<QString, SavesBackupIndex::Owner>();
    m_listLoading = true;
    if (m_backupList.value(QStringLiteral("loading")) != true) {
        m_backupList.insert(QStringLiteral("loading"), true);
        emit backupListChanged();
    }
    auto *watcher = new QFutureWatcher<SavesBackupIndex::Listing>(this);
    connect(watcher, &QFutureWatcher<SavesBackupIndex::Listing>::finished, this, [this, watcher, token] {
        SavesBackupIndex::Listing listing = watcher->result();
        watcher->deleteLater();
        if (token != m_listToken)
            return;
        m_listing = std::move(listing);
        m_listLoading = false;
        publishAll();
    });
    watcher->setFuture(QtConcurrent::run([folder, owners = std::move(owners)] {
        return SavesBackupIndex::read(folder, owners, &SavesBackup::archiveTitle);
    }));
}

void GameSaves::publishAll()
{
    QList<SavesBackupIndex::Key> keys = m_listing.keys;
    SavesBackupIndex::sortKeys(keys, SavesBackupIndex::orderFrom(m_listOrder));
    QVariantList list;
    int strangers = 0;
    for (const SavesBackupIndex::Key &key : std::as_const(keys)) {
        QVariantList backups;
        for (const SavesBackupIndex::Archive &archive : key.archives) {
            backups.append(QVariantMap{{QStringLiteral("path"), archive.path},
                                       {QStringLiteral("when"), whenText(archive.when)},
                                       {QStringLiteral("name"), archive.name},
                                       {QStringLiteral("size"), sizeText(archive.size)},
                                       {QStringLiteral("bytes"), archive.size}});
        }
        const bool stranger = key.kind == SavesBackupIndex::Key::Kind::Stranger;
        strangers += stranger ? 1 : 0;
        list.append(QVariantMap{
            {QStringLiteral("key"), key.key},
            {QStringLiteral("title"), key.title},
            {QStringLiteral("untitled"), key.untitled},
            {QStringLiteral("kind"), stranger ? QStringLiteral("stranger")
                                   : key.kind == SavesBackupIndex::Key::Kind::Emulator ? QStringLiteral("emulator")
                                                                                        : QStringLiteral("game")},
            {QStringLiteral("gameId"), key.gameId},
            {QStringLiteral("games"), key.games},
            {QStringLiteral("backUpVia"), key.backUpVia},
            {QStringLiteral("platform"), key.platform},
            {QStringLiteral("count"), int(key.archives.size())},
            {QStringLiteral("named"), key.named},
            {QStringLiteral("bytes"), key.bytes},
            {QStringLiteral("size"), sizeText(key.bytes)},
            {QStringLiteral("newest"), key.archives.isEmpty() ? QString() : whenText(key.newest)},
            {QStringLiteral("nothingFound"), key.nothingFound},
            {QStringLiteral("checked"), key.nothingFound ? whenText(key.checked) : QString()},
            {QStringLiteral("backups"), backups},
        });
    }
    m_backupList = {
        {QStringLiteral("keys"), list},
        {QStringLiteral("totals"),
         QVariantMap{{QStringLiteral("keys"), int(keys.size())},
                     {QStringLiteral("strangers"), strangers},
                     {QStringLiteral("archives"), m_listing.archives},
                     {QStringLiteral("named"), m_listing.named},
                     {QStringLiteral("bytes"), m_listing.bytes},
                     {QStringLiteral("size"), sizeText(m_listing.bytes)}}},
        {QStringLiteral("folder"), m_listing.folder},
        {QStringLiteral("exists"), m_listing.exists},
        {QStringLiteral("order"), m_listOrder},
        {QStringLiteral("loading"), m_listLoading},
    };
    emit backupListChanged();
}

QString GameSaves::rename(const QString &gameId, const QString &archive, const QString &name)
{
    QString folder;
    QString id;
    const bool isGame = locate(gameId, &folder, &id);
    if (id.isEmpty())
        return {};
    if (!SavesBackup::backups(folder, id).contains(archive))
        return tr("That backup is gone.");
    const QString error = SavesBackup::setBackupName(archive, name);
    if (isGame)
        load(gameId);
    refreshLast();
    refreshAll();
    return error;
}

QString GameSaves::trashOne(const QString &archive)
{
    QString error;
    Removed removed;
    bool trashed = false;
    if (m_setup.trash) {
        trashed = m_setup.trash(archive, &error, &removed.movedTo);
    } else {
        QFile file(archive);
        trashed = file.moveToTrash();
        if (trashed)
            removed.movedTo = file.fileName();
        else
            error = file.errorString();
    }
    if (!trashed)
        return tr("Couldn't delete the backup: %1").arg(error);
    QFile name(archive + QStringLiteral(".name"));
    if (name.open(QIODevice::ReadOnly)) {
        removed.name = name.readAll();
        removed.named = true;
        name.close();
    }
    name.remove();
    m_removed.insert(archive, removed);
    return {};
}

QString GameSaves::restoreOne(const QString &archive)
{
    const auto it = m_removed.constFind(archive);
    if (it == m_removed.constEnd())
        return tr("Nothing to undo");
    const QString file = QFileInfo(archive).fileName();
    if (QFileInfo::exists(archive))
        return tr("%1 has changed since, so it was left as it is").arg(file);
    if (!QFileInfo::exists(it->movedTo))
        return tr("%1 is no longer in the trash").arg(file);
    QFile trashed(it->movedTo);
    if (!trashed.rename(archive))
        return tr("Couldn't put back %1: %2").arg(file, trashed.errorString());
    const QFileInfo moved(it->movedTo);
    if (moved.dir().dirName() == QLatin1String("files"))
        QFile::remove(moved.dir().filePath(QStringLiteral("../info/%1.trashinfo").arg(moved.fileName())));
    if (it->named) {
        QSaveFile name(archive + QStringLiteral(".name"));
        if (name.open(QIODevice::WriteOnly)) {
            name.write(it->name);
            name.commit();
        }
    }
    m_removed.erase(it);
    return {};
}

void GameSaves::reloaded(const QString &gameId)
{
    if (locate(gameId, nullptr, nullptr))
        load(gameId);
    refreshLast();
    refreshAll();
}

QString GameSaves::remove(const QString &gameId, const QString &archive)
{
    QString folder;
    QString id;
    locate(gameId, &folder, &id);
    if (id.isEmpty())
        return {};
    if (!SavesBackup::backups(folder, id).contains(archive))
        return tr("That backup is gone.");
    const QString error = trashOne(archive);
    if (!error.isEmpty())
        return error;
    reloaded(gameId);
    return {};
}

QString GameSaves::removeMany(const QString &gameId, bool keepNewestAndNamed)
{
    QString folder;
    QString id;
    locate(gameId, &folder, &id);
    if (id.isEmpty())
        return {};
    const QStringList all = SavesBackup::backups(folder, id);
    QString error;
    for (qsizetype i = 0; i < all.size(); ++i) {
        if (keepNewestAndNamed && (i == 0 || !SavesBackup::backupName(all.at(i)).isEmpty()))
            continue;
        const QString problem = trashOne(all.at(i));
        if (error.isEmpty())
            error = problem;
    }
    reloaded(gameId);
    return error;
}

QString GameSaves::removeOlder(const QString &gameId)
{
    return removeMany(gameId, true);
}

QString GameSaves::removeAll(const QString &gameId)
{
    return removeMany(gameId, false);
}

QString GameSaves::undoRemove(const QString &gameId, const QString &archive)
{
    const QString error = restoreOne(archive);
    if (error.isEmpty())
        reloaded(gameId);
    return error;
}

QString GameSaves::undoRemoveMany(const QString &gameId, const QStringList &archives)
{
    QString error;
    bool any = false;
    for (const QString &archive : archives) {
        const QString problem = restoreOne(archive);
        if (problem.isEmpty())
            any = true;
        else if (error.isEmpty())
            error = problem;
    }
    if (any)
        reloaded(gameId);
    return error;
}

void GameSaves::backUpAll()
{
    if (m_working || !m_setup.playedInputs)
        return;
    QList<SavesBackup::Input> inputs = m_setup.playedInputs();
    if (inputs.isEmpty()) {
        setMessage(tr("No played games with saves to back up."));
        emit backedUpAll({});
        return;
    }
    m_working = true;
    setMessage({});
    emit workingChanged();
    auto *watcher = new QFutureWatcher<std::array<int, 4>>(this);
    connect(watcher, &QFutureWatcher<std::array<int, 4>>::finished, this, [this, watcher] {
        const std::array<int, 4> counts = watcher->result();
        watcher->deleteLater();
        m_working = false;
        const int written = counts[0];
        const int failed = counts[1];
        const int unchanged = counts[2];
        const int uncovered = counts[3];
        QString text;
        if (failed > 0)
            text = tr("%n game(s) couldn't be backed up.", "", failed);
        else if (written > 0)
            text = tr("Backed up the saves of %n game(s).", "", written);
        else if (unchanged > 0)
            // With the games left out after it, one line has no room for the longer sentence.
            text = uncovered > 0 ? tr("Saves unchanged since the last backup.")
                                 : tr("The saves haven't changed since the last backup.");
        else
            text = tr("No saves found to back up.");
        // A failure's message has the room, so only it says what isn't covered.
        if (uncovered > 0) {
            text += u' ' + (failed > 0 ? tr("Not covered: the Wine prefix of %n game(s).", "", uncovered)
                                       : tr("%n not covered.", "", uncovered));
        }
        setMessage(text);
        emit workingChanged();
        emit backedUpAll(failed > 0 ? tr("Couldn't back up all saves") : QString(), written > 0);
        refreshLast();
        refreshAll();
    });
    // One after another: games of one emulator share a backup folder.
    watcher->setFuture(QtConcurrent::run([inputs = std::move(inputs)] {
        std::array<int, 4> counts{};
        for (const SavesBackup::Input &input : inputs) {
            const SavesBackup::Result result = SavesBackup::run(input);
            counts[3] += result.notCovered.isEmpty() ? 0 : 1;
            switch (result.status) {
            case SavesBackup::Status::Written: ++counts[0]; break;
            case SavesBackup::Status::Failed:
            case SavesBackup::Status::TooBig: ++counts[1]; break;
            case SavesBackup::Status::Unchanged: ++counts[2]; break;
            case SavesBackup::Status::Nothing: break;
            }
        }
        return counts;
    }));
}

void GameSaves::backUpNow(const QString &gameId)
{
    if (m_working)
        return;
    std::optional<SavesBackup::Input> input = m_setup.input ? m_setup.input(gameId) : std::nullopt;
    if (!input) {
        emit backedUp(gameId, tr("This game's saves can't be backed up."), tr("Couldn't back up saves"));
        return;
    }
    m_working = true;
    setMessage({});
    emit workingChanged();
    auto *watcher = new QFutureWatcher<SavesBackup::Result>(this);
    connect(watcher, &QFutureWatcher<SavesBackup::Result>::finished, this, [this, watcher, gameId] {
        const SavesBackup::Result result = watcher->result();
        watcher->deleteLater();
        m_working = false;
        const bool stillOpen = gameId == m_openGame;
        QString text;
        QString title;
        switch (result.status) {
        case SavesBackup::Status::Written:
            text = tr("Backed up %n file(s), %1.", "", result.files).arg(sizeText(result.bytes));
            break;
        case SavesBackup::Status::Unchanged:
            text = tr("The saves haven't changed since the last backup.");
            break;
        case SavesBackup::Status::TooBig:
            text = tr("The saves come to %1, over the limit in Settings → Library.").arg(sizeText(result.bytes));
            title = tr("Couldn't back up saves");
            break;
        case SavesBackup::Status::Failed:
            text = tr("Couldn't back up: %1").arg(result.error);
            title = tr("Couldn't back up saves");
            break;
        case SavesBackup::Status::Nothing:
            if (result.notCovered.isEmpty()) {
                text = tr("No saves found to back up.");
            } else {
                text = tr("No saves found to back up. %1").arg(result.notCovered);
                title = tr("No saves found to back up");
            }
            break;
        }
        if (stillOpen)
            setMessage(text);
        emit workingChanged();
        if (stillOpen)
            load(gameId);
        refreshLast();
        refreshAll();
        emit backedUp(gameId, text, title, result.status == SavesBackup::Status::Written);
    });
    watcher->setFuture(QtConcurrent::run([in = std::move(*input)] { return SavesBackup::run(in); }));
}

QVariantList GameSaves::search(const QString &text) const
{
    QVariantList out;
    const QStringList words = SearchText::words(text);
    if (!m_index || words.isEmpty())
        return out;
    if (m_foldedFor != m_index.get()) {
        m_folded.clear();
        m_folded.reserve(m_index->games.size());
        for (const SavesGame &game : m_index->games)
            m_folded.append(SearchText::fold(game.name));
        m_foldedFor = m_index.get();
    }
    for (qsizetype i = 0; i < m_folded.size() && out.size() < kMostResults; ++i) {
        if (SearchText::matches(m_folded.at(i), words))
            out.append(m_index->games.at(i).name);
    }
    return out;
}

QString GameSaves::choose(const QString &gameId, const QString &name)
{
    if (!m_setup.choose)
        return {};
    const QString error = m_setup.choose(gameId, name);
    if (error.isEmpty())
        load(gameId);
    return error;
}

void GameSaves::setMessage(const QString &text)
{
    if (m_message == text)
        return;
    m_message = text;
    emit messageChanged();
}
