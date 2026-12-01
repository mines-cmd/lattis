#include "prefixmovejob.h"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QLoggingCategory>
#include <QThread>
#include <QtConcurrentRun>

#include <cerrno>

#include <unistd.h>

Q_DECLARE_LOGGING_CATEGORY(lcLibrary)

namespace fs = std::filesystem;

namespace {
QString sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

fs::path toPath(const QString &path)
{
    return fs::path(QFile::encodeName(path).toStdString());
}

// LATTIS_PREFIX_ONLY keeps the holds and failures to the prefixes whose path has it, for
// one game in the middle of a bulk move.
bool picked(const QString &from)
{
    return from.contains(qEnvironmentVariable("LATTIS_PREFIX_ONLY"));
}

// The LATTIS_PREFIX_ and LATTIS_FREE_SPACE variables, which show states a scratch
// folder can't: another drive, a full one, a bad copy.
class FixtureFiles : public PrefixMove::Files
{
public:
    bool sameDrive(const fs::path &from, const fs::path &folder) const override
    {
        if (qEnvironmentVariable("LATTIS_PREFIX_DRIVE") == QLatin1String("other") && picked(QFile::decodeName(from.c_str())))
            return false;
        return Files::sameDrive(from, folder);
    }
    qint64 freeSpace(const fs::path &folder) const override
    {
        bool set = false;
        const qint64 bytes = qEnvironmentVariable("LATTIS_FREE_SPACE").toLongLong(&set);
        return set ? bytes : Files::freeSpace(folder);
    }
    std::error_code copyFile(const fs::path &from, const fs::path &to,
                             const std::function<bool(qint64)> &wrote) override
    {
        const QString fail = picked(QFile::decodeName(from.c_str()))
            ? qEnvironmentVariable("LATTIS_PREFIX_FAIL") : QString();
        if (fail == QLatin1String("copy") && m_files++ > 0)
            return {ENOSPC, std::generic_category()};
        const std::error_code ec = Files::copyFile(from, to, wrote);
        if (!ec && fail == QLatin1String("check") && m_files < 3 && fs::file_size(to) > 0) {
            ++m_files;
            fs::resize_file(to, fs::file_size(to) - 1);
        }
        return ec;
    }

private:
    int m_files = 0;
};
}

bool PrefixMoveJob::held(const char *stage, const QString &from)
{
    return qEnvironmentVariable("LATTIS_PREFIX_HOLD").split(u',').contains(QLatin1String(stage)) && picked(from);
}

PrefixMoveJob::PrefixMoveJob(QObject *parent)
    : QObject(parent)
{
    connect(&m_copy, &QFutureWatcherBase::finished, this, &PrefixMoveJob::copied);
    connect(&m_trash, &QFutureWatcherBase::finished, this, [this] { end({}, false, m_trash.result()); });
    connect(&m_measure, &QFutureWatcherBase::finished, this, [this] {
        const PrefixMove::Size size = m_measure.result();
        if (!size.error.isEmpty())
            return;
        m_size = sizeText(size.bytes);
        if (m_measureRoom) {
            const qint64 room = freeSpace(m_measureTarget);
            if (room >= 0 && room < size.bytes)
                m_noRoom = tr("Only %1 free on that drive.").arg(sizeText(room));
        }
        emit measured();
    });
}

PrefixMoveJob::~PrefixMoveJob()
{
    // Quitting mid-copy leaves the old folder as it was and takes the unfinished copy away.
    m_quit.store(true);
    m_cancel->store(true);
    if (m_cancelMeasure)
        m_cancelMeasure->store(true);
    m_copy.waitForFinished();
    m_trash.waitForFinished();
    m_measure.waitForFinished();
    if (m_move)
        m_move->discard();
}

void PrefixMoveJob::measure(const QString &from, const QString &to, bool otherDrive)
{
    if (m_cancelMeasure)
        m_cancelMeasure->store(true);
    m_cancelMeasure = std::make_shared<std::atomic_bool>(false);
    m_size.clear();
    m_noRoom.clear();
    m_measureTarget = to;
    m_measureRoom = otherDrive;
    emit measured();
    m_measure.setFuture(QtConcurrent::run([from, cancel = m_cancelMeasure] {
        while (held("adding", from) && !cancel->load())
            QThread::msleep(20);
        return PrefixMove::measure(from, cancel.get());
    }));
}

