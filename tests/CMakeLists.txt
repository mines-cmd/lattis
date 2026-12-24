# The default platforms.toml and the emulator presets, relative to this folder.
list(TRANSFORM LIBRARY_RESOURCES PREPEND "../" OUTPUT_VARIABLE TEST_LIBRARY_RESOURCES)

find_package(Qt6 REQUIRED COMPONENTS Test Qml Gui Concurrent Network DBus)

# Every source folder, as the app has them; no two headers share a name.
set(TEST_INCLUDES ../src/core ../src/input ../src/launch ../src/library ../src/metadata ../src/steam ../src/heroic ../src/theme
    ../src/backup ../src/install ../src/saves)

# A test <name> from <name>.cpp and SOURCES (and core/problems.cpp, which every writer reports to), linked to
# Qt Test, Qt Qml and LIBS. PRESETS embeds the default
# platforms.toml and the emulator presets under the app's resource path; OFFSCREEN runs it without a
# display; BENCH builds it without adding it to ctest.
function(lattis_test name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "PRESETS;OFFSCREEN;BENCH" "" "SOURCES;LIBS;DEFINES")
    qt_add_executable(${name} ${name}.cpp ${ARG_SOURCES} ../src/core/problems.h ../src/core/problems.cpp)
    target_include_directories(${name} PRIVATE ${TEST_INCLUDES})
    target_link_libraries(${name} PRIVATE Qt6::Test Qt6::Qml ${ARG_LIBS})
    if(ARG_DEFINES)
        target_compile_definitions(${name} PRIVATE ${ARG_DEFINES})
    endif()
    if(ARG_PRESETS)
        qt_add_resources(${name} "${name}_presets"
            PREFIX "/qt/qml/Launcher/resources"
            BASE ../resources
            FILES ${TEST_LIBRARY_RESOURCES}
        )
    endif()
    if(NOT ARG_BENCH)
        add_test(NAME ${name} COMMAND ${name})
        if(ARG_OFFSCREEN)
            set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_XHR_ALLOW_FILE_READ=1")
        endif()
    endif()
endfunction()

