# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
project(
    ScreenPlaySysInfo
    VERSION 0.1
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(infoware CONFIG REQUIRED)
find_package(
    Qt6
    COMPONENTS Quick
               Core
               Concurrent
               NetworkPrivate
    REQUIRED)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(
        Qt6
        COMPONENTS DBus
        REQUIRED)
endif()

qt_standard_project_setup(REQUIRES 6.8)

set(QML # cmake-format: sort
        qml/AudioTestMain.qml qml/TestMain.qml)

set(QML_PLUGIN_SOURCES
    # cmake-format: sort
    src/audiovisualizer.cpp
    src/battery.cpp
    src/cpu.cpp
    src/gpu.cpp
    src/ipaddress.cpp
    src/networkinterface.cpp
    src/nowplaying.cpp
    src/ram.cpp
    src/storage.cpp
    src/sysinfo.cpp
    src/uptime.cpp
    src/wifi.cpp)

# Media session and Wi-Fi readers, one file per OS. These live in the Qt module rather than ScreenPlaySysInfoNativeLib: the Godot wallpaper
# has no use for them and the Linux side talks D-Bus through QtDBus.
if(WIN32)
    list(
        APPEND
        QML_PLUGIN_SOURCES
        src/nowplaying_win.cpp
        src/wifi_win.cpp)
elseif(APPLE)
    list(
        APPEND
        QML_PLUGIN_SOURCES
        src/nowplaying_mac.mm
        src/wifi_mac.mm)
    set_source_files_properties(src/nowplaying_mac.mm src/wifi_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    list(
        APPEND
        QML_PLUGIN_SOURCES
        src/nowplaying_linux.cpp
        src/wifi_linux.cpp)
endif()

# Qt-free native layer: the system counters behind RAM/Battery/Uptime/CPU/NetworkInterface plus the audio loopback capture and spectrum
# analysis behind AudioVisualizer, with one backend file per OS. Kept as a separate target on purpose: the Godot GDExtension
# (ScreenPlayWallpaper/Godot/GDExtention) cannot link Qt, so it links this instead of the QML module - same split as ScreenPlayCoreIpcLib.
if(WIN32)
    set(NATIVE_BACKEND
        src/audiocapture_win.cpp
        src/cpumetrics_win.cpp
        src/gpumetrics_win.cpp
        src/networkmetrics_win.cpp
        src/systemmetrics_win.cpp)
elseif(APPLE)
    set(NATIVE_BACKEND
        src/audiocapture_mac.mm
        src/cpumetrics_mac.cpp
        src/gpumetrics_mac.cpp
        src/networkmetrics_mac.cpp
        src/systemmetrics_mac.cpp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(NATIVE_BACKEND
        src/cpumetrics_linux.cpp
        src/gpumetrics_linux.cpp
        src/networkmetrics_linux.cpp
        src/systemmetrics_linux.cpp)

    # PipeWire is the default audio server on modern Linux and its STREAM_CAPTURE_SINK mode gives us WASAPI-style loopback. Fall back to the
    # silent stub if the dev package is missing so the module still builds.
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PIPEWIRE IMPORTED_TARGET libpipewire-0.3)
    endif()
    if(PIPEWIRE_FOUND)
        list(APPEND NATIVE_BACKEND src/audiocapture_pipewire.cpp)
    else()
        message(WARNING "ScreenPlaySysInfo: libpipewire-0.3 not found, audio visualizer will be silent")
        list(APPEND NATIVE_BACKEND src/audiocapture_stub.cpp)
    endif()
else()
    message(FATAL_ERROR "ScreenPlaySysInfo: no native backend for ${CMAKE_SYSTEM_NAME}")
endif()

add_library(
    ScreenPlaySysInfoNativeLib STATIC
    ${NATIVE_BACKEND}
    src/audiolog.cpp
    src/spectrumanalyzer.cpp
    inc/public/ScreenPlaySysInfo/audiocapture.h
    inc/public/ScreenPlaySysInfo/audiolog.h
    inc/public/ScreenPlaySysInfo/cpumetrics.h
    inc/public/ScreenPlaySysInfo/fft.h
    inc/public/ScreenPlaySysInfo/gpumetrics.h
    inc/public/ScreenPlaySysInfo/networkmetrics.h
    inc/public/ScreenPlaySysInfo/spectrumanalyzer.h
    inc/public/ScreenPlaySysInfo/systemmetrics.h)
target_compile_features(ScreenPlaySysInfoNativeLib PUBLIC cxx_std_23)
target_include_directories(ScreenPlaySysInfoNativeLib PUBLIC inc/public/)
set_target_properties(ScreenPlaySysInfoNativeLib PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    # IOKit powers the battery readout, CoreFoundation its dictionary access. AudioToolbox/CoreAudio back the Core Audio process tap, whose
    # Objective-C++ backend uses ARC for the tap description, the dispatch queue and the property listener block.
    set_source_files_properties(src/audiocapture_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(
        ScreenPlaySysInfoNativeLib
        PUBLIC "-framework AudioToolbox"
               "-framework CoreAudio"
               "-framework CoreFoundation"
               "-framework Foundation"
               "-framework IOKit")
endif()

if(WIN32)
    # pdh: per-core "% Processor Time" and "GPU Engine" counters. dxgi: the GPU adapter list. advapi32: the registry read that replaced the
    # WMI query for the CPU name and clock. iphlpapi: GetIfEntry2 for the network byte counters. ole32: WASAPI device enumeration and audio
    # client.
    target_link_libraries(
        ScreenPlaySysInfoNativeLib
        PUBLIC advapi32.lib
               dxgi.lib
               iphlpapi.lib
               ole32.lib
               pdh.lib)
    target_compile_definitions(ScreenPlaySysInfoNativeLib PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

if(PIPEWIRE_FOUND)
    target_link_libraries(ScreenPlaySysInfoNativeLib PRIVATE PkgConfig::PIPEWIRE)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # dlopen for NVML, so the build needs no NVIDIA driver or CUDA toolkit.
    target_link_libraries(ScreenPlaySysInfoNativeLib PRIVATE ${CMAKE_DL_LIBS})
endif()

set(QML_PLUGIN_HEADER
    # cmake-format: sort
    inc/public/ScreenPlaySysInfo/audiovisualizer.h
    inc/public/ScreenPlaySysInfo/battery.h
    inc/public/ScreenPlaySysInfo/cpu.h
    inc/public/ScreenPlaySysInfo/gpu.h
    inc/public/ScreenPlaySysInfo/ipaddress.h
    inc/public/ScreenPlaySysInfo/networkinterface.h
    inc/public/ScreenPlaySysInfo/nowplaying.h
    inc/public/ScreenPlaySysInfo/nowplayingbackend.h
    inc/public/ScreenPlaySysInfo/ram.h
    inc/public/ScreenPlaySysInfo/storage.h
    inc/public/ScreenPlaySysInfo/sysinfo.h
    inc/public/ScreenPlaySysInfo/uptime.h
    inc/public/ScreenPlaySysInfo/wifi.h
    inc/public/ScreenPlaySysInfo/wifibackend.h)

qt_add_library(ScreenPlaySysInfoLib STATIC)
target_compile_features(ScreenPlaySysInfoLib PRIVATE cxx_std_23)

target_link_libraries(
    ScreenPlaySysInfoLib
    PRIVATE Qt::NetworkPrivate
            Qt6::Concurrent
            Qt6::Core
            Qt6::Quick
            infoware
            ScreenPlaySysInfoNativeLib)

target_include_directories(ScreenPlaySysInfoLib PUBLIC inc/public)

# Add full inc/public/ScreenPlaySysInfo path for moc includes
target_include_directories(ScreenPlaySysInfoLib PRIVATE inc/public/ScreenPlaySysInfo)

if(WIN32)
    # Qt6::AxContainer is gone: the CPU name/clock now come from the registry. The native counters and the WASAPI capture live in
    # ScreenPlaySysInfoNativeLib, which carries pdh/iphlpapi/ole32. windowsapp: C++/WinRT for the media session (Windows.Media.Control).
    # shell32: the player display name. wlanapi: the Wi-Fi connection state.
    target_link_libraries(
        ScreenPlaySysInfoLib
        PUBLIC winmm.lib
               shell32.lib
               windowsapp.lib
               wlanapi.lib)
    target_compile_definitions(ScreenPlaySysInfoLib PUBLIC WIN32_LEAN_AND_MEAN _WINSOCKAPI_ NOMINMAX)
endif()

if(APPLE)
    # AppKit: NSRunningApplication, so now playing never launches a player. CoreWLAN: the Wi-Fi connection state.
    target_link_libraries(ScreenPlaySysInfoLib PRIVATE "-framework AppKit" "-framework CoreWLAN")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(ScreenPlaySysInfoLib PRIVATE Qt6::DBus)
endif()

qt_add_qml_module(
    ScreenPlaySysInfoLib
    URI
    ScreenPlaySysInfo
    VERSION
    1.0
    QML_FILES
    ${QML}
    SOURCES
    ${QML_PLUGIN_SOURCES}
    ${QML_PLUGIN_HEADER})

if(${SCREENPLAY_TESTS})
    qt_add_executable(tst_ScreenPlaySysInfo src/tst_ScreenPlaySysInfo.cpp)
    target_link_libraries(tst_ScreenPlaySysInfo PRIVATE Qt6::Quick ScreenPlaySysInfoLib ScreenPlaySysInfoLibplugin)
endif()
