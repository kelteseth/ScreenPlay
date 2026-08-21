# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
project(
    ScreenPlayAudio
    VERSION 0.1
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(
    Qt6
    COMPONENTS Quick Core
    REQUIRED)

qt_standard_project_setup(REQUIRES 6.8)

set(QML qml/TestMain.qml)

set(QML_PLUGIN_SOURCES # cmake-format: sort
                       src/audiovisualizer.cpp)

if(WIN32)
    list(APPEND QML_PLUGIN_SOURCES src/audiocapture_win.cpp)
elseif(APPLE)
    list(APPEND QML_PLUGIN_SOURCES src/audiocapture_mac.mm)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # PipeWire is the default audio server on modern Linux and its STREAM_CAPTURE_SINK mode gives us WASAPI-style loopback. Fall back to the
    # silent stub if the dev package is missing so the module still builds.
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PIPEWIRE IMPORTED_TARGET libpipewire-0.3)
    endif()
    if(PIPEWIRE_FOUND)
        list(APPEND QML_PLUGIN_SOURCES src/audiocapture_pipewire.cpp)
    else()
        message(WARNING "ScreenPlayAudio: libpipewire-0.3 not found, audio visualizer will be silent")
        list(APPEND QML_PLUGIN_SOURCES src/audiocapture_stub.cpp)
    endif()
else()
    list(APPEND QML_PLUGIN_SOURCES src/audiocapture_stub.cpp)
endif()

set(QML_PLUGIN_HEADER # cmake-format: sort
                      inc/private/audiocapture.h inc/private/fft.h inc/public/ScreenPlayAudio/audiovisualizer.h)

qt_add_library(ScreenPlayAudioLib STATIC)
target_compile_features(ScreenPlayAudioLib PRIVATE cxx_std_23)

target_link_libraries(ScreenPlayAudioLib PRIVATE Qt6::Core Qt6::Quick)

target_include_directories(ScreenPlayAudioLib PUBLIC inc/public)

# Add the private and full public paths for moc/include resolution.
target_include_directories(ScreenPlayAudioLib PRIVATE inc/private inc/public/ScreenPlayAudio)

if(WIN32)
    # WASAPI loopback: device enumeration + audio client live in ole32.
    target_link_libraries(ScreenPlayAudioLib PUBLIC ole32.lib)
    target_compile_definitions(ScreenPlayAudioLib PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
elseif(PIPEWIRE_FOUND)
    # Loopback capture backend for the audio visualizer widgets.
    target_link_libraries(ScreenPlayAudioLib PRIVATE PkgConfig::PIPEWIRE)
endif()

if(APPLE)
    # Core Audio process tap loopback. The backend is Objective-C++ and uses ARC for the tap description, the dispatch queue and the
    # property listener block.
    set_source_files_properties(src/audiocapture_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(ScreenPlayAudioLib PUBLIC "-framework AudioToolbox" "-framework CoreAudio" "-framework Foundation")
endif()

qt_add_qml_module(
    ScreenPlayAudioLib
    URI
    ScreenPlayAudio
    VERSION
    1.0
    QML_FILES
    ${QML}
    SOURCES
    ${QML_PLUGIN_SOURCES}
    ${QML_PLUGIN_HEADER})
