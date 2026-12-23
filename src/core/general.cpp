#include "general.h"
#include "applog.h"
#include "tomlstring.h"
#include "autostart.h"
#include "problems.h"
#include "tomlpatch.h"

#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcGeneral, "lattis.general")

General::General(const QString &dataDir, QObject *parent)
    : QObject(parent), m_dataDir(dataDir)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_verboseExpiry.setSingleShot(true);
    connect(&m_verboseExpiry, &QTimer::timeout, this, &General::applyVerbose);
    load();
    m_startedFullscreen = m_settings.startFullscreen;
    loadAutostart();
}

General::~General()
{
    if (s_instance == this)
        s_instance = nullptr;
}

General *General::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString General::setFlag(const QString &key, bool value)
{
    QString error;
    if (value) {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), key, QStringLiteral("true"), &error);
    } else {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), key, &error);
    }
    return finishSave(error);
}

// Every change to settings.toml ends here: one that was written is read back, one that wasn't goes to Problems.
QString General::finishSave(const QString &error, const QString &source)
{
    if (error.isEmpty())
        load();
    return Problems::savedMessage(source, settingsFile(), error);
}

QString General::setStartFullscreen(bool value)
{
    return setFlag(QStringLiteral("start_fullscreen"), value);
}

QString General::setDownloadBarCollapsed(bool value)
{
    return setFlag(QStringLiteral("download_bar_collapsed"), value);
}

QString General::setSystemLocale(bool value)
{
    QString error;
    if (value) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("system_locale"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("system_locale"),
                                  QStringLiteral("false"), &error);
    }
    return finishSave(error);
}

QString General::setReduceMotion(bool value)
{
    return setFlag(QStringLiteral("reduce_motion"), value);
}

QString General::setRailHidden(bool value)
{
    return setFlag(QStringLiteral("rail_hidden"), value);
}

QString General::setToolbar(bool value)
{
    return setFlag(QStringLiteral("toolbar"), value);
}

QString General::setView(const QString &view)
{
    if (!libraryViews().contains(view))
        return {};
    QString error;
    if (view == GeneralSettings{}.view)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("view"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("view"),
                                  u'"' + view + u'"', &error);
    return finishSave(error);
}

QString General::setDateFormat(const QString &style)
{
    if (!DateFormat::styles().contains(style))
        return {};
    QString error;
    if (style == GeneralSettings{}.dateFormat)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("date_format"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("date_format"),
                                  u'"' + style + u'"', &error);
    return finishSave(error);
}

QString General::setNotificationsPlace(const QString &place)
{
    if (!notificationPlaces().contains(place))
        return {};
    QString error;
    if (place == GeneralSettings{}.notificationsPlace)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("notifications_place"),
                                     &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("notifications_place"),
                                  u'"' + place + u'"', &error);
    return finishSave(error);
}

QString General::setGridCoverWidth(int width)
{
    width = std::clamp(width, kMinGridCoverWidth, kMaxGridCoverWidth);
    QString error;
    if (width == GeneralSettings{}.gridCoverWidth)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("grid_cover_width"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("grid_cover_width"),
                                  QString::number(width), &error);
    return finishSave(error);
}

QString General::setGridPanel(bool shown)
{
    QString error;
    if (shown)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("grid_panel"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("grid_panel"),
                                  QStringLiteral("false"), &error);
    return finishSave(error);
}

QString General::setGridShowTitles(bool shown)
{
    return setFlag(QStringLiteral("grid_show_titles"), shown);
}

QString General::setCheckForUpdates(bool value)
{
    QString error;
    if (value) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("check_for_updates"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("check_for_updates"),
                                  QStringLiteral("false"), &error);
    }
    return finishSave(error);
}

QString General::setAppMenuEntry(bool value)
{
    QString error;
    if (value) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("app_menu_entry"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("app_menu_entry"),
                                  QStringLiteral("false"), &error);
    }
    return finishSave(error);
}

