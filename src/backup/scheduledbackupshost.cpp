#include "scheduledbackups.h"
#include "backups.h"

namespace {
// What Backups gives the schedule.
class BackupsHost : public ScheduledBackups::Host
{
public:
    explicit BackupsHost(Backups *backups, QObject *parent = nullptr)
        : ScheduledBackups::Host(parent), m_backups(backups)
    {
        connect(backups, &Backups::finished, this, &ScheduledBackups::Host::finished);
    }

    bool busy() const override { return m_backups->busy(); }
    QString start(const QString &kind, const QString &path) override { return m_backups->startScheduled(kind, path); }
    void cancel() override { m_backups->cancel(); }

private:
    Backups *m_backups;
};
}

ScheduledBackups::Host *ScheduledBackups::backupsHost(QObject *parent)
{
    return new BackupsHost(Backups::instance(), parent);
}
