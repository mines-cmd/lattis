#include "backups.h"
#include "dateformat.h"
#include "paths.h"
#include "scheduledbackups.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLocale>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <memory>

namespace {
QString skippedName(BackupPlan::EmulatorPart::Skipped skipped)
{
    switch (skipped) {
    case BackupPlan::EmulatorPart::Skipped::No: return {};
    case BackupPlan::EmulatorPart::Skipped::NotInstalled: return QStringLiteral("notInstalled");
    case BackupPlan::EmulatorPart::Skipped::NoSaves: return QStringLiteral("noSaves");
    }
    return {};
}

QString skippedName(ProtonSaves::Skipped skipped)
{
    switch (skipped) {
    case ProtonSaves::Skipped::No: return {};
    case ProtonSaves::Skipped::NeverLaunched: return QStringLiteral("neverLaunched");
    case ProtonSaves::Skipped::Uninstalled: return QStringLiteral("uninstalled");
    case ProtonSaves::Skipped::Unlisted: return QStringLiteral("unlisted");
    case ProtonSaves::Skipped::NotRun: return QStringLiteral("notRun");
    case ProtonSaves::Skipped::Unfilled: return QStringLiteral("unfilled");
    case ProtonSaves::Skipped::OwnVariable: return QStringLiteral("ownVariable");
    }
    return {};
}

std::pair<QStringList, qint64> found(const QList<BackupPlan::Place> &places, const QString &home)
{
    QStringList paths;
    qint64 bytes = 0;
    for (const BackupPlan::Place &p : places) {
        if (!p.exists)
            continue;
        paths.append(Paths::tilde(p.path, home));
        bytes = p.bytes < 0 || bytes < 0 ? -1 : bytes + p.bytes;
    }
    return {paths, bytes};
}
}

Backups *Backups::instance()
{
    if (!s_instance) {
        s_instance = new Backups(s_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    }
    return s_instance;
}

Backups::Backups(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_setup(setup)
    , m_job(Backup::lastFile(setup.stateDir, setup.dataDirKey), setup.runningGames)
    , m_restore(setup.runningGames)
    , m_importsFile(MovedAside::file(setup.stateDir, setup.dataDirKey))
{
    // Quitting doesn't wait for a backup to finish (the thread pool is waited on before this
    // object goes); its partial file is removed. An Import cancelled puts everything back.
    if (auto *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            m_job.cancel();
            m_restore.cancel();
            m_scheduledCancelled = true;
        });
    }
    connect(&m_restore, &RestoreJob::finished, this, &Backups::onImportFinished);
    connect(&m_restore, &RestoreJob::runningChanged, this, &Backups::importingChanged);
    connect(&m_restore, &RestoreJob::progressChanged, this, &Backups::importProgressChanged);
    connect(&m_measureImport, &QFutureWatcher<QList<QList<qint64>>>::finished, this, [this] {
        const QList<QList<qint64>> now = m_measureImport.result();
        if (m_import && now.size() == m_import->parts.size()) {
            m_importNow = now;
            updateImportMap();
        }
    });
    connect(&m_measureImports, &QFutureWatcher<QList<qint64>>::finished, this, [this] {
        const QList<qint64> bytes = m_measureImports.result();
        if (bytes.size() == m_imports.size()) {
            m_importBytes = bytes;
            emit importsChanged();
        }
    });
    loadImports();
    connect(this, &Backups::lastChanged, this, &Backups::scheduleChanged);
    if (ScheduledBackups *scheduled = ScheduledBackups::instance())
        connect(scheduled, &ScheduledBackups::changed, this, &Backups::scheduleChanged);
    connect(&m_job, &BackupJob::runningChanged, this, &Backups::runningChanged);
    connect(&m_job, &BackupJob::progressChanged, this, &Backups::progressChanged);
    connect(&m_job, &BackupJob::finished,
            this, [this](const QString &kind, const QString &path, const QString &error, bool scheduled) {
        if (error.isEmpty())
            emit lastChanged();
        emit finished(kind, path, error, scheduled);
    });
    connect(&m_measureLibrary, &QFutureWatcher<BackupPlan::LibraryPlan>::finished, this, [this] {
        const bool credentials = m_library.credentials;
        m_library = m_measureLibrary.result();
        m_library.credentials = credentials;
        updateLibraryMap();
    });
    connect(&m_measureSaveBackups, &QFutureWatcher<BackupPlan::SaveBackupsPlan>::finished, this, [this] {
        m_saveBackups = m_measureSaveBackups.result();
        m_saveBackupsMeasured = true;
        updateSaveBackupsMap();
    });
    connect(&m_measureSaves, &QFutureWatcher<BackupPlan::SavesPlan>::finished, this, [this] {
        m_saves = m_measureSaves.result();
        BackupPlan::applyChoices(m_saves, readSettings());
        updateSavesMap();
    });
}

Backups::~Backups()
{
    if (s_instance == this)
        s_instance = nullptr;
    m_measureLibrary.waitForFinished();
    m_measureSaves.waitForFinished();
    m_measureScheduled.waitForFinished();
    m_measureSaveBackups.waitForFinished();
    m_measureImports.waitForFinished();
    m_measureImport.waitForFinished();
}

