cmake_minimum_required(VERSION 3.21)

project(Lattis VERSION 1.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Rebuilds after a header edit, and builds in a fresh worktree, mostly hit the cache. A launcher the caller
# passed (-DCMAKE_CXX_COMPILER_LAUNCHER=...) wins.
if(NOT CMAKE_CXX_COMPILER_LAUNCHER)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    endif()
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Concurrent Network DBus Multimedia ShaderTools)
find_package(tomlplusplus 3 REQUIRED)
# Backups (.tar.zst); zstd threads need 3.6.
find_package(LibArchive 3.6 REQUIRED)
# The Ludusavi manifest (save locations of games), parsed once per download.
find_package(yaml-cpp REQUIRED)
# Ubuntu 22.04's yaml-cpp 0.7, which the AppImage builds on, exports the target without its namespace.
if(NOT TARGET yaml-cpp::yaml-cpp)
    add_library(yaml-cpp::yaml-cpp ALIAS yaml-cpp)
endif()

qt_standard_project_setup(REQUIRES 6.8)

# The app icon at the hicolor sizes (tools/logo/icons.js): the window icon and the installed
# icon.
set(APP_ICON_SIZES 16 24 32 48 64 128 256 512)
set(APP_ICONS)
foreach(size IN LISTS APP_ICON_SIZES)
    list(APPEND APP_ICONS resources/logo/icons/lattis-${size}.png)
endforeach()

# The setup guide's cover wall: Steam's library covers by app ID, in the wall's order
# (qml/setup/SetupCoverWall.qml lists the same IDs). Swapping the covers means replacing
# these files and that list.
set(COVER_IDS
    271590 1245620 1145360 367520 504230 292030 620 220 1091500 1174180 413150 105600 374320 814380 782330
    1086940 632470 1145350 753640 1092790 588650 268910 1057090 264710 1850570 1151640 1593500 1817070
    1687950 582010 2050650 524220 870780 1649240 1328670 976730 584400 250760 1627720 1888160 1244090
    553420 2138710 1817230)
set(COVER_IMAGES)
foreach(id IN LISTS COVER_IDS)
    list(APPEND COVER_IMAGES resources/covers/${id}.webp)
endforeach()

# The default platforms.toml and tags.toml, and the built-in emulator presets (see
# docs/code/library.md); the tests load them too.
set(LIBRARY_RESOURCES
    resources/platforms.toml
    resources/tags.toml
    resources/emulators/ares.toml
    resources/emulators/azahar.toml
    resources/emulators/blastem.toml
    resources/emulators/cemu.toml
    resources/emulators/dolphin.toml
    resources/emulators/duckstation.toml
    resources/emulators/eden.toml
    resources/emulators/flycast.toml
    resources/emulators/lichii.toml
    resources/emulators/mame.toml
    resources/emulators/melonds.toml
    resources/emulators/mgba.toml
    resources/emulators/pcsx2.toml
    resources/emulators/ppsspp.toml
    resources/emulators/punes.toml
    resources/emulators/rmg.toml
    resources/emulators/rpcs3.toml
    resources/emulators/ryubing.toml
    resources/emulators/shadps4.toml
    resources/emulators/snes9x.toml
)

qt_add_executable(lattis src/main.cpp)

set_source_files_properties(qml/components/Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/Motion.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/FailedSaves.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/SettingUndo.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/OpenDialogs.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/Frosting.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/components/UpdateInfo.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# licensed/ holds icons that may ship inside the app but not in the public repo; without it,
# the stand-ins in qml/components/LicensedIcons.qml build.
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/licensed/LicensedIcons.qml)
    set(licensed_icons licensed/LicensedIcons.qml)
else()
    set(licensed_icons qml/components/LicensedIcons.qml)
endif()
set_source_files_properties(${licensed_icons} PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS qml/components/LicensedIcons.qml)