bool PrefixMoveJob::sameDrive(const QString &from, const QString &to) const
{
    const QString folder = PrefixMove::existingPart(QFileInfo(to).path());
    const QString source = QFileInfo(from).canonicalFilePath();
    const std::shared_ptr<PrefixMove::Files> files = m_files ? m_files : std::make_shared<FixtureFiles>();
    return files->sameDrive(toPath(source.isEmpty() ? from : source), toPath(folder));
}

qint64 PrefixMoveJob::freeSpace(const QString &to) const
{
    const QString folder = PrefixMove::existingPart(QFileInfo(to).path());
    const std::shared_ptr<PrefixMove::Files> files = m_files ? m_files : std::make_shared<FixtureFiles>();
    return files->freeSpace(toPath(folder));
}

void PrefixMoveJob::start(const QString &from, const QString &to, bool keepSource, const Hooks &hooks)
{
    if (running()) {
        emit finished({{QStringLiteral("ok"), false},
                       {QStringLiteral("cancelled"), false},
                       {QStringLiteral("error"), tr("Another prefix is being moved.")},
                       {QStringLiteral("reason"), tr("Another move running")},
                       {QStringLiteral("left"), QString()}});
        return;
    }
    const std::shared_ptr<PrefixMove::Files> files = m_files ? m_files : std::make_shared<FixtureFiles>();
    m_move = std::shared_ptr<PrefixMove::Move>(new PrefixMove::Move(*files, from, to, keepSource),
                                               [files](PrefixMove::Move *move) { delete move; });
    m_hooks = hooks;
    m_from = from;
    m_keepSource = keepSource;
    m_trashing = false;
    m_progress = {};
    m_cancel = std::make_shared<std::atomic_bool>(false);
    qCInfo(lcLibrary).noquote() << QStringLiteral("%1 the prefix %2 to %3")
                                       .arg(keepSource ? QStringLiteral("copying") : QStringLiteral("moving"), from, to);
    if (const PrefixMove::Failure why = m_hooks.guard ? m_hooks.guard() : PrefixMove::Failure(); !why.isEmpty()) {
        end(why);
        return;
    }
    if (!keepSource) {
        QString error;
        switch (m_move->rename(&error)) {
        case PrefixMove::Move::Renamed::Yes:
            putInPlace();
            return;
        case PrefixMove::Move::Renamed::Failed:
            end(m_move->failure());
            return;
        case PrefixMove::Move::Renamed::OtherDrive:
            break;
        }
    }
    emit changed();
    m_copy.setFuture(QtConcurrent::run([this, from, move = m_move, cancel = m_cancel] {
        QElapsedTimer since;
        PrefixMove::Stage last = PrefixMove::Stage::Copying;
        return move->copy(*cancel, [&](const PrefixMove::Progress &progress) {
            const bool hold = (progress.stage == PrefixMove::Stage::Copying && held("copying", from)
                               && progress.done * 4 >= progress.total)
                || (progress.stage == PrefixMove::Stage::Checking && held("checking", from)
                    && progress.done * 7 >= progress.total * 4)
                || (progress.stage == PrefixMove::Stage::Removing && held("removing", from));
            if (hold || !since.isValid() || progress.stage != last || progress.done == progress.total
                || since.elapsed() >= 80) {
                since.restart();
                last = progress.stage;
                QMetaObject::invokeMethod(this, [this, progress, cancel] {
                    if (cancel != m_cancel)
                        return;
                    // The bar stays where it was while the copy is taken away.
                    if (progress.stage != PrefixMove::Stage::Removing)
                        m_progress = progress;
                    else
                        m_progress.stage = progress.stage;
                    emit changed();
                }, Qt::QueuedConnection);
            }
            // A held removal waits for the job to go away, the other stages for a cancel too.
            while (hold && !m_quit.load() && !(cancel->load() && progress.stage != PrefixMove::Stage::Removing))
                QThread::msleep(20);
        });
    }));
}

