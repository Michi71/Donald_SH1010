# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
#
# Donald SH1010 -- Pamplejuce layout, as in Donald D500 and Kong M100: JUCE,
# the Pamplejuce cmake helpers (sudara/cmake-includes) and
# clap-juce-extensions are git submodules; the engine is its own library in
# engine/, the plugin code lives in plugin/, the tests in tests/.
cmake_minimum_required(VERSION 3.25)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(PamplejuceVersion)
# CPM 0.42.0, kept in the repository (MIT). The Pamplejuce bootstrap
# (cmake/CPM.cmake, also included by cmake/Tests.cmake) downloads it; with the
# file already in place and its hash matching, CMake's file(DOWNLOAD) skips
# the download.
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake/CPM_0.42.0.cmake" DESTINATION "${CMAKE_BINARY_DIR}/cmake")
include(CPM)
include(PamplejuceMacOS)
# 10.15, so the plugins load on Catalina; the template's 10.14 no longer
# builds with the libc++ of current SDKs
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version" FORCE)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(JUCEDefaults)

set(PROJECT_NAME "DonaldSH1010")
set(PRODUCT_NAME "Donald SH1010")
set(COMPANY_NAME "Michi71")
set(BUNDLE_ID "de.michi71.donaldsh1010")
set(FORMATS AU VST3)

# As in Donald D500 and Kong M100: the unsigned Windows .exe trips a generic
# virus-scanner heuristic, so the standalone is opt-in there.
if(WIN32)
    option(SH1010_STANDALONE "Build the standalone app" OFF)
else()
    option(SH1010_STANDALONE "Build the standalone app" ON)
endif()
if(SH1010_STANDALONE)
    list(PREPEND FORMATS Standalone)
endif()

option(SH1010_LTO "Link-time optimisation of the plugin binaries" ON)

set(CMAKE_POLICY_DEFAULT_CMP0141 NEW CACHE STRING "" FORCE)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded CACHE STRING "" FORCE)

project(${PROJECT_NAME} VERSION ${CURRENT_VERSION})

include(PamplejuceLog)
include(PamplejuceFunctions)

add_subdirectory(JUCE)
add_subdirectory(modules/clap-juce-extensions EXCLUDE_FROM_ALL)
# Its headers reach the plug-in's own code (the parameters modulate per note): as the headers of a system, so that
# their warnings are not ours.
foreach(clapTarget IN ITEMS clap_juce_extensions clap clap-helpers)
  if(TARGET ${clapTarget})
    get_target_property(clapIncludes ${clapTarget} INTERFACE_INCLUDE_DIRECTORIES)
    if(clapIncludes)
      set_target_properties(${clapTarget} PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${clapIncludes}")
    endif()
  endif()
endforeach()

# The engine: plain C++20, no JUCE.
add_subdirectory(engine)

juce_add_plugin("${PROJECT_NAME}"
    COMPANY_NAME "${COMPANY_NAME}"
    COMPANY_COPYRIGHT "Copyright 2026 Michi71, AGPL-3.0-or-later"
    BUNDLE_ID "${BUNDLE_ID}"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/donald_sh1010_icon.png"
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Mi71
    PLUGIN_CODE Dsh1
    FORMATS "${FORMATS}"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    PRODUCT_NAME "${PRODUCT_NAME}")

clap_juce_extensions_plugin(TARGET "${PROJECT_NAME}"
    CLAP_ID "${BUNDLE_ID}"
    CLAP_FEATURES instrument synthesizer mono)

# The panel's fonts, so that it looks the same on every system.
file(GLOB SH1010_FONTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/*.ttf")
juce_add_binary_data(DonaldSH1010Fonts HEADER_NAME FontData.h NAMESPACE FontData SOURCES ${SH1010_FONTS})
set_target_properties(DonaldSH1010Fonts PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

# The panel's pictures, if there are any: without them it is drawn by hand.
file(GLOB SH1010_SKIN CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/skin/*.png")
if(SH1010_SKIN)
  juce_add_binary_data(DonaldSH1010Skin HEADER_NAME SkinData.h NAMESPACE SkinData SOURCES ${SH1010_SKIN})
  set_target_properties(DonaldSH1010Skin PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
endif()

# ODDSound's MTS-ESP client (0BSD-style licence): the tuning of a master plug-in, or of MTS SysEx. Its code is
# not ours, so it is built on its own and without our warnings.
add_library(MtsEspClient STATIC "${CMAKE_CURRENT_SOURCE_DIR}/modules/MTS-ESP/Client/libMTSClient.cpp")
target_include_directories(MtsEspClient SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/modules/MTS-ESP/Client")
set_target_properties(MtsEspClient PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
if(MSVC)
  target_compile_options(MtsEspClient PRIVATE /w)
else()
  target_compile_options(MtsEspClient PRIVATE -w)
endif()
target_link_libraries(MtsEspClient PUBLIC ${CMAKE_DL_LIBS})

add_library(SharedCode INTERFACE)
target_compile_features(SharedCode INTERFACE cxx_std_20)
if(MSVC)
  target_compile_options(SharedCode INTERFACE /Zc:__cplusplus)
endif()

file(GLOB_RECURSE SourceFiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/plugin/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/plugin/*.h")
target_sources(SharedCode INTERFACE ${SourceFiles})

target_compile_definitions(SharedCode
    INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    CMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    VERSION="${CURRENT_VERSION}"
    PRODUCT_NAME_WITHOUT_VERSION="Donald SH1010")
if(SH1010_SKIN)
  target_compile_definitions(SharedCode INTERFACE SH1010_HAS_SKIN=1)
  target_link_libraries(SharedCode INTERFACE DonaldSH1010Skin)
endif()

target_link_libraries(SharedCode
    INTERFACE
    sh1010::engine
    clap_juce_extensions
    MtsEspClient
    DonaldSH1010Fonts
    juce_audio_utils
    juce_audio_processors
    juce_gui_basics
    juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(SH1010_LTO)
  target_link_libraries(SharedCode INTERFACE juce::juce_recommended_lto_flags)
endif()

target_link_libraries("${PROJECT_NAME}" PRIVATE SharedCode)

# One Tests target from tests/*.cpp.
pamplejuce_add_tests(SOURCE_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/plugin")
add_library(TestWarnings INTERFACE)
if(NOT MSVC)
  target_compile_options(TestWarnings INTERFACE -Wno-float-equal)
endif()
target_link_libraries(Tests PRIVATE TestWarnings)
# Where the golden renders keep their reference spectra (tests/golden_test.cpp).
target_compile_definitions(Tests PRIVATE SH1010_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")

include(GitHubENV)
