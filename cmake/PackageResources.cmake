cmake_minimum_required(VERSION 3.20)

if(NOT DESTINATION)
    message(FATAL_ERROR "Set DESTINATION to the package staging directory.")
endif()
get_filename_component(SOURCE "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(PLATFORM STREQUAL "linux")
    file(COPY "${SOURCE}/resources/ctr-expanded.png" DESTINATION "${DESTINATION}/resources")
endif()
file(COPY "${SOURCE}/LICENSE" "${SOURCE}/THIRD_PARTY_NOTICES.md"
    DESTINATION "${DESTINATION}")
file(COPY "${SOURCE}/resources/presets/vanilla.ini" "${SOURCE}/resources/presets/expanded.ini"
    DESTINATION "${DESTINATION}/resources/presets")
include("${CMAKE_CURRENT_LIST_DIR}/CopyTextCatalogs.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Xdelta.cmake")
file(COPY "${tools}/${decoder}" "${tools}/xdelta-LICENSE.txt" DESTINATION "${DESTINATION}/assets/tools")
configure_file("${SOURCE}/packaging/TRACK_TOOLS.txt" "${DESTINATION}/assets/tools/README.txt" COPYONLY)
