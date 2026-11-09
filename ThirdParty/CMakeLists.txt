include(FetchContent)

FetchContent_Declare(
    QArchive
    GIT_REPOSITORY https://github.com/antony-jr/QArchive.git
    GIT_TAG e587f30507c0e6d92f79a2dc1a6aa7ebb1f8e679
    # Workaround because: 1. QtCreator cannot handle QML_ELEMENT stuff when it is in bin folder
    # https://bugreports.qt.io/browse/QTCREATORBUG-27083
    SOURCE_DIR ${THIRD_PARTY_PATH}/QArchive)

# Do not use vcpkg qcoro. This will add all of Qt as a vcpkg dependcy.
FetchContent_Declare(
    qcoro
    GIT_REPOSITORY https://github.com/qcoro/qcoro.git
    GIT_TAG v0.13.0
    # Workaround because: 1. QtCreator cannot handle QML_ELEMENT stuff when it is in bin folder
    # https://bugreports.qt.io/browse/QTCREATORBUG-27083
    SOURCE_DIR ${THIRD_PARTY_PATH}/qqcoro)

# Account tokens go to the OS password store (Windows Credential Manager, macOS Keychain, libsecret). Not the vcpkg port: it pulls its own
# qtbase and qttools.
set(BUILD_TRANSLATIONS
    OFF
    CACHE BOOL "" FORCE)
FetchContent_Declare(
    qtkeychain
    GIT_REPOSITORY https://github.com/frankosterfeld/qtkeychain.git
    GIT_TAG 0.17.0
    SOURCE_DIR ${THIRD_PARTY_PATH}/qtkeychain)

if(APPLE)
    # Error when using precompiled vcpkg godot-cpp on macOS universal builds: ERROR: Can't open dynamic library:
    # /Users/eliassteurer/Code/Qt/ScreenPlay/ScreenPlay/ScreenPlayWallpaper/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib/macOS-universal/libScreenPlayGodotWallpaperd.dylib.
    # Error:
    # dlopen(/Users/eliassteurer/Code/Qt/ScreenPlay/ScreenPlay/ScreenPlayWallpaper/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib/macOS-universal/libScreenPlayGodotWallpaperd.dylib,
    # 0x0002): symbol not found in flat namespace

    # Match godot-cpp target to CMAKE_BUILD_TYPE so the GDExtension ABI matches the Godot export template (--export-release uses
    # template_release, --export-debug uses template_debug). A mismatch causes heap corruption at extension init.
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

    FetchContent_Declare(
        godot_cpp
        GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
        GIT_TAG godot-4.5-stable
        SOURCE_DIR ${THIRD_PARTY_PATH}/godot_cpp)
    FetchContent_MakeAvailable(godot_cpp)
endif()

FetchContent_MakeAvailable(QArchive qcoro)

# qtkeychain declares BUILD_SHARED_LIBS with cmake_dependent_option(), which writes it to the cache with FORCE. Left there it would decide
# shared or static for every other project that reads it (layer-shell-qt on Linux), so the entry is removed again unless it was set before.
function(screenplay_add_qtkeychain)
    if(NOT DEFINED CACHE{BUILD_SHARED_LIBS})
        set(remove_shared_libs_entry ON)
    endif()
    set(BUILD_SHARED_LIBS OFF)
    FetchContent_MakeAvailable(qtkeychain)
    if(remove_shared_libs_entry)
        unset(BUILD_SHARED_LIBS CACHE)
    endif()
    # Upstream only sets an include path for installed builds.
    target_include_directories(qt6keychain INTERFACE $<BUILD_INTERFACE:${THIRD_PARTY_PATH}> $<BUILD_INTERFACE:${qtkeychain_BINARY_DIR}>)
endfunction()
screenplay_add_qtkeychain()

# chuck_tester is a git submodule so the testing framework can be edited in-tree. Run `git submodule update --init` after cloning.
if(NOT EXISTS ${THIRD_PARTY_PATH}/chuck_tester/tester/CMakeLists.txt)
    message(FATAL_ERROR "chuck_tester submodule is missing. Run: git submodule update --init")
endif()
add_subdirectory(chuck_tester/tester)

add_subdirectory(Steam)

qcoro_enable_coroutines()

if(UNIX AND NOT APPLE)
    add_subdirectory(layer-shell-qt)
endif()