# Source groups, each with what it needs: network requests, TOML parsing, Steam, the library's files, the whole
# library, the backups.
set(HTTP_SOURCES ../src/core/http.h ../src/core/http.cpp)
set(CORE_SOURCES
    ../src/core/suggestion.h ../src/core/suggestion.cpp
    ../src/core/tomlsection.h ../src/core/tomlsection.cpp
    ../src/core/parsed.h
)
set(STEAM_SOURCES
    ../src/steam/vdf.h ../src/steam/vdf.cpp
    ../src/steam/steamlocate.h ../src/steam/steamlocate.cpp
    ../src/steam/steampresets.h ../src/steam/steampresets.cpp
    ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
    ../src/steam/steamscan.h ../src/steam/steamscan.cpp
    ../src/steam/binaryvdf.h ../src/steam/binaryvdf.cpp
    ../src/steam/steamshortcuts.h ../src/steam/steamshortcuts.cpp
    ../src/steam/steamachievements.h ../src/steam/steamachievements.cpp
    ../src/steam/steamcollections.h ../src/steam/steamcollections.cpp
    ../src/steam/steamwebapi.h ../src/steam/steamwebapi.cpp
    ${CORE_SOURCES}
)
set(LIBRARY_FILE_SOURCES
    ../src/library/libraryfiles.h ../src/library/libraryfiles.cpp
    ../src/library/steamwebmerge.h ../src/library/steamwebmerge.cpp
    ../src/library/heroicmerge.h ../src/library/heroicmerge.cpp
    ../src/heroic/heroiclocate.h ../src/heroic/heroiclocate.cpp
    ../src/heroic/heroicscan.h ../src/heroic/heroicscan.cpp
    ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
    ../src/heroic/heroicprefix.h ../src/heroic/heroicprefix.cpp
    ../src/heroic/heroicgameconfig.h ../src/heroic/heroicgameconfig.cpp
    ../src/heroic/heroicpresets.h ../src/heroic/heroicpresets.cpp
    ../src/heroic/heroicwines.h ../src/heroic/heroicwines.cpp
    ../src/heroic/heroicsettings.h ../src/heroic/heroicsettings.cpp
    ../src/library/emulators.h ../src/library/emulators.cpp
    ../src/install/releasesource.h ../src/install/releasesource.cpp
    ../src/install/appimageupdateinfo.h ../src/install/appimageupdateinfo.cpp
    ../src/library/romscan.h ../src/library/romscan.cpp
    ../src/library/rominfo.h ../src/library/rominfo.cpp
    ../src/library/romdb.h ../src/library/romdb.cpp
    ../src/library/gamefile.h ../src/library/gamefile.cpp
    ../src/library/gameprefix.h ../src/library/gameprefix.cpp
    ../src/library/collection.h ../src/library/collection.cpp
    ../src/library/filtermatcher.h ../src/library/filtermatcher.cpp
    ../src/library/listsettings.h ../src/library/listsettings.cpp
    ../src/library/modmanagers.h ../src/library/modmanagers.cpp
    ../src/core/gameid.h ../src/core/gameid.cpp
    ${STEAM_SOURCES}
)
set(LIBRARY_SOURCES
    ${HTTP_SOURCES}
    ../src/library/library.h ../src/library/library.cpp
    ../src/library/gridlines.h ../src/library/gridlines.cpp
    ../src/library/managericon.h ../src/library/managericon.cpp
    ../src/library/installedapps.h ../src/library/installedapps.cpp
    ../src/library/romdbfetch.h ../src/library/romdbfetch.cpp
    ../src/metadata/metadatasettings.h ../src/metadata/metadatasettings.cpp
    ../src/steam/steamdownloads.h ../src/steam/steamdownloads.cpp
    ../src/metadata/igdb.h ../src/metadata/igdb.cpp
    ../src/metadata/namematch.h ../src/metadata/namematch.cpp
    ../src/core/uninstall.h ../src/core/uninstall.cpp
    ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
    ../src/install/desktopentry.h ../src/install/desktopentry.cpp
    ../src/launch/umu.h ../src/launch/umu.cpp
    ../src/launch/prefixrun.h ../src/launch/prefixrun.cpp
    ../src/launch/wininstaller.h ../src/launch/wininstaller.cpp
    ../src/library/winlnk.h ../src/library/winlnk.cpp
    ../src/library/installerfind.h ../src/library/installerfind.cpp
    ../src/library/peicon.h ../src/library/peicon.cpp
    ../src/library/librarystore.h ../src/library/librarystore.cpp
    ../src/library/prefixcheck.h ../src/library/prefixcheck.cpp
    ../src/library/prefixmove.h ../src/library/prefixmove.cpp
    ../src/library/prefixmovejob.h ../src/library/prefixmovejob.cpp
    ../src/library/prefixbatch.h ../src/library/prefixbatch.cpp
    ../src/library/libraryprefix.cpp
    ../src/library/offereddefaults.h ../src/library/offereddefaults.cpp
    ../src/library/libraryundo.h ../src/library/libraryundo.cpp
    ../src/library/playhistory.h ../src/library/playhistory.cpp
    ../src/library/devicesync.h ../src/library/devicesync.cpp
    ../src/library/libraryoverview.h ../src/library/libraryoverview.cpp
    ../src/library/emulatorscreenshots.h ../src/library/emulatorscreenshots.cpp
    ../src/library/mediafolders.h ../src/library/mediafolders.cpp
    ../src/library/mediafavorites.h ../src/library/mediafavorites.cpp
    ../src/library/videothumbnails.h ../src/library/videothumbnails.cpp
    ../src/library/artimage.h ../src/library/artimage.cpp
    ../src/library/herocache.h ../src/library/herocache.cpp
    ../src/library/libraryversion.h ../src/library/libraryversion.cpp
    ../src/library/librarycache.h ../src/library/librarycache.cpp
    ../src/library/romfoldermatch.h ../src/library/romfoldermatch.cpp
    ../src/core/searchtext.h ../src/core/searchtext.cpp
    ../src/saves/savesbackupindex.h ../src/saves/savesbackupindex.cpp
    ../src/core/apppaths.h ../src/core/apppaths.cpp
    ../src/core/dateformat.h ../src/core/dateformat.cpp
    ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
    ../src/steam/steamsync.h ../src/steam/steamsync.cpp
    ../src/steam/steamart.h ../src/steam/steamart.cpp
    ../src/steam/steammedia.h ../src/steam/steammedia.cpp
    ${LIBRARY_FILE_SOURCES}
)
set(BACKUP_SOURCES
    ${HTTP_SOURCES}
    ../src/saves/savesindex.h ../src/saves/savesindex.cpp
    ../src/saves/savesfinder.h ../src/saves/savesfinder.cpp
    ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
    ../src/saves/savesmanifest.h ../src/saves/savesmanifest.cpp
    ../src/core/searchtext.h ../src/core/searchtext.cpp ../src/core/parsed.h
    ../src/core/apppaths.h ../src/core/apppaths.cpp
    ../src/backup/backupplan.h ../src/backup/backupplan.cpp
    ../src/backup/besiderom.h ../src/backup/besiderom.cpp
    ../src/backup/protonsaves.h ../src/backup/protonsaves.cpp
    ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
    ../src/metadata/credentials.h ../src/metadata/credentials.cpp
    ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
    ${LIBRARY_FILE_SOURCES}
)
# The Installer, ffmpeg and the launcher's own update, on top of the library's files.
set(INSTALL_SOURCES
    ../src/install/appimageinstall.h ../src/install/appimageinstall.cpp
    ../src/install/archiveunpacker.h ../src/install/archiveunpacker.cpp
    ../src/install/releasefetcher.h ../src/install/releasefetcher.cpp
    ../src/install/githubauth.h ../src/install/githubauth.cpp
    ../src/core/secretstore.h ../src/core/secretstore.cpp
    ../src/core/dateformat.h ../src/core/dateformat.cpp
    ../src/install/desktopentry.h ../src/install/desktopentry.cpp
    ../src/install/tomlrecords.h
    ../src/install/installrecord.h ../src/install/installrecord.cpp
    ../src/install/flatpakinstall.h ../src/install/flatpakinstall.cpp
    ../src/install/installer.h ../src/install/installer.cpp
    ../src/install/installjobs.h ../src/install/installjobs.cpp
    ../src/install/releaselookup.h ../src/install/releaselookup.cpp
    ../src/install/emulatorinstaller.h ../src/install/emulatorinstaller.cpp
    ../src/install/gameupdater.h ../src/install/gameupdater.cpp
    ../src/install/flatpakroute.h ../src/install/flatpakroute.cpp
    ../src/install/installerrows.h ../src/install/installerrows.cpp
    ../src/install/ffmpegtool.h ../src/install/ffmpegtool.cpp
    ../src/install/versions.h ../src/install/versions.cpp
    ../src/install/appupdate.h ../src/install/appupdate.cpp
    ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
)
set(LIBRARY_LIBS Qt6::Qml Qt6::Gui Qt6::Concurrent Qt6::Network Qt6::Multimedia tomlplusplus::tomlplusplus)
set(STEAM_DATA "STEAM_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/steam\"")
set(DEMO_DATA "DEMO_DATA_DIR=\"${CMAKE_SOURCE_DIR}/tools/demo-data\"")
set(DOCS "DOCS_DIR=\"${CMAKE_SOURCE_DIR}/docs\"")
set(VDF_DATA "VDF_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/vdf\"")
set(HISTORY_DATA "HISTORY_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/history\"")
set(INSTALLER_DATA "INSTALLER_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/installers\"")

# Core
lattis_test(atomicwrite_test SOURCES ../src/core/atomicwrite.h)
lattis_test(problems_test)
lattis_test(tomlstring_test
    SOURCES ../src/core/tomlstring.h
    LIBS tomlplusplus::tomlplusplus)
lattis_test(tomlpatch_test
    SOURCES ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
    LIBS tomlplusplus::tomlplusplus)
