#include "problemsread.h"
#include "appicon.h"
#include "schemamodel.h"
#include "theme.h"
#include "themeschema.h"

#include <unistd.h>
#include <QColor>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Exercises the settings-window path end to end: setValue() applies live, then persists
// after the debounce into the file of the setting's half (colors or style); resetValue()
// removes the key; switching colors, a style or a theme updates settings.toml. No QML engine
// involved: Theme is plain C++ here.
class ThemeTest : public QObject
{
    Q_OBJECT

private slots:
    void setValueAppliesLiveAndSaves();
    void pendingSaveIsWrittenWhenThemeIsDestroyed();
    void typedHexWithAlphaSavesAsRgba();
    void changedOnlyFiltersToCustomizedSettings();
    void resetsUndoInAnyOrder();
    void resetValueRemovesKey();
    void heroLogoPositionAcceptsCenterSides();
    void heroScrimSettings();
    void radiusTiersDriveMembers();
    void perElementRadiusWinsOverTier();
    void radiusTierLinksHold();
    void migrateLayoutRadiusToMedium();
    void migrateLayoutRadiusSmallToSmall();
    void migrateReferenceValue();
    void migrationIdempotent();
    void migrationSkipsExistingNewKey();
    void createColorsAndStyleSwitchTheActiveOnes();
    void failedWritesStayInProblems();
    void brokenSettingsGoToProblems();
    void onlyAThemeFileThatDoesNotParseLightsTheDot();
    void newNamesAreChecked();
    void aLongChainOfColorsLoads();
    void nanIsRefused();
    void saveThemeNamesTheActivePair();
    void halfModelsListOnlyTheirOwnSettings();
    void customizeModelListsBothHalves();
    void customizeSectionsStayInSchemaOrderUnderFilters();
    void followersAcceptTheirTargetsRange();
    void deletedSettingsAreUnknownKeys();
    void subHeadingsGroupSettingsIntoCards();
    void previewReadsAnotherTheme();
    void previewCarriesThePopupFields();
    void dogColorsResolveReferences();
    void brokenColorsGiveEmbersDog();
    void themePopupSettingsHaveTheirDefaults();
    void appIconPickerSettingsHaveTheirDefaults();
    void styleDescriptions();
    void styleSummaryListsWhatDiffers();
    void builtInsResolveWithoutProblems();
    void builtInStylesDifferWhereDecided();
    void eachHalfLoadsItsOwnSettings();
    void legacyGamePageKeysAreCollected();
    void wrongHalfIsReportedAndIgnored();
    void firstEditOfABuiltInWritesItsLayer();
    void userFileLayersOnBuiltInOfTheSameName();
    void builtInsExtendTheOriginalBuiltIn();
    void editsRouteByHalf();
    void switchingTheStyleStartsANewSession();
    void resetToBuiltInRemovesTheLayer();
    void openingAnUneditedBuiltInWritesTheHeaderFirst();
    void activeThemeIsEmptyWhenThePairMatchesNone();
    void missingFileFallsBackToBuiltIn();
    void newFilesReload();
    void extendsLoopIsReported();
    void syntaxErrorKeepsTheCurrentTheme();
    void misplacedKeysAndSectionsAreReported();
    void deletingRefusesBuiltInsAndUnknownNames();
    void usedByListsThemesAndExtendingFiles();
    void deletingTheActiveColorsSwitchesToEmber();
    void deletingAThemeLeavesItsHalves();
    void renamingColorsRepointsWhatNamesThem();
    void renamingRefusesBuiltInsAndTakenNames();
    void aFailingTrashKeepsTheFile();
    void referenceFilesAreWritten();
    void gradientEndDefaultsMatchStart();
    void gradientEndFollowsStartOverride();
    void layoutDirectionPropagates();
    void unknownDirectionFallsBack();
    void gradientEndSchemaIntegrity();
    void paletteEndCascades();
    void onboardingNewKeysResolveInDefault();
    void cardBackgroundFollowsSurface();
    void downloadBarResolvesInDefault();
    void motionDefaultsAndRanges();
    void schemaModelRows();
    void schemaModelFilter();
    void schemaModelLinks();
    void rowMenuDescribesEachItem();
    void rowMenuWrites();
    void schemaModelGroups();
    void schemaModelKeepsEditedFollowers();
    void unknownSettingsCanBeDeletedAndPutBack();
    void removedSettingsAreSaidToBeRemoved();
    void aFailedDeletionIsReportedAndLeavesTheFile();
    void schemaModelFilterCombinations();

private:
    QString writeDataDir(QTemporaryDir &dir);
    static void write(const QString &path, const QByteArray &content);
    static QString read(const QString &path);
    // Colors and a style that are empty files named after no built-in: the schema defaults.
    static void usePlainDefaults(const QString &dataDir);
};

QString ThemeTest::writeDataDir(QTemporaryDir &dir)
{
    const QString path = dir.path();
    QDir().mkpath(path + "/themes");
    return path;
}

void ThemeTest::write(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QString ThemeTest::read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void ThemeTest::usePlainDefaults(const QString &dataDir)
{
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Plain\"\nstyle = \"Plain\"\n");
    write(dataDir + "/themes/colors/Plain.toml", "");
    write(dataDir + "/themes/styles/Plain.toml", "");
}

void ThemeTest::heroLogoPositionAcceptsCenterSides()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));

    for (const char *position : {"center_left", "center_right"}) {
        theme.setValue("hero", "logo_position", QString::fromLatin1(position));
        QCOMPARE(theme.resolvedValue("hero", "logo_position").toString(), QString::fromLatin1(position));
    }
}

void ThemeTest::heroScrimSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));

    QCOMPARE(theme.resolvedValue("hero", "scrim_style").toString(), QStringLiteral("shadow"));
    QCOMPARE(theme.resolvedValue("hero", "scrim_side").toString(), QStringLiteral("auto"));
    QCOMPARE(theme.resolvedValue("hero", "shadow_size").toInt(), 48);
    QCOMPARE(theme.resolvedValue("hero", "shadow_offset").toInt(), 0);
    for (const char *side : {"auto", "top", "bottom", "left", "right", "full"}) {
        theme.setValue("hero", "scrim_side", QString::fromLatin1(side));
        QCOMPARE(theme.resolvedValue("hero", "scrim_side").toString(), QString::fromLatin1(side));
    }
    theme.setValue("hero", "scrim_style", QStringLiteral("gradient"));
    QCOMPARE(theme.resolvedValue("hero", "scrim_style").toString(), QStringLiteral("gradient"));
    theme.setValue("hero", "shadow_offset", -12);
    QCOMPARE(theme.resolvedValue("hero", "shadow_offset").toInt(), -12);
}

void ThemeTest::setValueAppliesLiveAndSaves()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QCOMPARE(theme.activeTheme(), QStringLiteral("Ember"));

    theme.setValue("palette", "accent", QColor("#ff0000"));

    // Applied immediately, before any save.
    auto *palette = theme.property("palette").value<QObject *>();
    QVERIFY(palette);
    QCOMPARE(palette->property("accent").value<QColor>(), QColor("#ff0000"));
    QCOMPARE(theme.isCustomized("palette", "accent"), true);

    // Debounced save (400ms); wait for it rather than for a fixed sleep.
    QTest::qWait(700);

    const QString contents = read(dataDir + "/themes/colors/Ember.toml");
    QVERIFY2(contents.contains("accent = \"#ff0000\""), qPrintable(contents));
    QVERIFY(!QFile::exists(dataDir + "/themes/styles/Soft.toml"));
}

void ThemeTest::pendingSaveIsWrittenWhenThemeIsDestroyed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    {
        Theme theme(dataDir);
        theme.setValue("palette", "accent", QColor("#00ff00"));
        QTest::qWait(100); // under the 400 ms debounce
        QVERIFY(!read(dataDir + "/themes/colors/Ember.toml").contains("#00ff00"));
    }
    const QString contents = read(dataDir + "/themes/colors/Ember.toml");
    QVERIFY2(contents.contains("accent = \"#00ff00\""), qPrintable(contents));
}

// The settings window passes typed text through as-is. "#rrggbbaa" must be saved in that
// order; QColor on its own would read 8 digits as #aarrggbb.
void ThemeTest::typedHexWithAlphaSavesAsRgba()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.setValue("palette", "surface", QStringLiteral("#10101080"));
    theme.setValue("tags", "palette", QVariantList{QColor("#c0392b"), QStringLiteral("#20304080")});

    auto *palette = theme.property("palette").value<QObject *>();
    QCOMPARE(palette->property("surface").value<QColor>(), QColor(0x10, 0x10, 0x10, 0x80));

    QTest::qWait(700);

    const QString contents = read(dataDir + "/themes/colors/Ember.toml");
    QVERIFY2(contents.contains("surface = \"#10101080\""), qPrintable(contents));
    QVERIFY2(contents.contains("palette = [\"#c0392b\", \"#20304080\"]"), qPrintable(contents));
}

void ThemeTest::changedOnlyFiltersToCustomizedSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.styleSchema());
    auto *colorsModel = qobject_cast<ThemeSettingsModel *>(theme.colorsSchema());
    QVERIFY(model);
    QCOMPARE(model->changedCount(), 0);

    model->setChangedOnly(true);
    QCOMPARE(model->rowCount(), 0);

    theme.setValue("radius", "medium", 30);
    QCOMPARE(model->changedCount(), 1);
    QCOMPARE(colorsModel->changedCount(), 0); // counted per half
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->data(model->index(0), ThemeSettingsModel::KeyRole).toString(), QStringLiteral("medium"));

    // Editing a row that's already shown must not reset the model (that would close an
    // open color picker mid-drag).
    QSignalSpy resets(model, &QAbstractItemModel::modelReset);
    theme.setValue("radius", "medium", 31);
    QCOMPARE(resets.count(), 0);

    // Rows come and go without a reset, so the list keeps its scroll position.
    theme.setValue("radius", "large", 30);
    QCOMPARE(model->rowCount(), 2);
    theme.resetValue("radius", "medium");
    QCOMPARE(model->rowCount(), 1);
    QCOMPARE(model->data(model->index(0), ThemeSettingsModel::KeyRole).toString(), QStringLiteral("large"));
    theme.resetValue("radius", "large");
    QCOMPARE(model->changedCount(), 0);
    QCOMPARE(model->rowCount(), 0);
    QCOMPARE(resets.count(), 0);

    model->setChangedOnly(false);
    QVERIFY(model->rowCount() > 100);

    colorsModel->setFilterText(QStringLiteral("icon_button.badge"));
    QCOMPARE(colorsModel->rowCount(), 2);
    QCOMPARE(colorsModel->data(colorsModel->index(0), ThemeSettingsModel::KeyRole).toString(), QStringLiteral("badge"));
    QCOMPARE(colorsModel->data(colorsModel->index(1), ThemeSettingsModel::KeyRole).toString(),
             QStringLiteral("badge_border"));
    colorsModel->setFilterText(QStringLiteral("icon button badge"));
    QCOMPARE(colorsModel->rowCount(), 2);
    colorsModel->setFilterText({});
}

void ThemeTest::resetsUndoInAnyOrder()
{
    QTemporaryDir dir;
    Theme theme(writeDataDir(dir));
    theme.setValue("radius", "medium", 3);
    theme.setValue("radius", "large", 5);
    QTest::qWait(700);

    const quint64 older = theme.nextResetToken();
    theme.resetValue("radius", "medium");
    const quint64 newer = theme.nextResetToken();
    theme.resetValue("radius", "large");

    QCOMPARE(theme.undoReset(older), QString());
    QCOMPARE(theme.undoReset(newer), QString());
    QVERIFY(!theme.undoReset(older).isEmpty());
}

void ThemeTest::resetValueRemovesKey()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.setValue("radius", "medium", 30);
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/styles/Soft.toml").contains("medium = 30"));

    theme.resetValue("radius", "medium");
    QCOMPARE(theme.isCustomized("radius", "medium"), false);
    QVERIFY(!read(dataDir + "/themes/styles/Soft.toml").contains("medium = 30"));
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 8); // Soft's own
}

