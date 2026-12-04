set(PLUGIN_NAME settings)

add_plugin_library(${PLUGIN_NAME}
    QML_URI "dltool.settings"
    PUBLIC_LIBS dltool_parameter
    PRIVATE_LIBS Qt6::Core Qt6::Qml Qt6::Quick quickui dltool_common dltool_database dltool_ui
)

add_executable(dltool_settings_keygen
    ${CMAKE_SOURCE_DIR}/tools/settings_keygen.cpp
)
set_target_properties(dltool_settings_keygen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/keygen/$<CONFIG>"
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
)
target_link_libraries(dltool_settings_keygen
    PRIVATE Qt6::Core
)
foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
    string(TOUPPER "${config}" config_upper)
    set_target_properties(dltool_settings_keygen PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_CURRENT_BINARY_DIR}/keygen/${config}")
endforeach()
target_include_directories(dltool_settings_keygen PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src/common/include")
if(WIN32)
    add_custom_command(TARGET dltool_settings_keygen POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:Qt6::Core>" "$<TARGET_FILE_DIR:dltool_settings_keygen>" VERBATIM)
endif()
if(MSVC)
    target_compile_options(dltool_settings_keygen PRIVATE /wd4067)
endif()

file(GLOB SETTINGS_SCHEMA_FILES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/config/settings/*.json"
)

set(SETTINGS_GENERATED_INCLUDE_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/include/${PROJECT_NAME}/${PLUGIN_NAME}"
)
set(SETTINGS_GENERATED_KEYS_HEADER
    "${SETTINGS_GENERATED_INCLUDE_DIR}/SettingsKeys.hpp"
)

add_custom_command(
    OUTPUT "${SETTINGS_GENERATED_KEYS_HEADER}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SETTINGS_GENERATED_INCLUDE_DIR}"
    COMMAND $<TARGET_FILE:dltool_settings_keygen>
            --input-dir "${CMAKE_SOURCE_DIR}/config/settings"
            --output "${SETTINGS_GENERATED_KEYS_HEADER}"
    DEPENDS dltool_settings_keygen ${SETTINGS_SCHEMA_FILES}
    COMMENT "Generating settings keys header"
    VERBATIM
)

add_custom_target(dltool_settings_generated_keys
    DEPENDS "${SETTINGS_GENERATED_KEYS_HEADER}"
)

add_dependencies(dltool_settings dltool_settings_generated_keys)
target_sources(dltool_settings PRIVATE "${SETTINGS_GENERATED_KEYS_HEADER}")
set_source_files_properties("${SETTINGS_GENERATED_KEYS_HEADER}" PROPERTIES GENERATED TRUE)
target_include_directories(dltool_settings PRIVATE "${SETTINGS_GENERATED_INCLUDE_DIR}")

target_compile_definitions(dltool_settings
    PRIVATE SETTINGS_LIBRARY
)

install(FILES "${SETTINGS_GENERATED_KEYS_HEADER}"
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}/${PLUGIN_NAME}
        COMPONENT dev)
