#include "datamove.h"

#include "apppaths.h"
#include "paths.h"
#include "uninstall.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QStorageInfo>
#include <QThread>
#include <QTimer>
#include <QtConcurrent>

#include <memory>

namespace {
// LATTIS_DATA_MOVE_SLOW=<ms>: every piece of a copy takes that long, and the move is always a copy, so a
// screenshot can catch the progress bar.
// LATTIS_FREE_SPACE=<bytes> is what the target drive has free, for the "not enough room" state.
class HookedFiles : public DataMover::Files
{
public:
    HookedFiles(int slowMs, qint64 free) : m_ms(slowMs), m_free(free) {}
    bool sameDrive(const std::filesystem::path &from, const std::filesystem::path &folder) const override
    {
        return m_ms > 0 ? false : DataMover::Files::sameDrive(from, folder);
    }
    qint64 freeSpace(const std::filesystem::path &folder) const override
    {
        return m_free >= 0 ? m_free : DataMover::Files::freeSpace(folder);
    }
    std::error_code copyFile(const std::filesystem::path &from, const std::filesystem::path &to,
                             const std::function<bool(qint64)> &wrote) override
    {
        return DataMover::Files::copyFile(from, to, [this, &wrote](qint64 n) {
            if (m_ms > 0)
                QThread::msleep(m_ms);
            return wrote(n);
        });
    }

private:
    int m_ms;
    qint64 m_free;
};

// LATTIS_DATA_MOVE=open treats LATTIS_DATA as the default data dir, so a screenshot run (which always sets it)
// can show the card and the dialog; moved:<folder> also shows the data dir as a link to that folder.
QString hook()
{
    return qEnvironmentVariable("LATTIS_DATA_MOVE");
}

bool envLocks()
{
    if (qEnvironmentVariableIsEmpty("LATTIS_DATA"))
        return false;
    const QString mode = hook();
    return mode != QLatin1String("open") && !mode.startsWith(QLatin1String("moved:"));
}

std::unique_ptr<DataMover::Files> makeFiles()
{
    bool freeSet = false;
    const qint64 free = qEnvironmentVariable("LATTIS_FREE_SPACE").toLongLong(&freeSet);
    const int ms = qEnvironmentVariable("LATTIS_DATA_MOVE_SLOW").toInt();
    if (ms <= 0 && !freeSet)
        return std::make_unique<DataMover::Files>();
    return std::make_unique<HookedFiles>(ms, freeSet ? free : -1);
}

// LATTIS_DATA_MOVE_HOLD=<verifying|switching|restarting>:<ms> stops the move that long as that stage starts, so a
// screenshot can catch it (the check and the switch are over in a blink otherwise).
std::pair<QString, int> holdHook()
{
    const QString value = qEnvironmentVariable("LATTIS_DATA_MOVE_HOLD");
    const qsizetype colon = value.indexOf(QLatin1Char(':'));
    return colon < 0 ? std::pair<QString, int>{} : std::pair<QString, int>{value.left(colon), value.mid(colon + 1).toInt()};
}

QVariantMap checkMap(const DataMover::Check &c)
{
    return {
        {QStringLiteral("ok"), c.ok()},
        {QStringLiteral("text"), c.text},
        {QStringLiteral("holdsLibrary"), c.reason == DataMover::Reason::HoldsLibrary},
        {QStringLiteral("noRoom"), c.reason == DataMover::Reason::NoRoom},
        {QStringLiteral("target"), c.target},
        {QStringLiteral("bytes"), c.bytes},
        {QStringLiteral("needed"), c.needed},
        {QStringLiteral("free"), c.free},
        {QStringLiteral("sameDrive"), c.sameDrive},
        {QStringLiteral("shortBy"), c.shortBy()},
    };
}
}

namespace {
DataMove::Setup g_setup;
}

void DataMove::setup(const Setup &setup)
{
    g_setup = setup;
}