// New colors or a style extend the one they're based on and become the active one.
void ThemeTest::createColorsAndStyleSwitchTheActiveOnes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QVERIFY(theme.createColors("nightly", "Mythos"));
    QCOMPARE(theme.activeColors(), QStringLiteral("nightly"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Soft"));
    QCOMPARE(theme.activeTheme(), QString());
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#04a5ff"));
    QVERIFY(read(dataDir + "/themes/colors/nightly.toml").contains("extends = \"Mythos\""));
    QVERIFY(!QFile::exists(dataDir + "/themes/styles/nightly.toml"));

    QVERIFY(theme.createStyle("boxy", "Sharp"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("boxy"));
    QCOMPARE(theme.activeColors(), QStringLiteral("nightly"));
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 0);
    const QString settings = read(dataDir + "/settings.toml");
    QVERIFY2(settings.contains("colors = \"nightly\""), qPrintable(settings));
    QVERIFY2(settings.contains("style = \"boxy\""), qPrintable(settings));

    // Empty `basedOn` means the one in use.
    QVERIFY(theme.createStyle("boxier", ""));
    QVERIFY(read(dataDir + "/themes/styles/boxier.toml").contains("extends = \"boxy\""));
}

void ThemeTest::newNamesAreChecked()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Taken.toml", "");

    Theme theme(dataDir);
    for (const QString kind : {"colors", "style"}) {
        QCOMPARE(theme.nameError(kind, "Fresh name"), QString());
        QVERIFY(!theme.nameError(kind, "").isEmpty());
        QVERIFY(!theme.nameError(kind, "  ").isEmpty());
        QVERIFY(!theme.nameError(kind, "a/b").isEmpty());
        QVERIFY(!theme.nameError(kind, "reference").isEmpty());
    }
    // Built-ins and names in use are refused, each half on its own.
    QVERIFY(!theme.nameError("colors", "Ember").isEmpty());
    QVERIFY(!theme.nameError("style", "Soft").isEmpty());
    QVERIFY(!theme.nameError("colors", "Taken").isEmpty());
    QVERIFY(theme.nameError("style", "Taken").isEmpty());
    QVERIFY(theme.nameError("style", "Ember").isEmpty());

    // A name is a file name the user can see: no control character, no leading dot, no more than 200 bytes.
    for (const QString kind : {"colors", "style"}) {
        QVERIFY(!theme.nameError(kind, "a\nb").isEmpty());
        QVERIFY(!theme.nameError(kind, QStringLiteral("a\u0007b")).isEmpty());
        QVERIFY(!theme.nameError(kind, ".mine").isEmpty());
        QVERIFY(!theme.nameError(kind, QString(300, QLatin1Char('n'))).isEmpty());
        QVERIFY(!theme.nameError(kind, QString(101, QChar(0x00e9))).isEmpty());
        QCOMPARE(theme.nameError(kind, QString(200, QLatin1Char('n'))), QString());
        QCOMPARE(theme.nameError(kind, "  padded  "), QString());
    }
    QVERIFY(!theme.createColors("a\nb", "Ember"));
    QVERIFY(!theme.createColors(".mine", "Ember"));
    QVERIFY(!theme.createColors(QString(300, QLatin1Char('n')), "Ember"));
    QVERIFY(!theme.createStyle("a\nb", "Soft"));
    QVERIFY(!theme.saveTheme("a\nb"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Ember"));

    QVERIFY(!theme.createColors("Ember", "Ember"));
    QVERIFY(!theme.createColors("reference", "Ember"));
    QVERIFY(!theme.createColors("Taken", "Ember"));
    QVERIFY(!theme.createStyle("a/b", "Soft"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Ember"));
}

// A theme is a name for the active pair; saving over a theme of the user's needs the caller to have asked.
void ThemeTest::saveThemeNamesTheActivePair()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.setStyle("Sharp");
    QCOMPARE(theme.activeTheme(), QString());

    QVERIFY(!theme.themeExists("Angular"));
    QVERIFY(theme.nameError("theme", "Angular").isEmpty());
    QVERIFY(theme.saveTheme("Angular"));
    QCOMPARE(read(dataDir + "/themes/Angular.toml"), QStringLiteral("colors = \"Ember\"\nstyle = \"Sharp\"\n"));
    QVERIFY(theme.themeExists("Angular"));
    QVERIFY(theme.availableThemes().contains("Angular"));
    QCOMPARE(theme.activeTheme(), QStringLiteral("Angular"));

    // It exists now: replacing it is refused unless asked for, and then it names the new pair.
    theme.setStyle("Round");
    QVERIFY(theme.themeExists("Angular"));
    QVERIFY(!theme.saveTheme("Angular"));
    QVERIFY(read(dataDir + "/themes/Angular.toml").contains("Sharp"));
    QVERIFY(theme.saveTheme("Angular", true));
    QVERIFY(read(dataDir + "/themes/Angular.toml").contains("Round"));

    // Built-in themes can't be replaced, and the name rules hold.
    QVERIFY(!theme.nameError("theme", "Ember").isEmpty());
    QVERIFY(!theme.saveTheme("Ember", true));
    QVERIFY(!theme.saveTheme("reference"));
    QVERIFY(!theme.saveTheme("a/b"));
    QVERIFY(!QFile::exists(dataDir + "/themes/Ember.toml"));
}

// The setup's theme cards: another theme's colors, read without switching to it.
void ThemeTest::previewReadsAnotherTheme()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/mine.toml", "colors = \"mine\"\nstyle = \"Soft\"\n");
    write(dataDir + "/themes/colors/mine.toml", "[palette]\nsurface = \"#202020\"\naccent = \"#d0bcff\"\n");

    Theme theme(dataDir);
    theme.setValue("palette", "accent", QColor("#ff0000"));
    const QStringList problems = theme.problems();

    const QVariantMap own = theme.preview("mine", "Soft");
    QCOMPARE(own.value("surface").value<QColor>(), QColor("#202020"));
    QCOMPARE(own.value("accent").value<QColor>(), QColor("#d0bcff"));
    QCOMPARE(own.value("background").value<QColor>(), QColor("#050505"));
    QVERIFY(own.value("rail").value<QColor>().isValid());
    QCOMPARE(own.value("launch").value<QColor>(), QColor("#d0bcff"));

    QCOMPARE(theme.preview("Mythos", "Soft").value("accent").value<QColor>(), QColor("#04a5ff"));

    // The pair is any colors with any style: Ember's colors with Sharp's corners.
    const QVariantMap sharp = theme.preview("Ember", "Sharp");
    QCOMPARE(sharp.value("accent").value<QColor>(), QColor("#e15f24"));
    for (const QString tier : {"large", "medium", "small", "tiny"})
        QCOMPARE(sharp.value("radius").toMap().value(tier).toInt(), 0);
    QCOMPARE(sharp.value("searchRadius").toInt(), 0);
    QCOMPARE(theme.preview("Ember", "Soft").value("radius").toMap().value("medium").toInt(), 8);

    QCOMPARE(theme.themePair("mine").value("colors").toString(), QStringLiteral("mine"));
    QCOMPARE(theme.themePair("Steam").value("style").toString(), QStringLiteral("Steam"));
    QVERIFY(theme.themePair("missing").isEmpty());

    // The active theme and its unsaved edit are untouched.
    QCOMPARE(theme.activeTheme(), QStringLiteral("Ember"));
    auto *palette = theme.property("palette").value<QObject *>();
    QCOMPARE(palette->property("accent").value<QColor>(), QColor("#ff0000"));
    const QColor surfaceAfterPreviews = theme.resolvedValue("palette", "surface").value<QColor>();
    QCOMPARE(surfaceAfterPreviews, theme.preview("Ember", "Soft").value("surface").value<QColor>());
    QCOMPARE(theme.problems(), problems);
}

// What the theme popup draws for a pair: launch states, and the style's corners, borders and rail.
void ThemeTest::dogColorsResolveReferences()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/mine.toml",
          "extends = \"Ember\"\n[palette]\naccent = \"#123456\"\n"
          "[rail]\ndog_background = \"@palette.accent\"\ndog_coat = \"@rail.dog_details\"\ndog_details = \"#abcdef\"\n");

    Theme theme(dataDir);
    const QString active = theme.activeColors();
    const QVariantMap mine = theme.dogColors("mine");
    QCOMPARE(mine.value("background").value<QColor>(), QColor("#123456"));
    QCOMPARE(mine.value("coat").value<QColor>(), QColor("#abcdef"));
    QCOMPARE(mine.value("details").value<QColor>(), QColor("#abcdef"));
    QCOMPARE(mine.value("coatEnd").value<QColor>(), QColor("#e9cdb8"));

    // Moss points its background at the launch button's.
    const QVariantMap moss = theme.dogColors("Moss");
    QCOMPARE(moss.value("background").value<QColor>(), QColor("#78b922"));
    QCOMPARE(moss.value("backgroundEnd").value<QColor>(), QColor("#49b018"));
    QCOMPARE(moss.value("details").value<QColor>(), QColor("#207e7c"));

    QCOMPARE(theme.activeColors(), active);
    QCOMPARE(theme.resolvedValue("rail", "dog_details").value<QColor>(), QColor("#2b3a5a"));
}

void ThemeTest::brokenColorsGiveEmbersDog()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/broken.toml", "[rail\ndog_coat = \"#000000\"\n");

    Theme theme(dataDir);
    const QStringList problems = theme.problems();
    const auto same = [](const AppIcon::Colors &a, const AppIcon::Colors &b) {
        return a.background == b.background && a.backgroundEnd == b.backgroundEnd && a.coat == b.coat
               && a.coatEnd == b.coatEnd && a.details == b.details;
    };
    // AppIcon's own Ember colors are the built-in theme's.
    QVERIFY(same(AppIcon::fromMap(theme.dogColors("Ember")), AppIcon::ember()));
    QVERIFY(same(AppIcon::fromMap(theme.dogColors("broken")), AppIcon::ember()));
    QVERIFY(same(AppIcon::fromMap(theme.dogColors("gone")), AppIcon::ember()));
    QVERIFY(same(AppIcon::fromMap({}), AppIcon::ember()));
    QCOMPARE(theme.problems(), problems);
}

void ThemeTest::previewCarriesThePopupFields()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    Theme theme(dataDir);

    const QVariantMap soft = theme.preview("Ember", "Soft");
    QVERIFY(soft.value("launchRunning").value<QColor>().isValid());
    QVERIFY(soft.value("launchInstall").value<QColor>().isValid());
    QCOMPARE(soft.value("launchInstall").value<QColor>(), theme.resolvedValue("launch_button", "install_background").value<QColor>());
    QCOMPARE(soft.value("railBorderWidth").toInt(), 1);
    QCOMPARE(soft.value("searchRadius").toInt(), 8);
    QCOMPARE(soft.value("launchRadius").toInt(), 8);
    QCOMPARE(soft.value("launchBorderWidth").toInt(), 0);
    QCOMPARE(soft.value("launchLabel").toString(), QStringLiteral("Launch"));
    QCOMPARE(soft.value("railContainer").toBool(), true);
    QCOMPARE(soft.value("railContainerRadius").toInt(), 12);
    QCOMPARE(soft.value("railButtonRadius").toInt(), 8);

    const QVariantMap steam = theme.preview("Steam", "Steam");
    QCOMPARE(steam.value("railBorderWidth").toInt(), 1);
    QCOMPARE(steam.value("searchBorderWidth").toInt(), 0);
    QCOMPARE(steam.value("launchLabel").toString(), QStringLiteral("▶  PLAY"));
    QCOMPARE(steam.value("launchRunning").value<QColor>(), theme.preview("Steam", "Soft").value("launchRunning").value<QColor>());

    // A missing half falls back like the loader does.
    const QVariantMap missing = theme.preview("Ember", "NoSuchStyle");
    QCOMPARE(missing.value("launchLabel").toString(), QStringLiteral("Launch"));
    QCOMPARE(missing.value("searchRadius").toInt(), 8);
    QVERIFY(missing.value("launchRunning").value<QColor>().isValid());
}

void ThemeTest::themePopupSettingsHaveTheirDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));

    const auto number = [&](const char *key) { return theme.resolvedValue("settings_window", key).toInt(); };
    QCOMPARE(number("theme_popup_width"), 720);
    QCOMPARE(number("theme_popup_list_height"), 420);
    QCOMPARE(number("theme_popup_padding"), 10);
    QCOMPARE(number("theme_popup_column_spacing"), 10);
    QCOMPARE(number("theme_popup_row_spacing"), 3);
    QCOMPARE(number("theme_popup_row_radius"), theme.resolvedValue("radius", "small").toInt());
    QCOMPARE(number("theme_popup_selected_border_width"), 1);
    QCOMPARE(number("theme_popup_swatch_size"), 16);
    QCOMPARE(number("theme_popup_swatch_spacing"), 4);
    QCOMPARE(number("theme_popup_button_height"), theme.resolvedValue("controls", "footer_button_height").toInt());
    QCOMPARE(number("theme_popup_fade_height"), 18);
    QCOMPARE(number("theme_popup_header_font_size"), 11);
    QCOMPARE(number("theme_popup_description_font_size"), theme.resolvedValue("font", "small_size").toInt());
    QCOMPARE(number("theme_popup_scene_height"), 30);
    QCOMPARE(number("theme_popup_scene_padding"), 8);

    const auto color = [&](const char *key) { return theme.resolvedValue("settings_window", key).value<QColor>(); };
    QCOMPARE(color("theme_popup_selected_background"), theme.resolvedValue("palette", "selected_overlay").value<QColor>());
    QCOMPARE(color("theme_popup_selected_border"), theme.resolvedValue("palette", "accent").value<QColor>());
    QCOMPARE(color("theme_popup_header_color"), theme.resolvedValue("palette", "text_muted").value<QColor>());
    QCOMPARE(color("theme_popup_scene_background"), theme.resolvedValue("palette", "background").value<QColor>());
}

void ThemeTest::appIconPickerSettingsHaveTheirDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));

    const auto number = [&](const char *key) { return theme.resolvedValue("settings_window", key).toInt(); };
    QCOMPARE(number("app_icon_field_width"), 170);
    QCOMPARE(number("app_icon_field_icon_size"), 20);
    QCOMPARE(number("app_icon_columns"), 5);
    QCOMPARE(number("app_icon_max_rows"), 4);
    QCOMPARE(number("app_icon_padding"), theme.resolvedValue("layout", "spacing").toInt());
    QCOMPARE(number("app_icon_spacing"), theme.resolvedValue("layout", "spacing_small").toInt());
    QCOMPARE(number("app_icon_tile_width"), 96);
    QCOMPARE(number("app_icon_tile_icon_size"), 48);
    QCOMPARE(number("app_icon_tile_padding_top"), 10);
    QCOMPARE(number("app_icon_tile_spacing"), 6);
    QCOMPARE(number("app_icon_tile_radius"), theme.resolvedValue("radius", "small").toInt());
    QCOMPARE(number("app_icon_name_font_size"), theme.resolvedValue("font", "size").toInt());
    QCOMPARE(number("app_icon_selected_border_width"), theme.resolvedValue("layout", "hairline_width").toInt());

    const auto color = [&](const char *key) { return theme.resolvedValue("settings_window", key).value<QColor>(); };
    QCOMPARE(color("app_icon_selected_border"), theme.resolvedValue("palette", "accent").value<QColor>());
    QCOMPARE(color("app_icon_tile_hover"), QColor(0xff, 0xff, 0xff, 0x0f));
}

void ThemeTest::styleDescriptions()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/styles/Sharp.toml", "[radius]\ntiny = 1\n");
    write(dataDir + "/themes/styles/long.toml", "extends = \"Soft\"\ndescription = \"" + QByteArray(60, 'x') + "\"\n");
    write(dataDir + "/themes/styles/bare.toml", "extends = \"Soft\"\n");

    Theme theme(dataDir);
    QCOMPARE(theme.styleDescription("Sharp"), QStringLiteral("Square corners, rounded tags and chips"));
    QVERIFY(!theme.styleDescription("Soft").isEmpty());
    QCOMPARE(theme.styleDescription("bare"), QString());
    QCOMPARE(theme.styleDescription("missing"), QString());

    // A hand-edited value that is too long is elided.
    const QString elided = theme.styleDescription("long");
    QCOMPARE(elided.size(), 48);
    QVERIFY(elided.endsWith(QChar(0x2026)));

    // `description` is a key of the file, not an unknown section.
    theme.setStyle("long");
    for (const QString &problem : theme.problems())
        QVERIFY2(!problem.contains("description"), qPrintable(problem));

    QVERIFY(theme.createStyle("boxy", "Sharp", "  Boxes   all\nround "));
    QCOMPARE(theme.styleDescription("boxy"), QStringLiteral("Boxes all round"));
    QVERIFY(read(dataDir + "/themes/styles/boxy.toml").contains("description = \"Boxes all round\""));
    QVERIFY(theme.createStyle("capped", "Soft", QString(60, QLatin1Char('y'))));
    QCOMPARE(theme.styleDescription("capped").size(), 48);
    QVERIFY(theme.createStyle("plain", "Soft", ""));
    QVERIFY(!read(dataDir + "/themes/styles/plain.toml").contains("description"));

    QVERIFY(theme.setStyleDescription("plain", "Changed"));
    QCOMPARE(theme.styleDescription("plain"), QStringLiteral("Changed"));
    QVERIFY(theme.setStyleDescription("plain", "Again"));
    QCOMPARE(theme.styleDescription("plain"), QStringLiteral("Again"));
    QVERIFY(theme.setStyleDescription("plain", ""));
    QVERIFY(!read(dataDir + "/themes/styles/plain.toml").contains("description"));
    QVERIFY(!theme.setStyleDescription("Soft", "Mine"));
    QVERIFY(!theme.setStyleDescription("missing", "Mine"));
}

// The line a style without a description gets in the theme popup.
void ThemeTest::styleSummaryListsWhatDiffers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/styles/plain.toml", "extends = \"Soft\"\n");
    write(dataDir + "/themes/styles/bare.toml",
          "extends = \"Soft\"\n[layout]\nborder_width = 0\n[rail]\ncontainer = false\n"
          "[launch_button]\nlabel = \"Play\"\n[motion]\nfast = 90\nnormal = 150\nslow = 400\n");
    write(dataDir + "/themes/styles/child.toml", "extends = \"bare\"\n[radius]\nlarge = 1\n");
    write(dataDir + "/themes/styles/one.toml", "extends = \"Soft\"\n[motion]\nfast = 90\n");

    Theme theme(dataDir);
    QCOMPARE(theme.styleSummary("plain"), QStringLiteral("Radius 12 · 8 · 6 · 4"));
    QCOMPARE(theme.styleSummary("bare"),
             QStringLiteral("Radius 12 · 8 · 6 · 4 · no borders · no rail panel · Play · +2 other changes"));
    QCOMPARE(theme.styleSummary("child"),
             QStringLiteral("Radius 1 · 8 · 6 · 4 · no borders · no rail panel · Play · +2 other changes"));
    QCOMPARE(theme.styleSummary("one"), QStringLiteral("Radius 12 · 8 · 6 · 4 · +1 other change"));
    QVERIFY(theme.styleSummary("Steam").contains("▶  PLAY"));
    QVERIFY(theme.styleSummary("missing").startsWith("Radius 12"));

    // Reading a style changes nothing of the active theme.
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 12);
    QCOMPARE(theme.activeStyle(), QStringLiteral("Soft"));
}

