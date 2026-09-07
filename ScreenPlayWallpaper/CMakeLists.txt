# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
project(ScreenPlayWallpaper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOMOC ON)

find_package(
    Qt6
    COMPONENTS Core
               Quick
               Gui
               Widgets
               WebSockets
               Svg
               Multimedia
               WebEngineCore
               WebEngineQuick
               WebChannel
               Positioning)

# Make sentry win only for now because it is constantly buggy on osx
if(WIN32)
    find_package(sentry CONFIG REQUIRED)
    include(FixSentryCrashpad)
    fix_sentry_crashpad_wer()
endif()

qt_standard_project_setup(REQUIRES 6.8)

if(WIN32)
    set(SOURCES src/windowsdesktopproperties.cpp src/winwindow.cpp)
    set(HEADER src/windowsdesktopproperties.h src/winwindow.h)
elseif(APPLE)
    set(SOURCES src/macwindow.cpp)
    set(HEADER src/macwindow.h)
elseif(UNIX)
    set(SOURCES src/linuxx11window.cpp src/linuxwaylandwindow.cpp)
    set(HEADER src/linuxx11window.h src/linuxwaylandwindow.h)
endif()

set(SOURCES ${SOURCES} src/basewindow.cpp src/framelimiter.cpp)
set(HEADER
    ${HEADER}
    src/basewindow.h
    src/framelimiter.h
    src/wallpaperstate.h)

set(QML
    # cmake-format: sort
    qml/CrossFadeVideoPlayer.qml
    qml/GifWallpaper.qml
    qml/MultimediaView.qml
    qml/MultimediaWebView.qml
    qml/Test.qml
    qml/WebsiteWallpaper.qml
    ScreenPlayWallpaperMain.qml)

set(RESOURCES qtquickcontrols2.conf index.html)

# Create a separate Windows Integration library
if(WIN32)
    qt_add_library(ScreenPlayWallpaperWindowsIntegration STATIC)
    target_sources(
        ScreenPlayWallpaperWindowsIntegration
        PRIVATE src/windowsintegration.cpp
        PUBLIC src/windowsintegration.h)
    target_compile_features(ScreenPlayWallpaperWindowsIntegration PRIVATE cxx_std_23)
    target_include_directories(ScreenPlayWallpaperWindowsIntegration PUBLIC src)

    # Used for query windows monitor data
    target_link_libraries(ScreenPlayWallpaperWindowsIntegration PUBLIC ScreenPlayCoreWindowsExtrasLib shcore.lib)
endif()

if(APPLE)
    qt_add_library(ScreenPlayWallpaperMacIntegration STATIC)
    target_sources(
        ScreenPlayWallpaperMacIntegration
        PRIVATE src/macintegration.cpp src/macintegration.mm
        PUBLIC src/macintegration.h)
    target_compile_features(ScreenPlayWallpaperMacIntegration PRIVATE cxx_std_23)
    target_include_directories(ScreenPlayWallpaperMacIntegration PUBLIC src)
    target_link_libraries(ScreenPlayWallpaperMacIntegration PRIVATE "-framework Cocoa")
endif()

qt_add_library(ScreenPlayWallpaperLib STATIC)
target_compile_features(ScreenPlayWallpaperLib PRIVATE cxx_std_23)

# qml_typeregistration
target_include_directories(ScreenPlayWallpaperLib PUBLIC src)

qt_add_qml_module(
    ScreenPlayWallpaperLib
    URI
    ScreenPlayWallpaper
    VERSION
    1.0
    QML_FILES
    ${QML}
    SOURCES
    ${SOURCES}
    ${HEADER}
    RESOURCES
    ${RESOURCES})

# Add qtquickcontrols2.conf at the root resource path so QQuickStyle can find it. It only reads :/qtquickcontrols2.conf at the resource
# root, not the module's /qt/qml prefix. Without this the wallpaper process falls back to Qt's default Material accent (pink/red) instead of
# Accent=Orange.
qt_add_resources(
    ScreenPlayWallpaperLib
    "qtquickcontrols2"
    PREFIX
    "/"
    FILES
    qtquickcontrols2.conf)

target_link_libraries(
    ScreenPlayWallpaperLib
    PUBLIC ScreenPlaySDKLib
           ScreenPlayCoreLibplugin
           ScreenPlayWeatherLibplugin
           ScreenPlaySysInfoLibplugin
           Qt6::Quick
           Qt6::Gui
           Qt6::Widgets
           Qt6::Core
           Qt6::WebSockets
           Qt6::Svg
           Qt6::Multimedia
           Qt6::WebEngineCore
           Qt6::WebEngineQuick)

if(APPLE)
    target_link_libraries(ScreenPlayWallpaperLib PUBLIC ScreenPlayWallpaperMacIntegration)
endif()

qt_add_executable(SPWallpaper main.cpp)
target_compile_features(SPWallpaper PRIVATE cxx_std_23)
target_link_libraries(SPWallpaper PRIVATE ScreenPlayWallpaperLib ScreenPlayWallpaperLibplugin)

if(WIN32)
    target_link_libraries(ScreenPlayWallpaperLib PUBLIC ScreenPlayWallpaperWindowsIntegration ScreenPlayCoreWindowsExtrasLib sentry::sentry)
    target_compile_definitions(SPWallpaper PRIVATE SENTRY_BACKEND_CRASHPAD CLIENT_STACKTRACES_ENABLED)
    target_compile_definitions(ScreenPlayWallpaperLib PRIVATE SENTRY_BACKEND_CRASHPAD CLIENT_STACKTRACES_ENABLED)

    configure_file(${VCPKG_INSTALLED_PATH}/tools/sentry-native/crashpad_handler.exe ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ COPYONLY)
    configure_file(${VCPKG_INSTALLED_PATH}/tools/sentry-native/z.dll ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ COPYONLY)

    configure_file(${VCPKG_BIN_PATH}/libssl-3-x64.dll ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ COPYONLY)
    configure_file(${VCPKG_BIN_PATH}/libcrypto-3-x64.dll ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ COPYONLY)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(ScreenPlayWallpaperLib PRIVATE X11)
endif()

if(UNIX AND NOT APPLE)
    find_package(
        ECM
        CONFIG
        REQUIRED
        NO_MODULE)
    set(LayerShellQt "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/layer-shell-qt/")
    find_package(LayerShellQt REQUIRED)
    target_link_libraries(ScreenPlayWallpaperLib PRIVATE LayerShellQtInterface)
endif()

if(APPLE)
    target_link_libraries(ScreenPlayWallpaperLib PRIVATE "-framework Cocoa")

    add_custom_command(
        TARGET SPWallpaper
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/index.html"
                "$<TARGET_BUNDLE_DIR:ScreenPlayApp>/Contents/MacOS/")
endif()

if(WIN32)
    # Disable console window on Windows
    # https://stackoverflow.com/questions/8249028/how-do-i-keep-my-qt-c-program-from-opening-a-console-in-windows
    set_property(TARGET SPWallpaper PROPERTY WIN32_EXECUTABLE true)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/index.html ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/index.html COPYONLY)
endif()

# ##### USE CMAKE VARIABLES IN CODE #####
include(GenerateCMakeVariableHeader)
generate_cmake_variable_header(SPWallpaper)

include(GNUInstallDirs)
install(TARGETS SPWallpaper BUNDLE DESTINATION .)

register_qt_additional_deployment(SPWallpaper)
