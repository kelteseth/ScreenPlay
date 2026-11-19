# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
project(ScreenPlay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOMOC ON)

# ##### USE CMAKE VARIABLES IN CODE #####
include(GenerateCMakeVariableHeader)

set(SOURCES
    # cmake-format: sort
    src/app.cpp
    src/contentusagestore.cpp
    src/create.cpp
    src/createimportvideo.cpp
    src/errormanager.cpp
    src/gifoptimizer.cpp
    src/globalvariables.cpp
    src/installedcontentdata.cpp
    src/installedcontentmigrator.cpp
    src/installedlistfilter.cpp
    src/installedlistmodel.cpp
    src/monitorlistmodel.cpp
    src/profilelistmodel.cpp
    src/projectsettingslistmodel.cpp
    src/screenplayexternalprocess.cpp
    src/screenplaymanager.cpp
    src/screenplaytimelinemanager.cpp
    src/screenplaywallpaper.cpp
    src/screenplaywidget.cpp
    src/sdkconnection.cpp
    src/settings.cpp
    src/steamdlcchecker.cpp
    src/uiappstatesignals.cpp
    src/wallpaperdata.cpp
    src/wallpapertimelinesection.cpp
    src/widgetdata.cpp
    src/wizards.cpp)

set(HEADER
    # cmake-format: sort
    inc/public/ScreenPlay/app.h
    inc/public/ScreenPlay/contentusagestore.h
    inc/public/ScreenPlay/create.h
    inc/public/ScreenPlay/createimportstates.h
    inc/public/ScreenPlay/createimportvideo.h
    inc/public/ScreenPlay/errormanager.h
    inc/public/ScreenPlay/gifoptimizer.h
    inc/public/ScreenPlay/globalvariables.h
    inc/public/ScreenPlay/installedcontentdata.h
    inc/public/ScreenPlay/installedcontentmigrator.h
    inc/public/ScreenPlay/installedlistfilter.h
    inc/public/ScreenPlay/installedlistmodel.h
    inc/public/ScreenPlay/monitorlistmodel.h
    inc/public/ScreenPlay/profile.h
    inc/public/ScreenPlay/profilelistmodel.h
    inc/public/ScreenPlay/projectsettingslistmodel.h
    inc/public/ScreenPlay/screenplayexternalprocess.h
    inc/public/ScreenPlay/screenplaymanager.h
    inc/public/ScreenPlay/screenplaytimelinemanager.h
    inc/public/ScreenPlay/screenplaywallpaper.h
    inc/public/ScreenPlay/screenplaywidget.h
    inc/public/ScreenPlay/sdkconnection.h
    inc/public/ScreenPlay/settings.h
    inc/public/ScreenPlay/steamdlcchecker.h
    inc/public/ScreenPlay/uiappstatesignals.h
    inc/public/ScreenPlay/wallpaperdata.h
    inc/public/ScreenPlay/wallpapertimelinesection.h
    inc/public/ScreenPlay/widgetdata.h
    inc/public/ScreenPlay/wizards.h)