// Every built-in pair loads, and nothing needs a font or a layout the other half doesn't give.
void ThemeTest::builtInsResolveWithoutProblems()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QCOMPARE(theme.activeColors(), QStringLiteral("Ember"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Soft"));
    QCOMPARE(theme.activeTheme(), QStringLiteral("Ember"));
    QCOMPARE(theme.availableThemes(), QStringList({"Ember", "Moss", "Mythos", "Steam", "Catppuccin", "Gruvbox", "Rose Pine", "Nord"}));
    QCOMPARE(theme.availableColors(), QStringList({"Ember", "Moss", "Mythos", "Steam", "Catppuccin", "Gruvbox", "Rose Pine", "Nord"}));
    QCOMPARE(theme.availableStyles(), QStringList({"Sharp", "Soft", "Round", "Steam"}));
    QCOMPARE(theme.builtInThemes(), theme.availableThemes());
    QVERIFY(theme.problems().isEmpty());

    for (const QString &name : theme.builtInThemes()) {
        theme.setTheme(name);
        QCOMPARE(theme.activeTheme(), name);
        QVERIFY2(theme.problems().isEmpty(), qPrintable(name + ": " + theme.problems().join('\n')));
    }
    for (const QString &style : theme.builtInStyles()) {
        theme.setStyle(style);
        QCOMPARE(theme.activeStyle(), style);
        QVERIFY2(theme.problems().isEmpty(), qPrintable(style + ": " + theme.problems().join('\n')));
    }
    for (const QString &colors : theme.builtInColors()) {
        theme.setColors(colors);
        QVERIFY2(theme.problems().isEmpty(), qPrintable(colors + ": " + theme.problems().join('\n')));
    }
}

void ThemeTest::builtInStylesDifferWhereDecided()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    const auto radii = [&] {
        return QList<int>{theme.resolvedValue("radius", "large").toInt(), theme.resolvedValue("radius", "medium").toInt(),
                          theme.resolvedValue("radius", "small").toInt(), theme.resolvedValue("radius", "tiny").toInt()};
    };

    QCOMPARE(radii(), (QList<int>{12, 8, 6, 4})); // Soft
    QCOMPARE(theme.resolvedValue("layout", "border_width").toInt(), 1);
    QCOMPARE(theme.resolvedValue("launch_button", "hover_brightness").toDouble(), 1.1);
    QCOMPARE(theme.resolvedValue("launch_button", "gradient_direction").toString(), QStringLiteral("down"));
    QCOMPARE(theme.resolvedValue("settings_window", "window_border_radius").toInt(), 12);
    QCOMPARE(theme.resolvedValue("font", "family").toString(), QStringLiteral("Inter"));
    QCOMPARE(theme.resolvedValue("list", "width").toInt(), 400);

    theme.setStyle("Round");
    QCOMPARE(radii(), (QList<int>{16, 12, 8, 4}));
    QCOMPARE(theme.resolvedValue("list", "width").toInt(), 400);

    theme.setStyle("Sharp");
    QCOMPARE(radii(), (QList<int>{0, 0, 0, 0}));
    QCOMPARE(theme.resolvedValue("hero", "radius").toInt(), 0);
    QCOMPARE(theme.resolvedValue("controls", "checkbox_radius").toInt(), 0);
    // The kept corners.
    QCOMPARE(theme.resolvedValue("tags", "radius").toInt(), 6);
    QCOMPARE(theme.resolvedValue("settings_window", "source_tag_radius").toInt(), 6);
    QCOMPARE(theme.resolvedValue("settings_window", "key_chip_radius").toInt(), 6);
    QCOMPARE(theme.resolvedValue("filters", "chip_radius").toInt(), 12);
    QCOMPARE(theme.resolvedValue("list", "icon_radius").toInt(), 4);
    QCOMPARE(theme.resolvedValue("list", "width").toInt(), 400);

    theme.setStyle("Steam");
    QCOMPARE(radii(), (QList<int>{4, 2, 0, 2}));
    QCOMPARE(theme.resolvedValue("launch_button", "label").toString(), QString::fromUtf8("▶  PLAY"));
    QCOMPARE(theme.resolvedValue("settings_window", "window_border_radius").toInt(), 4);
    QCOMPARE(theme.resolvedValue("settings_window", "window_border_width").toInt(), 0);
    QCOMPARE(theme.resolvedValue("rail", "border_width").toInt(), 1);
}

void ThemeTest::eachHalfLoadsItsOwnSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Dusk\"\nstyle = \"Boxy\"\n");
    write(dataDir + "/themes/colors/Dusk.toml", "[palette]\naccent = \"#112233\"\nmoss = \"#223311\"\n");
    write(dataDir + "/themes/styles/Boxy.toml", "[radius]\nlarge = 3\n[layout]\ngradient_direction = \"right\"\n");

    Theme theme(dataDir);
    QVERIFY2(theme.problems().isEmpty(), qPrintable(theme.problems().join('\n')));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#112233"));
    auto *palette = theme.property("palette").value<QObject *>();
    QCOMPARE(palette->property("moss").value<QColor>(), QColor("#223311")); // a custom color
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 3);
    QCOMPARE(theme.resolvedValue("layout", "gradient_direction").toString(), QStringLiteral("right"));
    QCOMPARE(theme.sourceLabel("palette", "accent"), QStringLiteral("Dusk.toml (colors)"));
    QCOMPARE(theme.sourceLabel("radius", "large"), QStringLiteral("Boxy.toml (style)"));
    QCOMPARE(theme.sourceLabel("radius", "medium"), QStringLiteral("default"));
    QCOMPARE(theme.activeFile("palette", "accent"), QStringLiteral("Dusk.toml"));
    QCOMPARE(theme.activeFile("radius", "large"), QStringLiteral("Boxy.toml"));
}

// The details keys that became [game_page] settings are collected from the active style and what it
// extends (the child wins), and still reported as unknown.
void ThemeTest::legacyGamePageKeysAreCollected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Ember\"\nstyle = \"Boxy\"\n");
    write(dataDir + "/themes/styles/Parent.toml",
          "[details]\nstats = [\"play_time\"]\nshow_tags = false\nshow_description = true\n");
    write(dataDir + "/themes/styles/Boxy.toml",
          "extends = \"Parent\"\n[details]\nstats = [\"last_played\", \"play_time\"]\nspacing = 10\n");

    Theme theme(dataDir);
    const QVariantMap legacy = theme.legacyGamePage();
    QCOMPARE(legacy.size(), 3);
    QCOMPARE(legacy.value("stats").toStringList(), (QStringList{"last_played", "play_time"}));
    QCOMPARE(legacy.value("show_tags").toBool(), false);
    QCOMPARE(legacy.value("show_description").toBool(), true);
    QVERIFY(theme.problems().join('\n').contains(QStringLiteral("unknown setting details.stats")));

    // A style that sets none gives nothing.
    write(dataDir + "/themes/styles/Boxy.toml", "[details]\nspacing = 10\n");
    Theme plain(dataDir);
    QVERIFY(plain.legacyGamePage().isEmpty());
}

// A radius in a colors file (or a color in a style file) is reported, with the folder it
// belongs in, and not applied.
void ThemeTest::wrongHalfIsReportedAndIgnored()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Dusk\"\nstyle = \"Boxy\"\n");
    write(dataDir + "/themes/colors/Dusk.toml", "[palette]\naccent = \"#112233\"\n[radius]\nlarge = 3\n");
    write(dataDir + "/themes/styles/Boxy.toml", "[palette]\nsurface = \"#202020\"\nmoss = \"#223311\"\n[radius]\nmedium = 5\n");

    Theme theme(dataDir);
    const QString problems = theme.problems().join('\n');
    QVERIFY2(problems.contains("radius.large belongs to a theme's style, not its colors; put it in themes/styles/"),
             qPrintable(problems));
    QVERIFY2(problems.contains("palette.surface belongs to a theme's colors, not its style; put it in themes/colors/"),
             qPrintable(problems));
    QVERIFY2(problems.contains("palette.moss belongs to a theme's colors"), qPrintable(problems));

    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 12); // the schema default
    QCOMPARE(theme.resolvedValue("palette", "surface").value<QColor>(), QColor("#101010"));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#112233"));
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 5);
    auto *palette = theme.property("palette").value<QObject *>();
    QVERIFY(!palette->property("moss").isValid());
}

// Built-ins aren't copied: the first edit writes the file that layers on the built-in of the same name.
void ThemeTest::firstEditOfABuiltInWritesItsLayer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    theme.setValue("palette", "accent", QColor("#00ff00"));
    QTest::qWait(700);

    QVERIFY(QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QVERIFY(!QFile::exists(dataDir + "/themes/styles/Soft.toml"));
    QVERIFY(!QFile::exists(dataDir + "/themes/Ember.toml"));
    QCOMPARE(theme.sourceLabel("palette", "accent"), QStringLiteral("Ember.toml (colors)"));
    // The built-in's other values still apply under it.
    QCOMPARE(theme.resolvedValue("palette", "background").value<QColor>(), QColor("#0d1117"));
}

void ThemeTest::userFileLayersOnBuiltInOfTheSameName()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Ember.toml", "[palette]\naccent = \"#abcdef\"\n");

    Theme theme(dataDir);
    QVERIFY2(theme.problems().isEmpty(), qPrintable(theme.problems().join('\n')));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#abcdef"));
    QCOMPARE(theme.resolvedValue("palette", "background").value<QColor>(), QColor("#0d1117"));
    QVERIFY(theme.isCustomized("palette", "accent"));
    QVERIFY(!theme.isCustomized("palette", "background"));

    // A file whose extends names itself layers the same way.
    write(dataDir + "/themes/colors/Ember.toml", "extends = \"Ember\"\n[palette]\ntext = \"#fefefe\"\n");
    QTRY_COMPARE(theme.resolvedValue("palette", "text").value<QColor>(), QColor("#fefefe"));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24"));
    QCOMPARE(theme.resolvedValue("palette", "background").value<QColor>(), QColor("#0d1117"));

    // Deleting the file goes back to the built-in.
    QVERIFY(QFile::remove(dataDir + "/themes/colors/Ember.toml"));
    QTRY_COMPARE(theme.resolvedValue("palette", "text").value<QColor>(), QColor("#e6edf3"));
    QVERIFY(!theme.isCustomized("palette", "text"));
    QVERIFY(theme.problems().isEmpty());
}

// Editing Soft must not change Sharp, which extends it; your own styles based on Soft follow the edit.
void ThemeTest::builtInsExtendTheOriginalBuiltIn()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/styles/Soft.toml", "[search]\nradius = 12\n");
    write(dataDir + "/themes/styles/Mine.toml", "extends = \"Soft\"\n");
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Ember\"\nstyle = \"Sharp\"\n");

    Theme theme(dataDir);
    QVERIFY2(theme.problems().isEmpty(), qPrintable(theme.problems().join(QLatin1Char(10))));
    QCOMPARE(theme.resolvedValue("search", "radius").toInt(), 0);
    QCOMPARE(theme.preview("Ember", "Mine").value("searchRadius").toInt(), 12);
    QCOMPARE(theme.preview("Ember", "Soft").value("searchRadius").toInt(), 12);
    QCOMPARE(theme.preview("Ember", "Sharp").value("searchRadius").toInt(), 0);
}

void ThemeTest::activeThemeIsEmptyWhenThePairMatchesNone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Mythos\"\nstyle = \"Sharp\"\n");

    Theme theme(dataDir);
    QCOMPARE(theme.activeColors(), QStringLiteral("Mythos"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Sharp"));
    QCOMPARE(theme.activeTheme(), QString());

    QSignalSpy changed(&theme, &Theme::activeThemeChanged);
    theme.setStyle("Soft");
    QCOMPARE(theme.activeTheme(), QStringLiteral("Mythos"));
    QCOMPARE(changed.count(), 1);

    // A theme of your own is found by its pair, not its name.
    write(dataDir + "/themes/Mine.toml", "colors = \"Mythos\"\nstyle = \"Round\"\n");
    theme.setStyle("Round");
    QCOMPARE(theme.activeTheme(), QStringLiteral("Mine"));
    QCOMPARE(theme.availableThemes().last(), QStringLiteral("Mine"));
}

void ThemeTest::aLongChainOfColorsLoads()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    QByteArray colors = "[palette]\n";
    const int links = 100000;
    for (int i = 1; i < links; ++i)
        colors += "c" + QByteArray::number(i) + " = \"@c" + QByteArray::number(i + 1) + "\"\n";
    colors += "c" + QByteArray::number(links) + " = \"#123456\"\n";
    write(dataDir + "/themes/colors/Chain.toml", colors);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Chain\"\nstyle = \"Soft\"\n");

    QElapsedTimer timer;
    timer.start();
    Theme theme(dataDir);
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_UNDEFINED__) || !defined(__OPTIMIZE__)
    const qint64 limit = 60000; // sanitized and unoptimized builds are many times slower on 100,000 problem lines
#else
    const qint64 limit = 1000;
#endif
    QVERIFY2(timer.elapsed() < limit, qPrintable(QString::number(timer.elapsed()) + " ms"));
    QVERIFY(theme.problems().join('\n').contains(QStringLiteral("or refers back to this setting")));
}

void ThemeTest::nanIsRefused()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/styles/Nan.toml", "extends = \"Soft\"\n[motion]\nduration_scale = nan\n");
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Ember\"\nstyle = \"Nan\"\n");

    Theme theme(dataDir);
    QVERIFY2(theme.problems().join('\n').contains(QStringLiteral("duration_scale")), qPrintable(theme.problems().join('\n')));
    const double scale = theme.resolvedValue("motion", "duration_scale").toDouble();
    QVERIFY(scale == scale);
}

void ThemeTest::missingFileFallsBackToBuiltIn()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    const QByteArray settings = "[appearance]\ncolors = \"Gone\"\nstyle = \"Nope\"\n";
    write(dataDir + "/settings.toml", settings);

    Theme theme(dataDir);
    const QString problems = theme.problems().join('\n');
    QVERIFY2(problems.contains("colors \"Gone\" not found"), qPrintable(problems));
    QVERIFY2(problems.contains("style \"Nope\" not found"), qPrintable(problems));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24")); // Ember
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 12);                         // Soft
    QCOMPARE(theme.activeColors(), QStringLiteral("Gone"));
    QCOMPARE(theme.activeTheme(), QString());
    QCOMPARE(read(dataDir + "/settings.toml").toUtf8(), settings); // not rewritten

    // Putting the file back restores it.
    write(dataDir + "/themes/colors/Gone.toml", "[palette]\naccent = \"#123456\"\n");
    QTRY_COMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#123456"));
    QVERIFY(!theme.problems().join('\n').contains("colors \"Gone\""));
}

// A trash that moves the file into a folder of the test's, or fails with the given result.
static Uninstall::Trash fakeTrash(const QString &folder, bool works, QStringList *trashed = nullptr)
{
    return [folder, works, trashed](const QString &path, QString *error) {
        if (!works) {
            *error = QStringLiteral("no trash");
            return false;
        }
        QDir().mkpath(folder);
        if (trashed)
            trashed->append(QFileInfo(path).fileName());
        return QFile::rename(path, folder + u'/' + QFileInfo(path).fileName());
    };
}

