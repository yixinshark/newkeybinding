# DdeShortcutI18n.cmake
#
# This module provides a helper function to automate the extraction of 
# shortcut display names from JSON configurations into Qt translation files.
#
# Usage:
#   find_package(DdeShortcutI18n REQUIRED)
#   dde_shortcut_add_translations(your_target
#       APP_ID "deepin-editor"
#       CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/configs" # Optional, default: ${CMAKE_CURRENT_SOURCE_DIR}/configs
#       TS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/translations" # Optional, default: ${CMAKE_CURRENT_SOURCE_DIR}/translations
#       LANGUAGES "zh_CN" "en_US" "fr"
#   )
#
# Note: The function automatically creates TS_DIR if it does not exist.

set(_DDE_I18N_MODULE_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(dde_shortcut_add_translations TARGET)
    set(options)
    set(oneValueArgs APP_ID CONFIG_DIR TS_DIR)
    set(multiValueArgs LANGUAGES)
    cmake_parse_arguments(DDE_I18N "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT DDE_I18N_APP_ID)
        message(FATAL_ERROR "dde_shortcut_add_translations: APP_ID is required")
    endif()
    
    if(NOT DDE_I18N_CONFIG_DIR)
        set(DDE_I18N_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/configs")
    endif()

    if(NOT DDE_I18N_TS_DIR)
        set(DDE_I18N_TS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/translations")
    endif()

    # Ensure the translation directory exists
    if(NOT EXISTS "${DDE_I18N_TS_DIR}")
        file(MAKE_DIRECTORY "${DDE_I18N_TS_DIR}")
    endif()
    
    if(NOT DDE_I18N_LANGUAGES)
        message(WARNING "dde_shortcut_add_translations: No LANGUAGES specified for ${DDE_I18N_APP_ID}")
        return()
    endif()

    set(SHORTCUT_I18N_SRC "${CMAKE_CURRENT_BINARY_DIR}/shortcut_i18n_strings_${DDE_I18N_APP_ID}.cpp")

    # Use the installed tool
    find_program(EXTRACT_TOOL NAMES extract_shortcuts_i18n)
    if(NOT EXTRACT_TOOL OR EXTRACT_TOOL MATCHES "NOTFOUND")
        # Fallback for local development if not installed yet
        set(EXTRACT_TOOL "${_DDE_I18N_MODULE_DIR}/../tools/extract_shortcuts_i18n.py")
        if(NOT EXISTS "${EXTRACT_TOOL}")
             message(FATAL_ERROR "dde_shortcut_add_translations: extract_shortcuts_i18n tool not found in system or locally at ${EXTRACT_TOOL}")
        endif()
    endif()

    file(GLOB_RECURSE JSON_CONFIGS "${DDE_I18N_CONFIG_DIR}/*.json")

    add_custom_command(
        OUTPUT ${SHORTCUT_I18N_SRC}
        COMMAND ${EXTRACT_TOOL} 
                ${DDE_I18N_CONFIG_DIR} 
                ${SHORTCUT_I18N_SRC} 
                ${DDE_I18N_APP_ID}
        DEPENDS ${EXTRACT_TOOL} ${JSON_CONFIGS}
        COMMENT "Extracting shortcut names for translation for ${DDE_I18N_APP_ID}"
        VERBATIM
    )

    set(TS_FILES)
    # Always include the base translation file
    list(APPEND TS_FILES "${DDE_I18N_TS_DIR}/${DDE_I18N_APP_ID}.ts")
    
    foreach(LANG ${DDE_I18N_LANGUAGES})
        list(APPEND TS_FILES "${DDE_I18N_TS_DIR}/${DDE_I18N_APP_ID}_${LANG}.ts")
    endforeach()

    target_sources(${TARGET} PRIVATE ${SHORTCUT_I18N_SRC})

    # We assume the caller has already done find_package(Qt6 REQUIRED COMPONENTS Core)
    if(COMMAND qt6_add_translations)
        qt6_add_translations(${TARGET}
            TS_FILES ${TS_FILES}
            SOURCES ${SHORTCUT_I18N_SRC}
            LUPDATE_OPTIONS "-locations" "none"
            QM_FILES_OUTPUT_VARIABLE QM_FILES
        )
    elseif(COMMAND qt_add_translations)
        qt_add_translations(${TARGET}
            TS_FILES ${TS_FILES}
            SOURCES ${SHORTCUT_I18N_SRC}
            LUPDATE_OPTIONS "-locations" "none"
            QM_FILES_OUTPUT_VARIABLE QM_FILES
        )
    else()
        message(FATAL_ERROR "dde_shortcut_add_translations: qt6_add_translations or qt_add_translations not found. Please find_package(Qt6 LINGUIST_TOOLS REQUIRED)")
    endif()

    install(FILES ${QM_FILES} DESTINATION "share/org.deepin.dde.keybinding/translations/${DDE_I18N_APP_ID}")
endfunction()