set(QML
    # cmake-format: sort
    qml/Community/CommunityNavItem.qml
    qml/Community/CommunityView.qml
    qml/Community/XMLNewsfeed.qml
    qml/Components/ClosingOverlay.qml
    qml/Components/ErrorManagerPopup.qml
    qml/Components/FreeDuringBetaButton.qml
    qml/Components/LineHandle.qml
    qml/Components/LineIndicator.qml
    qml/Components/ScreenPlayProPopup.qml
    qml/Components/Timeline.qml
    qml/Components/TimelineSection.qml
    qml/Components/TrayIcon.qml
    qml/ContentSettings/ContentSettingsView.qml
    qml/ContentSettings/DefaultGodotControls.qml
    qml/ContentSettings/DefaultVideoControls.qml
    qml/ContentSettings/MonitorSelection.qml
    qml/ContentSettings/MonitorSelectionItem.qml
    qml/ContentSettings/MonitorsProjectSettingItem.qml
    qml/ContentSettings/SaveNotification.qml
    qml/ContentSettings/SectionLabel.qml
    qml/ContentSettings/SettingComboBox.qml
    qml/ContentSettings/SettingHeadline.qml
    qml/ContentSettings/SettingRow.qml
    qml/ContentSettings/SettingSlider.qml
    qml/ContentSettings/SettingValue.qml
    qml/ContentSettings/WallpaperFpsControl.qml
    qml/ContentSettings/WallpaperSettingsPage.qml
    qml/ContentSettings/WidgetDetailsPanel.qml
    qml/ContentSettings/WidgetMinimap.qml
    qml/ContentSettings/WidgetsSettingsPage.qml
    qml/Create/CreateSidebar.qml
    qml/Create/CreateView.qml
    qml/Create/StartInfo.qml
    qml/Create/StartInfoLinkImage.qml
    qml/Create/Wizard.qml
    qml/Create/Wizards/ExampleContent.qml
    qml/Create/Wizards/GifWallpaper.qml
    qml/Create/Wizards/GodotWallpaper.qml
    qml/Create/Wizards/HTMLWallpaper.qml
    qml/Create/Wizards/HTMLWidget.qml
    qml/Create/Wizards/ImportVideoAndConvert/CreateWallpaper.qml
    qml/Create/Wizards/ImportVideoAndConvert/CreateWallpaperFileSelect.qml
    qml/Create/Wizards/ImportVideoAndConvert/CreateWallpaperResult.qml
    qml/Create/Wizards/ImportVideoAndConvert/CreateWallpaperSettings.qml
    qml/Create/Wizards/ImportVideoAndConvert/CreateWallpaperVideoImportConvert.qml
    qml/Create/Wizards/QMLWallpaper.qml
    qml/Create/Wizards/QMLWidget.qml
    qml/Create/Wizards/WebsiteWallpaper.qml
    qml/Create/Wizards/WizardPage.qml
    qml/Installed/ContentEditPopup.qml
    qml/Installed/InstalledContentMigrationPopup.qml
    qml/Installed/InstalledDrawer.qml
    qml/Installed/InstalledItem.qml
    qml/Installed/InstalledNavigation.qml
    qml/Installed/InstalledView.qml
    qml/Installed/InstalledWelcomeScreen.qml
    qml/Installed/ProjectSettingInspector.qml
    qml/Installed/ProjectSettingRow.qml
    qml/Installed/ProjectSettingsEditor.qml
    qml/Installed/RemoveContentDialog.qml
    qml/LoggingCategories.qml
    qml/Navigation/ExitPopup.qml
    qml/Navigation/Navigation.qml
    qml/ScreenPlayMain.qml
    qml/Settings/SettingsAccounts.qml
    qml/Settings/SettingsButton.qml
    qml/Settings/SettingsCardBackground.qml
    qml/Settings/SettingsCheckbox.qml
    qml/Settings/SettingsComboBox.qml
    qml/Settings/SettingsContentFolder.qml
    qml/Settings/SettingsExpander.qml
    qml/Settings/SettingsHeader.qml
    qml/Settings/SettingsHorizontalSeperator.qml
    qml/Settings/SettingsNavigation.qml
    qml/Settings/SettingsPage.qml
    qml/Settings/SettingsPhone.qml
    qml/Settings/SettingsScrollAnimation.qml
    qml/Settings/SettingsView.qml
    qml/Workshop/WorkshopView.qml)