QString General::setSkippedUpdate(const QString &version)
{
    QString error;
    if (version.isEmpty()) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("skipped_update"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("skipped_update"),
                                  tomlQuote(version), &error);
    }
    return finishSave(error);
}

QString General::setClipVolume(double value)
{
    value = std::clamp(std::round(value * 100) / 100, 0.0, 1.0);
    if (value == m_settings.clipVolume)
        return {};
    QString error;
    if (value == 1.0) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("clip_volume"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("clip_volume"),
                                  QString::number(value, 'f', 2), &error);
    }
    return finishSave(error);
}

QString General::setRailButtonShown(const QString &name, bool shown)
{
    if (!railButtons().contains(name))
        return {};
    QStringList hidden;
    for (const QString &button : railButtons()) {
        const bool isHidden = button == name ? !shown : m_settings.railHiddenButtons.contains(button);
        if (isHidden)
            hidden.append(u'"' + button + u'"');
    }
    QString error;
    if (hidden.isEmpty())
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("rail_hidden_buttons"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("rail_hidden_buttons"),
                                  u'[' + hidden.join(QLatin1String(", ")) + u']', &error);
    return finishSave(error);
}

QString General::setRailButtonOrder(const QStringList &order)
{
    QStringList sorted = order;
    QStringList known = railButtons();
    sorted.sort();
    known.sort();
    if (sorted != known)
        return {};
    QString error;
    if (order == railButtons()) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("rail_button_order"), &error);
    } else {
        QStringList quoted;
        for (const QString &button : order)
            quoted.append(u'"' + button + u'"');
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("rail_button_order"),
                                  u'[' + quoted.join(QLatin1String(", ")) + u']', &error);
    }
    return finishSave(error);
}

QString General::setToolbarButtonShown(const QString &name, bool shown)
{
    if (!toolbarButtons().contains(name))
        return {};
    QStringList hidden;
    for (const QString &button : toolbarButtons()) {
        const bool isHidden = button == name ? !shown : m_settings.toolbarHiddenButtons.contains(button);
        if (isHidden)
            hidden.append(u'"' + button + u'"');
    }
    QString error;
    if (hidden.isEmpty())
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("toolbar_hidden_buttons"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("toolbar_hidden_buttons"),
                                  u'[' + hidden.join(QLatin1String(", ")) + u']', &error);
    return finishSave(error);
}

QString General::setToolbarButtonOrder(const QStringList &order)
{
    QStringList sorted = order;
    QStringList known = toolbarButtons();
    sorted.sort();
    known.sort();
    if (sorted != known)
        return {};
    QString error;
    if (order == toolbarButtons()) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("toolbar_button_order"), &error);
    } else {
        QStringList quoted;
        for (const QString &button : order)
            quoted.append(u'"' + button + u'"');
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("toolbar_button_order"),
                                  u'[' + quoted.join(QLatin1String(", ")) + u']', &error);
    }
    return finishSave(error);
}

QStringList General::gamePageOrder(const QString &place) const
{
    if (isGamePagePlace(place))
        return ::gamePageOrder(m_gamePage, place);
    return {};
}

