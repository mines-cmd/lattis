#include "installjobs.h"

#include <QFileInfo>

using namespace InstallerParts;

namespace {
QString versionText(const QString &tag, bool prerelease)
{
    return prerelease ? tag + QStringLiteral(" (pre-release)") : tag;
}
}

QString Installer::stateName(State state)
{
    switch (state) {
    case State::Idle: return QStringLiteral("idle");
    case State::Checking: return QStringLiteral("checking");
    case State::Downloading: return QStringLiteral("downloading");
    case State::Extracting: return QStringLiteral("extracting");
    case State::Installing: return QStringLiteral("installing");
    case State::Removing: return QStringLiteral("removing");
    case State::Failed: return QStringLiteral("failed");
    }
    return {};
}

void Installer::rebuild()
{
    QVariantMap out;
    QVariantList updateList;
    const QList<EmulatorDef> defs = m_setup.emulators ? m_setup.emulators() : QList<EmulatorDef>();
    const QSet<QString> flatpaks = userFlatpaks(m_setup);
    for (const EmulatorDef &def : defs) {
        const bool appImage = !def.release.isEmpty() && !def.releaseAsset.isEmpty();
        const bool flatpak = FlatpakInstall::validId(def.flatpak);
        if (!appImage && !flatpak && !m_jobs.contains(def.id) && !m_records.contains(def.id))
            continue;
        const Job job = m_jobs.value(def.id);
        const InstallRecord record = m_records.value(def.id);
        const bool byApp = m_records.contains(def.id) && InstallRecords::stillThere(record, flatpaks);
        QStringList routes;
        if (appImage)
            routes.append(QStringLiteral("appimage"));
        if (flatpak && !m_flatpakProgram.isEmpty()) {
            if (def.releaseUnofficial.isEmpty())
                routes.append(QStringLiteral("flatpak"));
            else
                routes.prepend(QStringLiteral("flatpak"));
        }
        QString source;
        QString project;
        if (const auto parsed = sourceOf(def.release, def.releasePrereleases)) {
            source = parsed->label();
            project = parsed->project;
        }
        QString updateVersion;
        if (byApp && record.route == QLatin1String("appimage")) {
            if (const auto update = m_updates.constFind(def.id); update != m_updates.cend())
                updateVersion = update->release.tag.isEmpty() ? update->asset.date
                                                               : versionText(update->release.tag, update->release.prerelease);
        }
        if (!updateVersion.isEmpty())
            updateList.append(QVariantMap{{QStringLiteral("id"), def.id},
                                          {QStringLiteral("kind"), QStringLiteral("emulator")},
                                          {QStringLiteral("gameId"), QString()},
                                          {QStringLiteral("name"), def.name},
                                          {QStringLiteral("version"), updateVersion},
                                          {QStringLiteral("from"), versionText(record.tag, record.prerelease)},
                                          {QStringLiteral("notes"), m_updates.value(def.id).release.notes},
                                          {QStringLiteral("size"), double(m_updates.value(def.id).asset.size)},
                                          {QStringLiteral("state"), stateName(job.state)}});
        out.insert(def.id, QVariantMap{
                               {QStringLiteral("state"), stateName(job.state)},
                               {QStringLiteral("progress"), job.progress},
                               {QStringLiteral("error"), job.error},
                               {QStringLiteral("unchecked"), job.unchecked},
                               {QStringLiteral("jobRoute"), job.state == State::Idle ? QString()
                                    : job.flatpak.isNull() ? QStringLiteral("appimage") : QStringLiteral("flatpak")},
                               {QStringLiteral("routes"), routes},
                               {QStringLiteral("noFlatpak"), flatpak && m_flatpakProgram.isEmpty()},
                               {QStringLiteral("source"), source},
                               {QStringLiteral("installedByApp"), byApp},
                               {QStringLiteral("route"), byApp ? record.route : QString()},
                               {QStringLiteral("file"), byApp ? record.file : QString()},
                               {QStringLiteral("installed"), byApp ? record.installed : QString()},
                               {QStringLiteral("version"), byApp ? versionText(record.tag, record.prerelease) : QString()},
                               {QStringLiteral("updateVersion"), updateVersion},
                               {QStringLiteral("upToDate"), byApp && record.route == QLatin1String("appimage")
                                                                && updateVersion.isEmpty() && m_upToDate.contains(def.id)},
                               {QStringLiteral("project"), project},
                               {QStringLiteral("unofficial"), appImage && !def.releaseUnofficial.isEmpty()},
                               {QStringLiteral("size"), job.state == State::Downloading ? double(job.asset.size) : 0.0},
                               // The AppImage's rename into place is too short and too final to stop.
                               {QStringLiteral("canCancel"), job.state != State::Installing || !job.flatpak.isNull()},
                           });
    }
    QVariantMap gameRows;
    const QList<GameTarget> games = gameTargets();
    for (const GameTarget &game : games) {
        const QString key = gameKey(game.id);
        const Job job = m_jobs.value(key);
        const GameUpdateRecord record = m_gameRecords.value(game.id);
        const bool recorded = record.file == QFileInfo(game.file).absoluteFilePath();
        const auto update = m_updates.constFind(key);
        const bool hasUpdate = update != m_updates.cend();
        const bool upToDate = !hasUpdate && m_upToDate.contains(key);
        if (!hasUpdate && !upToDate && job.state == State::Idle)
            continue;
        QString updateVersion;
        if (hasUpdate)
            updateVersion = update->release.tag.isEmpty() ? update->asset.date
                                                           : versionText(update->release.tag, update->release.prerelease);
        const QString version = recorded ? record.tag : QString();
        if (hasUpdate)
            updateList.append(QVariantMap{{QStringLiteral("id"), key},
                                          {QStringLiteral("kind"), QStringLiteral("game")},
                                          {QStringLiteral("gameId"), game.id},
                                          {QStringLiteral("name"), game.title},
                                          {QStringLiteral("version"), updateVersion},
                                          {QStringLiteral("from"), version},
                                          {QStringLiteral("notes"), update->release.notes},
                                          {QStringLiteral("size"), double(update->asset.size)},
                                          {QStringLiteral("state"), stateName(job.state)}});
        QString project;
        if (const auto parsed = sourceOf(game.source, game.prereleases))
            project = parsed->label();
        gameRows.insert(game.id, QVariantMap{
                                     {QStringLiteral("state"), stateName(job.state)},
                                     {QStringLiteral("progress"), job.progress},
                                     {QStringLiteral("error"), job.error},
                                     {QStringLiteral("unchecked"), job.unchecked},
                                     {QStringLiteral("version"), version},
                                     {QStringLiteral("updateVersion"), updateVersion},
                                     {QStringLiteral("upToDate"), upToDate},
                                     {QStringLiteral("match"), m_matched.value(key)},
                                     {QStringLiteral("matched"), m_matched.contains(key)},
                                     {QStringLiteral("notes"), hasUpdate ? update->release.notes : QString()},
                                     {QStringLiteral("size"), hasUpdate ? double(update->asset.size) : 0.0},
                                     {QStringLiteral("source"), project},
                                     {QStringLiteral("canCancel"), job.state != State::Installing},
                                 });
    }
    if (out != m_emulators || gameRows != m_gameRows) {
        m_emulators = out;
        m_updateList = updateList;
        m_gameRows = gameRows;
        emit emulatorsChanged();
    }
}