void ThemeTest::deletingRefusesBuiltInsAndUnknownNames()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Ember.toml", "[palette]\naccent = \"#123456\"\n");

    QStringList trashed;
    Theme theme(dataDir, fakeTrash(dir.path() + "/trash", true, &trashed));
    for (const QString &name : {QStringLiteral("Ember"), QStringLiteral("Nope"), QStringLiteral("reference"),
                                QStringLiteral("../x"), QString()}) {
        QVERIFY2(!theme.deleteColors(name), qPrintable(name));
    }
    QVERIFY(!theme.deleteStyle("Soft"));
    QVERIFY(!theme.deleteStyle("Nope"));
    QVERIFY(!theme.deleteTheme("Ember"));
    QVERIFY(!theme.deleteTheme("Nope"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QVERIFY(trashed.isEmpty());
}

void ThemeTest::usedByListsThemesAndExtendingFiles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n");
    write(dataDir + "/themes/colors/Dusk.toml", "extends = \"Night\"\n");
    write(dataDir + "/themes/styles/Flat.toml", "extends = \"Soft\"\n");
    write(dataDir + "/themes/Late.toml", "colors = \"Night\"\nstyle = \"Flat\"\n");
    write(dataDir + "/themes/Early.toml", "colors = \"Night\"\nstyle = \"Soft\"\n");

    Theme theme(dataDir);
    QVariantMap night = theme.usedBy("colors", "Night");
    QCOMPARE(night["themes"].toStringList(), (QStringList{"Early", "Late"}));
    QCOMPARE(night["files"].toStringList(), QStringList{"Dusk"});
    QCOMPARE(theme.usedBy("style", "Flat")["themes"].toStringList(), QStringList{"Late"});
    QVERIFY(theme.usedBy("style", "Flat")["files"].toStringList().isEmpty());
    QVERIFY(theme.usedBy("theme", "Late").isEmpty());
    QVERIFY(theme.usedBy("colors", "Dusk")["themes"].toStringList().isEmpty());
    // A built-in is used by its pair and by the files layered on it.
    QVERIFY(theme.usedBy("colors", "Ember")["themes"].toStringList().contains("Ember"));
    QVERIFY(theme.usedBy("colors", "Ember")["files"].toStringList().contains("Night"));
}

void ThemeTest::deletingTheActiveColorsSwitchesToEmber()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n[palette]\naccent = \"#123456\"\n");
    write(dataDir + "/themes/Late.toml", "colors = \"Night\"\nstyle = \"Sharp\"\n");

    QStringList trashed;
    Theme theme(dataDir, fakeTrash(dir.path() + "/trash", true, &trashed));
    theme.setColors("Night");
    theme.setStyle("Sharp");
    QCOMPARE(theme.activeTheme(), QStringLiteral("Late"));
    theme.beginEditSession();
    theme.setValue("palette", "accent", QColor("#0000ff"));
    theme.setValue("radius", "large", 3);

    QVERIFY(theme.deleteColors("Night"));
    QCOMPARE(trashed, QStringList{"Night.toml"});
    QVERIFY(QFile::exists(dir.path() + "/trash/Night.toml"));
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Ember"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Sharp"));
    QVERIFY(!theme.availableColors().contains("Night"));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24"));
    QVERIFY(read(dataDir + "/settings.toml").contains("colors = \"Ember\""));
    QVERIFY(read(dataDir + "/settings.toml").contains("style = \"Sharp\""));
    // The unsaved color edit went with the file; switching colors starts a new session, and the style edit is saved.
    QTest::qWait(700);
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QCOMPARE(theme.sessionChanges().size(), 0);
    QVERIFY(read(dataDir + "/themes/styles/Sharp.toml").contains("large = 3"));
    // The theme that named it stays, falling back with a problem.
    QVERIFY(theme.availableThemes().contains("Late"));

    // A style that isn't active goes without touching the settings.
    write(dataDir + "/themes/styles/Flat.toml", "extends = \"Soft\"\n");
    QTRY_VERIFY(theme.availableStyles().contains("Flat"));
    QVERIFY(theme.deleteStyle("Flat"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Sharp"));
    QVERIFY(!theme.availableStyles().contains("Flat"));

    // Deleting the active style falls back to Soft.
    write(dataDir + "/themes/styles/Boxy.toml", "extends = \"Sharp\"\n");
    theme.setStyle("Boxy");
    QVERIFY(theme.deleteStyle("Boxy"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Soft"));
}

void ThemeTest::renamingColorsRepointsWhatNamesThem()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n[palette]\naccent = \"#123456\"\n");
    write(dataDir + "/themes/colors/Dusk.toml", "extends = \"Night\"\n");
    write(dataDir + "/themes/Late.toml", "colors = \"Night\"\nstyle = \"Sharp\"\n");

    Theme theme(dataDir, fakeTrash(dir.path() + "/trash", true));
    theme.setColors("Night");
    theme.setStyle("Sharp");
    QCOMPARE(theme.activeTheme(), QStringLiteral("Late"));

    QVERIFY(theme.renameColors("Night", "Fern"));
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Fern.toml"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Fern"));
    QCOMPARE(theme.activeTheme(), QStringLiteral("Late"));
    QVERIFY(read(dataDir + "/settings.toml").contains("colors = \"Fern\""));
    QVERIFY(read(dataDir + "/themes/Late.toml").contains("colors = \"Fern\""));
    QVERIFY(read(dataDir + "/themes/colors/Dusk.toml").contains("extends = \"Fern\""));
    QVERIFY(theme.availableColors().contains("Fern"));
    QVERIFY(!theme.availableColors().contains("Night"));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#123456"));

    QVERIFY(theme.renameTheme("Late", "Early"));
    QVERIFY(QFile::exists(dataDir + "/themes/Early.toml"));
    QVERIFY(!QFile::exists(dataDir + "/themes/Late.toml"));
    QCOMPARE(theme.activeTheme(), QStringLiteral("Early"));
}

void ThemeTest::renamingRefusesBuiltInsAndTakenNames()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n");
    write(dataDir + "/themes/colors/Dusk.toml", "extends = \"Ember\"\n");
    write(dataDir + "/themes/colors/Ember.toml", "[palette]\naccent = \"#123456\"\n");

    Theme theme(dataDir, fakeTrash(dir.path() + "/trash", true));
    QVERIFY(!theme.renameColors("Ember", "Fire"));
    QVERIFY(!theme.renameColors("Night", "Dusk"));
    QVERIFY(!theme.renameColors("Night", "Mythos"));
    QVERIFY(!theme.renameColors("Night", "reference"));
    QVERIFY(!theme.renameColors("Night", "a/b"));
    QVERIFY(!theme.renameColors("Night", QString()));
    QVERIFY(!theme.renameColors("Nope", "Other"));
    QVERIFY(!theme.renameStyle("Soft", "Mushy"));
    QVERIFY(!theme.renameTheme("Ember", "Fire"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Ember.toml"));
}

void ThemeTest::deletingAThemeLeavesItsHalves()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n");
    write(dataDir + "/themes/styles/Flat.toml", "extends = \"Soft\"\n");
    write(dataDir + "/themes/Late.toml", "colors = \"Night\"\nstyle = \"Flat\"\n");

    Theme theme(dataDir, fakeTrash(dir.path() + "/trash", true));
    theme.setTheme("Late");
    QCOMPARE(theme.activeTheme(), QStringLiteral("Late"));
    QVERIFY(theme.deleteTheme("Late"));
    QVERIFY(QFile::exists(dir.path() + "/trash/Late.toml"));
    QVERIFY(!theme.availableThemes().contains("Late"));
    QCOMPARE(theme.activeTheme(), QString());
    QCOMPARE(theme.activeColors(), QStringLiteral("Night"));
    QCOMPARE(theme.activeStyle(), QStringLiteral("Flat"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QVERIFY(QFile::exists(dataDir + "/themes/styles/Flat.toml"));
}

void ThemeTest::aFailingTrashKeepsTheFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Night.toml", "extends = \"Ember\"\n");

    Theme theme(dataDir, fakeTrash({}, false));
    theme.setColors("Night");
    QVERIFY(!theme.deleteColors("Night"));
    QVERIFY(theme.needsPermanent());
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Night"));
    QVERIFY(read(dataDir + "/settings.toml").contains("colors = \"Night\""));

    // Asked again, it deletes for good.
    QVERIFY(theme.deleteColors("Night", true));
    QVERIFY(!theme.needsPermanent());
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Night.toml"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Ember"));
}

void ThemeTest::newFilesReload()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QVERIFY(!theme.availableColors().contains("Neon"));
    write(dataDir + "/themes/colors/Neon.toml", "[palette]\naccent = \"#00ffaa\"\n");
    write(dataDir + "/themes/styles/Flat.toml", "[radius]\nlarge = 1\n");
    QTRY_VERIFY(theme.availableColors().contains("Neon"));
    QTRY_VERIFY(theme.availableStyles().contains("Flat"));
    QCOMPARE(theme.availableColors().last(), QStringLiteral("Neon"));

    // Editing the active file by hand applies at once.
    theme.setColors("Neon");
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#00ffaa"));
    write(dataDir + "/themes/colors/Neon.toml", "[palette]\naccent = \"#ffaa00\"\n");
    QTRY_COMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#ffaa00"));
}

void ThemeTest::extendsLoopIsReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Day.toml", "extends = \"Night\"\n[palette]\naccent = \"#112233\"\n");
    write(dataDir + "/themes/colors/Night.toml",
          "extends = \"Day\"\n[palette]\naccent = \"#445566\"\nsurface = \"#202020\"\n");
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Day\"\nstyle = \"Soft\"\n");

    // Said once, with the whole loop; each file is still read once, the one chosen last.
    Theme theme(dataDir);
    const QStringList problems = theme.problems();
    QCOMPARE(problems.filter("loop").size(), 1);
    QVERIFY2(problems.contains(QStringLiteral("colors extend each other in a loop: Day → Night → Day")),
             qPrintable(problems.join('\n')));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#112233"));
    QCOMPARE(theme.resolvedValue("palette", "surface").value<QColor>(), QColor("#202020"));
    QCOMPARE(theme.activeColors(), QStringLiteral("Day"));
}

void ThemeTest::syntaxErrorKeepsTheCurrentTheme()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Neon.toml", "[palette]\naccent = \"#00ffaa\"\n");
    write(dataDir + "/themes/styles/Flat.toml", "[radius\nlarge = 1\n");
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Neon\"\nstyle = \"Flat\"\n");

    // At start: the file and line are named, and the other half still loads.
    Theme theme(dataDir);
    const QString problems = theme.problems().join('\n');
    QVERIFY2(problems.contains(QStringLiteral("themes/styles/Flat.toml:1: ")), qPrintable(problems));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#00ffaa"));
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 12); // the schema default
    QCOMPARE(theme.activeStyle(), QStringLiteral("Flat"));

    // Fixed by hand: applied.
    QSignalSpy problemsChanged(&theme, &Theme::problemsChanged);
    write(dataDir + "/themes/styles/Flat.toml", "[radius]\nlarge = 1\n");
    QTRY_COMPARE(theme.resolvedValue("radius", "large").toInt(), 1);
    QVERIFY(theme.problems().isEmpty());

    // Broken again halfway through an edit: said, and the theme on screen stays as it was.
    problemsChanged.clear();
    write(dataDir + "/themes/colors/Neon.toml", "[palette]\naccent = \"#ff0000\n");
    QTRY_VERIFY(!problemsChanged.isEmpty());
    QVERIFY2(theme.problems().join('\n').contains(QStringLiteral("themes/colors/Neon.toml:2: ")),
             qPrintable(theme.problems().join('\n')));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#00ffaa"));
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 1);
    QCOMPARE(theme.activeColors(), QStringLiteral("Neon"));
}

void ThemeTest::misplacedKeysAndSectionsAreReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/colors/Loose.toml",
          "accent = \"#123456\"\n[pallete]\nsurface = \"#202020\"\n[nothing_like_it]\nx = 1\n"
          "[palette]\nbackground = \"#0a0b0c\"\n");
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Loose\"\nstyle = \"Soft\"\n");

    Theme theme(dataDir);
    const QStringList problems = theme.problems();
    const QString all = problems.join('\n');
    QVERIFY2(problems.contains(QStringLiteral("themes/colors/Loose.toml:1: \"accent\" must be inside a [section]")),
             qPrintable(all));
    QVERIFY2(problems.contains(
                 QStringLiteral("themes/colors/Loose.toml:2: unknown section [pallete] — did you mean \"palette\"?")),
             qPrintable(all));
    QVERIFY2(problems.contains(QStringLiteral("themes/colors/Loose.toml:4: unknown section [nothing_like_it]")),
             qPrintable(all));
    // Ignored, and the rest of the file applies.
    QVERIFY(theme.resolvedValue("palette", "accent").value<QColor>() != QColor("#123456"));
    QVERIFY(theme.resolvedValue("palette", "surface").value<QColor>() != QColor("#202020"));
    QCOMPARE(theme.resolvedValue("palette", "background").value<QColor>(), QColor("#0a0b0c"));
}

void ThemeTest::referenceFilesAreWritten()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    const QString colors = read(dataDir + "/themes/colors/reference.toml");
    const QString style = read(dataDir + "/themes/styles/reference.toml");
    QVERIFY(colors.contains("[palette]"));
    QVERIFY(colors.contains("accent = "));
    QVERIFY(!colors.contains("[radius]"));
    QVERIFY(style.contains("[radius]"));
    QVERIFY(style.contains("gradient_direction = "));
    QVERIFY(!style.contains("accent = "));
    QVERIFY(!QFile::exists(dataDir + "/themes/reference.toml"));
    QVERIFY(theme.availableColors().filter("reference").isEmpty());
    QVERIFY(theme.availableStyles().filter("reference").isEmpty());
}

// The dog's coat has a shaded side by design, so it is not flat out of the box.
static bool gradientByDefault(const QString &section, const QString &key)
{
    return section == u"rail" && key == u"dog_coat_end";
}

// Every other _end color in the defaults resolves to the same value as its start.
void ThemeTest::gradientEndDefaultsMatchStart()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);

    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        if (s.type != ThemeSchema::Type::Color)
            continue;
        const QString key = QString::fromUtf8(s.key.data(), qsizetype(s.key.size()));
        if (!key.endsWith(QStringLiteral("_end")))
            continue;
        const QString section = QString::fromUtf8(s.section.data(), qsizetype(s.section.size()));
        if (gradientByDefault(section, key))
            continue;
        const QString startKey = key.chopped(4);
        const QColor end = theme.resolvedValue(section, key).value<QColor>();
        const QColor start = theme.resolvedValue(section, startKey).value<QColor>();
        if (end != start)
            QFAIL(qPrintable(QStringLiteral("%1.%2 = %3 != %1.%4 = %5")
                                 .arg(section, key, end.name(), startKey, start.name())));
    }
}

// Changing a start color makes its _end follow automatically.
void ThemeTest::gradientEndFollowsStartOverride()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.setValue("rail", "background", QColor("#ff0000"));

    QCOMPARE(theme.resolvedValue("rail", "background").value<QColor>(), QColor("#ff0000"));
    QCOMPARE(theme.resolvedValue("rail", "background_end").value<QColor>(), QColor("#ff0000"));
}

// layout.gradient_direction = "right" propagates to every section; a section can override.
void ThemeTest::layoutDirectionPropagates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);
    theme.setValue("layout", "gradient_direction", QStringLiteral("right"));

    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        if (s.type != ThemeSchema::Type::Enum)
            continue;
        const QString key = QString::fromUtf8(s.key.data(), qsizetype(s.key.size()));
        if (key != QStringLiteral("gradient_direction"))
            continue;
        const QString section = QString::fromUtf8(s.section.data(), qsizetype(s.section.size()));
        if (section == QStringLiteral("layout"))
            continue;
        QCOMPARE(theme.resolvedValue(section, QStringLiteral("gradient_direction")).toString(),
                 QStringLiteral("right"));
    }

    // A section can still override its own direction.
    theme.setValue("rail", "gradient_direction", QStringLiteral("left"));
    QCOMPARE(theme.resolvedValue("rail", "gradient_direction").toString(), QStringLiteral("left"));
    QCOMPARE(theme.resolvedValue("search", "gradient_direction").toString(), QStringLiteral("right"));
}

// An unknown gradient_direction value produces a warning and falls back to "down".
void ThemeTest::unknownDirectionFallsBack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);
    write(dataDir + "/themes/styles/Plain.toml", "[rail]\ngradient_direction = \"diagonal\"\n");

    Theme theme(dataDir);
    QVERIFY(!theme.problems().isEmpty());
    QCOMPARE(theme.resolvedValue("rail", "gradient_direction").toString(), QStringLiteral("down"));
}

