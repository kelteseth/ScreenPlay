cmake_minimum_required(VERSION 3.24.0)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES
        "x86_64;arm64"
        CACHE STRING "Build a universal binary" FORCE)
endif()

# Main project information
project(ScreenPlayGodotWallpaper LANGUAGES CXX)
find_package(Catch2 CONFIG REQUIRED)

# Configure godot-cpp based on platform
if(APPLE)
    # macOS uses /ThirdParty folder FetchContent to build from source due to universal binary needs godot-cpp is fetched and made available
    # in ThirdParty/CMakeLists.txt
    set(godot_cpp_target godot-cpp)
else()
    # Windows and Linux use the original configuration

    # Match godot-cpp target to CMAKE_BUILD_TYPE so the GDExtension ABI matches the Godot export template. A mismatch causes heap corruption
    # at extension init.
    if(CMAKE_BUILD_TYPE STREQUAL "Release"
       OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo"
       OR CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
        set(GODOTCPP_TARGET
            "template_release"
            CACHE STRING "" FORCE)
    else()
        set(GODOTCPP_TARGET
            "template_debug"
            CACHE STRING "" FORCE)
    endif()

    # Override godot-cpp's MSVC runtime library defaults. godot-cpp's cmake/windows.cmake unconditionally caches CMAKE_MSVC_RUNTIME_LIBRARY
    # based on GODOTCPP_USE_STATIC_CPP (default ON) and GODOTCPP_DEBUG_CRT (default OFF), which resolves to plain "MultiThreaded" = /MT. The
    # rest of the project uses /MD (CMake default since 3.15), so any target processed after godot-cpp inherits /MT from cache and produces
    # LNK2038 mismatches at link time (e.g. ScreenPlaySysInfoLib's auto-generated Qt qmlcache / plugin-init objects vs main.cpp). Force the
    # DLL runtime, config-aware.
    if(WIN32)
        set(GODOTCPP_USE_STATIC_CPP
            OFF
            CACHE BOOL "" FORCE)
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            set(GODOTCPP_DEBUG_CRT
                ON
                CACHE BOOL "" FORCE)
        else()
            set(GODOTCPP_DEBUG_CRT
                OFF
                CACHE BOOL "" FORCE)
        endif()
    endif()

    set(GODOT_CPP_LOCAL_PATH
        ""
        CACHE PATH "Path to a local godot-cpp checkout to use instead of downloading")
    set(_godot_cpp_default_tag "godot-4.5-stable")
    if(DEFINED GODOT_CPP_GIT_TAG)
        if(GODOT_CPP_GIT_TAG STREQUAL "godot-cpp-4.5.1-stable" OR GODOT_CPP_GIT_TAG STREQUAL "godot-cpp-4.5-stable")
            set(GODOT_CPP_GIT_TAG
                "${_godot_cpp_default_tag}"
                CACHE STRING "godot-cpp tag or branch to fetch when no local copy is provided" FORCE)
        else()
            set(GODOT_CPP_GIT_TAG
                "${GODOT_CPP_GIT_TAG}"
                CACHE STRING "godot-cpp tag or branch to fetch when no local copy is provided" FORCE)
        endif()
    else()
        set(GODOT_CPP_GIT_TAG
            "${_godot_cpp_default_tag}"
            CACHE STRING "godot-cpp tag or branch to fetch when no local copy is provided" FORCE)
    endif()
    unset(_godot_cpp_default_tag)
    option(SP_GDE_USE_SYSTEM_GODOT_CPP "Use godot-cpp provided through find_package instead of fetching" OFF)

    set(godot_cpp_target "")

    if(GODOT_CPP_LOCAL_PATH)
        add_subdirectory(${GODOT_CPP_LOCAL_PATH} ${CMAKE_BINARY_DIR}/godot-cpp)
        set(godot_cpp_target godot-cpp)
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/godot-cpp/CMakeLists.txt")
        add_subdirectory(extern/godot-cpp)
        set(godot_cpp_target godot-cpp)
    elseif(SP_GDE_USE_SYSTEM_GODOT_CPP)
        find_package(unofficial-godot-cpp CONFIG REQUIRED)
        if(TARGET unofficial::godot::cpp::godot-cpp)
            set(godot_cpp_target unofficial::godot::cpp::godot-cpp)
        else()
            set(godot_cpp_target unofficial::godot::cpp)
        endif()
    else()
        include(FetchContent)
        set(GODOT_CPP_SYSTEM_HEADERS
            ON
            CACHE BOOL "Use system headers for godot-cpp" FORCE)
        set(GODOT_CPP_INSTALL_HEADERS
            OFF
            CACHE BOOL "Skip installing godot-cpp headers" FORCE)
        FetchContent_Declare(
            godot_cpp
            GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
            GIT_TAG ${GODOT_CPP_GIT_TAG})
        FetchContent_MakeAvailable(godot_cpp)
        set(godot_cpp_target godot-cpp)
    endif()

    if(NOT godot_cpp_target)
        message(FATAL_ERROR "Unable to locate a usable godot-cpp target. Provide GODOT_CPP_LOCAL_PATH or initialise extern/godot-cpp.")
    endif()
endif()

set(SOURCES
    src/ScreenPlayGodotWallpaper.h
    src/ScreenPlayGodotWallpaper.cpp
    src/ScreenPlayAudioVisualizer.h
    src/ScreenPlayAudioVisualizer.cpp
    src/ScreenPlaySystemInfo.h
    src/ScreenPlaySystemInfo.cpp
    src/LocalSocket.h
    src/LocalSocket.cpp
    src/RegisterExtension.cpp)

# Create our library
add_library(${PROJECT_NAME} SHARED ${SOURCES})

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

if(WIN32)
    # Ensure both Debug and Release configurations use dynamic runtime
    set_property(TARGET ${PROJECT_NAME} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

    # Set iterator debug level consistently
    target_compile_definitions(${PROJECT_NAME} PRIVATE $<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=2>
                                                       $<$<CONFIG:Release>:_ITERATOR_DEBUG_LEVEL=0>)
endif()

# Every ScreenPlay library linked here is Qt-free by design, so this extension shares the exact same code as the Qt endpoints instead of
# reimplementing it: IPC frame reassembly (ipcframebuffer.h), desktop-background reading (desktopbackground.h) plus, from
# ScreenPlaySysInfoNativeLib, the system audio capture and spectrum analysis (spectrumanalyzer.h) and the counters behind the
# RAM/Battery/Uptime/CPU types (systemmetrics.h, cpumetrics.h).
target_link_libraries(${PROJECT_NAME} PUBLIC ScreenPlayCoreIpcLib ScreenPlayCoreDesktopBackgroundLib ScreenPlaySysInfoNativeLib)
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PUBLIC ${godot_cpp_target} ScreenPlayWallpaperWindowsIntegration ScreenPlayCoreWindowsExtrasLib)
elseif(APPLE)
    target_link_libraries(${PROJECT_NAME} PUBLIC ${godot_cpp_target} ScreenPlayWallpaperMacIntegration)
elseif(UNIX)
    target_link_libraries(${PROJECT_NAME} PUBLIC ${godot_cpp_target})
endif()
target_include_directories(${PROJECT_NAME} PRIVATE "src")

set_target_properties(${PROJECT_NAME} PROPERTIES DEBUG_POSTFIX "d")

file(
    REAL_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/../../"
    SPGodot_BASE_PATH
    EXPAND_TILDE)
set(OUT_BASE_PATH "${SPGodot_BASE_PATH}/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib")

if(WIN32)
    set(GODOT_LIB_SUBDIR "Windows-AMD64")
elseif(APPLE)
    set(GODOT_LIB_SUBDIR "macOS-universal")
else()
    set(GODOT_LIB_SUBDIR "Linux-x86_64")
endif()

set(GODOT_LIB_OUTPUT_DIR "${OUT_BASE_PATH}/${GODOT_LIB_SUBDIR}")

set_target_properties(
    ${PROJECT_NAME}
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${GODOT_LIB_OUTPUT_DIR}"
               LIBRARY_OUTPUT_DIRECTORY "${GODOT_LIB_OUTPUT_DIR}"
               ARCHIVE_OUTPUT_DIRECTORY "${GODOT_LIB_OUTPUT_DIR}")

foreach(
    config
    DEBUG
    RELEASE
    RELWITHDEBINFO
    MINSIZEREL)
    string(TOUPPER ${config} config_upper)
    set_target_properties(
        ${PROJECT_NAME}
        PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${GODOT_LIB_OUTPUT_DIR}"
                   LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${GODOT_LIB_OUTPUT_DIR}"
                   ARCHIVE_OUTPUT_DIRECTORY_${config_upper} "${GODOT_LIB_OUTPUT_DIR}")
endforeach()

# Copy the GDExtension library next to the ScreenPlay executable inside the .app bundle so Godot can find it at runtime during development
add_custom_command(
    TARGET ScreenPlayGodotWallpaper
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:ScreenPlayGodotWallpaper>" "$<TARGET_FILE_DIR:ScreenPlayApp>/"
    COMMENT "Copying $<TARGET_FILE_NAME:ScreenPlayGodotWallpaper> to ScreenPlay.app bundle"
    VERBATIM)

# On macOS, also patch the dylib into the already-exported ScreenPlayWallpaperGodot.app (if it exists). Godot bakes the dylib into the .app
# at export time, so a rebuild of the extension leaves the embedded copy stale. A full re-export via build_godot.py is only needed for Godot
# project changes (scenes, scripts, resources).
if(APPLE)
    add_custom_command(
        TARGET ScreenPlayGodotWallpaper
        POST_BUILD
        COMMAND
            ${CMAKE_COMMAND} -DSRC_FILE=$<TARGET_FILE:ScreenPlayGodotWallpaper>
            "-DDST_DIR=$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot.app/Contents/Frameworks" -P
            "${CMAKE_CURRENT_SOURCE_DIR}/PatchDylibInBundle.cmake"
        COMMENT "Patching $<TARGET_FILE_NAME:ScreenPlayGodotWallpaper> into exported ScreenPlayWallpaperGodot.app (if present)"
        VERBATIM)
endif()

# Add Godot export when extension is built

if(WIN32)
    set(GODOT_BUILD_PATH $<TARGET_FILE_DIR:ScreenPlayApp>) # Adjust to your main project's bin path
    set(GODOT_EXECUTABLE_NAME "ScreenPlayWallpaperGodot.exe")
elseif(APPLE)
    # On macOS, $<TARGET_FILE_DIR:ScreenPlayApp> = ScreenPlay.app/Contents/MacOS/ Godot export produces a .app bundle on macOS
    set(GODOT_BUILD_PATH $<TARGET_FILE_DIR:ScreenPlayApp>)
    set(GODOT_EXECUTABLE_NAME "ScreenPlayWallpaperGodot.app")
elseif(UNIX AND NOT APPLE)
    set(GODOT_BUILD_PATH $<TARGET_FILE_DIR:ScreenPlayApp>)
    set(GODOT_EXECUTABLE_NAME "ScreenPlayWallpaperGodot")
endif()

# Automatically re-export the Godot project when any project file (*.gd, *.tscn, *.tres, project.godot, export_presets.cfg) changes.
#
# CMake mtime-compares GODOT_PROJECT_FILES against a stamp file. The actual exported bundle path uses $<TARGET_FILE_DIR:ScreenPlayApp> (a
# generator expression) — that can't appear in OUTPUT here because target visibility isn't guaranteed across subdirectories, but it works
# fine inside COMMAND.
#
# We pass --skip_extension_build because we're already inside a CMake build — re-invoking cmake from the script would loop.
#
# CONFIGURE_DEPENDS makes the glob re-check at build time, so new .gd/.tscn files get picked up without re-running cmake configure.
#
# Gotcha: if the exported bundle is deleted manually but no .gd file changes, the stamp is still fresh and the rule won't re-fire. Touch any
# .gd file, or delete the stamp (in the build dir), or run the VS Code "Build Godot Wallpaper plugin" task to force a re-export.
file(
    GLOB_RECURSE
    GODOT_PROJECT_FILES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/*.gd"
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/*.tscn"
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/*.tres"
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/*.gdextension"
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/project.godot"
    "${CMAKE_SOURCE_DIR}/ScreenPlayWallpaper/Godot/ScreenPlayGodot/export_presets.cfg")

set(GODOT_EXPORT_STAMP "${CMAKE_CURRENT_BINARY_DIR}/godot_export.stamp")
add_custom_command(
    OUTPUT "${GODOT_EXPORT_STAMP}"
    COMMAND uv run Tools/build_godot.py --build_path "${GODOT_BUILD_PATH}" --skip_extension_build --build_type
            $<IF:$<CONFIG:Debug>,debug,release>
    COMMAND ${CMAKE_COMMAND} -E touch "${GODOT_EXPORT_STAMP}"
    DEPENDS ${GODOT_PROJECT_FILES}
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Re-exporting Godot project for ${CMAKE_SYSTEM_NAME} (project files changed)"
    VERBATIM)

add_custom_target(GodotExport ALL DEPENDS "${GODOT_EXPORT_STAMP}")

# Configure-time hint: compute whether the next build will re-export Godot, and stash the result in a cache variable so the main CMakeLists
# can print it at the end alongside other configure-summary messages. Pure mtime comparison against the stamp — same logic CMake itself uses
# at build time.
if(NOT EXISTS "${GODOT_EXPORT_STAMP}")
    set(SCREENPLAY_GODOT_EXPORT_STATUS
        "🆕 WILL RE-EXPORT on next build (first build, no stamp)"
        CACHE INTERNAL "Godot export status reported at end of configure" FORCE)
else()
    set(_godot_changed_files "")
    foreach(_godot_file IN LISTS GODOT_PROJECT_FILES)
        if("${_godot_file}" IS_NEWER_THAN "${GODOT_EXPORT_STAMP}")
            cmake_path(
                GET
                _godot_file
                FILENAME
                _godot_file_name)
            list(APPEND _godot_changed_files "${_godot_file_name}")
        endif()
    endforeach()
    list(LENGTH _godot_changed_files _godot_changed_count)
    if(_godot_changed_count GREATER 0)
        list(
            JOIN
            _godot_changed_files
            ", "
            _godot_changed_joined)
        set(SCREENPLAY_GODOT_EXPORT_STATUS
            "🔄 WILL RE-EXPORT on next build (${_godot_changed_count} file(s) changed: ${_godot_changed_joined})"
            CACHE INTERNAL "" FORCE)
    else()
        set(SCREENPLAY_GODOT_EXPORT_STATUS
            "✅ up-to-date (no re-export needed)"
            CACHE INTERNAL "" FORCE)
    endif()
    unset(_godot_changed_files)
    unset(_godot_changed_count)
    unset(_godot_changed_joined)
    unset(_godot_file)
    unset(_godot_file_name)
endif()

# Order: ScreenPlayApp must exist (creates output dir), then the GDExtension dylib must be built (so Godot bakes the fresh dylib into the
# export), then GodotExport runs.
add_dependencies(ScreenPlayGodotWallpaper ScreenPlayApp)
add_dependencies(GodotExport ScreenPlayGodotWallpaper)

# Backstop: re-export when the exported bundle is missing (first build, or user deleted it manually). --skip_if_exists makes this a fast
# no-op when the bundle already exists, so it doesn't double-export on top of the stamp-driven rule above.
add_custom_command(
    TARGET ScreenPlayGodotWallpaper
    POST_BUILD
    COMMAND uv run Tools/build_godot.py --build_path "${GODOT_BUILD_PATH}" --skip_if_exists --build_type $<IF:$<CONFIG:Debug>,debug,release>
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Exporting Godot project for ${CMAKE_SYSTEM_NAME} (if bundle missing)"
    VERBATIM)

if(WIN32)
    set(GODOT_EDITOR_NAME "Godot_${GODOT_VERSION}_win64.exe")
elseif(APPLE)
    set(GODOT_EDITOR_NAME "Godot.app")
elseif(UNIX)
    set(GODOT_EDITOR_NAME "Godot_${GODOT_VERSION}_linux.x86_64")
else()
    message(FATAL_ERROR "Unsupported OS")
endif()

if(WIN32)
    # Todo: Add Linux and Mac support
    set(GODOT_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/Godot/${GODOT_EDITOR_NAME}")

    add_custom_command(
        TARGET ScreenPlayGodotWallpaper
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GODOT_PATH} $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME}
        COMMENT "Copying ${GODOT_PATH} to $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME} output directory"
        VERBATIM)

    # Install Godot executable to deploy folder
    install(
        FILES ${GODOT_PATH}
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        RENAME ${GODOT_EDITOR_NAME}
        COMPONENT Runtime)

    # Install exported Godot wallpaper files These files are generated by the build_godot.py script during post-build
    set(GODOT_WALLPAPER_EXE "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot.exe")
    set(GODOT_WALLPAPER_PCK "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot.pck")
    set(GODOT_EXTENSION_DLL "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayGodotWallpaper.dll")

    install(
        FILES "${GODOT_WALLPAPER_EXE}" "${GODOT_WALLPAPER_PCK}" "${GODOT_EXTENSION_DLL}"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        COMPONENT Runtime
        OPTIONAL) # OPTIONAL because these files are generated during build
elseif(APPLE)
    set(GODOT_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/Godot/${GODOT_EDITOR_NAME}")

    # For macOS, copy to the build directory Note: This copies Godot.app inside ScreenPlay.app (nested .app bundles). While unusual, this
    # works on macOS. The actual executable is accessed at Godot.app/Contents/MacOS/Godot by the godothandler code.
    add_custom_command(
        TARGET ScreenPlayGodotWallpaper
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${GODOT_PATH} $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME}
        COMMENT "Copying ${GODOT_PATH} to $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME} output directory"
        VERBATIM)

    # Install Godot.app to deploy folder Note: Installing nested .app bundle - ensure proper code signing order (sign Godot.app first, then
    # ScreenPlay.app)
    install(
        DIRECTORY ${GODOT_PATH}
        DESTINATION "ScreenPlay.app/Contents/MacOS"
        COMPONENT Runtime)

    # Install exported Godot wallpaper files for macOS
    set(GODOT_WALLPAPER_APP "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot.app")
    set(GODOT_EXTENSION_LIB "$<TARGET_FILE_DIR:ScreenPlayApp>/$<TARGET_FILE_NAME:ScreenPlayGodotWallpaper>")

    install(
        DIRECTORY "${GODOT_WALLPAPER_APP}"
        DESTINATION "ScreenPlay.app/Contents/MacOS"
        COMPONENT Runtime
        OPTIONAL)
    install(
        FILES "${GODOT_EXTENSION_LIB}"
        DESTINATION "ScreenPlay.app/Contents/MacOS"
        COMPONENT Runtime
        OPTIONAL)
elseif(UNIX)
    set(GODOT_PATH "${CMAKE_SOURCE_DIR}/ThirdParty/Godot/${GODOT_EDITOR_NAME}")

    add_custom_command(
        TARGET ScreenPlayGodotWallpaper
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${GODOT_PATH} $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME}
        COMMENT "Copying ${GODOT_PATH} to $<TARGET_FILE_DIR:ScreenPlayApp>/${GODOT_EDITOR_NAME} output directory"
        VERBATIM)

    # Install Godot executable to deploy folder
    install(
        PROGRAMS ${GODOT_PATH}
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        RENAME ${GODOT_EDITOR_NAME}
        COMPONENT Runtime)

    # Install exported Godot wallpaper files for Linux
    set(GODOT_WALLPAPER_EXE "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot")
    set(GODOT_WALLPAPER_PCK "$<TARGET_FILE_DIR:ScreenPlayApp>/ScreenPlayWallpaperGodot.pck")
    # The Godot export copies the library next to the binary under its own name (lib prefix, plus the "d" postfix for debug exports).
    set(GODOT_EXTENSION_SO "$<TARGET_FILE_DIR:ScreenPlayApp>/$<TARGET_FILE_NAME:${PROJECT_NAME}>")

    install(
        PROGRAMS "${GODOT_WALLPAPER_EXE}"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        COMPONENT Runtime
        OPTIONAL)
    install(
        FILES "${GODOT_WALLPAPER_PCK}" "${GODOT_EXTENSION_SO}"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        COMPONENT Runtime
        OPTIONAL)
endif()
