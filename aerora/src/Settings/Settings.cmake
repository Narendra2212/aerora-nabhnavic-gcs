# ============================================================================
# Aerora Settings module (M-Settings) - source manifest
#
# Variables only. This file defines no targets, calls no add_test(), and sets nothing in
# PARENT_SCOPE, so including it has no side effects beyond defining the variables below.
#
# ----------------------------------------------------------------------------
# Integration, in aerora/CMakeLists.txt
# ----------------------------------------------------------------------------
#
#   include(${CMAKE_CURRENT_SOURCE_DIR}/src/Settings/Settings.cmake)
#
#   list(APPEND CUSTOM_SOURCES ${AERORA_SETTINGS_SOURCES})
#   list(APPEND CUSTOM_INCLUDE_DIRECTORIES ${AERORA_SETTINGS_INCLUDE_DIRECTORIES})
#
#   if(QGC_BUILD_TESTING)
#       list(APPEND CUSTOM_SOURCES ${AERORA_SETTINGS_TEST_SOURCES})
#       list(APPEND CUSTOM_INCLUDE_DIRECTORIES ${AERORA_SETTINGS_TEST_INCLUDE_DIRECTORIES})
#       add_qgc_test(AeroraSettingsTest LABELS Unit)
#   endif()
#
# ----------------------------------------------------------------------------
# The JSON is not listed here, and that is not an omission
# ----------------------------------------------------------------------------
#
# Aerora.SettingsGroup.json is consumed by the settings code generator, not by target_sources.
# src/AppSettings/CMakeLists.txt globs ${QGC_CUSTOM_DIR}/src/Settings/*.SettingsGroup.json into
# the generator's input list under CONFIGURE_DEPENDS, so this directory name is load-bearing: the
# file is found because of where it sits, and moving it silently drops the group.
#
# ----------------------------------------------------------------------------
# Production sources
#
# AeroraSettings carries the two operator-adjustable retention caps D-DAT-01 settles, signed
# 2026-11-05 in closures/DG-STO.retention.json. AeroraStoreRetention deliberately ships no default
# of its own (P7-NOINV-002), so this group is where those values are written down.
# ----------------------------------------------------------------------------

set(AERORA_SETTINGS_DIR ${CMAKE_CURRENT_LIST_DIR})

set(AERORA_SETTINGS_SOURCES ${AERORA_SETTINGS_DIR}/AeroraSettings.cc ${AERORA_SETTINGS_DIR}/AeroraSettings.h)

set(AERORA_SETTINGS_INCLUDE_DIRECTORIES ${AERORA_SETTINGS_DIR})

# ----------------------------------------------------------------------------
# Fact metadata resource
#
# SettingsGroup reads its metadata at runtime from ":/json/<name>.SettingsGroup.json"
# (SettingsGroup.h:75, kJsonFileTemplate), so this file has to reach the /json resource prefix under
# its bare name. src/Settings/CMakeLists.txt covers the core groups with qgc_add_json_resources(),
# which globs its own directory only, so an overlay group is not included by it.
#
# Exported for the aggregation point to alias and embed. Getting this wrong is not a build error:
# FactMetaData::createMapFromJsonFile() would find nothing, SettingsGroup would qCritical() per
# missing fact, and qCCritical fails the unit tests - which is the loud failure, but it arrives at
# startup rather than at the mistake.
# ----------------------------------------------------------------------------

set(AERORA_SETTINGS_METADATA ${AERORA_SETTINGS_DIR}/Aerora.SettingsGroup.json)

# ----------------------------------------------------------------------------
# Test sources
# ----------------------------------------------------------------------------

set(AERORA_SETTINGS_TEST_DIR ${AERORA_SETTINGS_DIR}/../../test/Settings)
cmake_path(NORMAL_PATH AERORA_SETTINGS_TEST_DIR)

set(AERORA_SETTINGS_TEST_SOURCES ${AERORA_SETTINGS_TEST_DIR}/AeroraSettingsTest.cc
                                 ${AERORA_SETTINGS_TEST_DIR}/AeroraSettingsTest.h
)

set(AERORA_SETTINGS_TEST_INCLUDE_DIRECTORIES ${AERORA_SETTINGS_TEST_DIR} ${CMAKE_SOURCE_DIR}/test
                                             ${CMAKE_SOURCE_DIR}/test/UnitTestFramework
)

# ----------------------------------------------------------------------------
# CTest names
#
# Declared here so .kiro/tools/aerora-manifest-check.ps1 can cross-check them against the
# add_qgc_test() calls in aerora/CMakeLists.txt.
# ----------------------------------------------------------------------------

set(AERORA_SETTINGS_TEST_NAMES AeroraSettingsTest)