// Every _end key's default is either @section.start (self-reference) or a reference to
// another existing _end key (palette cascade). The start key must exist in the schema.
void ThemeTest::gradientEndSchemaIntegrity()
{
    QSet<QString> knownKeys;
    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        const QString section = QString::fromUtf8(s.section.data(), qsizetype(s.section.size()));
        const QString key = QString::fromUtf8(s.key.data(), qsizetype(s.key.size()));
        knownKeys.insert(section + u'.' + key);
    }

    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        if (s.type != ThemeSchema::Type::Color)
            continue;
        const QString key = QString::fromUtf8(s.key.data(), qsizetype(s.key.size()));
        if (!key.endsWith(QStringLiteral("_end")))
            continue;
        const QString section = QString::fromUtf8(s.section.data(), qsizetype(s.section.size()));
        const QString startKey = key.chopped(4);
        const QString selfDefault = u'@' + section + u'.' + startKey;
        const QString actualDefault = QString::fromUtf8(s.def.data(), qsizetype(s.def.size()));

        if (actualDefault != selfDefault && !gradientByDefault(section, key)) {
            // Also valid: a reference to an existing _end key (cascade via palette or another section).
            const QString refKey = actualDefault.startsWith(u'@') ? actualDefault.mid(1) : QString();
            if (refKey.isEmpty() || !refKey.endsWith(QStringLiteral("_end")) || !knownKeys.contains(refKey))
                QFAIL(qPrintable(QStringLiteral("%1.%2: expected \"%3\" or a reference to an existing _end key, got \"%4\"")
                                     .arg(section, key, selfDefault, actualDefault)));
        }
        if (!knownKeys.contains(section + u'.' + startKey))
            QFAIL(qPrintable(QStringLiteral("%1.%2: start %1.%3 not found in schema")
                                 .arg(section, key, startKey)));
    }
}

// Setting a palette _end cascades to all surfaces that reference that palette color.
void ThemeTest::paletteEndCascades()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);

    theme.setValue("palette", "surface_end", QColor("#aabbcc"));
    QCOMPARE(theme.resolvedValue("filters", "background_end").value<QColor>(), QColor("#aabbcc"));
    QCOMPARE(theme.resolvedValue("info_panel", "background_end").value<QColor>(), QColor("#aabbcc"));
    QCOMPARE(theme.resolvedValue("toast", "background_end").value<QColor>(), QColor("#aabbcc"));
    QCOMPARE(theme.resolvedValue("settings_window", "card_background_end").value<QColor>(), QColor("#aabbcc"));
    QCOMPARE(theme.resolvedValue("game_editor", "card_background_end").value<QColor>(), QColor("#aabbcc"));

    theme.setValue("palette", "accent_end", QColor("#ff4400"));
    QCOMPARE(theme.resolvedValue("launch_button", "background_end").value<QColor>(), QColor("#ff4400"));
    QCOMPARE(theme.resolvedValue("rail", "selected_background_end").value<QColor>(), QColor("#ff4400"));
    QCOMPARE(theme.resolvedValue("filters", "chip_background_end").value<QColor>(), QColor("#ff4400"));
    QCOMPARE(theme.resolvedValue("controls", "button_primary_background_end").value<QColor>(), QColor("#ff4400"));
    QCOMPARE(theme.resolvedValue("settings_window", "sidebar_selected_background_end").value<QColor>(), QColor("#ff4400"));

    theme.setValue("palette", "surface_raised_end", QColor("#334455"));
    QCOMPARE(theme.resolvedValue("launch_button", "uninstalled_background_end").value<QColor>(), QColor("#334455"));
    QCOMPARE(theme.resolvedValue("controls", "button_background_end").value<QColor>(), QColor("#334455"));

    theme.setValue("palette", "surface_hover_end", QColor("#223344"));
    QCOMPARE(theme.resolvedValue("icon_button", "hover_background_end").value<QColor>(), QColor("#223344"));
    QCOMPARE(theme.resolvedValue("controls", "button_hover_background_end").value<QColor>(), QColor("#223344"));
}

void ThemeTest::onboardingNewKeysResolveInDefault()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);

    QCOMPARE(theme.resolvedValue("onboarding", "background").value<QColor>(), QColor("#0a0605"));
    QCOMPARE(theme.resolvedValue("onboarding", "card_background").value<QColor>(),
             theme.resolvedValue("palette", "surface").value<QColor>());
    QCOMPARE(theme.resolvedValue("onboarding", "card_shadow_color").value<QColor>(), QColor(0x00, 0x00, 0x00, 0xa6));
    QCOMPARE(theme.resolvedValue("onboarding", "panel_background").value<QColor>(), QColor(0xff, 0xff, 0xff, 0x08));
    QCOMPARE(theme.resolvedValue("onboarding", "tile_background").value<QColor>(), QColor(0xff, 0xff, 0xff, 0x08));
}

void ThemeTest::cardBackgroundFollowsSurface()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);

    theme.setValue("palette", "surface", QColor("#202020"));
    QCOMPARE(theme.resolvedValue("onboarding", "card_background").value<QColor>(), QColor("#202020"));
    QCOMPARE(theme.resolvedValue("onboarding", "card_background_end").value<QColor>(), QColor("#202020"));
}

void ThemeTest::motionDefaultsAndRanges()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    {
        Theme theme(dataDir);
        QVERIFY(theme.problems().isEmpty());
        QCOMPARE(theme.resolvedValue("motion", "duration_scale").toDouble(), 1.0);
        QCOMPARE(theme.resolvedValue("motion", "fast").toInt(), 120);
        QCOMPARE(theme.resolvedValue("motion", "normal").toInt(), 220);
        QCOMPARE(theme.resolvedValue("motion", "slow").toInt(), 400);
        QCOMPARE(theme.resolvedValue("motion", "easing").toString(), QStringLiteral("snappy"));
        QCOMPARE(theme.resolvedValue("motion", "overshoot").toDouble(), 1.0);
        QCOMPARE(theme.resolvedValue("motion", "spring").toDouble(), 6.0);
        QCOMPARE(theme.resolvedValue("motion", "damping").toDouble(), 0.5);
        QCOMPARE(theme.resolvedValue("motion", "popup_scale").toDouble(), 0.95);
        QCOMPARE(theme.resolvedValue("motion", "press_scale").toDouble(), 0.96);
        QCOMPARE(theme.resolvedValue("motion", "chip_scale").toDouble(), 0.8);
    }

    // Motion is a style setting, so it can't be in a colors file.
    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        if (s.section == "motion")
            QVERIFY2(!ThemeSchema::isColorSetting(s), std::string(s.key).c_str());
    }

    // Out of range or unknown values report a problem and keep the default.
    write(dataDir + "/themes/styles/Plain.toml",
          "[motion]\nduration_scale = 9\ndamping = 0\neasing = \"bouncy\"\nfast = 80\n");
    Theme theme(dataDir);
    QCOMPARE(theme.problems().size(), 3);
    QCOMPARE(theme.resolvedValue("motion", "duration_scale").toDouble(), 1.0);
    QCOMPARE(theme.resolvedValue("motion", "damping").toDouble(), 0.5);
    QCOMPARE(theme.resolvedValue("motion", "easing").toString(), QStringLiteral("snappy"));
    QCOMPARE(theme.resolvedValue("motion", "fast").toInt(), 80);

    // The per-element durations that follow a speed change with it; one that is set stays.
    QCOMPARE(theme.resolvedValue("backdrop", "fade_duration").toInt(), 400);
    QCOMPARE(theme.resolvedValue("hero", "fade_duration").toInt(), 400);
    QCOMPARE(theme.resolvedValue("download_bar", "collapse_duration").toInt(), 400);
    theme.setValue("motion", "slow", 600);
    theme.setValue("motion", "normal", 300);
    theme.setValue("download_bar", "collapse_duration", 50);
    QCOMPARE(theme.resolvedValue("backdrop", "fade_duration").toInt(), 600);
    QCOMPARE(theme.resolvedValue("hero", "fade_duration").toInt(), 600);
    QCOMPARE(theme.resolvedValue("download_bar", "collapse_duration").toInt(), 50);
}

void ThemeTest::downloadBarResolvesInDefault()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);
    QVERIFY(theme.resolvedValue("download_bar", "show").toBool());
    QCOMPARE(theme.resolvedValue("download_bar", "height").toInt(), 56);
    QCOMPARE(theme.resolvedValue("download_bar", "fill_duration").toInt(), 400);
    QCOMPARE(theme.resolvedValue("download_bar", "chevron_size").toInt(), 16);
    QCOMPARE(theme.resolvedValue("download_bar", "collapse_duration").toInt(), 400);
    QCOMPARE(theme.resolvedValue("download_bar", "pill_height").toInt(), 32);
    QCOMPARE(theme.resolvedValue("download_bar", "pill_icon_size").toInt(), 16);
    QCOMPARE(theme.resolvedValue("download_bar", "pill_radius").toInt(), theme.resolvedValue("download_bar", "radius").toInt());
    QCOMPARE(theme.resolvedValue("download_bar", "chevron_hover").value<QColor>(),
             theme.resolvedValue("download_bar", "title").value<QColor>());
    QCOMPARE(theme.resolvedValue("download_bar", "radius").toInt(), theme.resolvedValue("radius", "medium").toInt());
    QCOMPARE(theme.resolvedValue("download_bar", "track_radius").toInt(), theme.resolvedValue("radius", "tiny").toInt());
    QCOMPARE(theme.resolvedValue("download_bar", "background_end").value<QColor>(),
             theme.resolvedValue("download_bar", "background").value<QColor>());

    theme.setValue("launch_button", "install_background", QColor("#ff0000"));
    QCOMPARE(theme.resolvedValue("download_bar", "fill").value<QColor>(), QColor("#ff0000"));
}

void ThemeTest::radiusTiersDriveMembers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);
    write(dataDir + "/themes/styles/Plain.toml", "[radius]\nlarge = 20\n");

    Theme theme(dataDir);
    QCOMPARE(theme.resolvedValue("hero", "radius").toInt(), 20);
    QCOMPARE(theme.resolvedValue("info_panel", "radius").toInt(), 20);
    QCOMPARE(theme.resolvedValue("filters", "radius").toInt(), 20);
    QCOMPARE(theme.resolvedValue("rail", "container_radius").toInt(), 20);
    QCOMPARE(theme.resolvedValue("settings_window", "card_radius").toInt(), 20);
    QCOMPARE(theme.resolvedValue("onboarding", "card_radius").toInt(), 20);
    QVERIFY(theme.problems().isEmpty());
}

void ThemeTest::perElementRadiusWinsOverTier()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);
    write(dataDir + "/themes/styles/Plain.toml", "[radius]\nlarge = 20\n[hero]\nradius = 5\n");

    Theme theme(dataDir);
    QCOMPARE(theme.resolvedValue("radius", "large").toInt(), 20);
    QCOMPARE(theme.resolvedValue("hero", "radius").toInt(), 5);
    QCOMPARE(theme.resolvedValue("info_panel", "radius").toInt(), 20);
}

void ThemeTest::radiusTierLinksHold()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    usePlainDefaults(dataDir);

    Theme theme(dataDir);
    // game_editor.card_radius → settings_window.card_radius → radius.large (12)
    QCOMPARE(theme.resolvedValue("settings_window", "card_radius").toInt(), 12);
    QCOMPARE(theme.resolvedValue("game_editor", "card_radius").toInt(), 12);

    // sidebar_container_radius → rail.container_radius → radius.large
    QCOMPARE(theme.resolvedValue("settings_window", "sidebar_container_radius").toInt(), 12);
    QVERIFY(theme.problems().isEmpty());
}

// The old layout's files (themes/<name>.toml with settings in them) are still rewritten in
// place for the new radius keys; the split into colors and a style reads the result.
void ThemeTest::migrateLayoutRadiusToMedium()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/Ember.toml", "extends = \"ember\"\n[layout]\nradius = 15\n");

    Theme theme(dataDir);

    const QString text = read(dataDir + "/themes/Ember.toml");
    QVERIFY2(text.contains("medium = 15"), qPrintable(text));
    QVERIFY2(!text.contains("radius = 15"), qPrintable(text));
}

void ThemeTest::migrateLayoutRadiusSmallToSmall()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/Ember.toml", "extends = \"ember\"\n[layout]\nradius_small = 3\n");

    Theme theme(dataDir);

    const QString text = read(dataDir + "/themes/Ember.toml");
    QVERIFY2(text.contains("small = 3"), qPrintable(text));
    QVERIFY2(!text.contains("radius_small"), qPrintable(text));
}

void ThemeTest::migrateReferenceValue()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    // A user-created custom setting that happened to reference the old keys.
    write(dataDir + "/themes/Ember.toml",
          "extends = \"ember\"\n[hero]\nradius = \"@layout.radius\"\n[notice]\nradius = \"@layout.radius_small\"\n");

    Theme theme(dataDir);

    const QString text = read(dataDir + "/themes/Ember.toml");
    QVERIFY2(text.contains("\"@radius.medium\""), qPrintable(text));
    QVERIFY2(text.contains("\"@radius.small\""), qPrintable(text));
    QVERIFY2(!text.contains("@layout."), qPrintable(text));
}

void ThemeTest::migrationIdempotent()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/Ember.toml", "extends = \"ember\"\n[layout]\nradius = 10\n");

    Theme first(dataDir);
    Q_UNUSED(first)
    const QString text1 = read(dataDir + "/themes/Ember.toml");

    // Second construction runs the migration again; file must be unchanged.
    Theme second(dataDir);
    Q_UNUSED(second)
    QCOMPARE(read(dataDir + "/themes/Ember.toml"), text1);
}

void ThemeTest::migrationSkipsExistingNewKey()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/Ember.toml", "extends = \"ember\"\n[radius]\nmedium = 14\n[layout]\nradius = 20\n");

    Theme theme(dataDir);

    const QString text = read(dataDir + "/themes/Ember.toml");
    QVERIFY2(text.contains("medium = 14"), qPrintable(text));
    QVERIFY2(!text.contains("radius = 20"), qPrintable(text));
}

void ThemeTest::schemaModelRows()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.styleSchema());
    const auto rowOf = [&](const QString &section, const QString &key) {
        for (int row = 0; row < model->rowCount(); ++row) {
            const QModelIndex i = model->index(row);
            if (i.data(ThemeSettingsModel::SectionRole) == section && i.data(ThemeSettingsModel::KeyRole) == key)
                return i;
        }
        return QModelIndex();
    };

    const QModelIndex hue = rowOf("hero", "placeholder_hue_shift");
    QVERIFY(hue.isValid());
    QCOMPARE(hue.data(ThemeSettingsModel::SectionTitleRole).toString(), QStringLiteral("Hero"));
    QVERIFY(hue.data(ThemeSettingsModel::SectionDocRole).toString().startsWith(QStringLiteral("The large banner")));
    QCOMPARE(hue.data(ThemeSettingsModel::TitleRole).toString(), QStringLiteral("Placeholder hue shift"));
    QCOMPARE(hue.data(ThemeSettingsModel::CamelKeyRole).toString(), QStringLiteral("placeholderHueShift"));
    QCOMPARE(hue.data(ThemeSettingsModel::TypeRole).toString(), QStringLiteral("Real"));
    QCOMPARE(hue.data(ThemeSettingsModel::MinRole).toDouble(), 0.0);
    QCOMPARE(hue.data(ThemeSettingsModel::MaxRole).toDouble(), 1.0);
    QCOMPARE(hue.data(ThemeSettingsModel::DefaultRole).toString(), QStringLiteral("0.08"));
    QCOMPARE(hue.data(ThemeSettingsModel::ValueRole).toDouble(), 0.08);
    QCOMPARE(hue.data(ThemeSettingsModel::SourceLabelRole).toString(), QStringLiteral("default"));
    QVERIFY(!hue.data(ThemeSettingsModel::IsCustomRole).toBool());

    const QModelIndex direction = rowOf("layout", "gradient_direction");
    QCOMPARE(direction.data(ThemeSettingsModel::ChoicesRole).toStringList(),
             (QStringList{"down", "up", "right", "left"}));
    QCOMPARE(direction.data(ThemeSettingsModel::DefaultRole).toString(), QStringLiteral("\"down\""));
    QCOMPARE(rowOf("window_controls", "buttons").data(ThemeSettingsModel::DefaultRole).toString(),
             QStringLiteral("[\"minimize\", \"maximize\", \"close\"]"));
    QCOMPARE(rowOf("hero", "radius").data(ThemeSettingsModel::DefaultRole).toString(), QStringLiteral("@radius.large"));

    // Set in the active style, then inherited by a theme that extends it.
    theme.setValue("hero", "placeholder_hue_shift", 0.2);
    QCOMPARE(hue.data(ThemeSettingsModel::SourceLabelRole).toString(), QStringLiteral("Soft.toml (style)"));
    QVERIFY(hue.data(ThemeSettingsModel::IsCustomRole).toBool());
    QCOMPARE(hue.data(ThemeSettingsModel::RawRole).toDouble(), 0.2);
    QTest::qWait(700); // the debounced save, which the next theme reads
    QVERIFY(theme.createColors("Child", "Ember"));
    QVERIFY(theme.createStyle("Child", "Soft"));
    const QModelIndex inherited = rowOf("hero", "placeholder_hue_shift");
    QCOMPARE(inherited.data(ThemeSettingsModel::SourceLabelRole).toString(), QStringLiteral("inherited from Soft"));
    QVERIFY(!inherited.data(ThemeSettingsModel::IsCustomRole).toBool());
}