QString General::writeGamePage(const QString &place, const QStringList &order, const QStringList &shown)
{
    const QStringList &choices = gamePageChoices(place);
    QStringList list;
    for (const QString &name : order)
        if (shown.contains(name))
            list.append(name);
    QStringList canonical = list;
    for (const QString &name : choices)
        if (!canonical.contains(name))
            canonical.append(name);

    const GamePageSettings defaults;
    const QStringList &defaultList = gamePageShown(defaults, place);
    const auto quoted = [](const QStringList &names) {
        QStringList out;
        for (const QString &name : names)
            out.append(tomlQuote(name));
        return u'[' + out.join(QLatin1String(", ")) + u']';
    };
    QString error;
    const auto write = [&](const QString &key, const QStringList &names, bool isDefault) {
        if (!error.isEmpty())
            return;
        if (isDefault)
            TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), key, &error);
        else
            TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), key, quoted(names), &error);
    };
    if (place == GamePage::sections)
        for (const char *flag : {"show_description", "show_tags", "show_clips"})
            if (error.isEmpty())
                TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), QLatin1String(flag), &error);
    if (place == GamePage::panels)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), QStringLiteral("show_achievements"),
                                     &error);
    write(place, list, list == defaultList);
    write(place + QStringLiteral("_order"), order, order == canonical);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setGamePageShown(const QString &place, const QString &name, bool shown)
{
    if (!isGamePagePlace(place) || !gamePageChoices(place).contains(name))
        return {};
    QStringList now;
    const QStringList order = ::gamePageOrder(m_gamePage, place);
    for (const QString &entry : order) {
        const bool on = entry == name ? shown : gamePageShown(m_gamePage, place).contains(entry);
        if (on)
            now.append(entry);
    }
    return writeGamePage(place, order, now);
}

QString General::setGamePageOrder(const QString &place, const QStringList &order)
{
    if (!isGamePagePlace(place))
        return {};
    QStringList sorted = order;
    QStringList known = gamePageChoices(place);
    sorted.sort();
    known.sort();
    if (sorted != known)
        return {};
    const QStringList &shown = gamePageShown(m_gamePage, place);
    return writeGamePage(place, order, shown);
}

QString General::setGamePageChoice(const QString &key, const QString &value, const QString &defaultValue)
{
    QString error;
    if (value == defaultValue)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), key, &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), key, u'"' + value + u'"', &error);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setRecentPeriod(const QString &period)
{
    if (!recentPeriods().contains(period))
        return {};
    return setGamePageChoice(QStringLiteral("recent_period"), period, GamePageSettings{}.recentPeriod);
}

QString General::setPlayTimeFormat(const QString &format)
{
    if (!playTimeFormats().contains(format))
        return {};
    return setGamePageChoice(QStringLiteral("play_time_format"), format, GamePageSettings{}.playTimeFormat);
}

QString General::setShowScreenshots(bool on)
{
    return setMediaFlag(QStringLiteral("show_screenshots"), on);
}

QString General::setShowVideo(bool on)
{
    return setMediaFlag(QStringLiteral("show_video"), on);
}

QString General::setMediaLimit(int limit)
{
    limit = std::clamp(limit, 0, 1000);
    QString error;
    if (limit == GamePageSettings{}.mediaLimit)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), QStringLiteral("media_limit"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), QStringLiteral("media_limit"),
                                  QString::number(limit), &error);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setFriendsGroup(const QString &name, bool on)
{
    const QStringList choices = GamePageSettings::friendsGroupNames();
    if (!choices.contains(name))
        return {};
    QStringList names;
    QStringList quoted;
    for (const QString &choice : choices) {
        if (choice == name ? on : m_gamePage.friendsGroups.contains(choice)) {
            names.append(choice);
            quoted.append(u'"' + choice + u'"');
        }
    }
    QString error;
    if (names == choices)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), QStringLiteral("friends_groups"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), QStringLiteral("friends_groups"),
                                  u'[' + quoted.join(QStringLiteral(", ")) + u']', &error);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setMediaFlag(const QString &key, bool on)
{
    QString error;
    if (on)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), key, &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), key, QStringLiteral("false"), &error);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setGamePageFlag(const QString &key, const QString &place, const QStringList &current,
                                 const QString &name, bool on)
{
    if (!gamePageChoices(place).contains(name))
        return {};
    QStringList names;
    for (const QString &choice : gamePageChoices(place))
        if (choice == name ? on : current.contains(choice))
            names.append(u'"' + choice + u'"');
    QString error;
    if (names.isEmpty())
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("game_page"), key, &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("game_page"), key,
                                  u'[' + names.join(QLatin1String(", ")) + u']', &error);
    return finishSave(error, QStringLiteral("game_page"));
}