lattis_test(offereddefaults_test PRESETS
    SOURCES ../src/library/offereddefaults.h ../src/library/offereddefaults.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
    LIBS tomlplusplus::tomlplusplus)
set(APPLOG_SOURCES ../src/core/applog.h ../src/core/applog.cpp ../src/core/apppaths.h ../src/core/apppaths.cpp)
lattis_test(general_test OFFSCREEN
    SOURCES ../src/core/general.h ../src/core/general.cpp ../src/core/dateformat.h ../src/core/dateformat.cpp
            ../src/core/generalsettings.h ../src/core/generalsettings.cpp
            ../src/core/gamepagesettings.h ../src/core/gamepagesettings.cpp
            ../src/core/gallerysettings.h ../src/core/gallerysettings.cpp
            ../src/core/overviewsettings.h ../src/core/overviewsettings.cpp
            ../src/core/gamepagemigration.h ../src/core/gamepagemigration.cpp
            ../src/core/autostart.h ../src/core/autostart.cpp
            ../src/core/notificationlogic.h ../src/core/notificationlogic.cpp
            ../src/core/atomicwrite.h ../src/install/tomlrecords.h
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp ${APPLOG_SOURCES} ${CORE_SOURCES}
    LIBS Qt6::Qml Qt6::Gui tomlplusplus::tomlplusplus)
lattis_test(notifications_test OFFSCREEN
    SOURCES ../src/core/notificationlogic.h ../src/core/notificationlogic.cpp
            ../src/core/atomicwrite.h ../src/install/tomlrecords.h ${CORE_SOURCES}
    LIBS tomlplusplus::tomlplusplus)
lattis_test(windowstate_test OFFSCREEN
    SOURCES ../src/core/windowstate.h ../src/core/windowstate.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
    LIBS Qt6::Qml Qt6::Gui tomlplusplus::tomlplusplus)
# The fake Secret Service needs a bus of its own whose config has no activatable services, so nothing here
# can reach (or start) the real keyring.
lattis_test(secretstore_test BENCH
    SOURCES ../src/core/secretstore.h ../src/core/secretstore.cpp
    LIBS Qt6::DBus)
find_program(DBUS_RUN_SESSION dbus-run-session)
if(DBUS_RUN_SESSION)
    add_test(NAME secretstore_test
        COMMAND ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/data/dbus-session.conf --
                $<TARGET_FILE:secretstore_test>)
    set_tests_properties(secretstore_test PROPERTIES ENVIRONMENT "LATTIS_TEST_PRIVATE_BUS=1;QT_QPA_PLATFORM=offscreen")
endif()
# A session bus address that leads nowhere: an unset one would fall back to the user's real bus.
add_test(NAME secretstore_nobus_test COMMAND secretstore_test withoutASessionBusNothingIsKept)
set_tests_properties(secretstore_nobus_test PROPERTIES ENVIRONMENT
    "LATTIS_TEST_NO_BUS=1;DBUS_SESSION_BUS_ADDRESS=unix:path=${CMAKE_CURRENT_BINARY_DIR}/no-session-bus;QT_QPA_PLATFORM=offscreen")
lattis_test(managericon_test OFFSCREEN
    SOURCES ../src/library/managericon.h ../src/library/managericon.cpp
    LIBS Qt6::Gui)
lattis_test(paths_test SOURCES ../src/core/paths.h)
lattis_test(apppaths_test SOURCES ../src/core/apppaths.h ../src/core/apppaths.cpp)
lattis_test(pathinput_test SOURCES ../src/core/pathinput.h ../src/core/pathinput.cpp ../src/core/paths.h)
lattis_test(qrcode_test
    SOURCES ../src/core/qrcode.h ../src/core/qrcode.cpp
    LIBS Qt6::Core)
lattis_test(steamauth_test
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/steam/steamauth.h ../src/steam/steamauth.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent)
lattis_test(githubauth_test
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/install/githubauth.h ../src/install/githubauth.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent)
lattis_test(releasefetcher_test
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/install/releasefetcher.h ../src/install/releasefetcher.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ../src/install/versions.h ../src/install/versions.cpp
            ../src/install/githubauth.h ../src/install/githubauth.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
            ../src/core/dateformat.h ../src/core/dateformat.cpp
            ../src/core/atomicwrite.h
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent
    DEFINES "TLS_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/tls\"")
lattis_test(steamlibrarysync_test OFFSCREEN
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/steam/steamlibrarysync.h ../src/steam/steamlibrarysync.cpp
            ../src/steam/steamwebapi.h ../src/steam/steamwebapi.cpp
            ../src/steam/steamauth.h ../src/steam/steamauth.cpp
            ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Gui tomlplusplus::tomlplusplus)
lattis_test(steamlibrary_test OFFSCREEN
    SOURCES fakehttpserver.h testfiles.h ${HTTP_SOURCES}
            ../src/steam/steamlibrary.h ../src/steam/steamlibrary.cpp
            ../src/steam/steamlibrarysync.h ../src/steam/steamlibrarysync.cpp
            ../src/steam/steamfriends.h ../src/steam/steamfriends.cpp
            ../src/steam/steamwebapi.h ../src/steam/steamwebapi.cpp
            ../src/steam/steamauth.h ../src/steam/steamauth.cpp
            ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
            ../src/core/qrcode.h ../src/core/qrcode.cpp
            ../src/core/pluralfallback.h ../src/core/pluralfallback.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Gui Qt6::Qml tomlplusplus::tomlplusplus)
lattis_test(steamfriends_test OFFSCREEN
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/steam/steamfriends.h ../src/steam/steamfriends.cpp
            ../src/steam/steamwebapi.h ../src/steam/steamwebapi.cpp
            ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Network Qt6::Gui tomlplusplus::tomlplusplus)
lattis_test(steammessages_test OFFSCREEN
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/steam/steammessages.h ../src/steam/steammessages.cpp
            ../src/steam/steamwebapi.h ../src/steam/steamwebapi.cpp
            ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Network Qt6::Gui tomlplusplus::tomlplusplus)