qt_add_qml_module(lattis
    URI Launcher
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/TestHooks.qml
        # Generic building blocks
        qml/components/ActionShortcuts.qml
        qml/components/AppLogo.qml
        qml/components/DogLogo.qml
        qml/components/ArtPlaceholder.qml
        qml/components/FadeImage.qml
        qml/components/RareGlow.qml
        qml/components/IconWall.qml
        qml/components/Frost.qml
        qml/components/FrostBlur.qml
        qml/components/FrostSlice.qml
        qml/components/FrostLayer.qml
        qml/components/GameIcon.qml
        qml/components/CheckList.qml
        qml/components/PickList.qml
        qml/components/CollapseHeading.qml
        qml/components/GroupHeader.qml
        qml/components/Icon.qml
        qml/components/BusyIcon.qml
        qml/components/Spinner.qml
        qml/components/Stars.qml
        qml/components/RangeHistogram.qml
        qml/components/CalendarPopup.qml
        qml/components/DateInput.js
        qml/components/DateFieldHost.qml
        qml/components/DateTimeField.qml
        qml/components/DurationField.qml
        qml/components/IconButton.qml
        qml/components/IconPicker.qml
        qml/components/CollectionIconPicker.qml
        qml/components/CoverPill.qml
        qml/components/CoverPillHang.qml
        qml/components/Args.js
        qml/components/TagSearch.js
        qml/components/Icons.qml
        qml/components/Motion.qml
        qml/components/UpdateInfo.qml
        qml/components/FailedSaves.qml
        qml/components/SettingUndo.qml
        qml/components/OpenDialogs.qml
        qml/components/Frosting.qml
        qml/components/MotionColor.qml
        qml/components/MotionNumber.qml
        qml/components/DropdownEnter.qml
        qml/components/DropdownExit.qml
        qml/components/MotionPop.qml
        qml/components/PlainLabel.qml
        qml/components/PopLeave.qml
        qml/components/BoxBump.qml
        qml/components/MarkPop.qml
        qml/components/MotionSpring.qml
        qml/components/PopupEnter.qml
        qml/components/PopupExit.qml
        qml/components/MotionPopup.qml
        qml/components/MenuPopEnter.qml
        qml/components/MenuPopExit.qml
        qml/components/Unfold.qml
        qml/components/LogoScrim.qml
        qml/components/AppDialog.qml
        qml/components/ChoiceList.qml
        qml/components/DialogCard.qml
        qml/components/DialogAlsoRemove.qml
        qml/components/DialogColumnCard.qml
        qml/components/FoldFooter.qml
        qml/components/DialogFieldLabel.qml
        qml/components/DialogHeading.qml
        qml/components/DialogHint.qml
        qml/components/DialogRow.qml
        qml/components/DialogRowBox.qml
        qml/components/DialogPathHint.qml
        qml/components/DialogFacts.qml
        qml/components/DialogCallout.qml
        qml/components/StageSteps.qml
        qml/components/AnimatedHeight.qml
        qml/components/TailPath.qml
        qml/components/SettingsGroupHeading.qml
        qml/components/SettingsSectionHeader.qml
        qml/components/SettingsStrip.qml
        qml/components/SettingsLabeledRow.qml
        qml/components/SettingsCheckMark.qml
        qml/components/SettingsDivider.qml
        qml/components/KeyFields.qml
        qml/components/LazyFolderDialog.qml
        qml/components/Scrim.qml
        qml/components/PopoverBackground.qml
        qml/components/PopoverFocusRing.qml
        qml/components/PopoverHeading.qml
        qml/components/PopoverPressDip.qml
        qml/components/ScreenSwap.qml
        ${licensed_icons}
        qml/components/LaunchButton.qml
        qml/components/NoticeBar.qml
        qml/components/NotificationBadge.qml
        qml/components/BellSwing.qml
        qml/components/CaptionLabel.qml
        qml/components/CardFrame.qml
        qml/components/CardFrost.qml
        qml/components/PageBackground.qml
        qml/components/Card.qml
        qml/components/CardTitle.qml
        qml/components/CardLabel.qml
        qml/components/Muted.qml
        qml/components/StatChip.qml
        qml/components/Surface.qml
        qml/components/ChromeButton.qml
        qml/components/SegmentedToggle.qml
        qml/components/TextLink.qml
        qml/components/JustifiedFlow.qml
        qml/components/TagChip.qml
        qml/components/ExcludeMark.qml
        qml/components/ExcludeButton.qml
        qml/components/FilterChip.qml
        qml/components/ToggleChip.qml
        qml/components/HelpTip.qml
        qml/components/ChoiceChips.qml
        qml/components/TabRow.qml
        qml/components/InstallProgress.qml
        qml/components/InstallStatus.qml
        qml/components/KeyedListModel.qml
        qml/components/ReopeningMenu.qml
        qml/components/MenuCheckRow.qml
        qml/components/ToolbarMenu.qml
        qml/components/SteamFriendsFace.qml
        qml/components/SteamStatusMenu.qml
        qml/components/TagPalettePopup.qml
        qml/components/ToastStack.qml
        qml/components/ToastDetailsDialog.qml
        qml/components/AboutContent.qml
        qml/components/TopToolbar.qml
        qml/components/WindowControls.qml
        qml/components/WindowFrame.qml
        qml/components/Wordmark.qml
        # Parts of the main window
        qml/views/Backdrop.qml
        qml/views/GameDetails.qml
        qml/views/ImportDeletePrompt.qml
        qml/views/WaitingGamesMenu.qml
        qml/views/NotificationsPopover.qml
        qml/views/NotificationRow.qml
        qml/views/MoreButton.qml
        qml/views/NotesSectionHeading.qml
        qml/views/LattisUpdateSection.qml
        qml/views/NotificationButton.qml
        qml/views/NotificationFeed.qml
        qml/views/DeckSlot.qml
        qml/views/TopNotices.qml
        qml/views/DownloadBar.qml
        qml/views/DownloadPill.qml
        qml/views/MediaRow.qml
        qml/views/SavesBackupList.qml
        qml/views/SavesPanel.qml
        qml/views/SavesGamePicker.qml
        qml/views/AddGameDialog.qml
        qml/views/CopyGamePicker.qml
        qml/views/MediaViewer.qml
        qml/views/ClipMenu.qml
        qml/views/FfmpegPrompt.qml
        qml/views/GameEditor.qml
        qml/views/EditorCopiesPage.qml
        qml/views/EditorGeneralPage.qml
        qml/views/EditorImagesPage.qml
        qml/views/EditorLaunchPage.qml
        qml/views/PrefixField.qml
        qml/views/PrefixSave.qml
        qml/views/PrefixShareDialog.qml
        qml/views/PrefixWineDialog.qml
        qml/views/EditorUpdatesCard.qml
        qml/views/EditorSavesPage.qml
        qml/views/EditorField.qml
        qml/views/EditorCard.qml
        qml/views/EditorHint.qml
        qml/views/EditorTextAction.qml
        qml/views/EditorMediaFolderRow.qml
        qml/views/EmulatorInstallDialog.qml
        qml/views/SetupGuide.qml
        qml/setup/SetupBackdrop.qml
        qml/setup/SetupCoverWall.qml
        qml/setup/SetupWelcome.qml
        qml/setup/SetupSteam.qml
        qml/setup/SetupHeroic.qml
        qml/setup/SetupCardHeader.qml
        qml/setup/SetupDivider.qml
        qml/setup/SetupFold.qml
        qml/setup/SetupFoundMark.qml
        qml/setup/SetupRow.qml
        qml/setup/SetupEmulators.qml
        qml/setup/SetupPlatformRow.qml
        qml/setup/SetupMetadata.qml
        qml/setup/SetupLook.qml
        qml/setup/SetupDone.qml
        qml/setup/FindRomFoldersDialog.qml
        qml/views/QuitPrompt.qml
        qml/views/MissingLibraryPrompt.qml
        qml/views/SteamLaunchPrompt.qml
        qml/views/WaitingUndoPrompt.qml
        qml/views/ForceClosePrompt.qml
        qml/views/RunWithField.qml
        qml/views/StartingNote.qml
        qml/views/UmuSwitchPrompt.qml
        qml/views/DlcPrompt.qml
        qml/views/InstallCancel.qml
        qml/views/InstallFinishDialog.qml
        qml/views/InstallGameDialog.qml
        qml/views/InstallerPrompt.qml
        qml/views/UnsureDlcDialog.qml
        qml/views/PlayHistoryPopup.qml
        qml/views/AddSessionDialog.qml
        qml/views/StatsPage.qml
        qml/views/OverviewPage.qml
        qml/views/OverviewCard.qml
        qml/views/OverviewCardTitle.qml
        qml/views/OverviewShelf.qml
        qml/views/OverviewQuiet.qml
        qml/views/OverviewReveal.qml
        qml/views/OverviewCardMenu.qml
        qml/views/OverviewEditFrame.qml
        qml/views/OverviewStorage.qml
        qml/views/OverviewBarRow.qml
        qml/views/OverviewPlatformInfo.qml
        qml/views/OverviewPlatforms.qml
        qml/views/OverviewAttention.qml
        qml/views/OverviewBacklog.qml
        qml/views/OverviewNearlyDone.qml
        qml/views/OverviewTagChip.qml
        qml/views/OverviewStatuses.qml
        qml/views/OverviewTags.qml
        qml/views/OverviewYears.qml
        qml/views/OverviewCompatibility.qml
        qml/views/OverviewSaves.qml
        qml/views/OverviewSavesList.qml
        qml/views/OverviewSavesExport.qml
        qml/views/OverviewFacts.qml
        qml/views/GalleryFilters.qml
        qml/views/GalleryPage.qml
        qml/views/StatsPeriodPicker.qml
        qml/views/SteamUninstallPrompt.qml
        qml/views/RemoveGameDialog.qml
        qml/views/RomUninstall.qml
        qml/views/ProtonUninstall.qml
        qml/views/EpicUninstall.qml
        qml/views/EpicInstallDialog.qml
        qml/views/LookupRow.qml
        qml/views/ArtBrowser.qml
        qml/views/DetailedLookup.qml
        qml/views/BulkLookup.qml
        qml/views/BulkOption.qml
        qml/views/BulkTagsPopup.qml
        qml/views/ArtEditor.qml
        qml/views/ArtGeometry.qml
        qml/views/LookupArt.qml
        qml/views/ArtThumb.qml
        qml/views/MediaTile.qml
        qml/views/ImageFileDialog.qml
        qml/views/TagAddPopup.qml
        qml/views/TagsEditor.qml
        qml/views/FieldChip.qml
        qml/views/GameGrid.qml
        qml/views/GameLaunchButton.qml
        qml/views/GridPanel.qml
        qml/views/GameList.qml
        qml/views/LibrarySearchRow.qml
        qml/views/GameMenu.qml
        qml/views/ModManagerMenu.qml
        qml/views/NewTagPrompt.qml
        qml/views/CollectionDialog.qml
        qml/views/CollectionEditForm.qml
        qml/views/SteamCollectionsDialog.qml
        qml/views/LogoAdjuster.qml
        qml/views/LogoMenu.qml
        qml/views/AboutDialog.qml
        qml/views/ProblemsDialog.qml
        qml/views/UpdateRowsDialog.qml
        qml/views/NotesText.qml
        qml/views/ReleaseNotes.qml
        qml/views/UpdatesDialog.qml
        qml/views/UpdateDialog.qml
        qml/views/WhatsNewDialog.qml
        qml/views/AppMenu.qml
        qml/views/PlatformMenu.qml
        qml/views/PinMenu.qml
        qml/views/PinPopups.qml
        qml/views/RailMenu.qml
        qml/views/GamePageMenu.qml
        qml/views/GamePageNames.qml
        qml/views/FilterPanel.qml
        qml/views/CollectionsPopup.qml
        qml/views/Hero.qml
        qml/views/InfoPanel.qml
        qml/views/AchievementsPanel.qml
        qml/views/FriendsPanel.qml
        qml/views/AchievementTip.qml
        qml/views/AchievementsViewer.qml
        qml/views/GameFields.qml
        qml/views/RatingEditor.qml
        qml/views/DateEditor.qml
        qml/views/StepField.qml
        qml/views/RomFileDialog.qml
        qml/views/Rail.qml
        qml/views/RailButton.qml
        qml/views/RailFriendsFace.qml
        # Settings window
        qml/settings/GeneralPage.qml
        qml/settings/GamePage.qml
        qml/settings/GamePageList.qml
        qml/settings/DragGrip.qml
        qml/settings/DragReorder.qml
        qml/settings/SettingsWindow.qml
        qml/settings/AppearancePage.qml
        qml/settings/DeleteThemeDialog.qml
        qml/settings/RenameThemeDialog.qml
        qml/settings/EditDescriptionDialog.qml
        qml/settings/StyleScene.qml
        qml/settings/ThemeSettingsList.qml
        qml/settings/ThemePickColumn.qml
        qml/settings/NewThemeDialog.qml
        qml/settings/ResetThemeDialog.qml
        qml/settings/CustomizePage.qml
        qml/settings/KeyboardPage.qml
        qml/settings/ShortcutRow.qml
        qml/settings/KeyChip.qml
        qml/settings/EmulatorsPage.qml
        qml/settings/ModManagersPage.qml
        qml/settings/ModManagerDialog.qml
        qml/settings/ModManagerRemove.qml
        qml/settings/ModManagerShortcutsPrompt.qml
        qml/settings/EmulatorRow.qml
        qml/settings/EmulatorProgramField.qml
        qml/settings/ProgramDialog.qml
        qml/settings/LibraryPage.qml
        qml/settings/MetadataPage.qml
        qml/settings/HeroicPage.qml
        qml/settings/SteamPage.qml
        qml/settings/PresetCommandTag.qml
        qml/settings/PresetDefaultRow.qml
        qml/settings/ProtonPage.qml
        qml/settings/SettingsField.qml
        qml/settings/PrefixMoveBox.qml
        qml/settings/PrefixMoveDialog.qml
        qml/settings/PrefixMoveProgress.qml
        qml/settings/PrefixMoveResult.qml
        qml/settings/PrefixMoveTally.qml
        qml/settings/ShortcutPicker.qml
        qml/settings/SteamAccountBox.qml
        qml/settings/SteamSignInPopup.qml
        qml/settings/SignInDialog.qml
        qml/settings/GitHubSignInPopup.qml
        qml/settings/SteamWholeLibrary.qml
        qml/settings/BackupDialog.qml
        qml/settings/ImportDialog.qml
        qml/settings/DataMoveDialog.qml
        qml/settings/InstallButton.qml
        qml/settings/EmulatorInstallTop.qml
        qml/settings/ReleaseChannel.qml
        qml/settings/KeyRow.qml
        qml/settings/ConnectionRow.qml
        qml/settings/HelpSectionHeader.qml
        qml/settings/SettingsCheckBox.qml
        qml/settings/SettingsRadioButton.qml
        qml/settings/SettingsRadioMark.qml
        qml/settings/PathField.qml
        qml/settings/ScheduleControl.qml
        qml/settings/PlatformsPage.qml
        qml/settings/PlatformRow.qml
        qml/settings/CommandField.qml
        qml/settings/Section.qml
        qml/settings/SectionTitle.qml
        qml/settings/ListRow.qml
        qml/settings/ListAction.qml
        qml/settings/ListButton.qml
        qml/settings/RomFolderDialog.qml
        qml/settings/ProblemsButton.qml
        qml/components/ProblemsList.qml
        qml/settings/SessionChangesPopup.qml
        qml/settings/SettingRow.qml
        qml/settings/SettingRowMenu.qml
        qml/settings/SettingTag.qml
        qml/settings/SettingsButton.qml
        qml/settings/SettingsPage.qml
        qml/settings/SettingsCard.qml
        qml/settings/StatusPill.qml
        qml/settings/OpenRowCard.qml
        qml/settings/RowCard.qml
        qml/settings/SettingsNote.qml
        qml/settings/SettingsComboBox.qml
        qml/settings/AppIconField.qml
        qml/settings/SettingsTextField.qml
        qml/settings/SettingsTextArea.qml
        qml/settings/SteamPresetDialog.qml
        qml/settings/PresetGamesPopup.qml
        qml/settings/PresetPlatformChip.qml
        qml/settings/LaunchPresetsPage.qml
        qml/settings/SteamPresetRemoveDialog.qml
        qml/settings/SettingsSearchField.qml
        qml/settings/SettingsSlider.qml
        qml/settings/SettingsMenu.qml
        qml/settings/SettingsMenuItem.qml
        qml/settings/SettingsMenuSlider.qml
        qml/settings/SettingsMenuSeparator.qml
        qml/settings/TextContextMenu.qml
        qml/settings/SettingsSwitch.qml
        qml/settings/SectionJump.qml
        qml/settings/SettingsScrollBar.qml
        qml/settings/editors/ColorEditor.qml
        qml/settings/editors/NumberEditor.qml
        qml/settings/editors/BoolEditor.qml
        qml/settings/editors/StringEditor.qml
        qml/settings/editors/EnumEditor.qml
        qml/settings/editors/StringListEditor.qml
        qml/settings/editors/ColorCodeMetrics.qml
        qml/settings/editors/ColorListEditor.qml
        qml/settings/editors/ColorPickerPopup.qml
    SOURCES
        src/app/services.h src/app/services.cpp
        src/app/testhooks.h src/app/testhooks.cpp
        src/core/applog.h src/core/applog.cpp src/core/runlogged.h
        src/core/apppaths.h src/core/apppaths.cpp
        src/core/datamove.h src/core/datamove.cpp
        src/core/datamover.h src/core/datamover.cpp
        src/core/dateformat.h src/core/dateformat.cpp
        src/core/flatpakid.h
        src/core/gameid.h src/core/gameid.cpp
        src/core/gamelogs.h src/core/gamelogs.cpp
        src/core/crashreport.h src/core/crashreport.cpp
        src/core/ziparchive.h src/core/ziparchive.cpp
        src/core/gameupdate.h
        src/core/parsed.h
        src/core/paths.h
        src/core/pathinput.h src/core/pathinput.cpp
        src/core/searchtext.h src/core/searchtext.cpp
        src/core/uninstall.h src/core/uninstall.cpp
        src/core/autostart.h src/core/autostart.cpp
        src/core/general.h src/core/general.cpp
        src/core/gamepagemigration.h src/core/gamepagemigration.cpp
        src/core/gamepagesettings.h src/core/gamepagesettings.cpp
        src/core/gallerysettings.h src/core/gallerysettings.cpp
        src/core/generalsettings.h src/core/generalsettings.cpp
        src/core/overviewsettings.h src/core/overviewsettings.cpp
        src/core/oldname.h src/core/oldname.cpp
        src/core/pluralfallback.h src/core/pluralfallback.cpp
        src/core/restart.h src/core/restart.cpp
        src/core/singleinstance.h src/core/singleinstance.cpp
        src/core/suggestion.h src/core/suggestion.cpp
        src/core/tomlsection.h src/core/tomlsection.cpp
        src/core/atomicwrite.h
        src/core/http.h src/core/http.cpp
        src/core/redact.h
        src/core/notificationlogic.h src/core/notificationlogic.cpp
        src/core/notifications.h src/core/notifications.cpp
        src/core/problems.h src/core/problems.cpp
        src/core/tomlpatch.h src/core/tomlpatch.cpp
        src/core/uidriver.h src/core/uidriver.cpp
        src/core/uitrace.h src/core/uitrace.cpp
        src/core/watchdog.h src/core/watchdog.cpp
        src/core/windowstate.h src/core/windowstate.cpp
        src/input/actionschema.h src/input/actionschema.cpp
        src/input/actions.h src/input/actions.cpp
        src/library/artimage.h src/library/artimage.cpp
        src/library/herocache.h src/library/herocache.cpp
        src/library/game.h
        src/library/lookupgame.h
        src/library/gamefile.h src/library/gamefile.cpp
        src/library/gameprefix.h src/library/gameprefix.cpp
        src/library/prefixcheck.h src/library/prefixcheck.cpp
        src/library/prefixmove.h src/library/prefixmove.cpp
        src/library/prefixmovejob.h src/library/prefixmovejob.cpp
        src/library/prefixbatch.h src/library/prefixbatch.cpp
        src/library/libraryprefix.cpp
        src/library/collection.h src/library/collection.cpp
        src/library/filtermatcher.h src/library/filtermatcher.cpp
        src/library/modmanagers.h src/library/modmanagers.cpp
        src/library/managericon.h src/library/managericon.cpp
        src/library/installedapps.h src/library/installedapps.cpp
        src/library/libraryfiles.h src/library/libraryfiles.cpp
        src/library/librarycache.h src/library/librarycache.cpp
        src/library/librarystore.h src/library/librarystore.cpp
        src/library/offereddefaults.h src/library/offereddefaults.cpp
        src/library/libraryundo.h src/library/libraryundo.cpp
        src/library/winlnk.h src/library/winlnk.cpp
        src/library/installerfind.h src/library/installerfind.cpp
        src/library/libraryversion.h src/library/libraryversion.cpp
        src/library/emulators.h src/library/emulators.cpp
        src/library/emulatorscreenshots.h src/library/emulatorscreenshots.cpp
        src/library/mediafolders.h src/library/mediafolders.cpp
        src/library/mediafavorites.h src/library/mediafavorites.cpp
        src/library/videothumbnails.h src/library/videothumbnails.cpp
        src/install/releasesource.h src/install/releasesource.cpp
        src/install/releasefetcher.h src/install/releasefetcher.cpp
        src/install/githubauth.h src/install/githubauth.cpp
        src/install/archiveunpacker.h src/install/archiveunpacker.cpp
        src/install/tomlrecords.h
        src/install/appimageupdateinfo.h src/install/appimageupdateinfo.cpp
        src/install/appimageinstall.h src/install/appimageinstall.cpp
        src/install/desktopentry.h src/install/desktopentry.cpp
        src/install/installrecord.h src/install/installrecord.cpp
        src/install/flatpakinstall.h src/install/flatpakinstall.cpp
        src/install/installer.h src/install/installer.cpp
        src/install/installjobs.h src/install/installjobs.cpp
        src/install/releaselookup.h src/install/releaselookup.cpp
        src/install/emulatorinstaller.h src/install/emulatorinstaller.cpp
        src/install/gameupdater.h src/install/gameupdater.cpp
        src/install/flatpakroute.h src/install/flatpakroute.cpp
        src/install/installerrows.h src/install/installerrows.cpp
        src/install/ffmpegtool.h src/install/ffmpegtool.cpp
        src/install/versions.h src/install/versions.cpp
        src/install/appupdate.h src/install/appupdate.cpp
        src/install/applocation.h src/install/applocation.cpp
        src/install/appicon.h src/install/appicon.cpp
        src/install/appiconsync.h src/install/appiconsync.cpp
        src/install/appiconimage.h src/install/appiconimage.cpp
        src/install/exeiconimage.h src/install/exeiconimage.cpp
        src/library/peicon.h src/library/peicon.cpp
        src/library/romfoldermatch.h src/library/romfoldermatch.cpp
        src/library/romscan.h src/library/romscan.cpp
        src/library/rominfo.h src/library/rominfo.cpp
        src/library/romdb.h src/library/romdb.cpp
        src/library/romdbfetch.h src/library/romdbfetch.cpp
        src/library/listsettings.h src/library/listsettings.cpp
        src/library/library.h src/library/library.cpp
        src/library/gridlines.h src/library/gridlines.cpp
        src/library/playhistory.h src/library/playhistory.cpp
        src/library/devicesync.h src/library/devicesync.cpp
        src/library/devicesyncsettings.h src/library/devicesyncsettings.cpp
        src/library/libraryoverview.h src/library/libraryoverview.cpp
        src/launch/launchsettings.h src/launch/launchsettings.cpp
        src/launch/launchcommand.h src/launch/launchcommand.cpp
        src/launch/launchoptions.h src/launch/launchoptions.cpp
        src/launch/umu.h src/launch/umu.cpp
        src/launch/prefixrun.h src/launch/prefixrun.cpp
        src/launch/wininstaller.h src/launch/wininstaller.cpp
        src/launch/detachedprocess.h src/launch/detachedprocess.cpp
        src/launch/gamerunner.h src/launch/gamerunner.cpp
        src/metadata/credentials.h src/metadata/credentials.cpp
        src/metadata/metadatahttp.h src/metadata/metadatahttp.cpp
        src/metadata/igdb.h src/metadata/igdb.cpp
        src/metadata/namematch.h src/metadata/namematch.cpp
        src/metadata/steamgriddb.h src/metadata/steamgriddb.cpp
        src/metadata/steamstore.h src/metadata/steamstore.cpp
        src/metadata/protondb.h src/metadata/protondb.cpp
        src/metadata/metadataclient.h src/metadata/metadataclient.cpp
        src/metadata/thumbnailcache.h
        src/metadata/idlistmodel.h src/metadata/idlistmodel.cpp
        src/metadata/bulklookup.h src/metadata/bulklookup.cpp
        src/metadata/scanlookup.h src/metadata/scanlookup.cpp
        src/metadata/steamartfetch.h src/metadata/steamartfetch.cpp
        src/metadata/metadatasettings.h src/metadata/metadatasettings.cpp
        src/steam/vdf.h src/steam/vdf.cpp
        src/steam/steamlocate.h src/steam/steamlocate.cpp
        src/steam/steamauth.h src/steam/steamauth.cpp
        src/steam/steamwebapi.h src/steam/steamwebapi.cpp
        src/steam/steamlibrarysync.h src/steam/steamlibrarysync.cpp
        src/steam/steamfriends.h src/steam/steamfriends.cpp
        src/steam/steammessages.h src/steam/steammessages.cpp
        src/steam/friendsactivity.h src/steam/friendsactivity.cpp
        src/steam/steamlibrary.h src/steam/steamlibrary.cpp
        src/core/qrcode.h src/core/qrcode.cpp
        src/library/steamwebmerge.h src/library/steamwebmerge.cpp
        src/library/heroicmerge.h src/library/heroicmerge.cpp
        src/core/secretstore.h src/core/secretstore.cpp
        src/core/backgroundjobs.h
        src/steam/steampresets.h src/steam/steampresets.cpp
        src/steam/steamscan.h src/steam/steamscan.cpp
        src/steam/steamdownloads.h src/steam/steamdownloads.cpp
        src/steam/steamstatus.h src/steam/steamstatus.cpp
        src/steam/binaryvdf.h src/steam/binaryvdf.cpp
        src/steam/steamshortcuts.h src/steam/steamshortcuts.cpp
        src/steam/steamachievements.h src/steam/steamachievements.cpp
        src/steam/steamcollections.h src/steam/steamcollections.cpp
        src/steam/steamsync.h src/steam/steamsync.cpp
        src/steam/steamart.h src/steam/steamart.cpp
        src/steam/steammedia.h src/steam/steammedia.cpp
        src/heroic/heroiclocate.h src/heroic/heroiclocate.cpp
        src/heroic/heroicscan.h src/heroic/heroicscan.cpp
        src/heroic/heroicgameconfig.h src/heroic/heroicgameconfig.cpp
        src/heroic/heroicpresets.h src/heroic/heroicpresets.cpp
        src/heroic/heroicwines.h src/heroic/heroicwines.cpp
        src/heroic/heroicsaves.h src/heroic/heroicsaves.cpp
        src/heroic/heroicprefix.h src/heroic/heroicprefix.cpp
        src/heroic/heroicsettings.h src/heroic/heroicsettings.cpp
        src/heroic/legendaryjobs.h src/heroic/legendaryjobs.cpp
        src/heroic/epicinstall.h src/heroic/epicinstall.cpp
        src/theme/theme.h src/theme/theme.cpp
        src/theme/themeschema.h src/theme/themeschema.cpp
        src/theme/schemamodel.h src/theme/schemamodel.cpp
        src/saves/savesindex.h src/saves/savesindex.cpp
        src/saves/savesfinder.h src/saves/savesfinder.cpp
        src/saves/savesmanifest.h src/saves/savesmanifest.cpp
        src/saves/savesbackup.h src/saves/savesbackup.cpp
        src/saves/savesbackupindex.h src/saves/savesbackupindex.cpp
        src/saves/savesbackuplibrary.h src/saves/savesbackuplibrary.cpp
        src/saves/savessettings.h src/saves/savessettings.cpp
        src/saves/gamesaves.h src/saves/gamesaves.cpp
        src/backup/backuparchive.h src/backup/backuparchive.cpp
        src/backup/besiderom.h src/backup/besiderom.cpp
        src/backup/protonsaves.h src/backup/protonsaves.cpp
        src/backup/backupplan.h src/backup/backupplan.cpp
        src/backup/backup.h src/backup/backup.cpp
        src/backup/backups.h src/backup/backups.cpp
        src/backup/restore.h src/backup/restore.cpp
        src/backup/movedaside.h src/backup/movedaside.cpp
        src/backup/schedule.h src/backup/schedule.cpp
        src/backup/scheduledbackups.h src/backup/scheduledbackups.cpp
        src/backup/scheduledbackupshost.cpp
    RESOURCES
        resources/themes/Catppuccin.toml
        resources/themes/Ember.toml
        resources/themes/Mythos.toml
        resources/themes/Moss.toml
        resources/themes/Steam.toml
        resources/themes/Gruvbox.toml
        "resources/themes/Rose Pine.toml"
        resources/themes/Nord.toml
        resources/themes/colors/Catppuccin.toml
        resources/themes/colors/Ember.toml
        resources/themes/colors/Mythos.toml
        resources/themes/colors/Moss.toml
        resources/themes/colors/Steam.toml
        resources/themes/colors/Gruvbox.toml
        "resources/themes/colors/Rose Pine.toml"
        resources/themes/colors/Nord.toml
        resources/themes/styles/Round.toml
        resources/themes/styles/Sharp.toml
        resources/themes/styles/Soft.toml
        resources/themes/styles/Steam.toml
        ${APP_ICONS}
        ${COVER_IMAGES}
        resources/fonts/InterVariable.ttf
        resources/setup/welcome.webp
        resources/logo/dog/lattis-dog-icon.svg
        resources/logo/dog/lattis-dog-icon-16px.svg
        resources/logo/dog/lattis-dog-wordmark.svg
        ${LIBRARY_RESOURCES}
)

