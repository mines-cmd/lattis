#include "libraryundo.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <utility>

namespace {
bool copyRecursive(const QString &from, const QString &to)
{
    if (QFileInfo(from).isDir()) {
        if (!QDir().mkpath(to))
            return false;
        const QStringList names = QDir(from).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
        for (const QString &name : names) {
            if (!copyRecursive(from + u'/' + name, to + u'/' + name))
                return false;
        }
        return true;
    }
    QDir().mkpath(QFileInfo(to).absolutePath());
    QFile::remove(to);
    return QFile::copy(from, to);
}

bool removeAny(const QString &path)
{
    if (QFileInfo(path).isDir() && !QFileInfo(path).isSymLink())
        return QDir(path).removeRecursively();
    return !QFileInfo::exists(path) || QFile::remove(path);
}

// The one way a kept file moves: a rename, and when that can't cross file systems, a copy and
// then the removal of the source. `to` must not exist. A failed copy removes what it wrote, so
// `from` is never the only half.
bool moveAcross(const QString &from, const QString &to)
{
    QDir().mkpath(QFileInfo(to).absolutePath());
    if (QFile::rename(from, to))
        return true;
    if (!copyRecursive(from, to)) {
        removeAny(to);
        return false;
    }
    return removeAny(from);
}

bool sameContent(const QString &a, const QString &b)
{
    const QFileInfo ia(a);
    const QFileInfo ib(b);
    if (ia.isDir() != ib.isDir())
        return false;
    if (!ia.isDir()) {
        QFile fa(a);
        QFile fb(b);
        return fa.open(QIODevice::ReadOnly) && fb.open(QIODevice::ReadOnly) && fa.readAll() == fb.readAll();
    }
    const QStringList na = QDir(a).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
    if (na != QDir(b).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name))
        return false;
    return std::all_of(na.cbegin(), na.cend(), [&](const QString &n) { return sameContent(a + u'/' + n, b + u'/' + n); });
}

QByteArray stateOf(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists())
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (info.isDir()) {
        hash.addData("d");
        const QStringList names = QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
        for (const QString &name : names) {
            hash.addData(name.toUtf8() + '\0');
            hash.addData(stateOf(path + u'/' + name));
        }
    } else {
        QFile file(path);
        const bool open = file.open(QIODevice::ReadOnly);
        hash.addData(open ? "f" : "?");
        if (open)
            hash.addData(&file);
    }
    return hash.result();
}
}

LibraryUndo::LibraryUndo(QObject *parent)
    : QObject(parent)
{
}

LibraryUndo::~LibraryUndo()
{
    // The Library that would pass it on is half destroyed by now.
    blockSignals(true);
    clear();
}

void LibraryUndo::setFolders(const QString &dataDir, const QString &undoDir)
{
    m_dataDir = dataDir;
    m_undoDir = undoDir;
}

QString LibraryUndo::folderOf(quint64 n) const
{
    return m_undoDir + u'/' + QString::number(n);
}

void LibraryUndo::start(const QString &subject)
{
    discard();
    if (!enabled())
        return;
    m_recording = true;
    m_subject = subject;
    m_pendingNumber = ++m_counter;
    QDir().mkpath(folderOf(m_pendingNumber));
}

void LibraryUndo::keepCopy(const QString &relative)
{
    keep(relative, false);
}

void LibraryUndo::keepMove(const QString &relative)
{
    keep(relative, true);
}

void LibraryUndo::keep(const QString &relative, bool move)
{
    if (!m_recording)
        return;
    const bool seen = std::any_of(m_pending.cbegin(), m_pending.cend(), [&](const Item &i) { return i.relative == relative; });
    if (seen)
        return;
    const QString source = m_dataDir + u'/' + relative;
    const QString saved = folderOf(m_pendingNumber) + QStringLiteral("/data/") + relative;
    Item item;
    item.relative = relative;
    // Asked before the change too: a deleted game has no title afterwards.
    item.name = m_namer ? m_namer(relative) : QString();
    item.existed = QFileInfo::exists(source);
    if (item.existed) {
        QDir().mkpath(QFileInfo(saved).absolutePath());
        const bool kept = move ? moveAcross(source, saved) : copyRecursive(source, saved);
        item.moved = move && kept;
        if (!kept) {
            // The entry would put back half of it, so there is none.
            discard();
            return;
        }
    }
    m_pending.append(item);
}

qsizetype LibraryUndo::indexOf(quint64 token) const
{
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).token == token)
            return i;
    }
    return -1;
}

bool LibraryUndo::changedByPending(const Item &item) const
{
    const QString now = m_dataDir + u'/' + item.relative;
    if (item.moved || item.existed != QFileInfo::exists(now))
        return true;
    return item.existed && !sameContent(now, folderOf(m_pendingNumber) + QStringLiteral("/data/") + item.relative);
}

void LibraryUndo::endRecording()
{
    m_pending.clear();
    m_recording = false;
    m_subject.clear();
}

