# 3.25 for the presets file (version 6, with its workflow presets)
cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)

project(UnitXP_SP3 C CXX RC)

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "64-bit unsupported. UnitXP_SP3 runs in the 1.12.1 client, which is 32-bit")
endif()

foreach(submodule minhook/include/MinHook.h mingw-directx-headers/d3dx9.h stb/stb_image_write.h)
    if (NOT EXISTS "${CMAKE_SOURCE_DIR}/external/${submodule}")
        message(FATAL_ERROR "external/${submodule} not found. Run 'git submodule update --init'")
    endif()
endforeach()

# MinHook from the external/minhook submodule, built from its sources here so its own install rules
# stay out of the release
add_library(minhook STATIC
        external/minhook/src/buffer.c
        external/minhook/src/hook.c
        external/minhook/src/trampoline.c
        external/minhook/src/hde/hde32.c
)
target_include_directories(minhook PUBLIC external/minhook/include)

add_library(UnitXP_SP3 SHARED
        src/coffTimeDateStamp.cpp
        src/distanceBetween.cpp
        src/dllmain.cpp
        src/editCamera.cpp
        src/embedded_addon.cpp
        src/edit_CWorld_Intersect.cpp
        src/FPScap.cpp
        src/gameQuit.cpp
        src/gameSocket.cpp
        src/hooks.cpp
        src/inSight.cpp
        src/LuaDebug.cpp
        src/modernNameplateDistance.cpp
        src/notifyOS.cpp
        src/performanceProfiling.cpp
        src/sceneBegin_sceneEnd.cpp
        src/screenshot.cpp
        src/settings.cpp
        src/stb_image_write.cpp
        src/targeting.cpp
        src/timer.cpp
        src/utf8_to_utf16.cpp
        src/Vanilla1121_functions.cpp
        src/weather.cpp
        src/worldText.cpp
)

# The Windows SDK no longer has the D3DX9 headers; the external/mingw-directx-headers submodule has
# clean-room ones. They name BOOL WINBOOL, a mingw alias. UnitXP loads d3dx9_43.dll at run time, so
# nothing links against it. external/stb has stb_image_write, which writes the screenshots.
target_include_directories(UnitXP_SP3 SYSTEM PRIVATE external/mingw-directx-headers external/stb)
target_compile_definitions(UnitXP_SP3 PRIVATE WIN32_LEAN_AND_MEAN WINBOOL=BOOL)
target_link_libraries(UnitXP_SP3 PRIVATE minhook)

# The version is the release tag CI builds (-DUNITXP_TAG=vN), going on from upstream's numbering, and
# UnitXP("version", "tag") answers it. Any other build answers "dev".
set(UNITXP_TAG "" CACHE STRING "Release tag to build as (vN); empty for a development build")
if (UNITXP_TAG STREQUAL "")
    set(UNITXP_VERSION_TAG dev)
elseif (UNITXP_TAG MATCHES "^v[0-9]+$")
    set(UNITXP_VERSION_TAG ${UNITXP_TAG})
else ()
    message(FATAL_ERROR "UNITXP_TAG '${UNITXP_TAG}' is not vN")
endif ()
message(STATUS "UnitXP_SP3 version ${UNITXP_VERSION_TAG}")
target_compile_definitions(UnitXP_SP3 PRIVATE UNITXP_VERSION_TAG="${UNITXP_VERSION_TAG}")

# The UnitXP_SP3_Addon addon (embed/UnitXP_SP3_Addon) goes into the DLL as RCDATA resources, which
# embedded_addon.cpp serves to the client in place of any copy in Interface\AddOns.
include("${CMAKE_SOURCE_DIR}/cmake/embed_addon.cmake")
embed_addon(
        TARGET UnitXP_SP3
        ADDON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/embed/UnitXP_SP3_Addon"
        RESOURCE_ID 101
        OUT_DIR "${CMAKE_BINARY_DIR}/generated")

# /O2 was seen to crash the game; MinHook's own MSVC projects build their release with /O1 too.
# /Zi and /DEBUG write a PDB even in Release so shipped crashes can be symbolicated; /DEBUG turns
# /OPT:REF,ICF off, so they are turned back on.
target_compile_options(UnitXP_SP3 PRIVATE /O1 /Zi /Zc:__cplusplus /utf-8)
target_link_options(UnitXP_SP3 PRIVATE /DEBUG /OPT:REF /OPT:ICF)

# Compile every source file as its own parallel job (MSBuild's MultiToolTask); without it MSBuild
# compiles a project's files one after another.
set_target_properties(UnitXP_SP3 minhook PROPERTIES VS_GLOBAL_UseMultiToolTask true)

install(TARGETS UnitXP_SP3 RUNTIME DESTINATION "${CMAKE_INSTALL_PREFIX}")
install(FILES $<TARGET_PDB_FILE:UnitXP_SP3> DESTINATION "${CMAKE_INSTALL_PREFIX}")
