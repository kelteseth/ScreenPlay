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
    GIT_REPOSITORY https://github.com/danvratil/qcoro.git
    GIT_TAG 3a6efdb
    # Workaround because: 1. QtCreator cannot handle QML_ELEMENT stuff when it is in bin folder
    # https://bugreports.qt.io/browse/QTCREATORBUG-27083
    SOURCE_DIR ${THIRD_PARTY_PATH}/qqcoro)

if(APPLE)
# Error when using precompiled vcpkg godot-cpp on macOS universal builds:
#   ERROR: Can't open dynamic library: /Users/eliassteurer/Code/Qt/ScreenPlay/ScreenPlay/ScreenPlayWallpaper/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib/macOS-universal/libScreenPlayGodotWallpaperd.dylib. 
#  Error: dlopen(/Users/eliassteurer/Code/Qt/ScreenPlay/ScreenPlay/ScreenPlayWallpaper/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib/macOS-universal/libScreenPlayGodotWallpaperd.dylib, 0x0002): symbol not found in flat namespace
    FetchContent_Declare(
        godot_cpp
        GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
        GIT_TAG godot-4.5-stable
        SOURCE_DIR ${THIRD_PARTY_PATH}/godot_cpp
    )
    FetchContent_MakeAvailable(godot_cpp)
endif()

FetchContent_MakeAvailable(QArchive qcoro)

add_subdirectory(Steam)

qcoro_enable_coroutines()

if(UNIX AND NOT APPLE)
    add_subdirectory(layer-shell-qt)
endif()