qt_add_shaders(lattis "shaders"
    PREFIX "/qt/qml/Launcher"
    FILES
        qml/shaders/backdropfade.frag
        qml/shaders/backdroplight.frag
        qml/shaders/coverround.frag
        qml/shaders/coverwall.frag
        qml/shaders/frostgrain.frag
        qml/shaders/frostslice.frag
)

# The subfolders are listed too: Qt's generated type registration includes QML_ELEMENT
# headers by file name only.
target_include_directories(lattis PRIVATE src src/core src/input src/launch src/library src/metadata src/steam src/heroic src/theme src/backup src/install src/saves)
# Shown in About.
target_compile_definitions(lattis PRIVATE LATTIS_VERSION="${PROJECT_VERSION}")
# Only the AppImage built for a release (tools/appimage.sh --update-info) checks for a newer one: a local
# test build would otherwise offer to replace itself with the public release.
option(LATTIS_UPDATES "Check the public releases for a newer AppImage" OFF)
if(LATTIS_UPDATES)
    target_compile_definitions(lattis PRIVATE LATTIS_UPDATES)
endif()

target_link_libraries(lattis PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Concurrent
    Qt6::Network
    Qt6::DBus
    Qt6::Multimedia
    tomlplusplus::tomlplusplus
    LibArchive::LibArchive
    yaml-cpp::yaml-cpp
)

