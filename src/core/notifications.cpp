#include "notifications.h"
#include "general.h"
#include "problems.h"

#include "appupdate.h"
#include "backups.h"
#include "installer.h"

#include "tomlsection.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcNotifications, "lattis.notifications")

Notifications *Notifications::instance()
{
    static Notifications *notifications = [] {
        auto *n = new Notifications(s_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(n, QJSEngine::CppOwnership);
        return n;
    }();
    return notifications;
}

Notifications::Notifications(const Setup &setup, QObject *parent)
    : QObject(parent), m_setup(setup)
{
    const Parsed<bool> loaded = m_recent.load(RecentStore::path(m_setup.stateDir), QDateTime::currentMSecsSinceEpoch());
    for (const QString &warning : loaded.warnings)
        qCWarning(lcNotifications).noquote() << warning;

    const auto onChange = [this] { refresh(); };
    if (m_setup.libraryObject) {
        connect(m_setup.libraryObject, SIGNAL(steamWaitingChanged()), this, SLOT(refresh()));
        connect(m_setup.libraryObject, SIGNAL(heroicWaitingChanged()), this, SLOT(refresh()));
    }
    connect(Problems::instance(), &Problems::changed, this, onChange);
    connect(AppUpdate::instance(), &AppUpdate::changed, this, onChange);
    connect(Installer::instance(), &Installer::emulatorsChanged, this, onChange);
    connect(Backups::instance(), &Backups::importsChanged, this, onChange);
    if (m_setup.general)
        connect(m_setup.general, &General::bellPlaceChanged, this, &Notifications::placeChanged);
    refresh();
}

void Notifications::refresh()
{
    int needs = Problems::instance()->seriousCount() + int(m_backupFailures.size())
                + (crashedLogPath().isEmpty() ? 0 : 1);
    if (m_setup.libraryNeeds)
        needs += m_setup.libraryNeeds();
    int updates = (AppUpdate::instance()->notify() ? 1 : 0) + int(Installer::instance()->updates().size());
    int imports = int(Backups::instance()->notices().size());
    if (m_sampleNeeds >= 0)
        needs = m_sampleNeeds;
    if (m_sampleUpdates >= 0)
        updates = m_sampleUpdates;
    if (m_sampleImports >= 0)
        imports = m_sampleImports;
    if (needs == m_needs && updates == m_updates && imports == m_imports)
        return;
    const bool arrived = needs > m_needs;
    m_needs = needs;
    m_updates = updates;
    m_imports = imports;
    emit changed();
    if (arrived)
        emit needsYouArrived();
}

QString Notifications::place() const
{
    return m_setup.general ? m_setup.general->bellPlace() : NotificationPlace::kLogo;
}

QString Notifications::placeNote() const
{
    return m_setup.general ? m_setup.general->bellPlaceNote() : QString();
}

void Notifications::setSample(int needs, int updates, int imports)
{
    m_sampleNeeds = needs;
    m_sampleUpdates = updates;
    m_sampleImports = imports;
    refresh();
}

QString Notifications::tooltip() const
{
    return NotificationText::tooltip(m_needs, messagesCount(), m_updates, m_imports);
}

void Notifications::setBackupFailures(const QVariantList &rows)
{
    if (rows == m_backupFailures)
        return;
    m_backupFailures = rows;
    emit backupFailuresChanged();
    refresh();
}

void Notifications::dismissCrash()
{
    if (m_crashDismissed || m_setup.crashedLog.isEmpty())
        return;
    m_crashDismissed = true;
    emit crashedLogChanged();
    refresh();
}

void Notifications::setMessages(const QVariantList &rows)
{
    if (rows == m_messages)
        return;
    const bool count = rows.size() != m_messages.size();
    m_messages = rows;
    emit messagesChanged();
    if (count)
        emit changed();
}

QVariantList Notifications::recent() const
{
    QVariantList out;
    for (const RecentEntry &entry : m_recent.entries()) {
        out.append(QVariantMap{{QStringLiteral("id"), entry.id},
                               {QStringLiteral("kind"), entry.kind},
                               {QStringLiteral("icon"), entry.icon},
                               {QStringLiteral("image"), entry.image},
                               {QStringLiteral("title"), entry.title},
                               {QStringLiteral("strong"), entry.strong},
                               {QStringLiteral("detail"), entry.detail},
                               {QStringLiteral("at"), entry.at},
                               {QStringLiteral("notesRef"), entry.notesRef},
                               {QStringLiteral("notes"), entry.notes},
                               {QStringLiteral("notesUrl"), entry.notesUrl}});
    }
    return out;
}

QString Notifications::addRecent(const QVariantMap &entry)
{
    RecentEntry e;
    e.kind = entry.value(QStringLiteral("kind")).toString();
    e.icon = entry.value(QStringLiteral("icon")).toString();
    e.image = entry.value(QStringLiteral("image")).toString();
    e.title = entry.value(QStringLiteral("title")).toString();
    e.strong = entry.value(QStringLiteral("strong")).toString();
    e.detail = entry.value(QStringLiteral("detail")).toString();
    e.notesRef = entry.value(QStringLiteral("notesRef")).toString();
    e.notes = entry.value(QStringLiteral("notes")).toString();
    e.notesUrl = entry.value(QStringLiteral("notesUrl")).toString();
    if (e.title.isEmpty())
        return {};
    const QString id = m_recent.add(e, QDateTime::currentMSecsSinceEpoch());
    saveRecent();
    emit recentChanged();
    return id;
}

void Notifications::dismissRecent(const QString &id)
{
    if (!m_recent.dismiss(id))
        return;
    saveRecent();
    emit recentChanged();
}

void Notifications::clearRecent()
{
    if (!m_recent.clear())
        return;
    saveRecent();
    emit recentChanged();
}

QString Notifications::when(qint64 atMs) const
{
    return NotificationTime::relative(atMs, QDateTime::currentMSecsSinceEpoch());
}

QString Notifications::checkedText() const
{
    qint64 newest = 0;
    for (const QString &name : {QStringLiteral("update-check.toml"), QStringLiteral("app-update.toml")}) {
        QFile file(QDir(m_setup.stateDir).filePath(name));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        QStringList warnings;
        toml::table table;
        if (!parseToml(file.readAll(), name, &table, &warnings))
            continue;
        if (const auto *text = table["last_check"].as_string()) {
            const QDateTime last = QDateTime::fromString(toQString(text->get()), Qt::ISODate);
            if (last.isValid())
                newest = std::max(newest, last.toMSecsSinceEpoch());
        }
    }
    if (newest == 0)
        return {};
    QString text = NotificationTime::relative(newest, QDateTime::currentMSecsSinceEpoch());
    text[0] = text[0].toLower();
    return text;
}

void Notifications::saveRecent()
{
    QString error;
    if (!m_recent.save(RecentStore::path(m_setup.stateDir), &error))
        qCWarning(lcNotifications).noquote() << error;
}