BackupPlan::Settings Backups::readSettings() const
{
    QFile file(m_setup.dataDir + QStringLiteral("/settings.toml"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings(file.readAll(), QStringLiteral("settings.toml"));
    for (const QString &warning : parsed.warnings)
        qCWarning(lcBackup).noquote() << warning;
    return parsed.value;
}

QVariantMap Backups::choices() const
{
    const BackupPlan::Settings s = readSettings();
    return {{QStringLiteral("credentials"), s.credentials},
            {QStringLiteral("keys"), s.keys},
            {QStringLiteral("proton"), s.proton}};
}

QString Backups::setTaken(const QStringList &rows, bool taken)
{
    const QString file = m_setup.dataDir + QStringLiteral("/settings.toml");
    BackupPlan::Settings settings = readSettings();
    QString error;
    // The old section switches are superseded by the rows: carry an off switch over as its rows being off.
    if (!settings.keys || !settings.proton) {
        for (const BackupPlan::EmulatorPart &part : std::as_const(m_saves.emulators)) {
            if (!settings.keys && !part.keys.isEmpty())
                settings.ignored.append(QStringLiteral("keys:") + part.id);
        }
        if (!settings.proton) {
            for (const BackupPlan::ProtonPart &part : std::as_const(m_saves.protonGames))
                settings.ignored.append(QStringLiteral("proton:") + part.gameId);
        }
        if ((!settings.keys && !BackupPlan::saveSetting(file, QStringLiteral("keys"), true, &error))
            || (!settings.proton && !BackupPlan::saveSetting(file, QStringLiteral("proton"), true, &error)))
            return tr("Couldn't save settings.toml: %1").arg(error);
        settings.keys = true;
        settings.proton = true;
    }
    for (const QString &row : rows) {
        if (taken)
            settings.ignored.removeAll(row);
        else if (!settings.ignored.contains(row))
            settings.ignored.append(row);
    }
    settings.ignored.removeDuplicates();
    if (!BackupPlan::saveIgnored(file, settings.ignored, &error))
        return tr("Couldn't save settings.toml: %1").arg(error);
    BackupPlan::applyChoices(m_saves, settings);
    emit choicesChanged();
    updateSavesMap();
    return {};
}

QString Backups::setChoice(const QString &key, bool value)
{
    QString error;
    if (!BackupPlan::saveSetting(m_setup.dataDir + QStringLiteral("/settings.toml"), key, value, &error))
        return tr("Couldn't save %1 in settings.toml: %2").arg(key, error);
    if (key == QLatin1String("credentials"))
        m_library.credentials = value;
    else if (key == QLatin1String("keys"))
        m_saves.keys = value;
    else if (key == QLatin1String("proton"))
        m_saves.proton = value;
    emit choicesChanged();
    return {};
}

void Backups::planLibrary()
{
    m_library = BackupPlan::planLibrary(m_setup.sources(), readSettings());
    updateLibraryMap();
    m_measureLibrary.setFuture(QtConcurrent::run([plan = m_library]() mutable {
        BackupPlan::measure(plan);
        return plan;
    }));
}

void Backups::planSaves()
{
    m_saves = BackupPlan::planSaves(m_setup.sources(), readSettings());
    updateSavesMap();
    m_measureSaves.setFuture(QtConcurrent::run([plan = m_saves]() mutable {
        BackupPlan::measure(plan);
        return plan;
    }));
}

void Backups::planSaveBackups()
{
    m_saveBackupsMeasured = false;
    m_saveBackups = {};
    updateSaveBackupsMap();
    std::function<SavesBackupIndex::Listing()> read = m_setup.saveBackupsReader ? m_setup.saveBackupsReader() : nullptr;
    m_measureSaveBackups.setFuture(QtConcurrent::run([read = std::move(read)] {
        return BackupPlan::planSaveBackups(read ? read() : SavesBackupIndex::Listing(), {});
    }));
}

namespace {
QVariantMap figuresMap(const BackupPlan::SaveBackupsFigures &f)
{
    return {{QStringLiteral("backups"), f.backups},
            {QStringLiteral("games"), f.games},
            {QStringLiteral("named"), f.named},
            {QStringLiteral("bytes"), f.bytes}};
}
}

void Backups::updateSaveBackupsMap()
{
    BackupPlan::SaveBackupsFigures strangers;
    for (const BackupPlan::SaveKey &key : std::as_const(m_saveBackups.keys)) {
        if (!key.stranger)
            continue;
        ++strangers.games;
        for (const BackupPlan::SaveArchive &archive : key.archives) {
            ++strangers.backups;
            strangers.bytes += archive.bytes;
        }
    }
    // Each choice of the dialog's: every backup or the newest of each, with the games not in the library or without.
    m_saveBackupsMap = {
        {QStringLiteral("measured"), m_saveBackupsMeasured},
        {QStringLiteral("folder"), m_saveBackups.folder},
        {QStringLiteral("every"), figuresMap(m_saveBackups.figures({false, true}))},
        {QStringLiteral("newest"), figuresMap(m_saveBackups.figures({true, true}))},
        {QStringLiteral("ownEvery"), figuresMap(m_saveBackups.figures({false, false}))},
        {QStringLiteral("ownNewest"), figuresMap(m_saveBackups.figures({true, false}))},
        {QStringLiteral("strangers"), figuresMap(strangers)},
    };
    emit saveBackupsPlanChanged();
}

void Backups::updateLibraryMap()
{
    const QString home = QDir::homePath();
    QVariantList roms;
    const QDir dataDir(m_library.dataDir);
    for (const BackupPlan::Place &rom : std::as_const(m_library.roms)) {
        if (rom.exists)
            roms.append(QVariantMap{{QStringLiteral("path"), dataDir.relativeFilePath(rom.path)},
                                    {QStringLiteral("bytes"), rom.bytes}});
    }
    m_libraryMap = {
        {QStringLiteral("measured"), m_library.dataBytes >= 0},
        {QStringLiteral("dataDir"), Paths::tilde(m_library.dataDir, home)},
        {QStringLiteral("games"), m_library.games},
        {QStringLiteral("credentials"),
         QVariantMap{{QStringLiteral("exists"), m_library.credentialsFile.exists},
                     {QStringLiteral("bytes"), m_library.credentialsFile.bytes}}},
        {QStringLiteral("roms"), roms},
        {QStringLiteral("dataBytes"), m_library.dataBytes},
    };
    emit libraryPlanChanged();
}

void Backups::updateSavesMap()
{
    const QString home = m_saves.home;
    QVariantList emulators;
    for (const BackupPlan::EmulatorPart &part : std::as_const(m_saves.emulators)) {
        const auto [saves, savesBytes] = found(part.saves, home);
        const auto [keys, keysBytes] = found(part.keys, home);
        qint64 besideBytes = part.measured ? 0 : -1;
        for (const BesideRom::GameSaves &game : part.besideRoms) {
            for (const BesideRom::SaveFile &file : game.files)
                besideBytes += file.size;
        }
        emulators.append(QVariantMap{
            {QStringLiteral("id"), part.id},
            {QStringLiteral("name"), part.name},
            {QStringLiteral("describe"), part.describe},
            {QStringLiteral("skipped"), skippedName(part.skipped)},
            {QStringLiteral("saves"), saves},
            {QStringLiteral("keys"), keys},
            {QStringLiteral("savesBytes"), savesBytes},
            {QStringLiteral("keysBytes"), keysBytes},
            {QStringLiteral("besideRomSaves"), part.besideRomSaves},
            {QStringLiteral("besideRoms"), part.besideRoms.size()},
            {QStringLiteral("besideBytes"), besideBytes},
            {QStringLiteral("takeSaves"), part.takeSaves},
            {QStringLiteral("takeKeys"), part.takeKeys && m_saves.keys},
        });
    }
    QVariantList games;
    for (const BackupPlan::GamePart &part : std::as_const(m_saves.savedGames)) {
        const auto [paths, bytes] = found(part.places, home);
        games.append(QVariantMap{
            {QStringLiteral("id"), part.gameId},
            {QStringLiteral("title"), part.title},
            {QStringLiteral("matched"), part.matched},
            {QStringLiteral("paths"), paths},
            {QStringLiteral("tooBig"), part.tooBig},
            {QStringLiteral("bytes"), part.measured ? bytes : -1},
            {QStringLiteral("take"), part.take},
        });
    }
    QVariantList proton;
    for (const BackupPlan::ProtonPart &part : std::as_const(m_saves.protonGames)) {
        if (part.superseded)
            continue;
        proton.append(QVariantMap{
            {QStringLiteral("id"), part.gameId},
            {QStringLiteral("title"), part.title},
            {QStringLiteral("skipped"), skippedName(part.saves.skipped)},
            {QStringLiteral("leftOut"), ProtonSaves::leftOutText(part.saves.leftOut)},
            {QStringLiteral("bytes"), part.measured ? part.saves.bytes : -1},
            {QStringLiteral("take"), part.take && m_saves.proton},
        });
    }
    m_savesMap = {
        {QStringLiteral("measured"), m_saves.measured},
        {QStringLiteral("emulators"), emulators},
        {QStringLiteral("games"), games},
        {QStringLiteral("hasManifest"), m_saves.hasManifest},
        {QStringLiteral("proton"), proton},
    };
    emit savesPlanChanged();
}

QVariantMap Backups::last() const
{
    QVariantMap out;
    const QString home = QDir::homePath();
    const QHash<QString, Backup::Last> all = Backup::readLast(Backup::lastFile(m_setup.stateDir, m_setup.dataDirKey));
    for (auto it = all.cbegin(); it != all.cend(); ++it) {
        const QDate date = it->time.toLocalTime().date();
        const qint64 days = date.daysTo(QDate::currentDate());
        const QString when = days <= 0 ? tr("Today")
            : days == 1                ? tr("Yesterday")
            : days < 7                 ? tr("%1 days ago").arg(days)
                                       : DateFormat::shortDate(date);
        const QString path = Paths::tilde(it->path, home);
        const QFileInfo file(it->path);
        out.insert(it.key(), QVariantMap{
            {QStringLiteral("path"), path},
            {QStringLiteral("size"), file.isFile() ? sizeText(file.size()) : QString()},
            {QStringLiteral("folder"), QUrl::fromLocalFile(QFileInfo(it->path).absolutePath())},
            {QStringLiteral("text"), file.isFile() ? tr("%1 · %2").arg(when, sizeText(file.size())) : when},
        });
    }
    return out;
}

QVariantMap Backups::schedule() const
{
    const Schedule::Settings settings = readSettings().schedule;
    const QString defaultFolder = Schedule::defaultFolder(QDir::homePath());
    QVariantMap next;
    QVariantMap problem;
    if (ScheduledBackups *scheduled = ScheduledBackups::instance()) {
        for (const QString &kind : {Backup::kLibrary, Backup::kSaves}) {
            next.insert(kind, scheduled->nextText(kind));
            problem.insert(kind, scheduled->problem(kind));
        }
    }
    return {{QStringLiteral("library"), settings.libraryDays},
            {QStringLiteral("saves"), settings.savesDays},
            {QStringLiteral("any"), settings.any()},
            {QStringLiteral("folder"), settings.folder.isEmpty() ? defaultFolder : settings.folder},
            {QStringLiteral("defaultFolder"), defaultFolder},
            {QStringLiteral("keep"), settings.keep},
            {QStringLiteral("next"), next},
            {QStringLiteral("problem"), problem}};
}

QString Backups::setScheduleDays(const QString &kind, int days)
{
    if (kind != Backup::kLibrary && kind != Backup::kSaves)
        return tr("Unknown backup: %1").arg(kind);
    if (days < 0 || days > Schedule::kMaxDays)
        return tr("Use a number of days from 1 to %1").arg(Schedule::kMaxDays);
    QString error;
    if (!BackupPlan::saveScheduleDays(m_setup.dataDir + QStringLiteral("/settings.toml"), kind, days, &error))
        return tr("Couldn't save settings.toml: %1").arg(error);
    emit scheduleChanged();
    return {};
}

QString Backups::scheduleFolderProblem(const QString &folder) const
{
    const QString trimmed = folder.trimmed();
    if (trimmed.isEmpty())
        return {};
    return Schedule::folderProblem(trimmed, m_setup.dataDir,
                                   m_setup.autoFolder ? m_setup.autoFolder() : QString());
}

QString Backups::setScheduleFolder(const QString &folder)
{
    if (const QString problem = scheduleFolderProblem(folder); !problem.isEmpty())
        return problem;
    QString error;
    const QString file = m_setup.dataDir + QStringLiteral("/settings.toml");
    const QString trimmed = folder.trimmed();
    const bool isDefault = QDir::cleanPath(trimmed) == Schedule::defaultFolder(QDir::homePath());
    if (!BackupPlan::saveScheduleFolder(file, isDefault ? QString() : trimmed, &error))
        return tr("Couldn't save settings.toml: %1").arg(error);
    emit scheduleChanged();
    return {};
}

QString Backups::setScheduleKeep(int keep)
{
    if (keep < 1 || keep > 1000)
        return tr("Keep between 1 and 1000 backups");
    QString error;
    if (!BackupPlan::saveScheduleKeep(m_setup.dataDir + QStringLiteral("/settings.toml"), keep, &error))
        return tr("Couldn't save settings.toml: %1").arg(error);
    emit scheduleChanged();
    return {};
}

QUrl Backups::defaultFile(const QString &kind) const
{
    const Backup::Last last = Backup::readLast(Backup::lastFile(m_setup.stateDir, m_setup.dataDirKey)).value(kind);
    QString folder = last.path.isEmpty() ? QString() : QFileInfo(last.path).absolutePath();
    if (folder.isEmpty() || !QFileInfo(folder).isDir())
        folder = QDir::homePath();
    return QUrl::fromLocalFile(QDir(folder).filePath(BackupPlan::fileName(kind, QDate::currentDate())));
}

QString Backups::start(const QString &kind, const QUrl &file, const QVariantMap &options)
{
    const QString path = file.toLocalFile();
    if (path.isEmpty())
        return tr("Pick a file on this computer.");
    if (m_scheduledPlanning)
        return tr("A backup is being made already.");
    if (kind == Backup::kLibrary)
        return m_job.start(m_library, path);
    if (kind == Backup::kSaves)
        return m_job.start(m_saves, path);
    if (kind == Backup::kSaveBackups) {
        if (!m_saveBackupsMeasured || m_saveBackups.keys.isEmpty())
            return tr("There are no save backups to export.");
        m_saveBackups.options = {options.value(QStringLiteral("newestOnly")).toBool(),
                                 options.value(QStringLiteral("strangers"), true).toBool()};
        if (m_saveBackups.figures(m_saveBackups.options).backups == 0)
            return tr("There are no save backups to export.");
        m_exportCount = m_saveBackups.figures(m_saveBackups.options).backups;
        return m_job.start(m_saveBackups, path);
    }
    return tr("Unknown backup: %1").arg(kind);
}

QString Backups::startScheduled(const QString &kind, const QString &path)
{
    if (busy())
        return tr("A backup is being made already.");
    if (kind != Backup::kLibrary && kind != Backup::kSaves)
        return tr("Unknown backup: %1").arg(kind);
    const BackupPlan::Settings settings = readSettings();
    const BackupPlan::Sources sources = m_setup.sources();
    m_scheduledPlanning = true;
    m_scheduledCancelled = false;

    // The plan is made on the main thread (it reads the library) and measured on the idle worker; what a plan holds is
    // a value, so the worker's copy goes back through the future's shared state.
    struct Planned
    {
        BackupPlan::LibraryPlan library;
        BackupPlan::SavesPlan saves;
    };
    auto planned = std::make_shared<Planned>();
    if (kind == Backup::kLibrary)
        planned->library = BackupPlan::planLibrary(sources, settings);
    else
        planned->saves = BackupPlan::planSaves(sources, settings);

    const auto done = [this, kind, path](const QString &error) {
        m_scheduledPlanning = false;
        emit finished(kind, path, error, true);
    };
    disconnect(&m_measureScheduled, nullptr, this, nullptr);
    connect(&m_measureScheduled, &QFutureWatcher<void>::finished, this, [this, kind, path, planned, done] {
        if (m_scheduledCancelled)
            return done(tr("Cancelled"));
        const qint64 needed = std::max<qint64>(kind == Backup::kLibrary ? planned->library.bytes() : planned->saves.bytes(), 0);
        QDir folder = QFileInfo(path).dir();
        while (!folder.exists() && folder.cdUp()) {
        }
        const QStorageInfo storage(folder.absolutePath());
        if (storage.isValid() && storage.isReady() && storage.bytesAvailable() >= 0 && storage.bytesAvailable() < needed) {
            const QString place = storage.displayName().isEmpty() ? folder.absolutePath() : storage.displayName();
            return done(tr("Not enough room on %1: needs %2").arg(place, sizeText(needed)));
        }
        m_scheduledPlanning = false;
        const Backup::Options options{true, true};
        const QString error = kind == Backup::kLibrary ? m_job.start(planned->library, path, options)
                                                       : m_job.start(planned->saves, path, options);
        if (!error.isEmpty())
            emit finished(kind, path, error, true);
    });
    m_measureScheduled.setFuture(QtConcurrent::run(Backup::idlePool(), [planned, library = kind == Backup::kLibrary] {
        Backup::lowerThreadPriority();
        if (library)
            BackupPlan::measure(planned->library);
        else
            BackupPlan::measure(planned->saves);
    }));
    return {};
}

QVariantMap Backups::target(const QString &path) const
{
    QFileInfo info(path);
    QDir folder = info.dir();
    while (!folder.exists() && folder.cdUp()) {
    }
    const QStorageInfo storage(folder.absolutePath());
    qint64 free = storage.isValid() && storage.isReady() ? storage.bytesAvailable() : -1;
    // Only to show a drive too small for the file.
    if (const QByteArray hook = qgetenv("LATTIS_EXPORT_FREE"); !hook.isEmpty())
        free = hook.toLongLong();
    // A drive other than the one holding the system or the home is named; a folder on those by its own name.
    const QStorageInfo home(QDir::homePath());
    const bool other = storage.isValid() && storage.rootPath() != QStringLiteral("/") && storage.rootPath() != home.rootPath();
    QString place = other ? (storage.name().isEmpty() ? QFileInfo(storage.rootPath()).fileName() : storage.name())
                          : QFileInfo(folder.absolutePath()).fileName();
    if (place.isEmpty())
        place = folder.absolutePath();
    return {{QStringLiteral("free"), free},
            {QStringLiteral("place"), place},
            {QStringLiteral("exists"), info.isFile()},
            {QStringLiteral("folder"), QUrl::fromLocalFile(info.absolutePath())}};
}

QString Backups::sizeText(qint64 bytes) const
{
    return QLocale().formattedDataSize(qMax<qint64>(bytes, 0), 1, QLocale::DataSizeTraditionalFormat);
}

QUrl Backups::screenshotTarget() const
{
    const QString file = qEnvironmentVariable("LATTIS_BACKUP_TO");
    return file.isEmpty() ? QUrl() : QUrl::fromLocalFile(QFileInfo(file).absoluteFilePath());
}

QString Backups::startImport(const Restore::Plan &plan)
{
    if (m_job.running())
        return tr("Wait for the backup to finish.");
    const bool library = plan.manifest.kind == Backup::kLibrary;
    if (library && m_setup.holdLibrary)
        m_setup.holdLibrary(true);
    const QString error = m_restore.start(plan);
    if (!error.isEmpty()) {
        if (library && m_setup.holdLibrary)
            m_setup.holdLibrary(false);
        return error;
    }
    m_restoreKind = plan.manifest.kind;
    m_restoreArchive = plan.archive;
    return {};
}

QString Backups::startImport()
{
    if (!m_import)
        return tr("Pick a backup first.");
    if (std::none_of(m_import->parts.cbegin(), m_import->parts.cend(), [](const Restore::Part &p) { return p.checked; }))
        return tr("Check what to restore.");
    return startImport(*m_import);
}

QString Backups::openImport(const QUrl &file)
{
    m_import.reset();
    m_importNow.clear();
    const QString path = file.toLocalFile();
    if (path.isEmpty()) {
        updateImportMap();
        return tr("Pick a file on this computer.");
    }
    const Restore::Opened opened = Restore::open(path);
    if (!opened.manifest) {
        updateImportMap();
        return opened.error;
    }
    m_import = Restore::plan(path, *opened.manifest, m_setup.sources());
    m_import->warning = opened.warning;

    QList<QStringList> paths;
    for (const Restore::Part &part : std::as_const(m_import->parts)) {
        QStringList targets;
        for (const Restore::Target &t : part.targets)
            targets.append(part.kind != Restore::Part::Kind::BesideRoms && part.kind != Restore::Part::Kind::SaveBackups
                               && t.exists && t.problem.isEmpty() ? t.path : QString());
        m_importNow.append(QList<qint64>(targets.size(), -1));
        paths.append(targets);
    }
    m_measureImport.setFuture(QtConcurrent::run([paths] {
        QList<QList<qint64>> bytes;
        for (const QStringList &targets : paths) {
            QList<qint64> b;
            for (const QString &path : targets)
                b.append(path.isEmpty() ? -1 : MovedAside::bytes({path}));
            bytes.append(b);
        }
        return bytes;
    }));
    updateImportMap();
    return {};
}

QString Backups::restoreGameSaves(const QString &archive)
{
    QString error = openImport(QUrl::fromLocalFile(archive));
    if (error.isEmpty()) {
        if (m_import->manifest.kind != Backup::kGameSaves)
            error = tr("%1 isn't a game saves backup.").arg(QFileInfo(archive).fileName());
        else if (std::none_of(m_import->parts.cbegin(), m_import->parts.cend(),
                              [](const Restore::Part &p) { return p.checked; }))
            error = m_import->parts.isEmpty() || m_import->parts.first().problem.isEmpty()
                        ? tr("Its saves can't go back where they came from.")
                        : m_import->parts.first().problem;
        else
            error = startImport(*m_import);
    }
    if (!error.isEmpty()) {
        m_import.reset();
        m_importNow.clear();
        updateImportMap();
    }
    return error;
}

void Backups::checkImportPart(int index, bool checked)
{
    if (!m_import || index < 0 || index >= m_import->parts.size() || !m_import->parts[index].restorable())
        return;
    m_import->parts[index].checked = checked;
    updateImportMap();
}

namespace {
QString partKind(Restore::Part::Kind kind)
{
    switch (kind) {
    case Restore::Part::Kind::Library: return QStringLiteral("library");
    case Restore::Part::Kind::Saves: return QStringLiteral("saves");
    case Restore::Part::Kind::Keys: return QStringLiteral("keys");
    case Restore::Part::Kind::BesideRoms: return QStringLiteral("besideRoms");
    case Restore::Part::Kind::Proton: return QStringLiteral("proton");
    case Restore::Part::Kind::GameSaves: return QStringLiteral("gameSaves");
    case Restore::Part::Kind::SaveBackups: return QStringLiteral("saveBackups");
    }
    return {};
}

QString installName(const QString &type)
{
    if (type == QLatin1String("flatpak"))
        return Backups::tr("the Flatpak");
    if (type == QLatin1String("portable"))
        return Backups::tr("the portable install");
    return Backups::tr("the native install");
}
}

void Backups::updateImportMap()
{
    if (!m_import) {
        m_importMap.clear();
        emit importPlanChanged();
        return;
    }
    const Restore::Plan &plan = *m_import;
    const Restore::Manifest &m = plan.manifest;
    const QString home = QDir::homePath();

    QVariantList parts;
    bool anyChecked = false;
    for (qsizetype i = 0; i < plan.parts.size(); ++i) {
        const Restore::Part &part = plan.parts[i];
        anyChecked = anyChecked || part.checked;
        QVariantList targets;
        int already = 0;
        const bool archives = part.kind == Restore::Part::Kind::SaveBackups;
        for (qsizetype j = 0; j < part.targets.size(); ++j) {
            const Restore::Target &t = part.targets[j];
            // An export holds hundreds of archives: only how many are there already is shown.
            already += archives && t.exists ? 1 : 0;
            if (archives)
                continue;
            targets.append(QVariantMap{
                {QStringLiteral("label"), t.label},
                {QStringLiteral("problem"), t.problem},
                {QStringLiteral("exists"), t.exists},
                {QStringLiteral("bytes"), m_importNow.value(i).value(j, -1)},
            });
        }
        QString installText;
        if (!part.install.isEmpty() && !part.backedUp.isEmpty() && part.install != part.backedUp)
            installText = tr("Backed up from %1, restored into %2's folders.")
                              .arg(installName(part.backedUp), installName(part.install));
        parts.append(QVariantMap{
            {QStringLiteral("index"), int(i)},
            {QStringLiteral("kind"), partKind(part.kind)},
            {QStringLiteral("id"), part.id},
            {QStringLiteral("name"), part.name},
            {QStringLiteral("installText"), installText},
            {QStringLiteral("already"), already},
            {QStringLiteral("bytes"), part.bytes},
            {QStringLiteral("problem"), part.problem},
            {QStringLiteral("restorable"), part.restorable()},
            {QStringLiteral("checked"), part.checked},
            {QStringLiteral("targets"), targets},
        });
    }

    const QDate today = QDate::currentDate();
    QString aside;
    for (int n = 1; aside.isEmpty(); ++n) {
        const QString stamp = n == 1 ? today.toString(Qt::ISODate)
                                     : QStringLiteral("%1-%2").arg(today.toString(Qt::ISODate)).arg(n);
        const QString candidate = plan.dataDir + QStringLiteral(".before-import-") + stamp;
        if (!QFileInfo::exists(candidate) && !QFileInfo::exists(plan.dataDir + QStringLiteral(".import-") + stamp))
            aside = QFileInfo(candidate).fileName();
    }

    const QString made = m.created.isValid()
        ? tr("%1, by Lattis %2").arg(DateFormat::shortDate(m.created.toLocalTime().date()), m.appVersion)
        : tr("By Lattis %1").arg(m.appVersion);
    m_importMap = {
        {QStringLiteral("kind"), m.kind},
        {QStringLiteral("file"), QFileInfo(plan.archive).fileName()},
        {QStringLiteral("made"), made},
        {QStringLiteral("warning"), plan.warning},
        {QStringLiteral("sameLibrary"), plan.sameLibrary},
        {QStringLiteral("games"), m.games},
        {QStringLiteral("gamesNow"), plan.games},
        {QStringLiteral("dataDir"), Paths::tilde(plan.dataDir, home)},
        {QStringLiteral("aside"), aside},
        {QStringLiteral("carriedOver"), plan.carriedOver},
        {QStringLiteral("bytes"), plan.bytes()},
        {QStringLiteral("anyChecked"), anyChecked},
        {QStringLiteral("parts"), parts},
    };
    emit importPlanChanged();
}

QUrl Backups::importFolder() const
{
    const QHash<QString, Backup::Last> all = Backup::readLast(Backup::lastFile(m_setup.stateDir, m_setup.dataDirKey));
    QDateTime newest;
    QString folder;
    for (const Backup::Last &last : all) {
        const QString dir = QFileInfo(last.path).absolutePath();
        if (QFileInfo(dir).isDir() && (!newest.isValid() || last.time > newest)) {
            newest = last.time;
            folder = dir;
        }
    }
    return QUrl::fromLocalFile(folder.isEmpty() ? QDir::homePath() : folder);
}

QVariantMap Backups::screenshotImport() const
{
    const QString file = qEnvironmentVariable("LATTIS_IMPORT_FROM");
    if (file.isEmpty())
        return {};
    const bool start = qEnvironmentVariableIntValue("LATTIS_IMPORT_START") == 1;
    // Once: the copy a library Import restarts has the same environment.
    qunsetenv("LATTIS_IMPORT_FROM");
    qunsetenv("LATTIS_IMPORT_START");
    return {{QStringLiteral("file"), QUrl::fromLocalFile(QFileInfo(file).absoluteFilePath())}, {QStringLiteral("start"), start}};
}

void Backups::onImportFinished(const QString &error)
{
    const bool library = m_restoreKind == Backup::kLibrary;
    if (!error.isEmpty()) {
        if (library && m_setup.holdLibrary)
            m_setup.holdLibrary(false);
        emit importFinished(m_restoreKind, error);
        return;
    }
    m_import.reset();
    m_importNow.clear();
    updateImportMap();
    const Restore::Result result = m_restore.result();
    MovedAside::Import import;
    import.kind = m_restoreKind;
    import.archive = m_restoreArchive;
    import.time = QDateTime::currentDateTime();
    import.paths = result.movedAside;
    import.added = result.restored;
    import.skipped = result.skipped;
    // Losing it loses only the notice: what was moved aside stays where it is.
    QString saveError;
    if (!MovedAside::record(m_importsFile, import, &saveError))
        qCWarning(lcBackup).noquote() << "Couldn't remember what the import moved aside:" << saveError;
    emit importFinished(m_restoreKind, {});
    if (m_restoreKind == Backup::kSaveBackups)
        if (m_setup.saveBackupsAdded)
            m_setup.saveBackupsAdded();
    if (library) {
        // The data dir under this copy is another one now: the restarted copy reads it.
        if (m_setup.restart)
            m_setup.restart();
        return;
    }
    loadImports();
}

void Backups::loadImports()
{
    const QList<MovedAside::Import> all = MovedAside::read(m_importsFile);
    m_imports = MovedAside::present(all);
    bool changed = m_imports.size() != all.size();
    for (qsizetype i = 0; !changed && i < m_imports.size(); ++i)
        changed = m_imports[i].paths != all[i].paths || m_imports[i].notice != all[i].notice;
    if (changed)
        saveImports();

    m_importBytes = QList<qint64>(m_imports.size(), -1);
    QList<QStringList> paths;
    for (const MovedAside::Import &import : std::as_const(m_imports))
        paths.append(import.paths);
    m_measureImports.setFuture(QtConcurrent::run([paths] {
        QList<qint64> bytes;
        for (const QStringList &p : paths)
            bytes.append(MovedAside::bytes(p));
        return bytes;
    }));
    emit importsChanged();
}

void Backups::saveImports()
{
    QString error;
    if (!MovedAside::write(m_importsFile, m_imports, &error))
        qCWarning(lcBackup).noquote() << "Couldn't save" << m_importsFile << ':' << error;
}

int Backups::noticed() const
{
    for (qsizetype i = m_imports.size() - 1; i >= 0; --i) {
        if (m_imports[i].notice)
            return int(i);
    }
    return -1;
}

namespace {
QString placesText(const QStringList &paths)
{
    int folders = 0;
    int files = 0;
    for (const QString &path : paths)
        (QFileInfo(path).isDir() ? folders : files) += 1;
    const QString f = folders == 1 ? Backups::tr("a folder") : Backups::tr("%1 folders").arg(folders);
    const QString g = files == 1 ? Backups::tr("a file") : Backups::tr("%1 files").arg(files);
    if (folders == 0)
        return g;
    if (files == 0)
        return f;
    return Backups::tr("%1 and %2").arg(f, g);
}

struct Arg {
    QString text;
    bool chip = false;
};

// Fills a translated pattern's %1, %2… and keeps the pieces apart, so the bar can draw the
// chip arguments (file names) as chips.
void appendParts(QVariantList &parts, QString &text, const QString &pattern, const QList<Arg> &args)
{
    const auto add = [&](const QString &piece, bool chip) {
        if (piece.isEmpty())
            return;
        text += piece;
        parts.append(QVariantMap{{QStringLiteral("text"), piece}, {QStringLiteral("chip"), chip}});
    };
    static const QRegularExpression marker(QStringLiteral("%(\\d)"));
    qsizetype from = 0;
    for (auto it = marker.globalMatch(pattern); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        add(pattern.mid(from, match.capturedStart() - from), false);
        const qsizetype n = match.captured(1).toInt() - 1;
        if (n >= 0 && n < args.size())
            add(args[n].text, args[n].chip);
        from = match.capturedEnd();
    }
    add(pattern.mid(from), false);
}

QUrl folderOf(const QString &path)
{
    const QFileInfo info(path);
    return QUrl::fromLocalFile(info.isDir() && !info.isSymLink() ? info.absoluteFilePath() : info.absolutePath());
}
}

QVariantMap Backups::notice() const
{
    return noticeAt(noticed());
}

QVariantList Backups::notices() const
{
    QVariantList out;
    for (qsizetype i = m_imports.size() - 1; i >= 0; --i) {
        if (m_imports[i].notice)
            out.append(noticeAt(int(i)));
    }
    return out;
}

QVariantMap Backups::noticeAt(int index) const
{
    if (index < 0 || index >= m_imports.size())
        return {};
    const MovedAside::Import &import = m_imports[index];
    if (import.kind == Backup::kSaveBackups) {
        // Nothing of the folder was replaced, so there is nothing to show or delete.
        QString text = tr("Save backups imported: %n added", "", import.added);
        if (import.skipped > 0)
            text += tr(", %1 already there").arg(import.skipped);
        text += QLatin1Char('.');
        return {
            {QStringLiteral("index"), index},
            {QStringLiteral("text"), text},
            {QStringLiteral("parts"), QVariantList{QVariantMap{{QStringLiteral("text"), text}, {QStringLiteral("chip"), false}}}},
            {QStringLiteral("folder"), QUrl()},
            {QStringLiteral("canDelete"), false},
            {QStringLiteral("places"), QString()},
            {QStringLiteral("title"), tr("Save backups imported")},
            {QStringLiteral("detail"), import.skipped > 0 ? tr("%n added, %1 already there", "", import.added).arg(import.skipped)
                                                          : tr("%n added", "", import.added)},
        };
    }
    QString text;
    QVariantList parts;
    appendParts(parts, text, import.kind == Backup::kLibrary ? tr("Library restored.")
                                                             : tr("Saves restored."),
                {});
    appendParts(parts, text, QStringLiteral(" "), {});
    const qint64 bytes = m_importBytes.value(index, -1);
    const QString size = bytes < 0 ? QString() : QStringLiteral(" (%1)").arg(sizeText(bytes));
    if (import.paths.isEmpty())
        appendParts(parts, text, tr("Nothing was replaced."), {});
    else if (import.paths.size() == 1)
        appendParts(parts, text, tr("Previous ones kept aside%1."),
                    {{size}});
    else
        appendParts(parts, text, tr("Previous ones moved aside: %1%2."), {{placesText(import.paths)}, {size}});
    // What the notification center's row says: "3 folders kept from an import", then when it was and how much it holds.
    QString title = import.paths.isEmpty() ? tr("Nothing was replaced") : tr("%1 kept from an import").arg(placesText(import.paths));
    title[0] = title[0].toUpper();
    const QDate day = import.time.toLocalTime().date();
    const qint64 daysAgo = day.daysTo(QDate::currentDate());
    QStringList detail{daysAgo == 0   ? tr("From today's import")
                       : daysAgo == 1 ? tr("From yesterday's import")
                                      : tr("From the import on %1").arg(DateFormat::shortDate(day))};
    if (bytes >= 0 && !import.paths.isEmpty())
        detail.append(import.kind == Backup::kLibrary ? sizeText(bytes) : tr("%1 of saves").arg(sizeText(bytes)));
    return {
        {QStringLiteral("index"), index},
        {QStringLiteral("text"), text},
        {QStringLiteral("parts"), parts},
        {QStringLiteral("folder"), import.paths.isEmpty() ? QUrl() : folderOf(import.paths.first())},
        {QStringLiteral("canDelete"), !import.paths.isEmpty()},
        {QStringLiteral("places"), import.paths.isEmpty() ? QString() : placesText(import.paths)},
        {QStringLiteral("title"), title},
        {QStringLiteral("detail"), detail.join(QStringLiteral(" · "))},
        {QStringLiteral("size"), bytes >= 0 ? sizeText(bytes) : QString()},
    };
}

QVariantList Backups::movedAside() const
{
    constexpr int kShown = 3;
    const QString home = QDir::homePath();
    QVariantList out;
    for (qsizetype i = m_imports.size() - 1; i >= 0; --i) {
        const MovedAside::Import &import = m_imports[i];
        if (import.paths.isEmpty())
            continue;
        QStringList paths;
        for (const QString &path : import.paths.first(qMin<qsizetype>(kShown, import.paths.size())))
            paths.append(Paths::tilde(path, home));
        const QString when = DateFormat::shortDate(import.time.toLocalTime().date());
        const QString file = QFileInfo(import.archive).fileName();
        const qint64 bytes = m_importBytes.value(i, -1);
        const QString places = placesText(import.paths);
        out.append(QVariantMap{
            {QStringLiteral("index"), int(i)},
            {QStringLiteral("title"), tr("Moved aside by the import on %1").arg(when)},
            {QStringLiteral("text"), bytes < 0 ? places : tr("%1 · %2").arg(places, sizeText(bytes))},
            {QStringLiteral("archive"), file},
            {QStringLiteral("paths"), paths},
            {QStringLiteral("more"), int(import.paths.size() - paths.size())},
            {QStringLiteral("places"), places},
            {QStringLiteral("folder"), folderOf(import.paths.first())},
        });
    }
    return out;
}

void Backups::dismissNotice(int index)
{
    if (index < 0)
        index = noticed();
    if (index < 0 || index >= m_imports.size())
        return;
    m_imports[index].notice = false;
    saveImports();
    loadImports();
}

QString Backups::removeImport(int index)
{
    if (index < 0 || index >= m_imports.size())
        return {};
    const QString error = MovedAside::remove(m_imports[index].paths);
    m_imports[index].paths = MovedAside::present({m_imports[index]}).value(0).paths;
    if (m_imports[index].paths.isEmpty())
        m_imports[index].notice = false;
    saveImports();
    loadImports();
    return error;
}

QString Backups::deleteMovedAside(int index)
{
    return removeImport(index);
}

QString Backups::deleteNoticed()
{
    return removeImport(noticed());
}
