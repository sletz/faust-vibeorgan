# The iPlug2 plugin: standalone, VST3, CLAP and Audio Unit. `make plugin` generates the C++ of the Faust programs
# (generated/) first and calls this file.
cmake_minimum_required(VERSION 3.20)
project(FaustVibeOrgan VERSION 0.5.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)   # static, as iPlug2 asks
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(IPLUG2_DIR "${ROOT}/build/iPlug2" CACHE PATH "iPlug2 checkout, with its VST3 and CLAP SDKs")
if(NOT EXISTS "${IPLUG2_DIR}/iPlug2.cmake")
  message(FATAL_ERROR "No iPlug2 in ${IPLUG2_DIR}: run `make iplug2`, or pass -DIPLUG2_DIR=...")
endif()
# iPlug2 copies the plugins to the system folders unless told otherwise.
option(IPLUG_DEPLOY_PLUGINS "Install the plugins in the system folders" OFF)
include("${IPLUG2_DIR}/iPlug2.cmake")
find_package(iPlug2 REQUIRED)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/config.h" VERSION_HEX REGEX "PLUG_VERSION_HEX")
string(REGEX REPLACE ".* " "" VERSION_HEX "${VERSION_HEX}")

# The property lists, the menu and the font are those of iPlug2's example instrument, renamed.
set(TEMPLATE "${IPLUG2_DIR}/Examples/IPlugInstrument/resources")
set(RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/resources")
file(MAKE_DIRECTORY "${RESOURCES}")
foreach(suffix macOS-Info.plist macOS-MainMenu.xib VST3-Info.plist CLAP-Info.plist AU-Info.plist)
  file(READ "${TEMPLATE}/IPlugInstrument-${suffix}" text)
  string(REPLACE "IPlugInstrument" "FaustVibeOrgan" text "${text}")
  string(REPLACE "com.AcmeInc" "fr.Grame" text "${text}")
  string(REPLACE "AcmeInc" "Grame" text "${text}")
  string(REPLACE "Acme Inc" "Grame" text "${text}")
  string(REPLACE "Acme" "Grme" text "${text}")
  string(REPLACE "PmBl" "FVbO" text "${text}")
  string(REPLACE "1.0.0" "${PROJECT_VERSION}" text "${text}")
  string(REPLACE "0x00010000" "${VERSION_HEX}" text "${text}")
  string(REPLACE "Copyright 2025 Grame" "GPL-3.0, after VibeOrgan by Pemace Electro" text "${text}")
  file(CONFIGURE OUTPUT "${RESOURCES}/FaustVibeOrgan-${suffix}" CONTENT "${text}" @ONLY)
endforeach()
foreach(file resource.h main.rc main.rc_mac_dlg main.rc_mac_menu)
  file(READ "${TEMPLATE}/${file}" text)
  string(REPLACE "IPlugInstrument" "FaustVibeOrgan" text "${text}")
  string(REPLACE "AcmeInc" "Grame" text "${text}")
  string(REPLACE "Copyright 2020 Acme Inc" "GPL-3.0, after VibeOrgan by Pemace Electro" text "${text}")
  string(REPLACE "\"0.0.1\"" "\"${PROJECT_VERSION}\"" text "${text}")
  string(REPLACE "VERSION 0,0,1,0" "VERSION ${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0" text "${text}")
  file(CONFIGURE OUTPUT "${RESOURCES}/${file}" CONTENT "${text}" @ONLY)
endforeach()

# On Windows main.rc puts the font and the icon in the binaries.
configure_file("${TEMPLATE}/IPlugInstrument.ico" "${RESOURCES}/FaustVibeOrgan.ico" COPYONLY)
configure_file("${TEMPLATE}/fonts/Roboto-Regular.ttf" "${RESOURCES}/fonts/Roboto-Regular.ttf" COPYONLY)

file(GLOB CHURCHES "${ROOT}/generated/church_*.cpp")
list(LENGTH CHURCHES count)
if(NOT count EQUAL 10 OR NOT EXISTS "${ROOT}/generated/Instruments.cpp")
  message(FATAL_ERROR "generated/ is not complete: run `make cpp`")
endif()
add_library(organ_dsp STATIC ${CHURCHES} Churches.cpp Temperaments.cpp "${ROOT}/generated/Instruments.cpp")
target_compile_features(organ_dsp PUBLIC cxx_std_20)
set_target_properties(organ_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(organ_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${IPLUG2_DIR}/Dependencies/Extras" ${FAUST_INCLUDE_DIR})
# Clang's SLP vectorizer makes the recursive code of the churches and of the pipes slower.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(organ_dsp PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-fno-slp-vectorize>)
endif()

if(MSVC)
  target_compile_options(organ_dsp PUBLIC $<$<COMPILE_LANGUAGE:C,CXX>:/utf-8> $<$<COMPILE_LANGUAGE:C,CXX>:/bigobj>)
  target_compile_definitions(organ_dsp PUBLIC NOMINMAX _USE_MATH_DEFINES)
endif()

iplug_add_plugin(FaustVibeOrgan
  SOURCES FaustVibeOrgan.cpp FaustVibeOrgan.h ConsoleView.h OrganHost.h config.h
  RESOURCES "${TEMPLATE}/fonts/Roboto-Regular.ttf"
  LINK organ_dsp
  FORMATS APP VST3 CLAP AU
  UI IGRAPHICS)