QString General::setChipIconShown(const QString &name, bool shown)
{
    return setGamePageFlag(QStringLiteral("chips_without_icon"), GamePage::chips, m_gamePage.chipsWithoutIcon, name,
                           !shown);
}

QString General::setSectionCollapsed(const QString &name, bool collapsed)
{
    return setGamePageFlag(QStringLiteral("collapsed_sections"), GamePage::sections, m_gamePage.collapsedSections,
                           name, collapsed);
}

QString General::setGalleryValue(const QString &key, const QString &value, bool isDefault)
{
    QString error;
    if (isDefault)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("gallery"), key, &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("gallery"), key, value, &error);
    return finishSave(error);
}

QString General::setGalleryGroup(const QString &group)
{
    if (!galleryGroups().contains(group))
        return {};
    return setGalleryValue(QStringLiteral("group"), u'"' + group + u'"', group == GallerySettings{}.group);
}

QString General::setGallerySort(const QString &sort)
{
    if (!gallerySorts().contains(sort))
        return {};
    return setGalleryValue(QStringLiteral("sort"), u'"' + sort + u'"', sort == GallerySettings{}.sort);
}

QString General::setGalleryTileWidth(int width)
{
    width = std::clamp(width, 80, 1000);
    return setGalleryValue(QStringLiteral("tile_width"), QString::number(width), false);
}

QString General::setGalleryCaptions(bool on)
{
    return setGalleryValue(QStringLiteral("captions"), on ? QStringLiteral("true") : QStringLiteral("false"),
                           on == GallerySettings{}.captions);
}

QString General::setGallerySectionFolded(const QString &name, bool folded)
{
    if (!gallerySections().contains(name))
        return {};
    QStringList names;
    for (const QString &section : gallerySections())
        if (section == name ? folded : m_gallery.foldedSections.contains(section))
            names.append(u'"' + section + u'"');
    return setGalleryValue(QStringLiteral("folded_sections"), u'[' + names.join(QLatin1String(", ")) + u']',
                           names.isEmpty());
}

// Writes each key, or removes it when its list is the default; `load()` runs once, after the last one.
QString General::setOverviewLists(const QList<std::pair<QString, QStringList>> &lists)
{
    const OverviewSettings defaults;
    QString error;
    for (const auto &[key, names] : lists) {
        const QStringList &fallback = key == QLatin1String("above") ? defaults.above : QStringList();
        if (names == fallback) {
            TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("overview"), key, &error);
        } else {
            QStringList quoted;
            for (const QString &name : names)
                quoted.append(u'"' + name + u'"');
            TomlPatch::setValueInFile(settingsFile(), QStringLiteral("overview"), key,
                                      u'[' + quoted.join(QLatin1String(", ")) + u']', &error);
        }
        if (!error.isEmpty())
            break;
    }
    load();
    return Problems::savedMessage(QStringLiteral("general"), settingsFile(), error);
}

QString General::setOverviewHidden(const QStringList &names)
{
    QStringList kept;
    for (const QString &name : overviewRowCards() + overviewColumnCards())
        if (names.contains(name))
            kept.append(name);
    return setOverviewLists({{QStringLiteral("hidden"), kept}});
}

QString General::setOverviewColumns(const QStringList &left, const QStringList &right)
{
    const OverviewLayout layout = resolveOverview({left, right, {}, {}, {}});
    return setOverviewLists({{QStringLiteral("left"), layout.left}, {QStringLiteral("right"), layout.right}});
}

QString General::setOverviewRows(const QStringList &above, const QStringList &below)
{
    const OverviewLayout layout = resolveOverview({{}, {}, {}, above, below});
    return setOverviewLists({{QStringLiteral("above"), layout.above}, {QStringLiteral("below"), layout.below}});
}