lattis_test(autostart_test OFFSCREEN
    SOURCES ../src/core/autostart.h ../src/core/autostart.cpp
    LIBS Qt6::Gui)
lattis_test(uidriver_test OFFSCREEN
    SOURCES ../src/core/uidriver.h ../src/core/uidriver.cpp
    LIBS Qt6::Quick)
lattis_test(singleinstance_test
    SOURCES ../src/core/singleinstance.h ../src/core/singleinstance.cpp
    LIBS Qt6::Network)
# The program applog_test runs to see what a crash leaves in the log.
lattis_test(applog_crasher BENCH SOURCES ${APPLOG_SOURCES} ../src/core/runlogged.h LIBS Qt6::Concurrent)
# Position independent, as the AppImage's binary is, so its backtrace holds offsets. Not every
# compiler builds that way by default.
include(CheckPIESupported)
check_pie_supported()
set_target_properties(applog_crasher PROPERTIES POSITION_INDEPENDENT_CODE ON)
lattis_test(applog_test
    SOURCES ${APPLOG_SOURCES}
    DEFINES "APPLOG_CRASHER=\"$<TARGET_FILE:applog_crasher>\"")
add_dependencies(applog_test applog_crasher)
# The program watchdog_test runs with its main thread stuck.
lattis_test(watchdog_hang BENCH SOURCES ${APPLOG_SOURCES} ../src/core/watchdog.h ../src/core/watchdog.cpp)
lattis_test(watchdog_test
    SOURCES ${APPLOG_SOURCES} ../src/core/watchdog.h ../src/core/watchdog.cpp
    DEFINES "WATCHDOG_HANG=\"$<TARGET_FILE:watchdog_hang>\"")
add_dependencies(watchdog_test watchdog_hang)
lattis_test(redact_test
    SOURCES ../src/core/redact.h)
lattis_test(gamelogs_test
    SOURCES ../src/core/gamelogs.h ../src/core/gamelogs.cpp ../src/core/redact.h)
lattis_test(crashreport_test
    SOURCES ${APPLOG_SOURCES} ../src/core/crashreport.h ../src/core/crashreport.cpp
            ../src/core/gamelogs.h ../src/core/gamelogs.cpp ../src/core/redact.h
            ../src/core/ziparchive.h ../src/core/ziparchive.cpp
    LIBS LibArchive::LibArchive Qt6::DBus)
lattis_test(oldname_test
    SOURCES ../src/core/oldname.h ../src/core/oldname.cpp ../src/core/apppaths.h ../src/core/apppaths.cpp)

# Theme and input
lattis_test(theme_test OFFSCREEN
    SOURCES ../src/theme/theme.h ../src/theme/theme.cpp
            ../src/theme/themeschema.h ../src/theme/themeschema.cpp
            ../src/theme/schemamodel.h ../src/theme/schemamodel.cpp
            ../src/core/gamepagemigration.h ../src/core/gamepagemigration.cpp
            ../src/core/gamepagesettings.h ../src/core/gamepagesettings.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp ${CORE_SOURCES}
            ../src/core/uninstall.h ../src/core/uninstall.cpp
            ../src/install/appicon.h ../src/install/appicon.cpp
    LIBS Qt6::Qml Qt6::Gui tomlplusplus::tomlplusplus)
lattis_test(themeguide_test
    SOURCES ../src/theme/themeschema.h ../src/theme/themeschema.cpp
    DEFINES ${DOCS})
lattis_test(appicon_test OFFSCREEN
    SOURCES ../src/install/appicon.h ../src/install/appicon.cpp
            ../src/install/appiconsync.h ../src/install/appiconsync.cpp
            ../src/install/desktopentry.h ../src/install/desktopentry.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
    LIBS Qt6::Gui Qt6::Qml Qt6::Concurrent tomlplusplus::tomlplusplus)
qt_add_resources(appicon_test "appicon_test_templates"
    PREFIX "/qt/qml/Launcher/resources"
    BASE ../resources
    FILES
        ../resources/logo/dog/lattis-dog-icon.svg
        ../resources/logo/dog/lattis-dog-icon-16px.svg
)
# The built-in themes under the app's resource path, so Theme's isBuiltIn() and extends resolve the
# same as in lattis.
qt_add_resources(theme_test "theme_test_builtin_themes"
    PREFIX "/qt/qml/Launcher/resources"
    BASE ../resources
    FILES
        ../resources/themes/Catppuccin.toml
        ../resources/themes/Ember.toml
        ../resources/themes/Mythos.toml
        ../resources/themes/Moss.toml
        ../resources/themes/Steam.toml
        ../resources/themes/Gruvbox.toml
        "../resources/themes/Rose Pine.toml"
        ../resources/themes/Nord.toml
        ../resources/themes/colors/Catppuccin.toml
        ../resources/themes/colors/Ember.toml
        ../resources/themes/colors/Mythos.toml
        ../resources/themes/colors/Moss.toml
        ../resources/themes/colors/Steam.toml
        ../resources/themes/colors/Gruvbox.toml
        "../resources/themes/colors/Rose Pine.toml"
        ../resources/themes/colors/Nord.toml
        ../resources/themes/styles/Round.toml
        ../resources/themes/styles/Sharp.toml
        ../resources/themes/styles/Soft.toml
        ../resources/themes/styles/Steam.toml
)
lattis_test(actions_test OFFSCREEN
    SOURCES ../src/input/actions.h ../src/input/actions.cpp
            ../src/input/actionschema.h ../src/input/actionschema.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp ${CORE_SOURCES}
    LIBS Qt6::Qml Qt6::Gui tomlplusplus::tomlplusplus
    DEFINES "QML_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../qml\"")

# Library
lattis_test(herocache_test SOURCES ../src/library/herocache.h ../src/library/herocache.cpp
    ../src/library/artimage.h ../src/library/artimage.cpp LIBS Qt6::Gui)