set(TS_FILES
    # cmake-format: sort
    translations/ScreenPlay_bg.ts
    translations/ScreenPlay_cs.ts
    translations/ScreenPlay_da.ts
    translations/ScreenPlay_de.ts
    translations/ScreenPlay_el.ts
    translations/ScreenPlay_en.ts
    translations/ScreenPlay_es.ts
    translations/ScreenPlay_es_ES.ts
    translations/ScreenPlay_fi.ts
    translations/ScreenPlay_fr.ts
    translations/ScreenPlay_hu.ts
    translations/ScreenPlay_id.ts
    translations/ScreenPlay_it.ts
    translations/ScreenPlay_ja.ts
    translations/ScreenPlay_ko.ts
    translations/ScreenPlay_nb.ts
    translations/ScreenPlay_nl.ts
    translations/ScreenPlay_pl.ts
    translations/ScreenPlay_pt.ts
    translations/ScreenPlay_pt_BR.ts
    translations/ScreenPlay_ro.ts
    translations/ScreenPlay_ru.ts
    translations/ScreenPlay_sv.ts
    translations/ScreenPlay_th.ts
    translations/ScreenPlay_tr.ts
    translations/ScreenPlay_uk.ts
    translations/ScreenPlay_vi.ts
    translations/ScreenPlay_zh_Hans.ts
    translations/ScreenPlay_zh_Hant.ts)

set(RESOURCES
    # cmake-format: sort
    "legal/Font Awesome Free License.txt"
    "legal/Qt LGPLv3.txt"
    assets/icons/app.ico
    assets/icons/app_macos.png
    assets/icons/brand_apple.svg
    assets/icons/brand_godot.svg
    assets/icons/brand_linux.svg
    assets/icons/brand_windows.svg
    assets/icons/steam_default_avatar.png
    assets/images/first_startup_mask.png
    assets/images/installed_item_mask.png
    assets/images/Intro.png
    assets/images/Intro_PC.png
    assets/images/Intro_shine.png
    assets/images/mask_round.svg
    assets/images/mask_workshop.png
    assets/images/missingPreview.png
    assets/images/noisy-texture-3.png
    assets/images/noisy-texture.png
    assets/images/pro_version.png
    assets/images/rocket_3d.png
    assets/images/scale_window_indicator.png
    assets/images/star.png
    assets/images/steam_offline.png
    assets/images/timeline_mask.png
    assets/images/trayIcon_osx.png
    assets/images/trayIcon_windows.png
    assets/images/Window.svg
    assets/licenses/Apache2.txt
    assets/licenses/OFL.txt
    assets/macos/app.screenplay.plist
    assets/startinfo/blender.png
    assets/startinfo/flaticon.png
    assets/startinfo/forums.png
    assets/startinfo/freesound.png
    assets/startinfo/gimp.png
    assets/startinfo/git_extentions.png
    assets/startinfo/gitlab.png
    assets/startinfo/godot.png
    assets/startinfo/handbreak.png
    assets/startinfo/inkscape.png
    assets/startinfo/kdeenlive.png
    assets/startinfo/krita.png
    assets/startinfo/obs.png
    assets/startinfo/qml_online.png
    assets/startinfo/reddit.png
    assets/startinfo/shadertoy.png
    assets/startinfo/sharex.png
    assets/startinfo/unsplash.png
    assets/startinfo/vscode.png
    assets/wizardfiles/godot/export_presets.cfg
    assets/wizardfiles/godot/project.godot
    assets/wizardfiles/godot/spinner.gd
    assets/wizardfiles/godot/spinner.gd.uid
    assets/wizardfiles/godot/wallpaper.tscn
    assets/wizardfiles/HTMLWallpaperMain.html
    assets/wizardfiles/HTMLWidgetMain.html
    assets/wizardfiles/QmlProject.qmlproject
    assets/wizardfiles/QMLWallpaperMain.qml
    assets/wizardfiles/QMLWidgetMain.qml
    assets/wizards/example_html.png
    assets/wizards/example_qml.png
    assets/wizards/License_All_Rights_Reserved_1.0.txt
    assets/wizards/License_Apache_2.0.txt
    assets/wizards/License_CC0_1.0.txt
    assets/wizards/License_CC_Attribution-NonCommercial-ShareAlike_4.0.txt
    assets/wizards/License_CC_Attribution-ShareAlike_4.0.txt
    assets/wizards/License_CC_Attribution_4.0.txt
    assets/wizards/License_GPL_3.0.txt
    legal/DataProtection.txt
    legal/gpl-3.0.txt
    legal/lgpl-2.1.txt
    legal/OFL.txt
    legal/OpenSSL.txt
    profiles.json)