void ThemeTest::schemaModelFilter()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.styleSchema());
    auto *colorsModel = qobject_cast<ThemeSettingsModel *>(theme.colorsSchema());
    QSignalSpy sectionsChanged(model, &ThemeSettingsModel::sectionsChanged);
    const auto keys = [](ThemeSettingsModel *m) {
        QStringList out;
        for (int row = 0; row < m->rowCount(); ++row) {
            const QModelIndex i = m->index(row);
            out.append(i.data(ThemeSettingsModel::SectionRole).toString() + u'.'
                       + i.data(ThemeSettingsModel::KeyRole).toString());
        }
        return out;
    };

    // By key, any case.
    model->setFilterText("PLACEHOLDER_HUE");
    QCOMPARE(keys(model), QStringList{"hero.placeholder_hue_shift"});
    QCOMPARE(sectionsChanged.size(), 1);
    model->setFilterText("placeholder hue");
    QCOMPARE(keys(model), QStringList{"hero.placeholder_hue_shift"});
    model->setFilterText("PLACEHOLDER_HUE");
    QCOMPARE(model->sections().size(), 1);
    QCOMPARE(model->firstRow("hero"), 0);
    QCOMPARE(model->firstRow("list"), -1);
    QVERIFY(model->index(0).data(ThemeSettingsModel::FirstInSectionRole).toBool());
    QVERIFY(model->index(0).data(ThemeSettingsModel::LastInSectionRole).toBool());
    // The other half's model has its own filter, and doesn't list that setting at all.
    QCOMPARE(colorsModel->filterText(), QString());
    colorsModel->setFilterText("PLACEHOLDER_HUE");
    QCOMPARE(colorsModel->rowCount(), 0);
    colorsModel->setFilterText("");

    // By the description, and a color by its reference or the color in use.
    colorsModel->setFilterText("the letter on the placeholder");
    QCOMPARE(keys(colorsModel), QStringList{"list.icon_placeholder_text"});
    theme.setValue("hero", "resize_frame", QStringLiteral("@palette.accent_end"));
    colorsModel->setFilterText("@palette.accent_end");
    QCOMPARE(keys(colorsModel), QStringList{"hero.resize_frame"});
    theme.setValue("palette", "accent", QColor("#123456"));
    colorsModel->setFilterText("#123456");
    QVERIFY(keys(colorsModel).contains("palette.accent"));
    theme.setValue("palette", "surface", QStringLiteral("#10101080"));
    colorsModel->setFilterText("#10101080");
    QVERIFY(keys(colorsModel).contains("palette.surface"));

    colorsModel->setFilterText("no such setting");
    QCOMPARE(colorsModel->rowCount(), 0);
    QVERIFY(colorsModel->sections().isEmpty());
    QCOMPARE(colorsModel->data(colorsModel->index(0), ThemeSettingsModel::KeyRole), QVariant());
}

// Each half's list has only its own settings and sections, and nothing is on both.
void ThemeTest::halfModelsListOnlyTheirOwnSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *colors = qobject_cast<ThemeSettingsModel *>(theme.colorsSchema());
    auto *style = qobject_cast<ThemeSettingsModel *>(theme.styleSchema());

    // The tag colors have their own editor.
    QCOMPARE(colors->rowCount() + style->rowCount(), int(ThemeSchema::settings().size()) - 1);

    QSet<QString> colorKeys;
    for (int row = 0; row < colors->rowCount(); ++row) {
        const QModelIndex i = colors->index(row);
        const QString full = i.data(ThemeSettingsModel::SectionRole).toString() + u'.' + i.data(ThemeSettingsModel::KeyRole).toString();
        const auto type = i.data(ThemeSettingsModel::TypeRole).toString();
        QVERIFY2(type == "Color" || type == "ColorList", qPrintable(full + " is a " + type));
        colorKeys.insert(full);
    }
    for (int row = 0; row < style->rowCount(); ++row) {
        const QModelIndex i = style->index(row);
        const QString full = i.data(ThemeSettingsModel::SectionRole).toString() + u'.' + i.data(ThemeSettingsModel::KeyRole).toString();
        const auto type = i.data(ThemeSettingsModel::TypeRole).toString();
        QVERIFY2(type != "Color" && type != "ColorList", qPrintable(full + " is a " + type));
        QVERIFY(!colorKeys.contains(full));
    }

    const auto sectionNames = [](ThemeSettingsModel *m) {
        QStringList out;
        for (const QVariant &s : m->sections())
            out.append(s.toMap().value("name").toString());
        return out;
    };
    QVERIFY(sectionNames(colors).contains("palette"));
    QVERIFY(sectionNames(style).contains("radius"));
    QVERIFY(!sectionNames(colors).contains("radius"));
    // Sections with settings of both kinds are in both lists, each with its own rows.
    QVERIFY(sectionNames(colors).contains("hero") && sectionNames(style).contains("hero"));

    // Link targets: a section jumps to its first row in that half's list.
    QCOMPARE(colors->firstRow("radius"), -1);
    QVERIFY(style->firstRow("radius") >= 0);
}

// With any filter, each section is one run and the runs follow the schema's order.
void ThemeTest::customizeSectionsStayInSchemaOrderUnderFilters()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *both = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());

    QHash<QString, int> schemaOrder;
    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        const QString section = QString::fromUtf8(s.section.data(), qsizetype(s.section.size()));
        if (!schemaOrder.contains(section))
            schemaOrder.insert(section, schemaOrder.size());
    }

    const auto check = [&](const QString &what) {
        QStringList runs;
        for (int row = 0; row < both->rowCount(); ++row) {
            const QString s = both->index(row).data(ThemeSettingsModel::SectionRole).toString();
            if (runs.isEmpty() || runs.last() != s)
                runs.append(s);
        }
        QVERIFY2(QSet<QString>(runs.begin(), runs.end()).size() == runs.size(), qPrintable(what + ": a section is in two runs"));
        QVERIFY2(both->sections().size() == runs.size(), qPrintable(what + ": sections() disagrees with the rows"));
        for (int i = 1; i < runs.size(); ++i)
            QVERIFY2(schemaOrder.value(runs[i - 1]) < schemaOrder.value(runs[i]),
                     qPrintable(what + ": " + runs[i - 1] + " before " + runs[i]));
    };

    check("no filter");
    for (const QString &text : {"width", "size", "text", "hover", "label", "color", "radius", "height", "font",
                                "background", "border", "opacity", "tag", "a"}) {
        both->setFilterText(text);
        check("search " + text);
    }
    both->setFilterText("");
    for (const ThemeSchema::Group &g : ThemeSchema::groups()) {
        const QString name = QString::fromUtf8(g.name.data(), qsizetype(g.name.size()));
        both->setGroup(name);
        check("group " + name);
    }
    both->setGroup("");
    for (const QString &show : {"colors", "style"}) {
        both->setShow(show);
        check("show " + show);
    }
}

// A setting that follows another takes the target's value, so its range must hold the target's.
void ThemeTest::followersAcceptTheirTargetsRange()
{
    QHash<QString, ThemeSchema::Setting> byKey;
    const auto nameOf = [](const ThemeSchema::Setting &s) {
        return QString::fromUtf8(s.section.data(), qsizetype(s.section.size())) + u'.'
            + QString::fromUtf8(s.key.data(), qsizetype(s.key.size()));
    };
    for (const ThemeSchema::Setting &s : ThemeSchema::settings())
        byKey.insert(nameOf(s), s);
    int followers = 0;
    QStringList narrow;
    for (const ThemeSchema::Setting &s : ThemeSchema::settings()) {
        if (s.type != ThemeSchema::Type::Int && s.type != ThemeSchema::Type::Real)
            continue;
        const QString def = QString::fromUtf8(s.def.data(), qsizetype(s.def.size()));
        if (!def.startsWith(u'@'))
            continue;
        ++followers;
        QVERIFY2(byKey.contains(def.mid(1)), qPrintable(nameOf(s) + " follows " + def));
        const ThemeSchema::Setting &target = byKey.value(def.mid(1));
        if (s.min > target.min || s.max < target.max)
            narrow.append(QStringLiteral("%1 (%2..%3) follows %4 (%5..%6)")
                              .arg(nameOf(s)).arg(s.min).arg(s.max).arg(def.mid(1)).arg(target.min).arg(target.max));
    }
    QVERIFY(followers > 0);
    QVERIFY2(narrow.isEmpty(), qPrintable(narrow.join('\n')));
}

// The settings nothing reads were deleted; a user file that still sets one gets the usual unknown-key problem.
void ThemeTest::deletedSettingsAreUnknownKeys()
{
    QSet<QString> known;
    for (const ThemeSchema::Setting &s : ThemeSchema::settings())
        known.insert(QString::fromUtf8(s.section.data(), qsizetype(s.section.size())) + u'.'
                     + QString::fromUtf8(s.key.data(), qsizetype(s.key.size())));
    for (const char *full : {"about.close_size", "about.close_margin", "about.close_color",
                             "about.close_hover_color", "tooltip.background_end", "tooltip.gradient_direction",
                             "game_editor.update_notes_height", "game_editor.chip_background",
                             "stat_chip.button_height"})
        QVERIFY2(!known.contains(QLatin1String(full)), full);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\ncolors = \"Old\"\nstyle = \"Old\"\n");
    write(dataDir + "/themes/colors/Old.toml", "[about]\nclose_color = \"#ff0000\"\n[tooltip]\nbackground_end = \"#00ff00\"\n");
    write(dataDir + "/themes/styles/Old.toml", "[tooltip]\ngradient_direction = \"right\"\n[stat_chip]\nbutton_height = 40\n");
    Theme theme(dataDir);
    const QStringList problems = theme.problems();
    QCOMPARE(problems.size(), 4);
    for (const QString &p : problems)
        QVERIFY2(p.contains("unknown", Qt::CaseInsensitive), qPrintable(p));
}

void ThemeTest::customizeModelListsBothHalves()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *both = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());
    auto *colors = qobject_cast<ThemeSettingsModel *>(theme.colorsSchema());
    auto *style = qobject_cast<ThemeSettingsModel *>(theme.styleSchema());
    const auto full = [](ThemeSettingsModel *m, int row) {
        const QModelIndex i = m->index(row);
        return i.data(ThemeSettingsModel::SectionRole).toString() + u'.' + i.data(ThemeSettingsModel::KeyRole).toString();
    };

    QCOMPARE(both->rowCount(), colors->rowCount() + style->rowCount());
    QSet<QString> seen;
    for (int row = 0; row < both->rowCount(); ++row) {
        QVERIFY2(!seen.contains(full(both, row)), qPrintable(full(both, row)));
        seen.insert(full(both, row));
    }
    for (int row = 0; row < colors->rowCount(); ++row)
        QVERIFY(seen.contains(full(colors, row)));
    for (int row = 0; row < style->rowCount(); ++row)
        QVERIFY(seen.contains(full(style, row)));

    // Each section is one run, and within each sub-heading colors come before style.
    QSet<QString> closed;
    QString section;
    bool sawStyle = false;
    for (int row = 0; row < both->rowCount(); ++row) {
        const QModelIndex i = both->index(row);
        const QString s = i.data(ThemeSettingsModel::SectionRole).toString();
        const QString half = i.data(ThemeSettingsModel::HalfRole).toString();
        if (s != section) {
            if (!section.isEmpty())
                closed.insert(section);
            QVERIFY2(!closed.contains(s), qPrintable(s));
            section = s;
            sawStyle = false;
            QVERIFY(i.data(ThemeSettingsModel::FirstInSectionRole).toBool());
        }
        if (i.data(ThemeSettingsModel::FirstInCardRole).toBool())
            sawStyle = false;
        if (half == "style")
            sawStyle = true;
        else
            QVERIFY2(!sawStyle, qPrintable(full(both, row)));
    }

    // The show filter trims rows and sections; the half models ignore it.
    both->setShow("colors");
    QCOMPARE(both->rowCount(), colors->rowCount());
    QVERIFY(both->firstRow("hero") >= 0);
    QCOMPARE(both->firstRow("radius"), -1);
    for (const QVariant &s : both->sections())
        QVERIFY(colors->firstRow(s.toMap().value("name").toString()) >= 0);
    both->setShow("style");
    QCOMPARE(both->rowCount(), style->rowCount());
    QCOMPARE(both->sections().size(), style->sections().size());
    const int styleRows = style->rowCount();
    style->setShow("colors");
    QCOMPARE(style->rowCount(), styleRows);
    both->setShow("all");
    QCOMPARE(both->rowCount(), colors->rowCount() + style->rowCount());

    // changedCount counts both halves; changedOnly and show combine.
    QCOMPARE(both->changedCount(), 0);
    theme.setValue("palette", "accent", QColor("#123456"));
    theme.setValue("radius", "medium", 21);
    QCOMPARE(both->changedCount(), colors->changedCount() + style->changedCount());
    QCOMPARE(both->changedCount(), 2);
    both->setChangedOnly(true);
    QCOMPARE(both->rowCount(), 2);
    QCOMPARE(full(both, 0), QStringLiteral("palette.accent"));
    both->setShow("style");
    QCOMPARE(both->rowCount(), 1);
    QCOMPARE(both->changedCount(), 2);
}

// A color edit and a radius edit land in different files; undoing all of them puts both back.
void ThemeTest::editsRouteByHalf()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.beginEditSession();
    theme.setValue("palette", "accent", QColor("#00ff00"));
    QTest::qWait(700);
    QVERIFY(QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QVERIFY(!QFile::exists(dataDir + "/themes/styles/Soft.toml"));
    QVERIFY(!read(dataDir + "/themes/colors/Ember.toml").contains("[radius]"));

    theme.setValue("radius", "medium", 20);
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/styles/Soft.toml").contains("medium = 20"));
    QVERIFY(!read(dataDir + "/themes/styles/Soft.toml").contains("accent"));
    QVERIFY(!read(dataDir + "/themes/colors/Ember.toml").contains("medium"));

    QCOMPARE(theme.activeFile("palette", "accent"), QStringLiteral("Ember.toml"));
    QCOMPARE(theme.activeFile("radius", "medium"), QStringLiteral("Soft.toml"));
    QCOMPARE(theme.sourceLabel("palette", "accent"), QStringLiteral("Ember.toml (colors)"));
    QCOMPARE(theme.sourceLabel("radius", "medium"), QStringLiteral("Soft.toml (style)"));
    QCOMPARE(theme.sessionChanges().size(), 2);

    theme.revertValue("radius", "medium");
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 8);
    QCOMPARE(theme.sessionChanges().size(), 1);

    theme.setValue("radius", "medium", 20);
    theme.revertAll();
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 8);
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24"));
    QVERIFY(theme.sessionChanges().isEmpty());
    QTest::qWait(700);
    QVERIFY(!read(dataDir + "/themes/styles/Soft.toml").contains("medium"));
    QVERIFY(!read(dataDir + "/themes/colors/Ember.toml").contains("accent"));
}

