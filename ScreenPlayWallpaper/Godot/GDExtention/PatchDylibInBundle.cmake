# PatchDylibInBundle.cmake
# Copies a rebuilt dylib into an already-exported Godot .app bundle.
# Called as a post-build script: cmake -DSRC_FILE=... -DDST_DIR=... -P PatchDylibInBundle.cmake
#
# If the destination directory doesn't exist (i.e. the Godot project hasn't been
# exported yet), this script silently skips — no error, no noise.

if(NOT EXISTS "${DST_DIR}")
    message(STATUS "Skipping dylib patch: ${DST_DIR} does not exist (run build_godot.py to export first)")
    return()
endif()

get_filename_component(FILENAME "${SRC_FILE}" NAME)
set(DST_FILE "${DST_DIR}/${FILENAME}")

if(EXISTS "${DST_FILE}")
    file(TIMESTAMP "${SRC_FILE}" SRC_TS "%s" UTC)
    file(TIMESTAMP "${DST_FILE}" DST_TS "%s" UTC)
    if("${SRC_TS}" STREQUAL "${DST_TS}")
        message(STATUS "Dylib in bundle is up-to-date, skipping copy")
        return()
    endif()
endif()

message(STATUS "Patching ${FILENAME} into exported Godot .app bundle")
file(COPY "${SRC_FILE}" DESTINATION "${DST_DIR}")