DataMove *DataMove::instance()
{
    if (!s_instance) {
        s_instance = new DataMove(g_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    }
    return s_instance;
}

DataMove::DataMove(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_setup(setup)
    , m_path(Paths::tilde(setup.dataDir, setup.home))
{
    const QString mode = hook();
    if (mode.startsWith(QLatin1String("moved:")))
        m_movedTo = Paths::tilde(mode.mid(6), setup.home);
    else if (const QFileInfo info(setup.dataDir); info.isSymLink())
        m_movedTo = Paths::tilde(info.symLinkTarget(), setup.home);
    m_locked = lockReason();

    connect(&m_watcher, &QFutureWatcher<DataMover::Result>::finished, this, &DataMove::onFinished);
    connect(&m_measure, &QFutureWatcher<qint64>::finished, this, [this] {
        m_bytes = m_measure.result();
        emit bytesChanged();
    });
    connect(&m_library, &QFutureWatcher<bool>::finished, this, [this] { emit libraryChecked(m_library.result()); });
    connect(&m_check, &QFutureWatcher<QVariantMap>::finished, this, [this] {
        const QVariantMap result = m_check.result();
        emit checked(result.value(QStringLiteral("folder")).toString(), result);
    });
}

DataMove::~DataMove()
{
    if (s_instance == this)
        s_instance = nullptr;
    m_cancel = true;
    m_watcher.waitForFinished();
    m_measure.waitForFinished();
    m_check.waitForFinished();
    m_library.waitForFinished();
}

QString DataMove::lockReason() const
{
    if (m_setup.temporary)
        return tr("This copy runs on a temporary library, as your drive isn't connected. Connect it and start Lattis again.");
    if (envLocks())
        return tr("Set by LATTIS_DATA. Unset it, or move the folder by hand.");
    const QFileInfo info(m_setup.dataDir);
    if (info.isDir() && !info.isSymLink() && QStorageInfo(m_setup.dataDir).rootPath() == QDir(m_setup.dataDir).absolutePath())
        return tr("The data folder is a mount point, which can't be replaced by a link; move it by hand.");
    return {};
}

QString DataMove::stage() const
{
    if (!running())
        return {};
    switch (m_progress.stage) {
    case DataMover::Stage::Copying: return QStringLiteral("copying");
    case DataMover::Stage::Verifying: return QStringLiteral("verifying");
    case DataMover::Stage::Switching: return QStringLiteral("switching");
    }
    return {};
}

void DataMove::measure()
{
    if (m_measure.isRunning())
        return;
    const QString folder = m_setup.dataDir;
    m_measure.setFuture(QtConcurrent::run([folder] { return DataMover::measure(folder).bytes; }));
}

QVariantMap DataMove::busy() const
{
    if (!m_setup.busy)
        return {};
    const Busy busy = m_setup.busy();
    QString lead;
    QString advice;
    if (!busy.games.isEmpty()) {
        const bool one = busy.games.size() == 1;
        lead = one ? tr("%1 is running.").arg(busy.games.first())
                   : tr("%1 are running.").arg(QLocale().createSeparatedList(busy.games));
        advice = one ? tr("Close it, then try again.") : tr("Close them, then try again.");
    } else {
        switch (busy.job) {
        case Busy::Job::Install: lead = tr("An install or update is running."); break;
        case Busy::Job::SteamSync: lead = tr("The Steam library sync is running."); break;
        case Busy::Job::PrefixMove: lead = tr("A prefix move is running."); break;
        case Busy::Job::None: return {};
        }
        advice = tr("Wait for it to finish, then try again.");
    }
    return {{QStringLiteral("lead"), lead}, {QStringLiteral("advice"), advice}};
}

QString DataMove::busyText() const
{
    const QVariantMap why = busy();
    return why.isEmpty() ? QString()
                         : why.value(QStringLiteral("lead")).toString() + QLatin1Char(' ')
                               + why.value(QStringLiteral("advice")).toString();
}

qint64 DataMove::secondsLeft() const
{
    return m_progress.stage == DataMover::Stage::Copying ? m_rate.secondsLeft(m_progress.done, m_progress.total) : -1;
}

bool DataMove::cancellable() const
{
    return running() && !cancelling() && m_progress.stage != DataMover::Stage::Switching;
}

void DataMove::checkLibrary()
{
    if (m_library.isRunning())
        return;
    m_library.setFuture(QtConcurrent::run([] { return AppPaths::libraryConnected(); }));
}

void DataMove::reopen()
{
    if (m_setup.restart)
        m_setup.restart();
}

void DataMove::check(const QString &folder)
{
    if (m_check.isRunning())
        m_check.waitForFinished();
    const QString dataDir = m_setup.dataDir;
    const QString target = Paths::expandHome(folder, m_setup.home);
    m_check.setFuture(QtConcurrent::run([dataDir, target, folder] {
        const std::unique_ptr<DataMover::Files> files = makeFiles();
        QVariantMap map = checkMap(DataMover::check(*files, dataDir, target));
        map.insert(QStringLiteral("folder"), folder);
        return map;
    }));
}

void DataMove::checkBack()
{
    if (m_check.isRunning())
        m_check.waitForFinished();
    const QString dataDir = m_setup.dataDir;
    m_check.setFuture(QtConcurrent::run([dataDir] {
        const std::unique_ptr<DataMover::Files> files = makeFiles();
        QVariantMap map = checkMap(DataMover::checkBack(*files, dataDir));
        map.insert(QStringLiteral("folder"), QString());
        return map;
    }));
}

QString DataMove::start(const QString &folder)
{
    const QString target = Paths::expandHome(folder, m_setup.home);
    return run([target](DataMover::Files &files, const QString &dataDir, const std::atomic_bool &cancel,
                        const DataMover::Report &report) {
        return DataMover::move(files, dataDir, target, cancel, report, Uninstall::systemTrash);
    });
}

QString DataMove::startBack()
{
    if (m_movedTo.isEmpty())
        return tr("The data folder isn't moved.");
    return run([](DataMover::Files &files, const QString &dataDir, const std::atomic_bool &cancel,
                  const DataMover::Report &report) {
        return DataMover::moveBack(files, dataDir, cancel, report, Uninstall::systemTrash);
    });
}

QString DataMove::run(const std::function<DataMover::Result(DataMover::Files &, const QString &, const std::atomic_bool &,
                                                            const DataMover::Report &)> &job)
{
    if (running())
        return tr("A move is running already.");
    if (!m_locked.isEmpty())
        return m_locked;
    if (const QString why = busyText(); !why.isEmpty())
        return why;
    if (m_setup.hold)
        m_setup.hold(true);
    m_cancel = false;
    m_progress = {};
    m_rate.clear();
    m_clock.start();
    const QString dataDir = m_setup.dataDir;
    auto timer = std::make_shared<QElapsedTimer>();
    m_watcher.setFuture(QtConcurrent::run([this, job, dataDir, timer] {
        const std::unique_ptr<DataMover::Files> files = makeFiles();
        const auto report = [this, timer](const DataMover::Progress &progress) {
            // A change of stage always shows; the byte counts come often.
            const bool first = !timer->isValid();
            if (!first && timer->elapsed() < 100 && progress.stage == DataMover::Stage::Copying)
                return;
            timer->start();
            const auto [holdStage, holdMs] = holdHook();
            const bool hold = (holdStage == QLatin1String("verifying") && progress.stage == DataMover::Stage::Verifying
                               && progress.done == 1)
                              || (holdStage == QLatin1String("switching") && progress.stage == DataMover::Stage::Switching
                                  && progress.done == 0);
            QMetaObject::invokeMethod(this, [this, progress] {
                m_progress = progress;
                if (progress.stage == DataMover::Stage::Copying)
                    m_rate.add(m_clock.elapsed(), progress.done);
                emit progressChanged();
            }, Qt::QueuedConnection);
            if (hold)
                QThread::msleep(holdMs);
        };
        return job(*files, dataDir, m_cancel, report);
    }));
    emit runningChanged();
    emit progressChanged();
    return {};
}

void DataMove::cancel()
{
    m_cancel = true;
    emit runningChanged();
}

void DataMove::onFinished()
{
    const DataMover::Result result = m_watcher.result();
    emit runningChanged();
    emit progressChanged();
    if (!result.ok()) {
        if (m_setup.hold)
            m_setup.hold(false);
        emit finished(result.cancelled() ? QString() : result.error, {});
        return;
    }
    emit finished({}, result.leftAt);
    // The data dir is a link now: the restarted copy opens every file again through it.
    if (!m_setup.restart)
        return;
    if (const auto [holdStage, holdMs] = holdHook(); holdStage == QLatin1String("restarting"))
        QTimer::singleShot(holdMs, this, m_setup.restart);
    else
        m_setup.restart();
}

QString DataMove::sizeText(qint64 bytes) const
{
    return QLocale().formattedDataSize(qMax<qint64>(bytes, 0), 1, QLocale::DataSizeTraditionalFormat);
}

QVariantMap DataMove::screenshotMove() const
{
    const QString folder = qEnvironmentVariable("LATTIS_DATA_MOVE_TO");
    const bool start = qEnvironmentVariableIntValue("LATTIS_DATA_MOVE_START") == 1;
    if (folder.isEmpty() && !start)
        return {};
    // Once: the copy a move restarts has the same environment.
    qunsetenv("LATTIS_DATA_MOVE_TO");
    qunsetenv("LATTIS_DATA_MOVE_START");
    return {{QStringLiteral("folder"), folder}, {QStringLiteral("start"), start}};
}