lattis_test(gameid_test SOURCES ../src/core/gameid.h ../src/core/gameid.cpp)
lattis_test(romfoldermatch_test SOURCES ../src/library/romfoldermatch.h ../src/library/romfoldermatch.cpp)
lattis_test(rominfo_test SOURCES ../src/library/rominfo.h ../src/library/rominfo.cpp)
lattis_test(romdb_test
    SOURCES ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus)
lattis_test(romdbfetch_test
    SOURCES fakehttpserver.h ../src/library/romdbfetch.h ../src/library/romdbfetch.cpp ${HTTP_SOURCES}
            ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network tomlplusplus::tomlplusplus
    DEFINES "TLS_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/tls\"")
find_program(PYTHON3 python3)
if(PYTHON3)
    add_test(NAME romdb_tool_test COMMAND ${PYTHON3} -I ${CMAKE_CURRENT_SOURCE_DIR}/../tools/romdb.py --test)
endif()
lattis_test(romscan_test PRESETS
    SOURCES ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus)
lattis_test(emulators_test PRESETS
    SOURCES ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus
    DEFINES ${DOCS})
lattis_test(appimageupdateinfo_test PRESETS
    SOURCES ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus
    DEFINES "APPIMAGE_DIR=\"${CMAKE_SOURCE_DIR}/build/appimage\"")
lattis_test(emulatorscreenshots_test PRESETS
    SOURCES ../src/library/emulatorscreenshots.h ../src/library/emulatorscreenshots.cpp
            ../src/library/playhistory.h ../src/library/playhistory.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network Qt6::Concurrent Qt6::Qml Qt6::Gui LibArchive::LibArchive tomlplusplus::tomlplusplus)
set(MEDIA_HOME "MEDIA_HOME_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/mediahome\"")
lattis_test(mediafolders_test
    SOURCES ../src/library/mediafolders.h ../src/library/mediafolders.cpp ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network Qt6::Concurrent Qt6::Qml Qt6::Gui LibArchive::LibArchive tomlplusplus::tomlplusplus
    DEFINES ${MEDIA_HOME})
lattis_test(mediafavorites_test
    SOURCES ../src/library/mediafavorites.h ../src/library/mediafavorites.cpp ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network Qt6::Concurrent Qt6::Qml Qt6::Gui LibArchive::LibArchive tomlplusplus::tomlplusplus)
lattis_test(videothumbnails_test OFFSCREEN
    SOURCES ../src/library/videothumbnails.h ../src/library/videothumbnails.cpp
    LIBS Qt6::Gui Qt6::Multimedia
    DEFINES ${MEDIA_HOME})
lattis_test(libraryformat_test PRESETS
    SOURCES ../src/library/game.h ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus
    DEFINES ${DEMO_DATA} ${DOCS})
lattis_test(collection_test
    SOURCES ../src/library/game.h ${LIBRARY_FILE_SOURCES}
    LIBS tomlplusplus::tomlplusplus)
lattis_test(librarycache_test OFFSCREEN
    SOURCES ../src/library/librarycache.h ../src/library/librarycache.cpp
            ../src/core/apppaths.h ../src/core/apppaths.cpp
            ../src/steam/steamsync.h ../src/steam/steamsync.cpp
            ../src/steam/steamart.h ../src/steam/steamart.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
            ../src/steam/steammedia.h ../src/steam/steammedia.cpp
            ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Gui tomlplusplus::tomlplusplus)
# The whole library, compiled once for the tests below that use it.
qt_add_library(library_objects OBJECT ${LIBRARY_SOURCES})
target_include_directories(library_objects PUBLIC ${TEST_INCLUDES})
target_link_libraries(library_objects PUBLIC ${LIBRARY_LIBS})

# One test per area, on the fixture in librarytestbase.h.
foreach(area list edit tags collections gridlines rom emulators platforms version steamimport steamlibrary heroic steamsync modmanagers programs prefix uninstall undo hero art media writes)
    lattis_test(library_${area}_test PRESETS
        SOURCES librarytestbase.h librarytestbase.cpp
        LIBS library_objects
        DEFINES ${DEMO_DATA} ${STEAM_DATA} ${MEDIA_HOME})
endforeach()
# The game page's saves, over the whole library for an emulated game's input.
lattis_test(gamesaves_test PRESETS
    SOURCES librarytestbase.h librarytestbase.cpp
            ../src/saves/gamesaves.h ../src/saves/gamesaves.cpp
            ../src/saves/savesbackup.h ../src/saves/savesbackup.cpp
            ../src/saves/savesbackuplibrary.h ../src/saves/savesbackuplibrary.cpp
            ../src/saves/savesindex.h ../src/saves/savesindex.cpp
            ../src/saves/savesfinder.h ../src/saves/savesfinder.cpp
            ../src/saves/savesmanifest.h ../src/saves/savesmanifest.cpp
            ../src/backup/backupplan.h ../src/backup/backupplan.cpp
            ../src/backup/besiderom.h ../src/backup/besiderom.cpp
            ../src/backup/protonsaves.h ../src/backup/protonsaves.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
            ../src/backup/movedaside.h ../src/backup/movedaside.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/core/pluralfallback.h ../src/core/pluralfallback.cpp
    LIBS library_objects LibArchive::LibArchive yaml-cpp::yaml-cpp
    DEFINES ${DEMO_DATA} ${STEAM_DATA})
lattis_test(library_overview_test
    SOURCES ../src/library/libraryoverview.h ../src/library/libraryoverview.cpp
            ../src/core/dateformat.h ../src/core/dateformat.cpp)
lattis_test(devicesync_test PRESETS LIBS library_objects)
lattis_test(play_history_test PRESETS
    SOURCES librarytestbase.h librarytestbase.cpp
    LIBS library_objects
    DEFINES ${DEMO_DATA} ${STEAM_DATA} ${HISTORY_DATA})
# Timings for a 1000-game library; run by hand (build/tests/library_bench), not by ctest.
lattis_test(library_bench BENCH PRESETS LIBS library_objects)

