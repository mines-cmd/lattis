#include "notifications.h"
#include "general.h"
#include "problems.h"

#include "appupdate.h"
#include "backups.h"
#include "installer.h"

#include <QCoreApplication>
#include <QDateTime>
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
    if (m_setup.general) {
        const auto onPlace = [this] { refreshPlace(); };
        connect(m_setup.general, &General::notificationsPlaceChanged, this, onPlace);
        connect(m_setup.general, &General::toolbarChanged, this, onPlace);
        connect(m_setup.general, &General::toolbarHiddenButtonsChanged, this, onPlace);
        connect(m_setup.general, &General::railHiddenChanged, this, onPlace);
        connect(m_setup.general, &General::railHiddenButtonsChanged, this, onPlace);
    }
    refresh();
    refreshPlace();
}

void Notifications::refresh()
{
    int needs = Problems::instance()->seriousCount();
    if (m_setup.libraryNeeds)
        needs += m_setup.libraryNeeds();
    const int updates = (AppUpdate::instance()->notify() ? 1 : 0) + int(Installer::instance()->updates().size());
    const int imports = int(Backups::instance()->notices().size());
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

void Notifications::refreshPlace()
{
    NotificationPlace::Input input;
    if (m_setup.general) {
        input.choice = m_setup.general->notificationsPlace();
        input.toolbarOn = m_setup.general->toolbar();
        input.toolbarBellHidden = m_setup.general->toolbarHiddenButtons().contains(QLatin1String("notifications"));
        input.railHidden = m_setup.general->railHidden();
        input.railBellHidden = m_setup.general->railHiddenButtons().contains(QLatin1String("notifications"));
    }
    const NotificationPlace::Result result = NotificationPlace::resolve(input);
    if (result == m_place)
        return;
    m_place = result;
    emit placeChanged();
}

QString Notifications::tooltip() const
{
    return NotificationText::tooltip(m_needs, m_updates, m_imports);
}

QVariantList Notifications::recent() const
{
    QVariantList out;
    for (const RecentEntry &entry : m_recent.entries()) {
        out.append(QVariantMap{{QStringLiteral("id"), entry.id},
                               {QStringLiteral("kind"), entry.kind},
                               {QStringLiteral("icon"), entry.icon},
                               {QStringLiteral("title"), entry.title},
                               {QStringLiteral("detail"), entry.detail},
                               {QStringLiteral("at"), entry.at},
                               {QStringLiteral("notesRef"), entry.notesRef}});
    }
    return out;
}

QString Notifications::addRecent(const QVariantMap &entry)
{
    RecentEntry e;
    e.kind = entry.value(QStringLiteral("kind")).toString();
    e.icon = entry.value(QStringLiteral("icon")).toString();
    e.title = entry.value(QStringLiteral("title")).toString();
    e.detail = entry.value(QStringLiteral("detail")).toString();
    e.notesRef = entry.value(QStringLiteral("notesRef")).toString();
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

void Notifications::saveRecent()
{
    QString error;
    if (!m_recent.save(RecentStore::path(m_setup.stateDir), &error))
        qCWarning(lcNotifications).noquote() << error;
}
