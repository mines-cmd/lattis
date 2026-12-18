#include "installerrows.h"
#include "releaselookup.h"

#include <QFileInfo>

namespace InstallerRows {
namespace {
using State = InstallJobs::State;

using ReleaseSources::versionText;

QString stateName(State state)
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
}

QString versionOf(const InstallJobs::Update &update)
{
    return update.release.tag.isEmpty()
               ? update.asset.date
               : versionText(update.release.tag, update.release.prerelease, update.asset.date);
}

Rows build(const InstallJobs &jobs, const QList<InstallGameTarget> &games, bool flatpakAvailable)
{
    QVariantMap out;
    QVariantList updateList;
    QVariantList skippedList;
    const QList<EmulatorDef> defs = jobs.setup.emulators ? jobs.setup.emulators() : QList<EmulatorDef>();
    const QSet<QString> flatpaks = jobs.userFlatpaks();
    for (const EmulatorDef &def : defs) {
        const bool appImage = !def.release.isEmpty() && !def.releaseAsset.isEmpty();
        const bool flatpak = FlatpakInstall::validId(def.flatpak);
        if (!appImage && !flatpak && !jobs.jobs.contains(def.id) && !jobs.records.contains(def.id))
            continue;
        const InstallJobs::Job job = jobs.jobs.value(def.id);
        const InstallRecord record = jobs.records.value(def.id);
        const bool byApp = jobs.records.contains(def.id) && InstallRecords::stillThere(record, flatpaks);
        QStringList routes;
        if (appImage)
            routes.append(QStringLiteral("appimage"));
        if (flatpak && flatpakAvailable) {
            if (def.releaseUnofficial.isEmpty())
                routes.append(QStringLiteral("flatpak"));
            else
                routes.prepend(QStringLiteral("flatpak"));
        }
        QString source;
        QString project;
        if (const auto parsed = ReleaseLookup::sourceOf(def.release, def.releasePrereleases, false)) {
            source = parsed->label();
            project = parsed->project;
        }
        const InstallRecords::Channel channel = InstallRecords::channelOf(&record, def.releasePrereleases);
        QString updateVersion;
        if (byApp && record.route == QLatin1String("appimage")) {
            if (const auto update = jobs.updates.constFind(def.id); update != jobs.updates.cend())
                updateVersion = versionOf(*update);
        }
        const bool skipped = !updateVersion.isEmpty() && record.skipped == updateVersion;
        if (!updateVersion.isEmpty())
            (skipped ? skippedList : updateList).append(QVariantMap{{QStringLiteral("id"), def.id},
                                          {QStringLiteral("kind"), QStringLiteral("emulator")},
                                          {QStringLiteral("gameId"), QString()},
                                          {QStringLiteral("name"), def.name},
                                          {QStringLiteral("version"), updateVersion},
                                          {QStringLiteral("from"), versionText(record.tag, record.prerelease, record.assetDate)},
                                          {QStringLiteral("notes"), jobs.updates.value(def.id).release.notes},
                                          {QStringLiteral("url"), jobs.updates.value(def.id).release.url},
                                          {QStringLiteral("size"), double(jobs.updates.value(def.id).asset.size)},
                                          {QStringLiteral("state"), stateName(job.state)}});
        out.insert(def.id, QVariantMap{
                               {QStringLiteral("state"), stateName(job.state)},
                               {QStringLiteral("progress"), job.progress},
                               {QStringLiteral("error"), job.error},
                               {QStringLiteral("unchecked"), job.unchecked},
                               {QStringLiteral("jobRoute"), job.state == State::Idle ? QString()
                                    : job.flatpak.isNull() ? QStringLiteral("appimage") : QStringLiteral("flatpak")},
                               {QStringLiteral("routes"), routes},
                               {QStringLiteral("noFlatpak"), flatpak && !flatpakAvailable},
                               {QStringLiteral("source"), source},
                               {QStringLiteral("installedByApp"), byApp},
                               {QStringLiteral("route"), byApp ? record.route : QString()},
                               {QStringLiteral("file"), byApp ? record.file : QString()},
                               {QStringLiteral("installed"), byApp ? record.installed : QString()},
                               {QStringLiteral("version"), byApp ? versionText(record.tag, record.prerelease, record.assetDate) : QString()},
                               {QStringLiteral("updateVersion"), updateVersion},
                               {QStringLiteral("prereleases"), channel.prereleases},
                               {QStringLiteral("nightlies"), channel.nightlies},
                               {QStringLiteral("installedPrerelease"), byApp && record.prerelease},
                               {QStringLiteral("skipped"), skipped},
                               {QStringLiteral("upToDate"), byApp && record.route == QLatin1String("appimage")
                                                                && updateVersion.isEmpty() && jobs.upToDate.contains(def.id)},
                               {QStringLiteral("project"), project},
                               {QStringLiteral("unofficial"), appImage && !def.releaseUnofficial.isEmpty()},
                               {QStringLiteral("size"), job.state == State::Downloading ? double(job.asset.size) : 0.0},
                               // The AppImage's rename into place is too short and too final to stop.
                               {QStringLiteral("canCancel"), job.state != State::Installing || !job.flatpak.isNull()},
                           });
    }
    QVariantMap gameRows;
    for (const InstallGameTarget &game : games) {
        const QString key = InstallJobs::gameKey(game.id);
        const InstallJobs::Job job = jobs.jobs.value(key);
        const GameUpdateRecord record = jobs.gameRecords.value(game.id);
        const bool recorded = record.file == QFileInfo(game.file).absoluteFilePath();
        const auto update = jobs.updates.constFind(key);
        const bool hasUpdate = update != jobs.updates.cend();
        const bool upToDate = !hasUpdate && jobs.upToDate.contains(key);
        if (!hasUpdate && !upToDate && job.state == State::Idle && !(recorded && !record.tag.isEmpty()))
            continue;
        QString updateVersion;
        if (hasUpdate)
            updateVersion = versionOf(*update);
        const bool skipped = hasUpdate && record.skipped == updateVersion;
        const QString version = recorded ? record.tag : QString();
        if (hasUpdate)
            (skipped ? skippedList : updateList).append(QVariantMap{{QStringLiteral("id"), key},
                                          {QStringLiteral("kind"), game.manager ? QStringLiteral("manager")
                                                                                : QStringLiteral("game")},
                                          {QStringLiteral("gameId"), game.id},
                                          {QStringLiteral("name"), game.title},
                                          {QStringLiteral("version"), updateVersion},
                                          {QStringLiteral("from"), version},
                                          {QStringLiteral("notes"), update->release.notes},
                                          {QStringLiteral("url"), update->release.url},
                                          {QStringLiteral("size"), double(update->asset.size)},
                                          {QStringLiteral("state"), stateName(job.state)}});
        QString project;
        if (const auto parsed = ReleaseLookup::sourceOf(game.source, game.prereleases, true))
            project = parsed->label();
        gameRows.insert(game.id, QVariantMap{
                                     {QStringLiteral("state"), stateName(job.state)},
                                     {QStringLiteral("progress"), job.progress},
                                     {QStringLiteral("error"), job.error},
                                     {QStringLiteral("unchecked"), job.unchecked},
                                     {QStringLiteral("version"), version},
                                     {QStringLiteral("updateVersion"), updateVersion},
                                     {QStringLiteral("skipped"), skipped},
                                     {QStringLiteral("upToDate"), upToDate},
                                     {QStringLiteral("match"), jobs.matched.value(key)},
                                     {QStringLiteral("matched"), jobs.matched.contains(key)},
                                     {QStringLiteral("notes"), hasUpdate ? update->release.notes : QString()},
                                     {QStringLiteral("size"), hasUpdate ? double(update->asset.size) : 0.0},
                                     {QStringLiteral("source"), project},
                                     {QStringLiteral("canCancel"), job.state != State::Installing},
                                 });
    }
    return {out, updateList, gameRows, skippedList};
}
}
