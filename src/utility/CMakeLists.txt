# Copyright (c) V-Nova International Limited 2023-2026. All rights reserved.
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

include("Sources.cmake")

find_package(fmt REQUIRED)
if (VN_SDK_JSON_CONFIG)
    find_package(nlohmann_json REQUIRED)
endif ()
if (VN_SDK_BASE_DECODER)
    find_package(ffmpeg-libs REQUIRED)
endif ()
if (VN_SDK_TRACING_SYSTEM_SINK)
    find_package(perfetto CONFIG REQUIRED)
endif ()

add_library(lcevc_dec_utility ${VN_SDK_STATIC_LIB_TYPE} ${SOURCES} ${HEADERS} ${INTERFACES})
lcevc_set_properties(lcevc_dec_utility)

target_include_directories(lcevc_dec_utility PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_include_directories(lcevc_dec_utility PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../api/include")

target_link_libraries(
    lcevc_dec_utility
    PUBLIC lcevc_dec::platform lcevc_dec::compiler $<TARGET_NAME_IF_EXISTS:ffmpeg-libs::ffmpeg-libs>
    PRIVATE lcevc_dec::api_utility lcevc_dec::extract fmt::fmt
            $<TARGET_NAME_IF_EXISTS:nlohmann_json::nlohmann_json>)

if (VN_SDK_TRACING_SYSTEM_SINK)
    target_include_directories(
        lcevc_dec_utility PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../common/include"
                                  "${PROJECT_BINARY_DIR}/generated")
    target_link_libraries(lcevc_dec_utility PUBLIC perfetto::perfetto)
    target_link_libraries(lcevc_dec_utility PRIVATE lcevc_dec::common)
    if (VN_SDK_API_LAYER)
        target_link_libraries(lcevc_dec_utility PRIVATE lcevc_dec::api)
        target_include_directories(lcevc_dec_utility PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../api/src")
        target_compile_definitions(lcevc_dec_utility PRIVATE VN_PERFETTO_API_BRIDGE=1)
    endif ()
    if (ANDROID)
        # Perfetto's Android SDK backend calls __android_log_print.
        target_link_libraries(lcevc_dec_utility PUBLIC log)
    endif ()
endif ()

add_library(lcevc_dec::utility ALIAS lcevc_dec_utility)

lcevc_install(lcevc_dec_utility)
install(FILES ${INTERFACES} DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/LCEVC/utility")