QString General::resetOverviewLayout()
{
    const OverviewSettings defaults;
    return setOverviewLists({{QStringLiteral("left"), {}},
                             {QStringLiteral("right"), {}},
                             {QStringLiteral("hidden"), {}},
                             {QStringLiteral("above"), defaults.above},
                             {QStringLiteral("below"), {}}});
}

QString General::setOverviewShelf(const QString &shelf)
{
    if (!overviewShelves().contains(shelf))
        return {};
    QString error;
    if (shelf == OverviewSettings{}.shelf)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("overview"), QStringLiteral("shelf"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("overview"), QStringLiteral("shelf"),
                                  u'"' + shelf + u'"', &error);
    return finishSave(error);
}

QString General::setOverviewExpanded(const QString &shelf, bool expanded)
{
    if (!overviewShelves().contains(shelf))
        return {};
    QStringList names;
    for (const QString &name : overviewShelves())
        if (name == shelf ? expanded : m_overviewLayout.expanded.contains(name))
            names.append(name);
    return setOverviewLists({{QStringLiteral("expanded"), names}});
}

QString General::setNewDays(int days)
{
    days = std::clamp(days, 0, kMaxNewDays);
    QString error;
    if (days == kDefaultNewDays)
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("library"), QStringLiteral("new_days"), &error);
    else
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("library"), QStringLiteral("new_days"),
                                  QString::number(days), &error);
    return finishSave(error);
}

QString General::setVerboseLogs(bool on)
{
    QString error;
    if (on) {
        const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("verbose_logs"), tomlQuote(now), &error);
    } else {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("verbose_logs"), &error);
    }
    return finishSave(error);
}

void General::setVerboseFlag(bool on)
{
    m_verboseFlag = on;
    applyVerbose();
}

void General::applyVerbose()
{
    const bool on = verboseLogs();
    // One timer for the switch's end, not a poll: the setting stops counting after kVerboseHours even in a run that
    // lasts longer. A --verbose run has no end.
    m_verboseExpiry.stop();
    if (on && !m_verboseFlag) {
        const QDateTime end = m_settings.verboseSince.addSecs(qint64(AppLog::kVerboseHours) * 3600);
        m_verboseExpiry.start(int(std::max<qint64>(QDateTime::currentDateTimeUtc().msecsTo(end), 0)) + 1);
    }
    if (m_verboseApplied == on)
        return;
    m_verboseApplied = on;
    qCInfo(lcGeneral) << "detailed logs" << (on ? "on" : "off");
    AppLog::setVerbose(on);
    emit verboseLogsChanged();
}

QString General::setStartAtLogin(bool on)
{
    const QString folder = Autostart::autostartFolder();
    QString error;
    if (on) {
        error = Autostart::writeEntry(folder, Autostart::currentProgram(), dataDirFromEnv() ? m_dataDir : QString(),
                                      m_appIconPath);
    } else {
        error = Autostart::removeEntry(folder);
    }
    if (error.isEmpty())
        loadAutostart();
    Problems::report(QStringLiteral("general"), Autostart::entryFile(folder), error);
    return error;
}

void General::reload()
{
    load();
    loadAutostart();
}

void General::refreshAutostart()
{
    loadAutostart();
    if (!m_loginExists || !m_loginOurs)
        return;
    // The entry belongs to the copy that set it: another copy's data dir, or the default one
    // from a copy on a custom dir, is left alone.
    const QString named = Autostart::execDataDir(m_loginExec);
    const bool mine = named.isEmpty() ? !dataDirFromEnv()
                                      : QDir::cleanPath(named) == QDir::cleanPath(m_dataDir);
    if (!mine)
        return;
    const bool execRight = m_loginExec == Autostart::entryExec(Autostart::currentProgram(), named);
    const bool iconRight = m_appIconPath.isEmpty() || m_loginIcon == m_appIconPath;
    if (execRight && iconRight)
        return;
    qCInfo(lcGeneral) << "rewriting stale autostart entry";
    const QString folder = Autostart::autostartFolder();
    Problems::report(QStringLiteral("general"), Autostart::entryFile(folder),
                     Autostart::writeEntry(folder, Autostart::currentProgram(), named, m_appIconPath));
    loadAutostart();
}

