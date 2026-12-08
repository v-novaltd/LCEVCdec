# Copyright (c) V-Nova International Limited 2025-2026. All rights reserved.
# This software is licensed under the BSD-3-Clause-Clear License by V-Nova Limited.
# No patent licenses are granted under this license. For enquiries about patent licenses,
# please contact legal@v-nova.com.
# The LCEVCdec software is a stand-alone project and is NOT A CONTRIBUTION to any other project.
# If the software is incorporated into another project, THE TERMS OF THE BSD-3-CLAUSE-CLEAR LICENSE
# AND THE ADDITIONAL LICENSING INFORMATION CONTAINED IN THIS FILE MUST BE MAINTAINED, AND THE
# SOFTWARE DOES NOT AND MUST NOT ADOPT THE LICENSE OF THE INCORPORATING PROJECT. However, the
# software may be incorporated into a project under a compatible license provided the requirements
# of the BSD-3-Clause-Clear license are respected, and V-Nova Limited remains
# licensor of the software ONLY UNDER the BSD-3-Clause-Clear license (not the compatible license).
# ANY ONWARD DISTRIBUTION, WHETHER STAND-ALONE OR AS PART OF ANY OTHER PROJECT, REMAINS SUBJECT TO
# THE EXCLUSION OF PATENT LICENSES PROVISION OF THE BSD-3-CLAUSE-CLEAR LICENSE.

# Check all versions match
if (NOT "${API_VERSION}" MATCHES "${PROJECT_VERSION}")
    message(
        FATAL_ERROR
            "CMake project version (${PROJECT_VERSION}) must match api_defs.h LCEVC_DEC_VERSION (${API_VERSION})"
    )
endif ()

if (NOT GIT_SHORT_VERSION STREQUAL "")
    string(REGEX REPLACE "^dev" "" GIT_SHORT_VERSION_NUMBER "${GIT_SHORT_VERSION}")
    if (NOT "${GIT_SHORT_VERSION_NUMBER}" MATCHES "${PROJECT_VERSION}")
        message(
            WARNING
                "Git tag version (${GIT_SHORT_VERSION}) doesn't match CMake project version (${PROJECT_VERSION})"
        )
    endif ()
endif ()

# Find correct pkg-config libs
if (NOT BUILD_SHARED_LIBS)
    if (CMAKE_SYSTEM_NAME STREQUAL "Android")
        set(PC_LIBS_PRIVATE "-lc++ -llog")
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(PC_LIBS_PRIVATE "-lstdc++")
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        # Further check if libc++ is used instead of libstdc++
        include(CheckCXXSourceCompiles)
        check_cxx_source_compiles(
            "
        #include <cstddef>
        int main() {
            #if defined(_LIBCPP_VERSION)
            return 0;
            #else
            return 1;
            #endif
        }"
            USING_LIBCXX)

        if (USING_LIBCXX)
            set(PC_LIBS_PRIVATE "-lc++")
        else ()
            set(PC_LIBS_PRIVATE "-lstdc++")
        endif ()
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        set(PC_LIBS_PRIVATE "-lc++")
    endif ()
endif ()

list(APPEND PC_LIBS_PRIVATE "-lm")

if (VN_SDK_API_LAYER)
    list(APPEND PC_LIBS "-llcevc_dec_api")
endif ()
if (NOT BUILD_SHARED_LIBS)
    if (VN_SDK_EXECUTABLES OR VN_SDK_UNIT_TESTS)
        list(APPEND PC_LIBS "-llcevc_dec_utility")
    endif ()
    if (VN_SDK_API_LAYER)
        list(APPEND PC_LIBS "-llcevc_dec_api_utility")
    endif ()
    if (VN_SDK_PIPELINE_CPU)
        list(APPEND PC_LIBS "-llcevc_dec_pipeline_cpu")
    endif ()
    if (VN_SDK_PIPELINE_VULKAN)
        list(APPEND PC_LIBS "-llcevc_dec_pipeline_vulkan -lvulkan")
    endif ()
    if (VN_SDK_PIPELINE_CPU OR VN_SDK_PIPELINE_VULKAN)
        list(APPEND PC_LIBS "-llcevc_dec_pipeline")
    endif ()
    list(APPEND PC_LIBS "-llcevc_dec_enhancement -llcevc_dec_pixel_processing -llcevc_dec_common")
