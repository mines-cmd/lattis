#pragma once

#include "applog.h"
#include "dateformat.h"
#include "gamepagesettings.h"
#include "gallerysettings.h"
#include "generalsettings.h"
#include "notificationlogic.h"
#include "overviewsettings.h"

#include <QCoreApplication>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// See docs/code/core.md.
class General : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool startFullscreen READ startFullscreen NOTIFY settingsChanged)
    Q_PROPERTY(bool startedFullscreen READ startedFullscreen CONSTANT)
    // Where the library is missing from, as shown, when this run is on a temporary one (the data dir is a link
    // to a drive that isn't connected); empty otherwise.
    Q_PROPERTY(QString missingLibrary READ missingLibrary CONSTANT)
    // The screenshot hook LATTIS_MISSING_LIBRARY: the state the dialog about it starts in (checking, still, found).
    Q_PROPERTY(QString missingLibraryStaged READ missingLibraryStaged CONSTANT)
    Q_PROPERTY(bool downloadBarCollapsed READ downloadBarCollapsed NOTIFY settingsChanged)
    Q_PROPERTY(bool systemLocale READ systemLocale NOTIFY systemLocaleChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion NOTIFY reduceMotionChanged)
    Q_PROPERTY(bool railHidden READ railHidden NOTIFY railHiddenChanged)
    Q_PROPERTY(bool toolbar READ toolbar NOTIFY toolbarChanged)
    Q_PROPERTY(QString view READ view NOTIFY viewChanged)
    // "auto", "toolbar", "rail" or "logo": where the user asked for the notifications bell (Notifications.place
    // is where it is).
    Q_PROPERTY(QString notificationsPlace READ notificationsPlace NOTIFY notificationsPlaceChanged)
    // "toolbar", "rail" or "logo": where the bell is, whatever the user chose (resolved here, not in Notifications,
    // so the toolbar and the rail know before the first frame), and why it isn't where they chose, or empty.
    Q_PROPERTY(QString bellPlace READ bellPlace NOTIFY bellPlaceChanged)
    Q_PROPERTY(QString bellPlaceNote READ bellPlaceNote NOTIFY bellPlaceChanged)
    Q_PROPERTY(int gridCoverWidth READ gridCoverWidth NOTIFY gridChanged)
    Q_PROPERTY(bool gridPanel READ gridPanel NOTIFY gridChanged)
    Q_PROPERTY(bool gridShowTitles READ gridShowTitles NOTIFY gridChanged)
    Q_PROPERTY(double clipVolume READ clipVolume NOTIFY clipVolumeChanged)
    Q_PROPERTY(bool checkForUpdates READ checkForUpdates NOTIFY settingsChanged)
    Q_PROPERTY(bool appMenuEntry READ appMenuEntry NOTIFY settingsChanged)
    Q_PROPERTY(bool isAppImage READ isAppImage CONSTANT)
    Q_PROPERTY(QString appIcon READ appIcon NOTIFY appIconChanged)
    Q_PROPERTY(QString appIconManagedBy READ appIconManagedBy NOTIFY appIconChanged)
    Q_PROPERTY(QString skippedUpdate READ skippedUpdate NOTIFY settingsChanged)
    Q_PROPERTY(QStringList railHiddenButtons READ railHiddenButtons NOTIFY railHiddenButtonsChanged)
    Q_PROPERTY(QStringList railButtonOrder READ railButtonOrder NOTIFY railButtonOrderChanged)
    Q_PROPERTY(QStringList toolbarHiddenButtons READ toolbarHiddenButtons NOTIFY toolbarHiddenButtonsChanged)
    Q_PROPERTY(QStringList toolbarButtonOrder READ toolbarButtonOrder NOTIFY toolbarButtonOrderChanged)
    Q_PROPERTY(QStringList gamePageChips READ gamePageChips NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageButtons READ gamePageButtons NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageInfoRows READ gamePageInfoRows NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageSections READ gamePageSections NOTIFY gamePageChanged)
    Q_PROPERTY(QString recentPeriod READ recentPeriod NOTIFY gamePageChanged)
    Q_PROPERTY(QString playTimeFormat READ playTimeFormat NOTIFY gamePageChanged)
    Q_PROPERTY(bool showDescription READ showDescription NOTIFY gamePageChanged)
    Q_PROPERTY(bool showTags READ showTags NOTIFY gamePageChanged)
    Q_PROPERTY(bool showClips READ showClips NOTIFY gamePageChanged)
    Q_PROPERTY(bool showScreenshots READ showScreenshots NOTIFY gamePageChanged)
    Q_PROPERTY(bool showVideo READ showVideo NOTIFY gamePageChanged)
    Q_PROPERTY(int mediaLimit READ mediaLimit NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePagePanels READ gamePagePanels NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageGridChips READ gamePageGridChips NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageGridPanels READ gamePageGridPanels NOTIFY gamePageChanged)
    Q_PROPERTY(bool showAchievements READ showAchievements NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList friendsGroups READ friendsGroups NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList chipsWithoutIcon READ chipsWithoutIcon NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList collapsedSections READ collapsedSections NOTIFY gamePageChanged)
    Q_PROPERTY(QStringList gamePageProblems READ gamePageProblems NOTIFY gamePageChanged)
    Q_PROPERTY(QString galleryGroup READ galleryGroup NOTIFY galleryChanged)
    Q_PROPERTY(QString gallerySort READ gallerySort NOTIFY galleryChanged)
    Q_PROPERTY(int galleryTileWidth READ galleryTileWidth NOTIFY galleryChanged)
    Q_PROPERTY(QStringList galleryFoldedSections READ galleryFoldedSections NOTIFY galleryChanged)
    Q_PROPERTY(bool galleryCaptions READ galleryCaptions NOTIFY galleryChanged)
    Q_PROPERTY(bool overviewAutomatic READ overviewAutomatic NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewLeft READ overviewLeft NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewRight READ overviewRight NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewHidden READ overviewHidden NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewAbove READ overviewAbove NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewBelow READ overviewBelow NOTIFY overviewChanged)
    Q_PROPERTY(QString overviewShelf READ overviewShelf NOTIFY overviewChanged)
    Q_PROPERTY(QStringList overviewExpanded READ overviewExpanded NOTIFY overviewChanged)
    Q_PROPERTY(int newDays READ newDays NOTIFY overviewChanged)
    Q_PROPERTY(QString dateFormat READ dateFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(QString shortDateFormat READ shortDateFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(QString compactDateFormat READ compactDateFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(QString weekdayDateFormat READ weekdayDateFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(QString inputDateFormat READ inputDateFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(QString dayMonthFormat READ dayMonthFormat NOTIFY dateFormatChanged)
    Q_PROPERTY(bool startAtLogin READ startAtLogin NOTIFY loginChanged)
    Q_PROPERTY(bool startAtLoginOurs READ startAtLoginOurs NOTIFY loginChanged)
    Q_PROPERTY(QStringList problems READ problems NOTIFY settingsChanged)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(bool dataDirFromEnv READ dataDirFromEnv CONSTANT)
    Q_PROPERTY(QString logDir READ logDir CONSTANT)
    Q_PROPERTY(QString logFile READ logFile CONSTANT)
    // Detailed logs: `[general] verbose_logs` turned on within the last 24 hours, or `--verbose` on this run.
    Q_PROPERTY(bool verboseLogs READ verboseLogs NOTIFY verboseLogsChanged)
    Q_PROPERTY(bool verboseFlag READ verboseFlag CONSTANT)

public:
    General(const QString &dataDir, QObject *parent = nullptr);
    ~General() override;

    static General *create(QQmlEngine *, QJSEngine *);

    bool startFullscreen() const { return m_settings.startFullscreen; }
    bool startedFullscreen() const { return m_startedFullscreen; }
    QString missingLibrary() const { return m_missingLibrary; }
    void setMissingLibrary(const QString &shown) { m_missingLibrary = shown; }
    QString missingLibraryStaged() const { return qEnvironmentVariable("LATTIS_MISSING_LIBRARY"); }
    bool downloadBarCollapsed() const { return m_settings.downloadBarCollapsed; }
    bool systemLocale() const { return m_settings.systemLocale; }
    bool reduceMotion() const { return m_settings.reduceMotion; }
    bool railHidden() const { return m_settings.railHidden; }
    bool toolbar() const { return m_settings.toolbar; }
    QString view() const { return m_settings.view; }
    QString notificationsPlace() const { return m_settings.notificationsPlace; }
    QString bellPlace() const { return m_bellPlace.place; }
    QString bellPlaceNote() const { return m_bellPlace.note; }
    int gridCoverWidth() const { return m_settings.gridCoverWidth; }
    bool gridPanel() const { return m_settings.gridPanel; }
    bool gridShowTitles() const { return m_settings.gridShowTitles; }
    double clipVolume() const { return m_settings.clipVolume; }
    bool checkForUpdates() const { return m_settings.checkForUpdates; }
    bool appMenuEntry() const { return m_settings.appMenuEntry; }
    bool isAppImage() const { return !qEnvironmentVariableIsEmpty("APPIMAGE"); }
    QString appIcon() const { return m_settings.appIcon; }
    QString appIconManagedBy() const { return m_appIconManagedBy; }
    QString skippedUpdate() const { return m_settings.skippedUpdate; }
    QStringList railHiddenButtons() const { return m_settings.railHiddenButtons; }
    QStringList railButtonOrder() const { return orderedRailButtons(m_settings.railButtonOrder); }
    QStringList toolbarHiddenButtons() const { return m_settings.toolbarHiddenButtons; }
    QStringList toolbarButtonOrder() const { return orderedToolbarButtons(m_settings.toolbarButtonOrder); }
    QStringList gamePageChips() const { return m_gamePage.chips; }
    QStringList gamePageButtons() const { return m_gamePage.buttons; }
    QStringList gamePageInfoRows() const { return m_gamePage.infoRows; }
    QStringList gamePageSections() const { return m_gamePage.sections; }
    QString recentPeriod() const { return m_gamePage.recentPeriod; }
    QString playTimeFormat() const { return m_gamePage.playTimeFormat; }
    bool showDescription() const { return m_gamePage.sections.contains(QLatin1String("description")); }
    bool showTags() const { return m_gamePage.sections.contains(QLatin1String("tags")); }
    bool showClips() const { return m_gamePage.sections.contains(QLatin1String("clips")); }
    bool showScreenshots() const { return m_gamePage.showScreenshots; }
    bool showVideo() const { return m_gamePage.showVideo; }
    int mediaLimit() const { return m_gamePage.mediaLimit; }
    QStringList gamePagePanels() const { return m_gamePage.panels; }
    QStringList gamePageGridChips() const { return m_gamePage.gridChips; }
    QStringList gamePageGridPanels() const { return m_gamePage.gridPanels; }
    bool showAchievements() const { return m_gamePage.panels.contains(QLatin1String("achievements")); }
    QStringList friendsGroups() const { return m_gamePage.friendsGroups; }
    QStringList chipsWithoutIcon() const { return m_gamePage.chipsWithoutIcon; }
    QStringList collapsedSections() const { return m_gamePage.collapsedSections; }
    QStringList gamePageProblems() const { return m_gamePageProblems; }
    QString galleryGroup() const { return m_gallery.group; }
    QString gallerySort() const { return m_gallery.sort; }
    int galleryTileWidth() const { return m_gallery.tileWidth; }
    QStringList galleryFoldedSections() const { return m_gallery.foldedSections; }
    bool galleryCaptions() const { return m_gallery.captions; }
    bool overviewAutomatic() const { return m_overviewLayout.automatic; }
    QStringList overviewLeft() const { return m_overviewLayout.left; }
    QStringList overviewRight() const { return m_overviewLayout.right; }
    QStringList overviewHidden() const { return m_overviewLayout.hidden; }
    QStringList overviewAbove() const { return m_overviewLayout.above; }
    QStringList overviewBelow() const { return m_overviewLayout.below; }
    QString overviewShelf() const { return m_overviewLayout.shelf; }
    QStringList overviewExpanded() const { return m_overviewLayout.expanded; }
    int newDays() const { return m_overviewLayout.newDays; }
    QString dateFormat() const { return m_settings.dateFormat; }
    QString shortDateFormat() const { return DateFormat::shortFormat(); }
    QString compactDateFormat() const { return DateFormat::compactFormat(); }
    QString weekdayDateFormat() const { return DateFormat::weekdayFormat(); }
    QString inputDateFormat() const { return DateFormat::inputFormat(); }
    QString dayMonthFormat() const { return DateFormat::dayMonthFormat(); }
    Q_INVOKABLE QStringList dateFormats() const { return DateFormat::styles(); }
    Q_INVOKABLE QString datePreview(const QString &style) const { return DateFormat::preview(style, QDate::currentDate()); }
    bool startAtLogin() const { return m_loginExists && m_loginEnabled; }
    bool startAtLoginOurs() const { return m_loginOurs; }
    QStringList problems() const { return m_problems; }
    QString dataDir() const { return m_dataDir; }
    bool dataDirFromEnv() const { return !qEnvironmentVariableIsEmpty("LATTIS_DATA"); }
    QString logDir() const;
    QString logFile() const;
    bool verboseLogs() const { return m_verboseFlag || AppLog::verboseActive(m_settings.verboseSince); }
    bool verboseFlag() const { return m_verboseFlag; }
    void setVerboseFlag(bool on);

    Q_INVOKABLE QString setStartFullscreen(bool value);
    Q_INVOKABLE QString setDownloadBarCollapsed(bool value);
    Q_INVOKABLE QString setSystemLocale(bool value);
    Q_INVOKABLE QString setReduceMotion(bool value);
    Q_INVOKABLE QString setRailHidden(bool value);
    Q_INVOKABLE QString setToolbar(bool value);
    Q_INVOKABLE QString setView(const QString &view);
    Q_INVOKABLE QString setDateFormat(const QString &style);
    Q_INVOKABLE QString setNotificationsPlace(const QString &place);
    Q_INVOKABLE QString setGridCoverWidth(int width);
    Q_INVOKABLE QString setGridPanel(bool shown);
    Q_INVOKABLE QString setGridShowTitles(bool shown);
    Q_INVOKABLE QString setClipVolume(double value);
    Q_INVOKABLE QString setCheckForUpdates(bool value);
    Q_INVOKABLE QString setAppMenuEntry(bool value);
    Q_INVOKABLE QString setSkippedUpdate(const QString &version);
    Q_INVOKABLE QString setRailButtonShown(const QString &name, bool shown);
    Q_INVOKABLE QString setRailButtonOrder(const QStringList &order);
    Q_INVOKABLE QString setToolbarButtonShown(const QString &name, bool shown);
    Q_INVOKABLE QString setToolbarButtonOrder(const QStringList &order);
    Q_INVOKABLE QStringList gamePageOrder(const QString &place) const;
    Q_INVOKABLE QString setGamePageShown(const QString &place, const QString &name, bool shown);
    Q_INVOKABLE QString setGamePageOrder(const QString &place, const QStringList &order);
    Q_INVOKABLE QString setRecentPeriod(const QString &period);
    Q_INVOKABLE QString setPlayTimeFormat(const QString &format);
    Q_INVOKABLE QString setShowScreenshots(bool on);
    Q_INVOKABLE QString setShowVideo(bool on);
    Q_INVOKABLE QString setMediaLimit(int limit);
    Q_INVOKABLE QString setFriendsGroup(const QString &name, bool on);
    Q_INVOKABLE QString setChipIconShown(const QString &name, bool shown);
    Q_INVOKABLE QString setSectionCollapsed(const QString &name, bool collapsed);
    Q_INVOKABLE QString setGalleryGroup(const QString &group);
    Q_INVOKABLE QString setGallerySort(const QString &sort);
    Q_INVOKABLE QString setGalleryTileWidth(int width);
    Q_INVOKABLE QString setGallerySectionFolded(const QString &name, bool folded);
    Q_INVOKABLE QString setGalleryCaptions(bool on);
    Q_INVOKABLE QString setOverviewHidden(const QStringList &names);
    Q_INVOKABLE QString setOverviewColumns(const QStringList &left, const QStringList &right);
    Q_INVOKABLE QString setOverviewRows(const QStringList &above, const QStringList &below);
    Q_INVOKABLE QString resetOverviewLayout();
    Q_INVOKABLE QString setOverviewShelf(const QString &shelf);
    Q_INVOKABLE QString setOverviewExpanded(const QString &shelf, bool expanded);
    Q_INVOKABLE QString setNewDays(int days);
    Q_INVOKABLE QString setStartAtLogin(bool on);
    Q_INVOKABLE QString setVerboseLogs(bool on);
    Q_INVOKABLE QString setAppIcon(const QString &choice);
    Q_INVOKABLE void reload();
    void refreshAutostart();
    void setAppIconApplied(const QString &icon, const QString &managedBy);

signals:
    void settingsChanged();
    void systemLocaleChanged();
    void reduceMotionChanged();
    void railHiddenChanged();
    void toolbarChanged();
    void viewChanged();
    void dateFormatChanged();
    void notificationsPlaceChanged();
    void bellPlaceChanged();
    void gridChanged();
    void clipVolumeChanged();
    void railHiddenButtonsChanged();
    void railButtonOrderChanged();
    void toolbarHiddenButtonsChanged();
    void toolbarButtonOrderChanged();
    void gamePageChanged();
    void galleryChanged();
    void overviewChanged();
    void loginChanged();
    void appIconChanged();
    void verboseLogsChanged();

private:
    void load();
    void loadAutostart();
    void applyVerbose();
    QString setGalleryValue(const QString &key, const QString &value, bool isDefault);
    QString setOverviewLists(const QList<std::pair<QString, QStringList>> &lists);
    QString setMediaFlag(const QString &key, bool on);
    QString setFlag(const QString &key, bool value);
    QString finishSave(const QString &error, const QString &source = QStringLiteral("general"));
    QString writeGamePage(const QString &place, const QStringList &order, const QStringList &shown);
    QString setGamePageChoice(const QString &key, const QString &value, const QString &defaultValue);
    QString setGamePageFlag(const QString &key, const QString &place, const QStringList &current, const QString &name,
                            bool on);
    QString settingsFile() const { return m_dataDir + QStringLiteral("/settings.toml"); }

    static inline General *s_instance = nullptr;

    QString m_dataDir;
    bool m_startedFullscreen = false;
    bool m_verboseFlag = false;
    bool m_verboseApplied = false;
    QTimer m_verboseExpiry;
    QString m_missingLibrary;
    GeneralSettings m_settings;
    NotificationPlace::Result m_bellPlace;
    GamePageSettings m_gamePage;
    GallerySettings m_gallery;
    QStringList m_galleryProblems;
    OverviewLayout m_overviewLayout;
    QStringList m_overviewProblems;
    QStringList m_gamePageProblems;
    QStringList m_problems;
    bool m_loginExists = false;
    bool m_loginOurs = false;
    bool m_loginEnabled = true;
    QString m_loginExec;
    QString m_loginIcon;
    QString m_appIconPath;
    QString m_appIconManagedBy;
};