# Needed on macos
find_package(Threads REQUIRED)
find_package(LibArchive REQUIRED)

# Make sentry win only for now because it is constantly buggy on osx
if(WIN32)
    # CURL must be included before sentry because sentry needs the module and does not include it itself on macos...
    find_package(CURL CONFIG REQUIRED)
    find_package(sentry CONFIG REQUIRED)
    include(FixSentryCrashpad)
    fix_sentry_crashpad_wer()
endif()

find_package(
    Qt6
    COMPONENTS Core
               Concurrent
               Quick
               QuickControls2
               Gui
               Widgets
               WebSockets
               Svg
               Multimedia
               Sql
               Xml
               LinguistTools
               Test)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_library(ScreenPlayLib STATIC)

target_compile_features(ScreenPlayLib PRIVATE cxx_std_23)

# Note making this public is so that *_qmltyperegistrations.cpp can find the needed include
target_include_directories(
    ScreenPlayLib
    PUBLIC inc/public/ inc/public/ScreenPlay
    PRIVATE src/)

# Mark LoggingCategories.qml as a singleton
set_source_files_properties(qml/LoggingCategories.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# ScreenPlayLib is our qml module needed for compiling of all classes and most importanly for QML_ELEMENT. So our app is mostly a module
# that then link to ScreenPlay executable.
qt_add_qml_module(
    ScreenPlayLib
    URI
    ScreenPlay
    VERSION
    1.0
    QML_FILES
    ${QML}
    SOURCES
    ${SOURCES}
    ${HEADER}
    RESOURCES
    ${RESOURCES})

target_link_libraries(
    ScreenPlayLib
    PUBLIC ScreenPlaySDKLib
           LibArchive::LibArchive
           ScreenPlayCoreLib
           ScreenPlayCoreLibplugin
           ScreenPlaySysInfoLib
           ScreenPlaySysInfoLibplugin
           ScreenPlayIntegrationsLib
           ScreenPlayIntegrationsLibplugin
           QArchive
           Threads::Threads
           QCoro6::Qml
           Qt6::Quick
           Qt6::Gui
           Qt6::Widgets
           Qt6::Core
           Qt6::Concurrent
           Qt6::WebSockets
           Qt6::Svg
           Qt6::Multimedia
           Qt6::QuickControls2
           Qt6::Sql
           Qt6::Xml)

if(${SCREENPLAY_STEAM})
    target_link_libraries(ScreenPlayLib PUBLIC ScreenPlayWorkshopLibplugin ScreenPlayWorkshopLib)
endif()

qt_add_executable(ScreenPlayApp main.cpp)

# QQuickStyle only reads :/qtquickcontrols2.conf at the resource ROOT. Inside the qml module's /qt/qml/ScreenPlay prefix (RESOURCES above)
# it was silently never found, so none of the conf values ever applied.
qt_add_resources(
    ScreenPlayApp
    "quickcontrolsconf"
    PREFIX
    "/"
    FILES
    qtquickcontrols2.conf)

target_link_libraries(ScreenPlayApp PRIVATE ScreenPlayLib ScreenPlayLibplugin tester)

# Ensure wallpaper and widget executables are built alongside the main app
add_dependencies(ScreenPlayApp SPWallpaper SPWidget)

if(${SCREENPLAY_TESTS})
    # Unit tests - fast, no GUI/QML dependencies
    qt_add_executable(tst_ScreenPlay tests/tst_ScreenPlay.cpp)
    target_link_libraries(tst_ScreenPlay PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)

    # Generate CMakeVariables.h before building the test
    generate_cmake_variable_header(tst_ScreenPlay)
    add_dependencies(tst_ScreenPlay ScreenPlayLib)

    if(${SCREENPLAY_STEAM})
        target_link_libraries(tst_ScreenPlay PUBLIC ScreenPlayWorkshopLib ScreenPlayWorkshopLibplugin)
    endif()

    # GUI/Integration tests - requires full QML engine
    qt_add_executable(tst_ScreenPlayGui tests/tst_ScreenPlayGui.cpp)
    target_link_libraries(
        tst_ScreenPlayGui
        PRIVATE ScreenPlayLib
                ScreenPlayLibplugin
                Qt6::Test
                Qt6::Quick)

    # Embed qtquickcontrols2.conf at the resource ROOT so the GUI test renders with the same Material theme/font as ScreenPlayApp (see the
    # note on the ScreenPlayApp qt_add_resources above). Without it QQuickStyle never finds the conf and the test falls back to Qt's
    # defaults.
    qt_add_resources(
        tst_ScreenPlayGui
        "quickcontrolsconf_guitest"
        PREFIX
        "/"
        FILES
        qtquickcontrols2.conf)

    # Generate CMakeVariables.h before building the GUI test
    generate_cmake_variable_header(tst_ScreenPlayGui)
    add_dependencies(tst_ScreenPlayGui ScreenPlayLib)

    if(${SCREENPLAY_STEAM})
        target_link_libraries(tst_ScreenPlayGui PUBLIC ScreenPlayWorkshopLib ScreenPlayWorkshopLibplugin)
    endif()

    # Timeline unit tests - data-driven tests for ScreenPlayTimelineManager logic, structural invariants, and regression coverage for
    # timeline bug fixes.
    qt_add_executable(tst_timeline tests/tst_timeline.cpp)
    target_link_libraries(tst_timeline PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)
    generate_cmake_variable_header(tst_timeline)
    add_dependencies(tst_timeline ScreenPlayLib)

    # External process unit tests - widget/wallpaper lifecycle state machine, timer-stop regression for ScreenPlayWidget::close(),
    # signal/state coverage.
    qt_add_executable(tst_external_process tests/tst_external_process.cpp)
    target_link_libraries(tst_external_process PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)
    generate_cmake_variable_header(tst_external_process)
    add_dependencies(tst_external_process ScreenPlayLib)

    # Favorites and play history stored in SQLite.
    qt_add_executable(tst_contentusagestore tests/tst_contentusagestore.cpp)
    target_link_libraries(tst_contentusagestore PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)
    generate_cmake_variable_header(tst_contentusagestore)
    add_dependencies(tst_contentusagestore ScreenPlayLib)

    qt_add_executable(tst_installedcontentmigrator tests/tst_installedcontentmigrator.cpp)
    target_link_libraries(tst_installedcontentmigrator PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)
    generate_cmake_variable_header(tst_installedcontentmigrator)
    add_dependencies(tst_installedcontentmigrator ScreenPlayLib)

    qt_add_executable(tst_installedlistfilter tests/tst_installedlistfilter.cpp)
    target_link_libraries(tst_installedlistfilter PRIVATE ScreenPlayLib ScreenPlayLibplugin Qt6::Test)
    generate_cmake_variable_header(tst_installedlistfilter)
    add_dependencies(tst_installedlistfilter ScreenPlayLib)

    # SDK IPC unit tests - SDKConnection readyRead protocol parsing, sendMessage round-trip, and close() return-value regression coverage.
    qt_add_executable(tst_sdk tests/tst_sdk.cpp)
    target_link_libraries(
        tst_sdk
        PRIVATE ScreenPlayLib
                ScreenPlayLibplugin
                Qt6::Test
                Qt6::Network)
    generate_cmake_variable_header(tst_sdk)
    add_dependencies(tst_sdk ScreenPlayLib)

    # Video import tests
    qt_add_executable(tst_VideoImport tests/tst_VideoImport.cpp)
    target_link_libraries(
        tst_VideoImport
        PRIVATE ScreenPlayLib
                ScreenPlayLibplugin
                Qt6::Gui
                Qt6::Test)

    generate_cmake_variable_header(tst_VideoImport)
    add_dependencies(tst_VideoImport ScreenPlayLib)

    if(${SCREENPLAY_STEAM})
        target_link_libraries(tst_VideoImport PUBLIC ScreenPlayWorkshopLib ScreenPlayWorkshopLibplugin)
    endif()

    # GIF optimizer tests
    qt_add_executable(tst_GifOptimizer tests/tst_GifOptimizer.cpp)
    target_link_libraries(
        tst_GifOptimizer
        PRIVATE ScreenPlayLib
                ScreenPlayLibplugin
                Qt6::Gui
                Qt6::Test)

    generate_cmake_variable_header(tst_GifOptimizer)
    add_dependencies(tst_GifOptimizer ScreenPlayLib)

    if(${SCREENPLAY_STEAM})
        target_link_libraries(tst_GifOptimizer PUBLIC ScreenPlayWorkshopLib ScreenPlayWorkshopLibplugin)
    endif()
endif()

if(WIN32)
    include(CopyRecursive)
    set(FONTS_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/assets/fonts)
    file(MAKE_DIRECTORY ${FONTS_OUT_DIR})
    copy_recursive(${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts ${FONTS_OUT_DIR} "*.ttf")
    copy_recursive(${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts ${FONTS_OUT_DIR} "*.otf")
    set(RESOURCES_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets")
    file(MAKE_DIRECTORY ${RESOURCES_DIR})
endif()

if(UNIX AND NOT APPLE)
    set(RESOURCES_DIR "${CMAKE_BINARY_DIR}/ScreenPlay/assets")
    file(MAKE_DIRECTORY ${RESOURCES_DIR})
endif()

if(WIN32)
    target_compile_definitions(ScreenPlayLib PRIVATE SENTRY_BACKEND_CRASHPAD CLIENT_STACKTRACES_ENABLED)
    target_compile_definitions(ScreenPlayApp PRIVATE SENTRY_BACKEND_CRASHPAD CLIENT_STACKTRACES_ENABLED)

    target_link_libraries(ScreenPlayLib PUBLIC CURL::libcurl sentry::sentry ScreenPlayWallpaperLib)

    # Icon
    target_sources(ScreenPlayApp PRIVATE ScreenPlay.rc)

    # Needed for the installscript.qs Windows entry
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app.ico ${CMAKE_CURRENT_BINARY_DIR} COPYONLY)

    # Disable console window on Windows
    # https://stackoverflow.com/questions/8249028/how-do-i-keep-my-qt-c-program-from-opening-a-console-in-windows
    set_property(TARGET ScreenPlayApp PROPERTY WIN32_EXECUTABLE true)

    # Copy ffmpeg. If the ffmpeg files are missing, run the setup.py!
    file(GLOB files "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/*")

    foreach(filename ${files})
        configure_file(${filename} ${CMAKE_CURRENT_BINARY_DIR} COPYONLY)
    endforeach()

    configure_file(${VCPKG_INSTALLED_PATH}/tools/sentry-native/crashpad_handler.exe ${CMAKE_CURRENT_BINARY_DIR}/ COPYONLY)
    configure_file(${VCPKG_INSTALLED_PATH}/tools/sentry-native/z.dll ${CMAKE_CURRENT_BINARY_DIR}/ COPYONLY)

    configure_file(${VCPKG_BIN_PATH}/libssl-3-x64.dll ${CMAKE_CURRENT_BINARY_DIR}/ COPYONLY)
    configure_file(${VCPKG_BIN_PATH}/libcrypto-3-x64.dll ${CMAKE_CURRENT_BINARY_DIR}/ COPYONLY)
endif()

if(APPLE)
    # Set the path to the icon file
    set(APP_ICON_MACOSX ${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/ScreenPlay.icns)

    set(RESOURCES_DIR "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/Resources")
    file(MAKE_DIRECTORY ${RESOURCES_DIR})

    # Specify the name of the icon file for the bundle
    set(MACOSX_BUNDLE_ICON_FILE ScreenPlay.icns) # Only the file name

    # Creates a ScreenPlay.app Note: Do NOT set MACOSX_BUNDLE TRUE for additional targets
    set_target_properties(
        ScreenPlayApp
        PROPERTIES OUTPUT_NAME "ScreenPlay" # This controls the .app name
                   MACOSX_BUNDLE TRUE
                   MACOSX_BUNDLE_BUNDLE_NAME "ScreenPlay" # This controls the bundle name
                   RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
                   MACOSX_RPATH TRUE
                   MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist
                   MACOSX_FRAMEWORK_IDENTIFIER app.screenplay
                   XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@loader_path/Libraries"
                   RESOURCE "${RESOURCE_FILES};${APP_ICON_MACOSX}"
                   XCODE_ATTRIBUTE_ENABLE_HARDENED_RUNTIME TRUE
                   XCODE_ATTRIBUTE_EXECUTABLE_NAME "ScreenPlay") # This controls the executable name inside the bundle

    add_custom_command(
        TARGET ScreenPlayApp
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffmpeg"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/MacOS/")

    add_custom_command(
        TARGET ScreenPlayApp
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffprobe"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/MacOS/")

    # Bundle Steam runtime next to the binary. The dylib's install_name is @loader_path/libsteam_api.dylib, so it must live in
    # Contents/MacOS/. CMAKE_RUNTIME_OUTPUT_DIRECTORY points at a sibling dir, not into the .app.
    if(${SCREENPLAY_STEAM})
        add_custom_command(
            TARGET ScreenPlayApp
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${STEAM_BINARY_PATH}"
                    "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/MacOS/${STEAM_BINARY}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/ScreenPlayWorkshop/steam_appid.txt"
                    "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/MacOS/steam_appid.txt"
            COMMENT "Bundling Steam runtime into ScreenPlay.app")
    endif()

    # Copy app icon to bundle
    add_custom_command(
        TARGET ScreenPlayApp
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${APP_ICON_MACOSX}"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/Resources/ScreenPlay.icns")

    # Copy fonts to bundle
    add_custom_command(
        TARGET ScreenPlayApp
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/Resources/fonts"
        COMMENT "Copying fonts to macOS bundle")

    # Copy Content to bundle
    add_custom_command(
        TARGET ScreenPlayApp
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../Content"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/Resources/Content"
        COMMENT "Copying example content to macOS bundle")
endif()

# Copy Content folder next to the executable for dev builds. Its own target, not a post-build step: a running ScreenPlay locks the exe, the
# link fails, and a post-build step would then never bring edited widgets over. The stamp makes it run only when a Content file changes;
# CONFIGURE_DEPENDS picks up new files. If you delete the copied Content folder by hand, delete content_copy.stamp too.
if(NOT APPLE)
    file(
        GLOB_RECURSE
        SCREENPLAY_CONTENT_FILES
        CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../Content/*")
    set(SCREENPLAY_CONTENT_STAMP "${CMAKE_CURRENT_BINARY_DIR}/content_copy.stamp")
    add_custom_command(
        OUTPUT "${SCREENPLAY_CONTENT_STAMP}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/../Content"
                "$<TARGET_FILE_DIR:ScreenPlayApp>/Content"
        COMMAND ${CMAKE_COMMAND} -E touch "${SCREENPLAY_CONTENT_STAMP}"
        DEPENDS ${SCREENPLAY_CONTENT_FILES}
        COMMENT "Copying example content to build directory")
    add_custom_target(ScreenPlayContent ALL DEPENDS "${SCREENPLAY_CONTENT_STAMP}")
    add_dependencies(ScreenPlayApp ScreenPlayContent)
endif()

# Must be set before qt_add_lrelease
if(NOT APPLE)
    # .qm translations
    set(QM_OUT_DIR "${RESOURCES_DIR}/translations")
    message(STATUS "QM_OUT_DIR: ${QM_OUT_DIR}")
    file(MAKE_DIRECTORY ${QM_OUT_DIR})
    set_source_files_properties(${TS_FILES} PROPERTIES OUTPUT_LOCATION ${QM_OUT_DIR})
endif()

# Must be called here, because we need to change the OUTPUT_LOCATION for macos
qt_add_lrelease(
    TS_FILES
    ${TS_FILES}
    LRELEASE_TARGET
    screenplay_translations
    QM_FILES_OUTPUT_VARIABLE
    qm_files)

if(APPLE)
    add_dependencies(ScreenPlayApp screenplay_translations)
endif()

# Note: We need the variables in the lib and exe!
generate_cmake_variable_header(ScreenPlayApp)
generate_cmake_variable_header(ScreenPlayLib)

include(GNUInstallDirs)
install(
    TARGETS ScreenPlayApp
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Install the application fonts. App::App() loads them at runtime from assets/fonts next to the executable (macOS:
# Contents/Resources/fonts); without this rule release builds shipped no fonts at all and silently fell back to whatever the user's system
# provides.
if(APPLE)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/" DESTINATION "ScreenPlay.app/Contents/Resources/fonts")
else()
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/" DESTINATION "${CMAKE_INSTALL_BINDIR}/assets/fonts")
endif()

# NOTE: The example Content folder is installed from the ROOT CMakeLists.txt, after the deploy script. Do not install it here: this
# subdirectory runs before the deploy script, so Content would end up in bin/Content before windeployqt runs and make the deploy fail. See
# the comment in the root CMakeLists.txt.

# Install ffmpeg and ffprobe binaries
if(WIN32)
    install(
        DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/"
        DESTINATION "${CMAKE_INSTALL_BINDIR}"
        FILES_MATCHING
        PATTERN "*.exe")
elseif(APPLE)
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffmpeg" "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffprobe"
        DESTINATION "ScreenPlay.app/Contents/MacOS"
        PERMISSIONS
            OWNER_READ
            OWNER_WRITE
            OWNER_EXECUTE
            GROUP_READ
            GROUP_EXECUTE
            WORLD_READ
            WORLD_EXECUTE)
elseif(UNIX)
    # Linux: ffmpeg/ffprobe are the self-contained static builds fetched by Tools/download_ffmpeg.py. They are only present for
    # deploy/AppImage builds; a plain developer build falls back to the system PATH (see Util::ffmpegExecutable).
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffmpeg" "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/ffmpeg/ffprobe"
        DESTINATION "${CMAKE_INSTALL_BINDIR}"
        PERMISSIONS
            OWNER_READ
            OWNER_WRITE
            OWNER_EXECUTE
            GROUP_READ
            GROUP_EXECUTE
            WORLD_READ
            WORLD_EXECUTE
        OPTIONAL)
endif()

# Linux desktop integration files (used by the AppImage packaging and by a system-wide install). Installed into the freedesktop.org standard
# locations so tools like linuxdeploy pick them up automatically.
if(UNIX AND NOT APPLE)
    set(SCREENPLAY_APP_ID "app.screen_play.ScreenPlay")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../Tools/Packaging/${SCREENPLAY_APP_ID}.desktop"
            DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../Tools/Packaging/${SCREENPLAY_APP_ID}.metainfo.xml"
            DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/metainfo")
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app_512x512.png"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/512x512/apps"
        RENAME "${SCREENPLAY_APP_ID}.png")
endif()

register_qt_mac_app_name("ScreenPlay")
register_qt_main_deployment(ScreenPlayApp)