void ThemeTest::switchingTheStyleStartsANewSession()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    theme.beginEditSession();
    theme.setValue("palette", "accent", QColor("#00ff00"));
    QCOMPARE(theme.sessionChanges().size(), 1);

    theme.setStyle("Round");
    QVERIFY(theme.sessionChanges().isEmpty());
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 12);
    // The colors edit was saved, not lost, and the colors didn't change.
    QVERIFY(read(dataDir + "/themes/colors/Ember.toml").contains("accent = \"#00ff00\""));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#00ff00"));
}

void ThemeTest::resetToBuiltInRemovesTheLayer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QVERIFY(!theme.canResetToBuiltIn("colors"));
    QVERIFY(!theme.resetToBuiltIn("colors"));

    theme.beginEditSession();
    theme.setValue("palette", "accent", QColor("#00ff00"));
    theme.setValue("radius", "medium", 20);
    QTest::qWait(700);
    QVERIFY(theme.canResetToBuiltIn("colors"));
    QVERIFY(theme.canResetToBuiltIn("style"));
    QVERIFY(!theme.canResetToBuiltIn("theme"));

    QVERIFY(theme.resetToBuiltIn("colors"));
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QVERIFY(QFile::exists(dataDir + "/themes/styles/Soft.toml"));
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24"));
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 20);
    QVERIFY(!theme.canResetToBuiltIn("colors"));
    // Only the style's change is left to undo.
    QCOMPARE(theme.sessionChanges().size(), 1);

    // Unsaved edits of that half go with it.
    theme.setValue("palette", "accent", QColor("#0000ff"));
    QVERIFY(theme.resetToBuiltIn("style"));
    QTest::qWait(700);
    QVERIFY(!QFile::exists(dataDir + "/themes/styles/Soft.toml"));
    QCOMPARE(theme.resolvedValue("radius", "medium").toInt(), 8);
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#0000ff"));

    // A user's own file isn't a layer on a built-in.
    QVERIFY(theme.createColors("mine", "Ember"));
    QVERIFY(theme.createStyle("mine", "Soft"));
    QVERIFY(!theme.canResetToBuiltIn("colors"));
    QVERIFY(QFile::exists(dataDir + "/themes/colors/mine.toml"));
}

void ThemeTest::openingAnUneditedBuiltInWritesTheHeaderFirst()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);

    Theme theme(dataDir);
    QVERIFY(!QFile::exists(dataDir + "/themes/colors/Ember.toml"));
    QCOMPARE(theme.colorsFilePath(), dataDir + "/themes/colors/Ember.toml");
    const QString header = read(dataDir + "/themes/colors/Ember.toml");
    QVERIFY2(header.startsWith("# Your changes to the built-in Ember colors"), qPrintable(header));
    QVERIFY(header.contains("themes/colors/reference.toml"));

    QCOMPARE(theme.styleFilePath(), dataDir + "/themes/styles/Soft.toml");
    QVERIFY(read(dataDir + "/themes/styles/Soft.toml").contains("built-in Soft style"));
    QVERIFY(read(dataDir + "/themes/styles/Soft.toml").contains("themes/styles/reference.toml"));

    // The file with only comments changes nothing, and a later edit keeps the header.
    QTRY_VERIFY(theme.problems().isEmpty());
    QCOMPARE(theme.resolvedValue("palette", "accent").value<QColor>(), QColor("#e15f24"));
    theme.setValue("palette", "accent", QColor("#00ff00"));
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/colors/Ember.toml").startsWith("# Your changes"));
    QVERIFY(read(dataDir + "/themes/colors/Ember.toml").contains("accent = \"#00ff00\""));

    // A file of the user's own starts empty.
    QVERIFY(theme.createColors("mine", "Ember"));
    QVERIFY(theme.createStyle("mine", "Soft"));
    QFile::remove(dataDir + "/themes/colors/mine.toml");
    QCOMPARE(theme.colorsFilePath(), dataDir + "/themes/colors/mine.toml");
    QCOMPARE(read(dataDir + "/themes/colors/mine.toml"), QString());
}

// A heading starts a card inside its section; headings with no matching rows are left out.
void ThemeTest::subHeadingsGroupSettingsIntoCards()
{
    for (const ThemeSchema::Setting &s : ThemeSchema::settings())
        QVERIFY2(!s.heading, qPrintable(QString::fromUtf8(s.key)));
    const auto headings = ThemeSchema::headings();
    QVERIFY(!headings.empty());
    for (size_t i = 0; i < headings.size(); ++i) {
        const ThemeSchema::Heading &h = headings[i];
        QVERIFY(h.first < int(ThemeSchema::settings().size()));
        QCOMPARE(ThemeSchema::settings()[h.first].section, h.section);
        if (i > 0)
            QVERIFY(h.first > headings[i - 1].first);
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *both = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());

    const auto section = [&](const QString &name) {
        for (const QVariant &s : both->sections()) {
            if (s.toMap().value("name") == name)
                return s.toMap();
        }
        return QVariantMap();
    };
    QVERIFY(section("palette").value("subsections").toList().isEmpty());
    const QVariantList sidebar = section("settings_window").value("subsections").toList();
    QCOMPARE(sidebar.size(), 6);
    QCOMPARE(sidebar.first().toMap().value("title").toString(), QStringLiteral("Window"));

    int total = 0;
    for (const QVariant &s : sidebar)
        total += s.toMap().value("count").toInt();
    int rows = 0;
    for (int row = 0; row < both->rowCount(); ++row) {
        const QModelIndex i = both->index(row);
        if (i.data(ThemeSettingsModel::SectionRole).toString() != QStringLiteral("settings_window"))
            continue;
        ++rows;
        QVERIFY(!i.data(ThemeSettingsModel::SubsectionRole).toString().isEmpty());
        if (i.data(ThemeSettingsModel::FirstInCardRole).toBool())
            QVERIFY(row == 0 || i.data(ThemeSettingsModel::SubsectionRole)
                                    != both->index(row - 1).data(ThemeSettingsModel::SubsectionRole));
    }
    QCOMPARE(total, rows);

    const int popup = both->firstRow("settings_window", "Theme popup");
    QVERIFY(popup > both->firstRow("settings_window", "Sidebar"));
    QVERIFY(both->index(popup).data(ThemeSettingsModel::FirstInCardRole).toBool());
    QVERIFY(both->index(popup - 1).data(ThemeSettingsModel::LastInCardRole).toBool());
    QCOMPARE(both->firstRow("settings_window", "Nope"), -1);

    // Searching narrows each card; a heading with nothing left disappears.
    both->setFilterText(QStringLiteral("key_chip"));
    const QVariantList narrowed = section("settings_window").value("subsections").toList();
    QCOMPARE(narrowed.size(), 1);
    QCOMPARE(narrowed.first().toMap().value("title").toString(), QStringLiteral("Pages"));
    QCOMPARE(both->firstRow("settings_window", "Sidebar"), -1);
}

namespace {
QModelIndex findRow(ThemeSettingsModel *model, const QString &section, const QString &key)
{
    const int row = model->rowOf(section, key);
    return row < 0 ? QModelIndex() : model->index(row);
}

QStringList rowKeys(ThemeSettingsModel *model)
{
    QStringList out;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex i = model->index(row);
        out.append(i.data(ThemeSettingsModel::SectionRole).toString() + u'.'
                   + i.data(ThemeSettingsModel::KeyRole).toString());
    }
    return out;
}

int groupCount(ThemeSettingsModel *model, const QString &name)
{
    for (const QVariant &g : model->groups()) {
        if (g.toMap().value("name") == name)
            return g.toMap().value("count").toInt();
    }
    return -1;
}
}

void ThemeTest::schemaModelLinks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());
    const auto role = [&](const char *section, const char *key, ThemeSettingsModel::Role r) {
        const QModelIndex i = findRow(model, section, key);
        return i.isValid() ? i.data(r) : QVariant();
    };

    QCOMPARE(role("filters", "sort_radius", ThemeSettingsModel::LinkTargetRole).toString(),
             QStringLiteral("radius.small"));
    // A bare palette name is a palette color.
    QCOMPARE(role("controls", "input_border", ThemeSettingsModel::LinkTargetRole).toString(),
             QStringLiteral("palette.border"));
    QCOMPARE(role("hero", "placeholder_hue_shift", ThemeSettingsModel::LinkTargetRole).toString(), QString());

    // Direct links only: a chain counts once per step.
    int toSearch = 0;
    int toLayout = 0;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QString target = model->index(row).data(ThemeSettingsModel::LinkTargetRole).toString();
        toSearch += target == QLatin1String("search.border_width");
        toLayout += target == QLatin1String("layout.border_width");
    }
    QVERIFY(toSearch >= 2);
    QCOMPARE(role("search", "border_width", ThemeSettingsModel::FollowersRole).toInt(), toSearch);
    QCOMPARE(role("layout", "border_width", ThemeSettingsModel::FollowersRole).toInt(), toLayout);
    QCOMPARE(role("filters", "sort_radius", ThemeSettingsModel::FollowersRole).toInt(), 0);

    // Own value: the default links, the theme sets a plain value.
    const int small = role("radius", "small", ThemeSettingsModel::FollowersRole).toInt();
    QVERIFY(small > 1);
    QVERIFY(!role("filters", "sort_radius", ThemeSettingsModel::OwnValueRole).toBool());
    theme.setValue("filters", "sort_radius", 5);
    QVERIFY(role("filters", "sort_radius", ThemeSettingsModel::OwnValueRole).toBool());
    QCOMPARE(role("filters", "sort_radius", ThemeSettingsModel::LinkTargetRole).toString(), QString());
    QCOMPARE(role("radius", "small", ThemeSettingsModel::FollowersRole).toInt(), small - 1);
    // A plain default never gets the tag, even when changed.
    theme.setValue("hero", "placeholder_hue_shift", 0.3);
    QVERIFY(!role("hero", "placeholder_hue_shift", ThemeSettingsModel::OwnValueRole).toBool());
    // Writing a link again follows it again.
    theme.setValue("filters", "sort_radius", QStringLiteral("@radius.small"));
    QVERIFY(!role("filters", "sort_radius", ThemeSettingsModel::OwnValueRole).toBool());
    QCOMPARE(role("radius", "small", ThemeSettingsModel::FollowersRole).toInt(), small);

    // The following filter lists the direct followers only.
    model->setFollowing("search.border_width");
    QCOMPARE(model->rowCount(), toSearch);
    QVERIFY(rowKeys(model).contains("filter_button.border_width"));
    QVERIFY(!rowKeys(model).contains("search.border_width"));
    QCOMPARE(model->following(), QStringLiteral("search.border_width"));
}

void ThemeTest::schemaModelGroups()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());
    const int all = model->rowCount();

    const QVariantList groups = model->groups();
    QCOMPARE(groups.first().toMap().value("name").toString(), QStringLiteral("everything"));
    QCOMPARE(groups.first().toMap().value("count").toInt(), all);

    model->setGroup("corners");
    QVERIFY(rowKeys(model).contains("filters.sort_radius"));
    QVERIFY(rowKeys(model).contains("radius.tiny"));
    QVERIFY(!rowKeys(model).contains("filters.heading_font_size"));
    QCOMPARE(model->rowCount(), groupCount(model, "corners"));

    model->setGroup("text_sizes");
    QVERIFY(rowKeys(model).contains("filters.heading_font_size"));
    QVERIFY(rowKeys(model).contains("font.small_size"));
    QVERIFY(rowKeys(model).contains("font.size"));
    QVERIFY(!rowKeys(model).contains("filters.sort_radius"));

    // A rule's wrong guess is fixed by the exceptions list.
    model->setGroup("spacing");
    QVERIFY(rowKeys(model).contains("layout.margin"));
    QVERIFY(!rowKeys(model).contains("font.label_letter_spacing"));
    model->setGroup("borders");
    QVERIFY(rowKeys(model).contains("layout.border_width"));
    QVERIFY(!rowKeys(model).contains("window_controls.resize_border"));
    QVERIFY(!rowKeys(model).contains("settings_window.window_border_radius"));
    model->setGroup("shadows");
    QVERIFY(rowKeys(model).contains("menu.popup_shadow_size"));
    model->setGroup("gradients");
    QVERIFY(rowKeys(model).contains("palette.background_end"));
    QVERIFY(rowKeys(model).contains("layout.gradient_direction"));

    // An unknown name means everything.
    model->setGroup("nonsense");
    QCOMPARE(model->group(), QStringLiteral("everything"));
    QCOMPARE(model->rowCount(), all);
}

void ThemeTest::schemaModelFilterCombinations()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(writeDataDir(dir));
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());

    model->setGroup("corners");
    const int corners = model->rowCount();
    // Show narrows a group; the group's count follows it.
    model->setShow("colors");
    QCOMPARE(model->rowCount(), 0);
    QCOMPARE(groupCount(model, "corners"), 0);
    model->setShow("style");
    QCOMPARE(model->rowCount(), corners);
    QCOMPARE(groupCount(model, "borders") > 0, true);

    // Changed narrows it further, and the group counts follow.
    theme.setValue("filters", "sort_radius", 5);
    model->setChangedOnly(true);
    QCOMPARE(rowKeys(model), QStringList{"filters.sort_radius"});
    QCOMPARE(groupCount(model, "corners"), 1);
    QCOMPARE(groupCount(model, "borders"), 0);
    // The search narrows it too.
    model->setFilterText("no such setting");
    QCOMPARE(model->rowCount(), 0);
    model->setFilterText("");
    model->setChangedOnly(false);

    // Shared values only keeps the shared sections, and combines with a group.
    model->setShow("all");
    model->setGroup("corners");
    const int allCorners = model->rowCount();
    model->setSharedOnly(true);
    QVERIFY(model->rowCount() > 0 && model->rowCount() < allCorners);
    QVERIFY(rowKeys(model).contains("radius.small"));
    QVERIFY(!rowKeys(model).contains("filters.sort_radius"));
    QCOMPARE(groupCount(model, "corners"), model->rowCount());
    for (const QVariant &s : model->sections())
        QVERIFY(s.toMap().value("shared").toBool());
    model->setSharedOnly(false);
    QCOMPARE(model->rowCount(), allCorners);
    model->setGroup("everything");

    // A group and following are one slot: picking one replaces the other.
    model->setGroup("corners");
    QSignalSpy groupChanged(model, &ThemeSettingsModel::groupChanged);
    QSignalSpy followingChanged(model, &ThemeSettingsModel::followingChanged);
    model->setFollowing("radius.small");
    QCOMPARE(model->group(), QStringLiteral("everything"));
    QCOMPARE(groupChanged.size(), 1);
    QVERIFY(model->rowCount() > 0);
    for (const QString &key : rowKeys(model)) {
        const QModelIndex i = findRow(model, key.section('.', 0, 0), key.section('.', 1));
        QCOMPARE(i.data(ThemeSettingsModel::LinkTargetRole).toString(), QStringLiteral("radius.small"));
    }
    model->setGroup("borders");
    QCOMPARE(model->following(), QString());
    QCOMPARE(followingChanged.size(), 2);
    model->setFollowing("radius.small");
    QCOMPARE(model->group(), QStringLiteral("everything"));

    // Following combines with Show: radius.small has only style followers.
    model->setShow("colors");
    QCOMPARE(model->rowCount(), 0);
    model->setShow("all");
    // Clearing the group alone leaves following as it is.
    model->setGroup("everything");
    QCOMPARE(model->following(), QStringLiteral("radius.small"));
    model->setFollowing("");
    QCOMPARE(model->rowCount() > 0, true);
}