# Launching
lattis_test(launch_test PRESETS
    SOURCES ../src/launch/launchsettings.h ../src/launch/launchsettings.cpp
            ../src/core/restart.h ../src/core/restart.cpp
            ../src/launch/detachedprocess.h ../src/launch/detachedprocess.cpp
            ../src/launch/gamerunner.h ../src/launch/gamerunner.cpp
            ../src/install/flatpakinstall.h ../src/install/flatpakinstall.cpp
            ../src/core/gamelogs.h ../src/core/gamelogs.cpp
            ../src/core/crashreport.h ../src/core/crashreport.cpp
            ../src/core/applog.h ../src/core/applog.cpp
            ../src/core/ziparchive.h ../src/core/ziparchive.cpp
            ../src/heroic/legendaryjobs.h ../src/heroic/legendaryjobs.cpp
            ../src/heroic/epicinstall.h ../src/heroic/epicinstall.cpp
    LIBS library_objects LibArchive::LibArchive Qt6::DBus
    DEFINES ${DEMO_DATA} ${STEAM_DATA} ${INSTALLER_DATA})

lattis_test(prefixrun_test
    SOURCES testfiles.h
    LIBS library_objects)

lattis_test(wininstaller_test
    SOURCES testfiles.h
    LIBS library_objects
    DEFINES ${INSTALLER_DATA})

lattis_test(peicon_test
    SOURCES ../src/library/peicon.h ../src/library/peicon.cpp
    LIBS Qt6::Gui)

lattis_test(installerfind_test
    SOURCES testfiles.h
    LIBS library_objects
    DEFINES ${INSTALLER_DATA})

lattis_test(umu_test
    SOURCES testfiles.h
    LIBS library_objects)

# Steam
lattis_test(vdf_test
    SOURCES ../src/steam/vdf.h ../src/steam/vdf.cpp
    DEFINES ${VDF_DATA})
lattis_test(legendaryjobs_test
    SOURCES ../src/heroic/legendaryjobs.h ../src/heroic/legendaryjobs.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
    LIBS Qt6::Core Qt6::Qml
    DEFINES "LEGENDARY_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/legendary\"")
lattis_test(epicinstall_test
    SOURCES ../src/heroic/epicinstall.h ../src/heroic/epicinstall.cpp
    LIBS Qt6::Core
    DEFINES "LEGENDARY_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/legendary\"")
lattis_test(heroic_test
    SOURCES ../src/heroic/heroiclocate.h ../src/heroic/heroiclocate.cpp
            ../src/heroic/heroicscan.h ../src/heroic/heroicscan.cpp
    LIBS Qt6::Core
    DEFINES "LEGENDARY_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/legendary\"")
lattis_test(steam_test OFFSCREEN
    SOURCES ../src/steam/steamsync.h ../src/steam/steamsync.cpp
            ../src/steam/steamart.h ../src/steam/steamart.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
            ../src/steam/steammedia.h ../src/steam/steammedia.cpp
            ${STEAM_SOURCES}
    LIBS Qt6::Gui tomlplusplus::tomlplusplus
    DEFINES ${STEAM_DATA})
lattis_test(steamcollections_test
    SOURCES ../src/steam/steamcollections.h ../src/steam/steamcollections.cpp
    DEFINES "STEAM_COLLECTIONS_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/steam-collections\"")
lattis_test(steamstatus_test
    SOURCES ../src/steam/steamstatus.h ../src/steam/steamstatus.cpp
            ../src/steam/vdf.h ../src/steam/vdf.cpp
            ../src/steam/steamlocate.h ../src/steam/steamlocate.cpp
    LIBS Qt6::Qml)
lattis_test(steammedia_test
    SOURCES ../src/steam/steammedia.h ../src/steam/steammedia.cpp
            ../src/launch/launchcommand.h ../src/launch/launchcommand.cpp
            ${STEAM_SOURCES}
    LIBS tomlplusplus::tomlplusplus
    DEFINES ${STEAM_DATA})
lattis_test(steamachievements_test
    SOURCES binaryvdfbuilder.h ${STEAM_SOURCES}
    LIBS tomlplusplus::tomlplusplus
    DEFINES ${STEAM_DATA})
lattis_test(shortcuts_test
    SOURCES binaryvdfbuilder.h
            ../src/steam/binaryvdf.h ../src/steam/binaryvdf.cpp
            ../src/steam/steamshortcuts.h ../src/steam/steamshortcuts.cpp
    DEFINES ${STEAM_DATA} ${VDF_DATA})
lattis_test(steampresets_test
    SOURCES ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ${CORE_SOURCES}
    LIBS tomlplusplus::tomlplusplus)

# Metadata
lattis_test(namematch_test
    SOURCES ../src/metadata/namematch.h ../src/metadata/namematch.cpp
            ../src/core/searchtext.h ../src/core/searchtext.cpp)
lattis_test(metadata_test
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/metadata/igdb.h ../src/metadata/igdb.cpp
            ../src/metadata/namematch.h ../src/metadata/namematch.cpp
            ../src/metadata/steamgriddb.h ../src/metadata/steamgriddb.cpp
            ../src/metadata/steamstore.h ../src/metadata/steamstore.cpp
            ../src/metadata/metadataclient.h ../src/metadata/metadataclient.cpp
            ../src/metadata/idlistmodel.h ../src/metadata/idlistmodel.cpp
            ../src/metadata/bulklookup.h ../src/metadata/bulklookup.cpp
            ../src/metadata/scanlookup.h ../src/metadata/scanlookup.cpp
            ../src/metadata/steamartfetch.h ../src/metadata/steamartfetch.cpp
            ../src/metadata/metadatasettings.h ../src/metadata/metadatasettings.cpp
            ../src/library/lookupgame.h
            ../src/core/apppaths.h ../src/core/apppaths.cpp
            ../src/core/searchtext.h ../src/core/searchtext.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Qml Qt6::Gui Qt6::Network tomlplusplus::tomlplusplus
    DEFINES "METADATA_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/metadata\"")