void PrefixMoveJob::cancel()
{
    if (!cancellable())
        return;
    m_cancel->store(true);
    emit changed();
}

void PrefixMoveJob::copied()
{
    if (!m_move)
        return;
    const PrefixMove::Move::Outcome outcome = m_copy.result();
    if (outcome.cancelled || (outcome.ok() && m_cancel->load())) {
        m_move->discard();
        end({}, true);
    } else if (!outcome.ok()) {
        end(m_move->failure());
    } else if (const PrefixMove::Failure why = m_hooks.guard ? m_hooks.guard() : PrefixMove::Failure();
               !why.isEmpty()) {
        m_move->discard();
        end(why);
    } else if (const QString error = m_move->place(); !error.isEmpty()) {
        end(m_move->failure());
    } else {
        putInPlace();
    }
}

void PrefixMoveJob::putInPlace()
{
    if (PrefixMove::Failure error = m_hooks.commit ? m_hooks.commit() : PrefixMove::Failure(); !error.isEmpty()) {
        if (const QString back = m_move->takeBack(); !back.isEmpty())
            error.text += u'\n' + back;
        end(error);
        return;
    }
    m_trashing = true;
    emit changed();
    const bool refuse = picked(m_from) && qEnvironmentVariable("LATTIS_PREFIX_FAIL") == QLatin1String("trash");
    const auto remove = [move = m_move, trash = m_hooks.trash, refuse] {
        if (!refuse)
            return move->removeSource(trash);
        return move->removeSource([](const QString &, QString *error) {
            *error = QStringLiteral("LATTIS_PREFIX_FAIL");
            return false;
        });
    };
    m_trash.setFuture(QtConcurrent::run([this, remove, from = m_from] {
        while (held("trashing", from) && !m_quit.load())
            QThread::msleep(20);
        return remove();
    }));
}

void PrefixMoveJob::end(const PrefixMove::Failure &failure, bool cancelled, const QString &left)
{
    // A copy: `failure` may be the one in m_move, which goes now.
    const PrefixMove::Failure why = failure;
    if (!why.isEmpty())
        qCWarning(lcLibrary).noquote() << QStringLiteral("prefix not moved: %1").arg(why.text);
    m_move.reset();
    m_hooks = {};
    m_trashing = false;
    emit changed();
    emit finished({{QStringLiteral("ok"), why.isEmpty() && !cancelled},
                   {QStringLiteral("cancelled"), cancelled},
                   {QStringLiteral("error"), why.text},
                   {QStringLiteral("reason"), why.reason},
                   {QStringLiteral("action"), why.action},
                   {QStringLiteral("file"), why.file},
                   {QStringLiteral("left"), left}});
}

QString PrefixMoveJob::stage() const
{
    if (!running())
        return {};
    if (m_trashing)
        return QStringLiteral("trashing");
    if (m_cancel->load() || m_progress.stage == PrefixMove::Stage::Removing)
        return QStringLiteral("removing");
    return m_progress.stage == PrefixMove::Stage::Checking ? QStringLiteral("checking") : QStringLiteral("copying");
}

double PrefixMoveJob::progress() const
{
    if (m_trashing)
        return -1;
    return m_progress.total > 0 ? double(m_progress.done) / double(m_progress.total) : 0;
}

QString PrefixMoveJob::status() const
{
    const QString now = stage();
    if (now == QLatin1String("trashing"))
        return tr("Moving the old folder to the trash");
    if (now == QLatin1String("removing"))
        return tr("Removing the unfinished copy…");
    if (now == QLatin1String("checking")) {
        return tr("Checking the copy: %1 of %2 files")
            .arg(QLocale().toString(m_progress.done), QLocale().toString(m_progress.total));
    }
    if (now == QLatin1String("copying")) {
        return m_progress.total > 0
            ? tr("Copying: %1 of %2").arg(sizeText(m_progress.done), sizeText(m_progress.total))
            : tr("Adding up…");
    }
    return {};
}

QString PrefixMoveJob::file() const
{
    return stage() == QLatin1String("copying") ? m_progress.file : QString();
}