QString General::setAppIcon(const QString &choice)
{
    QString error;
    if (choice.isEmpty() || choice == kAppIconMatchTheme) {
        TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("app_icon"), &error);
    } else {
        TomlPatch::setValueInFile(settingsFile(), QStringLiteral("general"), QStringLiteral("app_icon"),
                                  tomlQuote(choice), &error);
    }
    return finishSave(error);
}

void General::setAppIconApplied(const QString &icon, const QString &managedBy)
{
    const bool changed = managedBy != m_appIconManagedBy;
    m_appIconManagedBy = managedBy;
    if (icon != m_appIconPath) {
        m_appIconPath = icon;
        refreshAutostart();
    }
    if (changed)
        emit appIconChanged();
}

void General::load()
{
    QFile file(settingsFile());
    QByteArray bytes;
    if (file.open(QIODevice::ReadOnly))
        bytes = file.readAll();

    const auto parsed = parseGeneralSettings(bytes, QStringLiteral("settings.toml"));
    const GeneralSettings prev = m_settings;
    const QStringList prevProblems = m_problems;
    m_settings = parsed.value;
    const auto page = parseGamePageSettings(bytes, QStringLiteral("settings.toml"));
    const GamePageSettings prevPage = m_gamePage;
    const QStringList prevPageProblems = m_gamePageProblems;
    m_gamePage = page.value;
    m_gamePageProblems = page.ok ? page.warnings : QStringList();
    const auto gallery = parseGallerySettings(bytes, QStringLiteral("settings.toml"));
    const GallerySettings prevGallery = m_gallery;
    const QStringList prevGalleryProblems = m_galleryProblems;
    m_gallery = gallery.value;
    m_galleryProblems = gallery.ok ? gallery.warnings : QStringList();
    const auto overview = parseOverviewSettings(bytes, QStringLiteral("settings.toml"));
    const OverviewLayout prevOverview = m_overviewLayout;
    m_overviewLayout = resolveOverview(overview.value);
    m_overviewProblems = overview.ok ? overview.warnings : QStringList();
    m_problems = parsed.warnings + m_gamePageProblems + m_galleryProblems + m_overviewProblems;
    // A file that doesn't parse says so here; every other warning is a line that was ignored.
    Problems::setLoaded(QStringLiteral("general"), parsed.warnings + m_galleryProblems + m_overviewProblems,
                        parsed.ok ? QStringList() : parsed.warnings, m_dataDir);
    Problems::setLoaded(QStringLiteral("game_page"), m_gamePageProblems, {}, m_dataDir);

    // The main window's visibility bindings listen to settingsChanged; re-evaluating them makes Qt
    // show the window again, which on some compositors (Hyprland) unmaps the settings window above it.
    // systemLocale, reduceMotion, railHidden, railHiddenButtons, railButtonOrder, the toolbar's three keys, the grid's four, clipVolume and appIcon have their own signals so that
    // flipping them leaves the window alone.
    GeneralSettings prevWindow = prev;
    prevWindow.clipVolume = m_settings.clipVolume;
    prevWindow.systemLocale = m_settings.systemLocale;
    prevWindow.reduceMotion = m_settings.reduceMotion;
    prevWindow.railHidden = m_settings.railHidden;
    prevWindow.railHiddenButtons = m_settings.railHiddenButtons;
    prevWindow.railButtonOrder = m_settings.railButtonOrder;
    prevWindow.toolbar = m_settings.toolbar;
    prevWindow.toolbarHiddenButtons = m_settings.toolbarHiddenButtons;
    prevWindow.toolbarButtonOrder = m_settings.toolbarButtonOrder;
    prevWindow.view = m_settings.view;
    prevWindow.notificationsPlace = m_settings.notificationsPlace;
    prevWindow.dateFormat = m_settings.dateFormat;
    prevWindow.gridCoverWidth = m_settings.gridCoverWidth;
    prevWindow.gridPanel = m_settings.gridPanel;
    prevWindow.gridShowTitles = m_settings.gridShowTitles;
    prevWindow.appIcon = m_settings.appIcon;
    prevWindow.verboseSince = m_settings.verboseSince;
    if (m_settings != prevWindow || m_problems != prevProblems)
        emit settingsChanged();
    if (m_gamePage != prevPage || m_gamePageProblems != prevPageProblems)
        emit gamePageChanged();
    if (m_gallery != prevGallery)
        emit galleryChanged();
    if (m_overviewLayout != prevOverview)
        emit overviewChanged();
    if (m_settings.systemLocale != prev.systemLocale)
        emit systemLocaleChanged();
    if (m_settings.reduceMotion != prev.reduceMotion)
        emit reduceMotionChanged();
    if (m_settings.railHidden != prev.railHidden)
        emit railHiddenChanged();
    if (m_settings.railHiddenButtons != prev.railHiddenButtons)
        emit railHiddenButtonsChanged();
    if (orderedRailButtons(m_settings.railButtonOrder) != orderedRailButtons(prev.railButtonOrder))
        emit railButtonOrderChanged();
    if (m_settings.toolbar != prev.toolbar)
        emit toolbarChanged();
    if (m_settings.toolbarHiddenButtons != prev.toolbarHiddenButtons)
        emit toolbarHiddenButtonsChanged();
    if (orderedToolbarButtons(m_settings.toolbarButtonOrder) != orderedToolbarButtons(prev.toolbarButtonOrder))
        emit toolbarButtonOrderChanged();
    if (m_settings.dateFormat != prev.dateFormat) {
        DateFormat::setStyle(m_settings.dateFormat);
        emit dateFormatChanged();
    }
    if (m_settings.view != prev.view)
        emit viewChanged();
    if (m_settings.notificationsPlace != prev.notificationsPlace)
        emit notificationsPlaceChanged();
    NotificationPlace::Input bell;
    bell.choice = m_settings.notificationsPlace;
    bell.toolbarOn = m_settings.toolbar;
    bell.toolbarBellHidden = m_settings.toolbarHiddenButtons.contains(QLatin1String("notifications"));
    bell.railHidden = m_settings.railHidden;
    bell.railBellHidden = m_settings.railHiddenButtons.contains(QLatin1String("notifications"));
    if (const NotificationPlace::Result place = NotificationPlace::resolve(bell); place != m_bellPlace) {
        m_bellPlace = place;
        emit bellPlaceChanged();
    }
    if (m_settings.gridCoverWidth != prev.gridCoverWidth || m_settings.gridPanel != prev.gridPanel
        || m_settings.gridShowTitles != prev.gridShowTitles)
        emit gridChanged();
    if (m_settings.clipVolume != prev.clipVolume)
        emit clipVolumeChanged();
    if (m_settings.appIcon != prev.appIcon)
        emit appIconChanged();
    applyVerbose();
    for (const QString &w : std::as_const(m_problems))
        qCWarning(lcGeneral).noquote() << w;
}

void General::loadAutostart()
{
    const Autostart::Entry entry = Autostart::readEntry(Autostart::autostartFolder());
    const bool prevExists = m_loginExists;
    const bool prevOurs = m_loginOurs;
    const bool prevEnabled = m_loginEnabled;
    m_loginExists = entry.exists;
    m_loginOurs = entry.ours;
    m_loginEnabled = entry.enabled;
    m_loginExec = entry.exec;
    m_loginIcon = entry.icon;

    if (m_loginExists != prevExists || m_loginOurs != prevOurs || m_loginEnabled != prevEnabled)
        emit loginChanged();
}

QString General::logDir() const
{
    return AppLog::dir();
}

QString General::logFile() const
{
    return AppLog::currentFile();
}