quint64 LibraryUndo::commit(quint64 replaces)
{
    if (!m_recording)
        return 0;
    if (std::none_of(m_pending.cbegin(), m_pending.cend(), [this](const Item &i) { return changedByPending(i); })) {
        discard();
        return 0;
    }
    Entry entry;
    entry.token = m_pendingNumber;
    entry.items = m_pending;
    for (Item &i : entry.items)
        i.after = stateOf(m_dataDir + u'/' + i.relative);
    endRecording();

    drop(replaces);
    while (m_entries.size() >= kMaxEntries)
        drop(m_entries.constFirst().token);

    entry.timer = new QTimer(this);
    entry.timer->setSingleShot(true);
    connect(entry.timer, &QTimer::timeout, this, [this, token = entry.token] { drop(token); });
    entry.timer->start(m_lifetime);
    m_entries.append(entry);
    return entry.token;
}

void LibraryUndo::discard()
{
    if (!m_recording)
        return;
    bool allBack = true;
    for (const Item &i : std::as_const(m_pending)) {
        if (!i.moved)
            continue;
        const QString target = m_dataDir + u'/' + i.relative;
        if (!QFileInfo::exists(target) && !moveAcross(folderOf(m_pendingNumber) + QStringLiteral("/data/") + i.relative, target))
            allBack = false;
    }
    // A file that could not go back stays in its folder; quit and startup remove the folder.
    if (allBack)
        QDir(folderOf(m_pendingNumber)).removeRecursively();
    endRecording();
}

QStringList LibraryUndo::rollBack(QString *error)
{
    if (!m_recording)
        return {};
    QList<Item> changed;
    std::copy_if(m_pending.cbegin(), m_pending.cend(), std::back_inserter(changed),
                 [this](const Item &i) { return changedByPending(i); });
    QList<Item> failed;
    const QStringList put = putBack(changed, m_pendingNumber, &failed, error);
    if (failed.isEmpty())
        QDir(folderOf(m_pendingNumber)).removeRecursively();
    endRecording();
    return put;
}

void LibraryUndo::drop(quint64 token)
{
    const qsizetype at = indexOf(token);
    if (at < 0)
        return;
    const Entry entry = m_entries.takeAt(at);
    entry.timer->stop();
    entry.timer->deleteLater();
    QDir(folderOf(token)).removeRecursively();
    emit dropped(token);
}

QStringList LibraryUndo::putBack(const QList<Item> &items, quint64 number, QList<Item> *failed, QString *error) const
{
    QStringList put;
    QStringList names;
    for (const Item &i : items) {
        const QString target = m_dataDir + u'/' + i.relative;
        const QString saved = folderOf(number) + QStringLiteral("/data/") + i.relative;
        bool ok = true;
        if (i.existed) {
            // The kept copy is made next to the target first, so the current file goes only
            // once the old one is there to take its place.
            const QString staged = target + QStringLiteral(".lattis-undo");
            removeAny(staged);
            QDir().mkpath(QFileInfo(target).absolutePath());
            ok = copyRecursive(saved, staged) && removeAny(target) && QFile::rename(staged, target);
            if (!ok)
                removeAny(staged);
        } else {
            ok = removeAny(target);
        }
        if (ok) {
            put.append(i.relative);
        } else {
            failed->append(i);
            names.append(i.relative);
        }
    }
    if (!names.isEmpty())
        *error = tr("Could not put back %1").arg(names.join(QLatin1String(", ")));
    return put;
}

QString LibraryUndo::refusal(qsizetype entry) const
{
    const QList<Item> &items = m_entries.at(entry).items;
    const auto differs = std::find_if(items.cbegin(), items.cend(), [this](const Item &i) {
        return stateOf(m_dataDir + u'/' + i.relative) != i.after;
    });
    if (differs == items.cend())
        return {};
    QString name = m_namer ? m_namer(differs->relative) : QString();
    if (name.isEmpty())
        name = differs->name.isEmpty() ? QFileInfo(differs->relative).fileName() : differs->name;
    const QString changed = tr("%1 has changed since, so it was left as it is").arg(name);

    const bool newer = std::any_of(m_entries.cbegin() + entry + 1, m_entries.cend(), [&](const Entry &later) {
        return std::any_of(later.items.cbegin(), later.items.cend(),
                           [&](const Item &i) { return i.relative == differs->relative; });
    });
    return newer ? tr("%1. Undo the newer change first.").arg(changed) : changed;
}

QStringList LibraryUndo::restore(quint64 token, QString *error)
{
    const qsizetype at = indexOf(token);
    if (at < 0) {
        *error = tr("Nothing to undo");
        return {};
    }
    if (const QString why = refusal(at); !why.isEmpty()) {
        *error = why;
        return {};
    }
    QList<Item> failed;
    const QStringList put = putBack(m_entries.at(at).items, token, &failed, error);
    if (failed.isEmpty()) {
        drop(token);
        return put;
    }
    // What failed stays kept (and the folder with it) until it expires. A half-removed folder
    // is this Undo's own doing, so it must not count as a later change.
    for (Item &i : failed)
        i.after = stateOf(m_dataDir + u'/' + i.relative);
    m_entries[at].items = failed;
    return put;
}

void LibraryUndo::clearLeftovers()
{
    if (enabled() && !m_recording && m_entries.isEmpty())
        QDir(m_undoDir).removeRecursively();
}

void LibraryUndo::clear()
{
    discard();
    while (!m_entries.isEmpty())
        drop(m_entries.constFirst().token);
    if (enabled())
        QDir(m_undoDir).removeRecursively();
}