endif ()

if (VN_SDK_BASE_DECODER)
    list(APPEND PC_UTILITY_REQUIRES
         "lcevc_dec_extract libavcodec libavformat libavfilter libavutil")
endif ()
if (VN_SDK_EXECUTABLES)
    list(APPEND PC_UTILITY_REQUIRES "libxxhash fmt")
endif ()
if (VN_SDK_TRACING_SYSTEM_SINK AND VN_SDK_API_LAYER)
    list(APPEND PC_UTILITY_REQUIRES "lcevc_dec")
endif ()
set(PC_VULKAN_PIPELINE "no")
if (VN_SDK_PIPELINE_VULKAN)
    if (NOT BUILD_SHARED_LIBS)
        list(APPEND PC_REQUIRES_PRIVATE "vulkan")
        if (VN_SDK_EXECUTABLES
            AND NOT VN_SDK_MINIMUM_LIB_SIZE
            AND NOT CMAKE_SYSTEM_NAME STREQUAL "Android")
            list(APPEND PC_REQUIRES_PRIVATE "glfw3")
        endif ()
    endif ()
    set(PC_VULKAN_PIPELINE "yes")
endif ()

if (BUILD_SHARED_LIBS)
    string(REPLACE ";" " " PC_LIBS_PRIVATE "${PC_LIBS_PRIVATE}")
    set(PC_LIBS_PRIVATE "Libs.private: ${PC_LIBS_PRIVATE}")
else ()
    set(PC_LIBS "${PC_LIBS_PRIVATE};${PC_LIBS}")
    unset(PC_LIBS_PRIVATE)
endif ()
string(REPLACE ";" " " PC_LIBS "${PC_LIBS}")

if (PC_REQUIRES_PRIVATE)
    string(REPLACE ";" " " PC_REQUIRES_PRIVATE "${PC_REQUIRES_PRIVATE}")
    set(PC_REQUIRES_PRIVATE "Requires.private: ${PC_REQUIRES_PRIVATE}")
endif ()
if (PC_UTILITY_REQUIRES)
    string(REPLACE ";" " " PC_UTILITY_REQUIRES "${PC_UTILITY_REQUIRES}")
    set(PC_UTILITY_REQUIRES "Requires: ${PC_UTILITY_REQUIRES}")
endif ()

set(PC_VERSION ${PROJECT_VERSION})
if (DEFINED GIT_SHORT_VERSION AND NOT GIT_SHORT_VERSION STREQUAL "")
    set(PC_VERSION ${GIT_SHORT_VERSION})
endif ()

# Configure templates for install
configure_file("cmake/templates/build_config.h.in" "generated/LCEVC/build_config.h")
configure_file("cmake/templates/lcevc_dec.pc.in" "generated/lcevc_dec.pc" @ONLY)
configure_file("cmake/templates/lcevc_dec_extract.pc.in" "generated/lcevc_dec_extract.pc" @ONLY)
if (VN_SDK_EXECUTABLES OR VN_SDK_UNIT_TESTS)
    configure_file("cmake/templates/lcevc_dec_utility.pc.in" "generated/lcevc_dec_utility.pc" @ONLY)
endif ()

# Install templates and static files
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/lcevc_dec.pc"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig/")
if (VN_SDK_EXECUTABLES OR VN_SDK_UNIT_TESTS)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/lcevc_dec_utility.pc"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig/")
endif ()
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/lcevc_dec_extract.pc"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig/")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/LCEVC/build_config.h"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/LCEVC")
install(FILES "include/LCEVC/api_defs.h" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/LCEVC")
if (VN_SDK_SYSTEM_INSTALL)
    install(FILES "COPYING" DESTINATION "${CMAKE_INSTALL_DOCDIR}/licenses")
    install(FILES "LICENSE.md" DESTINATION "${CMAKE_INSTALL_DOCDIR}/licenses")
else ()
    install(FILES "COPYING" DESTINATION "licenses")
    install(DIRECTORY "licenses" DESTINATION ".")
    install(FILES "LICENSE.md" DESTINATION "licenses/LCEVCdec")
endif ()

# Package install into a ZIP file
set(CPACK_PACKAGE_VERSION ${GIT_VERSION})
set(CPACK_GENERATOR "ZIP")
include(CPack)