lattis_test(protondb_test
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/metadata/protondb.h ../src/metadata/protondb.cpp
            ../src/metadata/igdb.h ../src/metadata/igdb.cpp
            ../src/metadata/namematch.h ../src/metadata/namematch.cpp
            ../src/metadata/steamgriddb.h ../src/metadata/steamgriddb.cpp
            ../src/metadata/steamstore.h ../src/metadata/steamstore.cpp
            ../src/metadata/metadataclient.h ../src/metadata/metadataclient.cpp
            ../src/library/lookupgame.h
            ../src/core/apppaths.h ../src/core/apppaths.cpp
            ../src/core/searchtext.h ../src/core/searchtext.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/library/gamefile.h ../src/library/gamefile.cpp
            ../src/install/releasesource.h ../src/install/releasesource.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Qml Qt6::Gui Qt6::Network tomlplusplus::tomlplusplus
    DEFINES "METADATA_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/metadata\"")

# Installing emulators
lattis_test(install_test OFFSCREEN
    SOURCES fakehttpserver.h ${HTTP_SOURCES}
            ${INSTALL_SOURCES}
            ../src/install/applocation.h ../src/install/applocation.cpp
            ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Qml Qt6::Gui LibArchive::LibArchive tomlplusplus::tomlplusplus
    DEFINES "TLS_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/tls\"")

# Saves manifest
find_package(yaml-cpp REQUIRED)
set(SAVES_FIXTURE "SAVES_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/saves\"")
lattis_test(savesmanifest_test
    SOURCES ${HTTP_SOURCES} ../src/saves/savesindex.h ../src/saves/savesindex.cpp
            ../src/saves/savesmanifest.h ../src/saves/savesmanifest.cpp
            ../src/core/apppaths.h ../src/core/apppaths.cpp ../src/core/parsed.h
    LIBS Qt6::Network yaml-cpp::yaml-cpp
    DEFINES ${SAVES_FIXTURE})
lattis_test(heroicsaves_test
    SOURCES ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
    LIBS Qt6::Core
    DEFINES "HEROIC_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/heroic\"")
lattis_test(heroicprefix_test
    SOURCES ../src/heroic/heroicprefix.h ../src/heroic/heroicprefix.cpp
            ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
            ../src/heroic/heroicgameconfig.h ../src/heroic/heroicgameconfig.cpp
    LIBS Qt6::Core
    DEFINES "HEROIC_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/heroic\"")
lattis_test(heroicgameconfig_test
    SOURCES ../src/heroic/heroicgameconfig.h ../src/heroic/heroicgameconfig.cpp
    LIBS Qt6::Core
    DEFINES "HEROIC_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/heroic\"")
lattis_test(heroicpresets_test
    SOURCES ../src/heroic/heroicpresets.h ../src/heroic/heroicpresets.cpp
            ../src/heroic/heroicgameconfig.h ../src/heroic/heroicgameconfig.cpp
            ../src/steam/steampresets.h ../src/steam/steampresets.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ${CORE_SOURCES}
    LIBS Qt6::Core tomlplusplus::tomlplusplus)
lattis_test(heroicwines_test
    SOURCES ../src/heroic/heroicwines.h ../src/heroic/heroicwines.cpp
            ../src/heroic/heroicgameconfig.h ../src/heroic/heroicgameconfig.cpp
    LIBS Qt6::Core)
lattis_test(savesfinder_test
    SOURCES ../src/library/gameprefix.h ../src/library/gameprefix.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/saves/savesindex.h ../src/saves/savesindex.cpp
            ../src/saves/savesfinder.h ../src/saves/savesfinder.cpp
            ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
            ../src/core/searchtext.h ../src/core/searchtext.cpp ../src/core/parsed.h
    LIBS yaml-cpp::yaml-cpp
    DEFINES ${SAVES_FIXTURE})
lattis_test(savesbackup_test
    SOURCES ../src/library/gameprefix.h ../src/library/gameprefix.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ${HTTP_SOURCES} ../src/saves/savesindex.h ../src/saves/savesindex.cpp
            ../src/saves/savesfinder.h ../src/saves/savesfinder.cpp
            ../src/heroic/heroicsaves.h ../src/heroic/heroicsaves.cpp
            ../src/saves/savesmanifest.h ../src/saves/savesmanifest.cpp
            ../src/saves/savesbackup.h ../src/saves/savesbackup.cpp
            ../src/saves/savesbackupindex.h ../src/saves/savesbackupindex.cpp
            ../src/core/searchtext.h ../src/core/searchtext.cpp ../src/core/parsed.h
            ../src/core/apppaths.h ../src/core/apppaths.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
            ../src/backup/protonsaves.h ../src/backup/protonsaves.cpp
            ../src/backup/movedaside.h ../src/backup/movedaside.cpp
    LIBS Qt6::Network Qt6::Concurrent LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp)
lattis_test(savessettings_test
    SOURCES ../src/saves/savessettings.h ../src/saves/savessettings.cpp
            ../src/core/dateformat.h ../src/core/dateformat.cpp
            ${BACKUP_SOURCES}
    LIBS Qt6::Qml Qt6::Concurrent Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${SAVES_FIXTURE})

# Backups
lattis_test(archive_test
    SOURCES ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
    LIBS LibArchive::LibArchive)
lattis_test(besiderom_test SOURCES ../src/backup/besiderom.h ../src/backup/besiderom.cpp)
lattis_test(gameprefix_test
    SOURCES ../src/library/gameprefix.h ../src/library/gameprefix.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp)
lattis_test(prefixcheck_test
    SOURCES ../src/library/prefixcheck.h ../src/library/prefixcheck.cpp
            ../src/library/gameprefix.h ../src/library/gameprefix.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp)
lattis_test(datamover_test
    SOURCES ../src/core/datamover.h ../src/core/datamover.cpp
            ../src/core/uninstall.h ../src/core/uninstall.cpp)
lattis_test(datamove_test
    SOURCES ../src/core/datamove.h ../src/core/datamove.cpp ../src/core/apppaths.h ../src/core/apppaths.cpp
            ../src/core/datamover.h ../src/core/datamover.cpp
            ../src/core/uninstall.h ../src/core/uninstall.cpp
    LIBS Qt6::Concurrent)