void ThemeTest::schemaModelKeepsEditedFollowers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/themes/styles/own.toml", "[filters]\nsort_radius = 5\n");
    Theme theme(dataDir);
    auto *model = qobject_cast<ThemeSettingsModel *>(theme.customizeSchema());
    model->setFollowing("radius.small");
    const QStringList followers = rowKeys(model);
    QVERIFY(followers.contains("filters.sort_radius"));

    // An edit unlinks the setting, but its row stays and nothing is rebuilt.
    QSignalSpy reset(model, &ThemeSettingsModel::modelReset);
    theme.setValue("filters", "sort_radius", 3);
    QCOMPARE(findRow(model, "filters", "sort_radius").data(ThemeSettingsModel::LinkTargetRole).toString(), QString());
    QCOMPARE(rowKeys(model), followers);
    QCOMPARE(reset.size(), 0);

    // Other filters narrow the view without forgetting it.
    model->setShow("colors");
    QCOMPARE(model->rowCount(), 0);
    model->setShow("all");
    QCOMPARE(rowKeys(model), followers);

    // Following again lists the direct followers as they are now.
    model->setFollowing("");
    model->setFollowing("radius.small");
    QCOMPARE(model->rowCount(), followers.size() - 1);
    QVERIFY(!rowKeys(model).contains("filters.sort_radius"));

    // So does switching themes.
    theme.useDefault("filters", "sort_radius");
    theme.setValue("filters", "sort_radius", 3);
    QVERIFY(rowKeys(model).contains("filters.sort_radius"));
    theme.setStyle("own");
    QCOMPARE(theme.activeStyle(), QStringLiteral("own"));
    QVERIFY(model->rowCount() > 0);
    QVERIFY(!rowKeys(model).contains("filters.sort_radius"));
}

void ThemeTest::rowMenuDescribesEachItem()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\nstyle = \"child\"\n");
    write(dataDir + "/themes/styles/base.toml", "extends = \"Soft\"\n[radius]\nsmall = 7\n");
    write(dataDir + "/themes/styles/child.toml", "extends = \"base\"\n[radius]\nlarge = 20\n[filters]\nsort_radius = 3\n");
    Theme theme(dataDir);

    // Set by the active file over its parent: removing falls back to the parent's value.
    QVariantMap menu = theme.rowMenu("radius", "large");
    QCOMPARE(menu.value("file").toString(), QStringLiteral("child.toml"));
    QCOMPARE(menu.value("fallback").toString(), QStringLiteral("12"));
    QCOMPARE(menu.value("fromParent").toBool(), false);
    QCOMPARE(menu.value("revert").toString(), QString());

    // Set by the active file where the parent has nothing: it falls back to the link.
    menu = theme.rowMenu("filters", "sort_radius");
    QCOMPARE(menu.value("fallback").toString(), QStringLiteral("radius.small, 7"));
    QCOMPARE(menu.value("defaultTarget").toString(), QStringLiteral("radius.small"));
    QCOMPARE(menu.value("defaultValue").toString(), QStringLiteral("7"));
    QCOMPARE(menu.value("current").toString(), QStringLiteral("3"));

    // Set only by the parent theme.
    menu = theme.rowMenu("radius", "small");
    QCOMPARE(menu.value("fromParent").toBool(), true);
    QVERIFY(!menu.contains("file"));
    QCOMPARE(menu.value("default").toString(), QStringLiteral("6"));
    QCOMPARE(menu.value("current").toString(), QStringLiteral("7"));

    // Not set anywhere, with a plain default.
    menu = theme.rowMenu("hero", "placeholder_hue_shift");
    QVERIFY(!menu.contains("file"));
    QCOMPARE(menu.value("fromParent").toBool(), false);
    QCOMPARE(menu.value("defaultTarget").toString(), QString());

    // Opening the menu adds nothing to the problems.
    QCOMPARE(theme.problems().size(), 0);
}

void ThemeTest::rowMenuWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    write(dataDir + "/settings.toml", "[appearance]\nstyle = \"child\"\n");
    write(dataDir + "/themes/styles/child.toml", "extends = \"Soft\"\n");
    Theme theme(dataDir);

    // Unlinking writes the value the link resolves to.
    theme.useOwnValue("filters", "sort_radius");
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/styles/child.toml").contains("sort_radius = 6"));

    // Following the link again writes it.
    theme.useDefault("filters", "sort_radius");
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/styles/child.toml").contains("sort_radius = \"@radius.small\""));

    // A value from the parent theme goes back to the schema default.
    theme.useDefault("radius", "small");
    QTest::qWait(700);
    QVERIFY(read(dataDir + "/themes/styles/child.toml").contains("small = 6"));
}

void ThemeTest::unknownSettingsCanBeDeletedAndPutBack()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    const QString colorsPath = dataDir + "/themes/colors/Ember.toml";
    const QString stylePath = dataDir + "/themes/styles/Soft.toml";
    const QByteArray colors = "# mine\n[rail]\nlogo_mark = \"#ff0000\"\nbackground = \"#101010\"\n";
    const QByteArray style = "[rail]\nwidth = 90\n# old\nupdate_dot_border_width = 2\nnope = 1\n[layout]\nspacing = \"x\"\n";
    write(colorsPath, colors);
    write(stylePath, style);
    Theme theme(dataDir);
    QCOMPARE(theme.problems().size(), 4);

    QStringList unknown;
    for (const QString &problem : theme.problems()) {
        if (!theme.unknownSetting(problem).isEmpty())
            unknown.append(problem);
    }
    // The out-of-place value is a problem of another kind.
    QCOMPARE(unknown.size(), 3);
    QCOMPARE(theme.unknownSetting(unknown.first()).value("setting").toString(), QStringLiteral("rail.logo_mark"));
    QCOMPARE(theme.unknownSetting(unknown.first()).value("file").toString(), QStringLiteral("themes/colors/Ember.toml"));

    // Reading the files for a preview records nothing new and forgets nothing.
    theme.preview("Ember", "Soft");
    QCOMPARE(theme.unknownSetting(unknown.first()).value("setting").toString(), QStringLiteral("rail.logo_mark"));

    QSignalSpy problemsChanged(&theme, &Theme::problemsChanged);
    QVariantMap result = theme.removeUnknownSettings(unknown);
    QCOMPARE(result.value("removed").toInt(), 3);
    QCOMPARE(result.value("error").toString(), QString());
    QVERIFY(!problemsChanged.isEmpty());
    QCOMPARE(theme.problems().size(), 1);
    QCOMPARE(read(colorsPath), QStringLiteral("# mine\n[rail]\nbackground = \"#101010\"\n"));
    QCOMPARE(read(stylePath), QStringLiteral("[rail]\nwidth = 90\n# old\n[layout]\nspacing = \"x\"\n"));

    QCOMPARE(theme.undoRemoveUnknownSettings(result.value("token").toULongLong()), QString());
    QCOMPARE(read(colorsPath), QString::fromUtf8(colors));
    QCOMPARE(read(stylePath), QString::fromUtf8(style));
    QCOMPARE(theme.problems().size(), 4);

    // Two removals from one file: the older waits for the newer.
    const auto older = theme.removeUnknownSettings({unknown.at(0)}).value("token").toULongLong();
    const auto newer = theme.removeUnknownSettings(theme.problems()).value("token").toULongLong();
    QVERIFY(theme.undoRemoveUnknownSettings(older).contains("Undo the newer change first."));
    QCOMPARE(theme.undoRemoveUnknownSettings(newer), QString());
    QCOMPARE(theme.undoRemoveUnknownSettings(older), QString());
    QCOMPARE(read(colorsPath), QString::fromUtf8(colors));
    QCOMPARE(read(stylePath), QString::fromUtf8(style));

    // Undo leaves a file edited since the removal alone, and still restores the other.
    result = theme.removeUnknownSettings(unknown);
    QCOMPARE(result.value("removed").toInt(), 3);
    write(colorsPath, "[rail]\nbackground = \"#202020\"\n");
    const QString error = theme.undoRemoveUnknownSettings(result.value("token").toULongLong());
    QVERIFY2(error.contains("themes/colors/Ember.toml"), qPrintable(error));
    QCOMPARE(read(colorsPath), QStringLiteral("[rail]\nbackground = \"#202020\"\n"));
    QCOMPARE(read(stylePath), QString::fromUtf8(style));
}

// Settings an earlier version had: no lookalike is suggested, and they delete like any unknown one.
void ThemeTest::removedSettingsAreSaidToBeRemoved()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    const QString stylePath = dataDir + "/themes/styles/Soft.toml";
    write(stylePath, "[game_editor]\ncheck_size = 18\ncheck_mark = \"#ffffff\"\nchecker_sise = 4\n");
    Theme theme(dataDir);

    const QStringList problems = theme.problems();
    QCOMPARE(problems.size(), 3);
    QCOMPARE(problems.at(0), QStringLiteral("themes/styles/Soft.toml:3: the setting game_editor.check_mark was removed"));
    QCOMPARE(problems.at(1), QStringLiteral("themes/styles/Soft.toml:2: the setting game_editor.check_size was removed"));
    // A misspelled name is still told what it may have meant.
    QVERIFY2(problems.at(2).contains(QStringLiteral("unknown setting game_editor.checker_sise — did you mean")),
             qPrintable(problems.at(2)));
    QCOMPARE(theme.unknownSetting(problems.at(1)).value("setting").toString(),
             QStringLiteral("game_editor.check_size"));

    QCOMPARE(theme.removeUnknownSettings(problems).value("removed").toInt(), 3);
    QCOMPARE(theme.problems(), QStringList());
    QCOMPARE(read(stylePath), QStringLiteral("[game_editor]\n"));
}

void ThemeTest::aFailedDeletionIsReportedAndLeavesTheFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dataDir = writeDataDir(dir);
    const QString stylePath = dataDir + "/themes/styles/Soft.toml";
    // A table where a setting goes: taking out its first line alone would break the file.
    const QByteArray style = "[rail.extra]\na = 1\n";
    write(stylePath, style);
    Theme theme(dataDir);
    QCOMPARE(theme.problems().size(), 1);

    const QVariantMap result = theme.removeUnknownSettings(theme.problems());
    QCOMPARE(result.value("removed").toInt(), 0);
    QVERIFY2(result.value("error").toString().startsWith("rail.extra from themes/styles/Soft.toml: "),
             qPrintable(result.value("error").toString()));
    QCOMPARE(read(stylePath), QString::fromUtf8(style));
    QCOMPARE(theme.problems().size(), 1);
}

void ThemeTest::failedWritesStayInProblems()
{
    if (geteuid() == 0)
        QSKIP("root writes into a read-only folder");
    Problems::instance()->clear();
    QTemporaryDir dir;
    const QString data = writeDataDir(dir);
    Theme theme(data);
    const QString colors = data + "/themes/colors";
    const QString night = colors + "/Night.toml";

    // A new theme file the folder refuses (Create in New colors, Save theme).
    LockedFolder locked(colors);
    QVERIFY(locked.locked());
    QVERIFY(!theme.createColors("Night", "Ember"));
    QCOMPARE(problemsFrom("theme", night), QStringList{"could not create " + night});
    locked.unlock();
    LockedFolder lockedThemes(data + "/themes");
    QVERIFY(!theme.saveTheme("Evening"));
    QCOMPARE(problemsFrom("theme", data + "/themes/Evening.toml").size(), 1);
    lockedThemes.unlock();

    QVERIFY(theme.createColors("Night", "Ember"));
    QCOMPARE(problemsFrom("theme", night), QStringList());

    // Renaming it, and an edit of it that can't be saved.
    LockedFolder again(colors);
    QVERIFY(!theme.renameColors("Night", "Dusk"));
    QCOMPARE(problemsFrom("theme", night).filter("could not rename").size(), 1);
    theme.setValue("palette", "accent", "#ff0000");
    QTRY_COMPARE(problemsFrom("theme", night).filter("could not save palette.accent").size(), 1);
    // A reload starts the theme's own warnings over; the failure stays until the file is written.
    theme.setColors("Ember");
    QVERIFY(theme.problems().isEmpty());
    QCOMPARE(problemsFrom("theme", night).size(), 1);
    // Dismissing it leaves nothing behind: a failed write isn't also one of the theme's warnings.
    QVERIFY(!theme.renameColors("Night", "Dusk"));
    const QStringList failed = problemsFrom("theme");
    QVERIFY(!failed.isEmpty());
    for (const QString &message : failed)
        Problems::instance()->dismiss(message);
    QCOMPARE(problemsFrom("theme"), QStringList());
    again.unlock();
    QVERIFY(theme.renameColors("Night", "Dusk"));
    QCOMPARE(problemsFrom("theme", night), QStringList());
}

// A settings.toml that doesn't parse (as a theme name with a line break once left it) is listed, and so is
// the switch it then refuses.
// A notice about a theme, an ignored line or a new custom color is only listed.
void ThemeTest::onlyAThemeFileThatDoesNotParseLightsTheDot()
{
    Problems::instance()->clear();
    QTemporaryDir dir;
    const QString data = writeDataDir(dir);
    write(data + "/themes/colors/Loop.toml", "extends = \"Loop2\"\n[palette]\nacent = \"#ff0000\"\n");
    write(data + "/themes/colors/Loop2.toml", "extends = \"Loop\"\n[radius]\nlarge = 1\n");
    write(data + "/themes/styles/Odd.toml", "[rail]\nnope = 1\nwidth = \"wide\"\n");
    write(data + "/settings.toml", "[appearance]\ncolors = \"Loop\"\nstyle = \"Odd\"\n");

    Theme theme(data);
    const QString listed = problemsFrom("theme").join(u'\n');
    for (const char *notice : {"extend each other in a loop", "new custom color", "belongs to a theme's",
                               "unknown setting rail.nope", "rail.width"})
        QVERIFY2(listed.contains(QLatin1String(notice)), qPrintable(listed));
    QCOMPARE(seriousFrom("theme"), QStringList());

    theme.setStyle("Gone");
    QVERIFY(!problemsFrom("theme").filter("\"Gone\" not found").isEmpty());
    QCOMPARE(seriousFrom("theme"), QStringList());

    write(data + "/themes/styles/Broken.toml", "[radius\n");
    theme.setStyle("Broken");
    const QStringList serious = seriousFrom("theme");
    QCOMPARE(serious.size(), 1);
    QVERIFY2(serious.first().startsWith("themes/styles/Broken.toml:1: "), qPrintable(serious.first()));

    // Reading other themes for their previews adds nothing.
    theme.preview("Nord", "Broken");
    theme.setStyle("Soft");
    QCOMPARE(seriousFrom("theme"), QStringList());
}

void ThemeTest::brokenSettingsGoToProblems()
{
    Problems::instance()->clear();
    QTemporaryDir dir;
    const QString data = writeDataDir(dir);
    const QString settings = data + "/settings.toml";
    write(settings, "[appearance]\ncolors = \"a\nb\"\n");
    Theme theme(data);
    QCOMPARE(problemsFrom("theme", settings), QStringList());

    theme.setColors("Nord");
    QCOMPARE(problemsFrom("theme", settings).filter("could not switch theme").size(), 1);
    write(settings, "[appearance]\ncolors = \"Ember\"\n");
    theme.setColors("Nord");
    QCOMPARE(problemsFrom("theme", settings), QStringList());

    write(data + "/themes/colors/Loose.toml", "accent = \"#ff0000\"\n");
    theme.setColors("Loose");
    QCOMPARE(problemsFrom("theme", data + "/themes/colors/Loose.toml"),
             QStringList{"themes/colors/Loose.toml:1: \"accent\" must be inside a [section]"});
}

QTEST_MAIN(ThemeTest)
#include "theme_test.moc"
