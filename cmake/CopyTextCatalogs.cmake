# Shipped catalogs are managed resources. User overrides under assets are never touched.
if(NOT EXISTS "${SOURCE}/resources/text/en/expanded.toml")
    message(FATAL_ERROR "Missing English text catalog in ${SOURCE}/resources/text")
endif()

file(GLOB catalogs LIST_DIRECTORIES FALSE RELATIVE "${SOURCE}/resources/text"
    "${SOURCE}/resources/text/*/expanded.toml" "${SOURCE}/resources/text/*/retail.toml"
    "${SOURCE}/resources/text/*/language.toml")
foreach(catalog IN LISTS catalogs)
    set(input "${SOURCE}/resources/text/${catalog}")
    set(output "${DESTINATION}/resources/text/${catalog}")
    if(NOT input STREQUAL output)
        get_filename_component(directory "${output}" DIRECTORY)
        file(MAKE_DIRECTORY "${directory}")
        configure_file("${input}" "${output}" COPYONLY)
    endif()
endforeach()