lattis_test(prefixmove_test
    SOURCES ../src/library/prefixmove.h ../src/library/prefixmove.cpp
            ../src/core/uninstall.h ../src/core/uninstall.cpp)
lattis_test(protonsaves_test
    SOURCES ../src/backup/protonsaves.h ../src/backup/protonsaves.cpp
            ../src/library/gameprefix.h ../src/library/gameprefix.cpp
            ../src/launch/launchoptions.h ../src/launch/launchoptions.cpp
            ../src/core/gameid.h ../src/core/gameid.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
    LIBS LibArchive::LibArchive
    DEFINES ${STEAM_DATA})
lattis_test(movedaside_test
    SOURCES ../src/backup/movedaside.h ../src/backup/movedaside.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
    LIBS LibArchive::LibArchive tomlplusplus::tomlplusplus)
lattis_test(schedule_test
    SOURCES ../src/backup/schedule.h ../src/backup/schedule.cpp
            ../src/backup/movedaside.h ../src/backup/movedaside.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
            ${BACKUP_SOURCES}
    LIBS Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${STEAM_DATA} ${SAVES_FIXTURE})
lattis_test(scheduledbackups_test
    SOURCES ../src/backup/scheduledbackups.h ../src/backup/scheduledbackups.cpp
            ../src/backup/schedule.h ../src/backup/schedule.cpp
            ../src/core/pluralfallback.h ../src/core/pluralfallback.cpp
            ../src/backup/backup.h ../src/backup/backup.cpp
            ../src/backup/movedaside.h ../src/backup/movedaside.cpp
            ../src/backup/backuparchive.h ../src/backup/backuparchive.cpp
            ${BACKUP_SOURCES}
    LIBS Qt6::Concurrent Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${STEAM_DATA} ${SAVES_FIXTURE})
lattis_test(backupplan_test
    SOURCES ${BACKUP_SOURCES}
    LIBS Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${STEAM_DATA} ${SAVES_FIXTURE})
lattis_test(backup_test
    SOURCES ../src/backup/backup.h ../src/backup/backup.cpp ${BACKUP_SOURCES}
    LIBS Qt6::Concurrent Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${STEAM_DATA})
lattis_test(restore_test
    SOURCES ../src/backup/restore.h ../src/backup/restore.cpp
            ../src/backup/movedaside.h ../src/backup/movedaside.cpp
            ../src/backup/backups.h ../src/backup/backups.cpp
            ../src/backup/schedule.h ../src/backup/schedule.cpp
            ../src/backup/scheduledbackups.h ../src/backup/scheduledbackups.cpp
            ../src/core/dateformat.h ../src/core/dateformat.cpp
            ../src/backup/backup.h ../src/backup/backup.cpp
            ${BACKUP_SOURCES}
    LIBS Qt6::Qml Qt6::Concurrent Qt6::Network LibArchive::LibArchive tomlplusplus::tomlplusplus yaml-cpp::yaml-cpp
    DEFINES ${STEAM_DATA})

# Every user of Http against each network rule.
lattis_test(http_test
    SOURCES fakehttpserver.h testfiles.h ${HTTP_SOURCES}
            ../src/metadata/metadatahttp.h ../src/metadata/metadatahttp.cpp
            ../src/metadata/credentials.h ../src/metadata/credentials.cpp
            ../src/core/tomlpatch.h ../src/core/tomlpatch.cpp
            ../src/core/secretstore.h ../src/core/secretstore.cpp
            ../src/steam/steamauth.h ../src/steam/steamauth.cpp
            ../src/library/romdbfetch.h ../src/library/romdbfetch.cpp
            ../src/saves/savesindex.h ../src/saves/savesindex.cpp
            ../src/saves/savesmanifest.h ../src/saves/savesmanifest.cpp
            ../src/core/apppaths.h ../src/core/apppaths.cpp
            ${INSTALL_SOURCES}
            ${LIBRARY_FILE_SOURCES}
    LIBS Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Qml Qt6::Gui LibArchive::LibArchive tomlplusplus::tomlplusplus
         yaml-cpp::yaml-cpp
    DEFINES "TLS_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/tls\""
            "SAVES_FIXTURE=\"${CMAKE_CURRENT_SOURCE_DIR}/data/saves\"")

# QML and JavaScript tests (tests/qml/tst_*.qml), run from the source folder.
find_package(Qt6 REQUIRED COMPONENTS QuickTest)
qt_add_executable(qmltest qmltest.cpp)
target_compile_definitions(qmltest PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
target_link_libraries(qmltest PRIVATE Qt6::QuickTest Qt6::Quick)

add_test(NAME qmltest COMMAND qmltest)
set_tests_properties(qmltest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QML_XHR_ALLOW_FILE_READ=1")

# Scripted UI tests (tests/ui/): the real app, offscreen, driven by clicks and keys (UiDriver).
if(PYTHON3)
    foreach(area startup onboarding overview stats selection gallery covered calendar addsession dialogs editor library collections checklist copies filters bulk steamstatus protondb friends plain lookup launch installer heroic settings settingspages export updates notifications toasts stress)
        add_test(NAME ui_${area}_test COMMAND ${PYTHON3} -I ${CMAKE_CURRENT_SOURCE_DIR}/ui/${area}_test.py $<TARGET_FILE:lattis>)
        # Leaks are not checked here: the app exits with Qt Quick objects still alive. Use-after-free, overflow and UBSan still are.
        set_tests_properties(ui_${area}_test PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0:abort_on_error=0")
    endforeach()
endif()

# The look rules for QML and the theme defaults.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME ui_lint COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/../tools/ui-lint.py)
endif()

# The qmllint warnings, which may only get fewer. The script reads which qmllint to run from the build folder,
# so it finds the build's own Qt when run by hand too.
if(Python3_FOUND AND TARGET Qt6::qmllint)
    file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/qmllint-path.txt CONTENT "$<TARGET_FILE:Qt6::qmllint>")
    add_test(NAME qml_lint COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/../tools/qml-lint.py
        --build ${CMAKE_BINARY_DIR})
endif()
