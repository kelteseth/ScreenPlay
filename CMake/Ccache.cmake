# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
# Include before project(): CMP0141 only affects the default MSVC flags if it is set before the languages are enabled.
option(SCREENPLAY_CCACHE "Use ccache as compiler launcher when it is installed." ON)

if(NOT SCREENPLAY_CCACHE)
    return()
endif()

find_program(CCACHE_PROGRAM ccache)
if(NOT CCACHE_PROGRAM)
    message(STATUS "ccache not found, building without it")
    return()
endif()

message(STATUS "Using ccache: ${CCACHE_PROGRAM}")
set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")

# ccache cannot cache /Zi objects, because they all write into one shared PDB. /Z7 keeps the debug info inside each object; the linker
# still writes the final .pdb.
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
endif()