# Runs on every build: a header moved to another folder changes no file the check reads, so a stamp
# file would miss it.
add_custom_target(layer_check
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check-layers.cmake
    COMMENT "Checking includes between source folders"
    VERBATIM)
add_dependencies(lattis layer_check)

enable_testing()
add_subdirectory(tests)

# For packaging (tools/appimage.sh): cmake --install puts these under a prefix.
include(GNUInstallDirs)
install(TARGETS lattis RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/lattis.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(CODE "
    if(\"\$ENV{DESTDIR}\" STREQUAL \"\" AND NOT \"\${CMAKE_INSTALL_PREFIX}\" STREQUAL \"/usr\")
        set(entry \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/applications/lattis.desktop\")
        file(READ \"\${entry}\" text)
        string(REPLACE \"Exec=lattis\" \"Exec=\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/lattis\" text \"\${text}\")
        string(REPLACE \"Icon=lattis\" \"Icon=\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps/lattis.png\" text \"\${text}\")
        file(WRITE \"\${entry}\" \"\${text}\")
    endif()
")
install(FILES resources/lattis.appdata.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/lattis)
install(FILES resources/fonts/OFL.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/lattis RENAME OFL-Inter.txt)
foreach(size IN LISTS APP_ICON_SIZES)
    install(FILES resources/logo/icons/lattis-${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps RENAME lattis.png)
endforeach()
