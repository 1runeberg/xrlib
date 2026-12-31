# xrlib tests
# Copyright 2026-27 Rune Berg
# https://github.com/1runeberg | http://runeberg.io | https://runeberg.social | https://www.youtube.com/@1RuneBerg
# Licensed under Apache 2.0: https://www.apache.org/licenses/LICENSE-2.0
# SPDX-License-Identifier: Apache-2.0
#
# This work is the next iteration of OpenXRProvider (v1, v2)
# OpenXRProvider (v1): Released 2021 -  https://github.com/1runeberg/OpenXRProvider
# OpenXRProvider (v2): Released 2022 - https://github.com/1runeberg/OpenXRProvider_v2/
# v1 & v2 licensed under MIT: https://opensource.org/license/mit


###################
# TEST DEFINITION #
###################

# Use the same headers and source files left after exclude_extension checks the dependencies
foreach(extension IN ITEMS
    KHR/visibility_mask
    EXT/hand_interaction
    EXT/hand_joints_motion_range
    EXT/hand_tracking
    EXT/palm_pose
    EXT/performance_settings
    FB/display_refresh_rate
    FB/foveation
    FB/hand_tracking_mesh
    FB/passthrough
    FB/triangle_mesh
    META/passthrough_color_lut
    META/simultaneous_hands_and_controllers
)
    if("${XRLIB_EXT_INCLUDE}/${extension}.hpp" IN_LIST XRLIB_HEADERS)
        list(APPEND XRLIB_EXT_TESTS "ext/${extension}.cpp")

        # Some extensions are header only
        if("${XRLIB_EXT_SRC}/${extension}.cpp" IN_LIST XRLIB_SOURCE)
            list(APPEND XRLIB_EXT_TESTS "${XRLIB_EXT_SRC}/${extension}.cpp")
        endif()
    endif()
endforeach()

# Only show test options for modules and extensions we're building
cmake_dependent_option(XRLIB_TEST_CORE "Build core xrlib tests" ON "XRLIB_BUILD_TESTS" OFF)
cmake_dependent_option(XRLIB_TEST_EXTENSIONS "Build OpenXR extension tests" ON "XRLIB_BUILD_TESTS AND XRLIB_EXT_TESTS" OFF)
cmake_dependent_option(XRLIB_TEST_XRVK "Build xrvk tests" ON "XRLIB_BUILD_TESTS AND ENABLE_XRVK" OFF)

# Set source files for the core xrlib tests
if(XRLIB_TEST_CORE)
    list(APPEND XRLIB_CORE_TESTS
        xrlib/data_types.cpp
        xrlib/data_types_bitmasks.cpp
        xrlib/thread_pool.cpp
        xrlib/utility_functions.cpp
    )
endif()

if(NOT XRLIB_TEST_EXTENSIONS)
    set(XRLIB_EXT_TESTS "")
endif()

# Add xrvk tests if building the render module
if(XRLIB_TEST_XRVK)
    list(APPEND XRVK_TESTS
        xrvk/animation.cpp
        xrvk/descriptors.cpp
        xrvk/environment.cpp
        xrvk/lighting.cpp
        xrvk/mesh.cpp
        xrvk/pipeline_workers.cpp
        xrvk/renderables.cpp
        xrvk/skinning.cpp
        xrvk/vkutils.cpp
    )
endif()

# No tests to build, so we don't need Catch2
if(NOT XRLIB_CORE_TESTS AND NOT XRLIB_EXT_TESTS AND NOT XRVK_TESTS)
    return()
endif()


##################################
# BUILD THIRD PARTY DEPENDENCIES #
##################################

# Add Catch2 if the parent project hasn't already included it
if(NOT TARGET Catch2::Catch2WithMain)
    if(NOT EXISTS "${THIRD_PARTY}/catch2/CMakeLists.txt")
        message(FATAL_ERROR "Run git submodule update --init third_party/catch2 to build xrlib tests")
    endif()

    add_subdirectory("${THIRD_PARTY}/catch2" catch2 EXCLUDE_FROM_ALL)
endif()

include(Catch)


#######################
# BUILD TEST BINARIES #
#######################

# Register each Catch2 test case with CTest and use its tags as labels
function(register_xrlib_tests target)
    target_link_libraries(${target} PRIVATE Catch2::Catch2WithMain)

    catch_discover_tests(${target}
        TEST_PREFIX "${target}."
        DISCOVERY_MODE PRE_TEST
        DL_PATHS "$<TARGET_FILE_DIR:xrlib>"
        ADD_TAGS_AS_LABELS
    )
endfunction()

# Create a separate executable for each set of tests
function(add_xrlib_tests target)
    if(NOT ARGN)
        return()
    endif()

    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE xrlib)

    # For macOS, add the path to the Vulkan loader so we can run the tests from the build directory
    if(APPLE)
        set_property(TARGET ${target} APPEND PROPERTY BUILD_RPATH "$<TARGET_FILE_DIR:Vulkan::Vulkan>")
    endif()

    register_xrlib_tests(${target})
endfunction()

add_xrlib_tests(xrlib-tests ${XRLIB_CORE_TESTS})
add_xrlib_tests(xrvk-tests ${XRVK_TESTS})

# Use our OpenXR functions for the interaction profiles and extensions so we don't need a runtime
if(XRLIB_TEST_CORE OR XRLIB_TEST_EXTENSIONS)
    add_library(xrlib-test-openxr STATIC mocks/openxr.cpp mocks/openxr.hpp "${XRLIB_SRC}/interaction_profiles.cpp")
    target_include_directories(xrlib-test-openxr PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}" "${XRLIB_INCLUDE}" "${XRLIB_ROOT}" "${OPENXR_INCLUDE}" "${Vulkan_INCLUDE_DIRS}"
    )
endif()

if(XRLIB_TEST_CORE)
    add_executable(xrlib-profile-tests xrlib/interaction_profiles.cpp)
    target_link_libraries(xrlib-profile-tests PRIVATE xrlib-test-openxr)
    register_xrlib_tests(xrlib-profile-tests)
endif()

if(XRLIB_TEST_EXTENSIONS)
    add_executable(xrlib-ext-tests ${XRLIB_EXT_TESTS})
    target_link_libraries(xrlib-ext-tests PRIVATE xrlib-test-openxr)
    register_xrlib_tests(xrlib-ext-tests)
endif()
