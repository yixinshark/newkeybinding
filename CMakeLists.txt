cmake_minimum_required(VERSION 3.16)
project(dde-shortcut-manager VERSION 0.1 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui WaylandClient)
find_package(Dtk6 REQUIRED COMPONENTS Core DConfig)
find_package(PkgConfig REQUIRED)
find_package(TreelandProtocols REQUIRED)

pkg_check_modules(XCB REQUIRED xcb xcb-keysyms xcb-record xcb-xtest)
pkg_check_modules(X11 REQUIRED x11)
pkg_check_modules(WAYLAND_CLIENT REQUIRED wayland-client)

add_executable(dde-shortcut-manager
    src/main.cpp
    src/core/shortcutmanager.cpp
    src/core/shortcutmanager.h
    src/core/keybindingmanager.cpp
    src/core/keybindingmanager.h
    src/core/gesturemanager.cpp
    src/core/gesturemanager.h
    src/core/qkeysequenceconverter.cpp
    src/core/qkeysequenceconverter.h
    src/core/actionexecutor.cpp
    src/core/actionexecutor.h
    src/core/translationmanager.cpp
    src/core/translationmanager.h
    src/core/shortcutconfig.h
    src/config/configloader.cpp
    src/config/configloader.h
    src/backend/abstractkeyhandler.h
    src/backend/abstractgesturehandler.h
    src/backend/specialkeyhandler.cpp
    src/backend/specialkeyhandler.h
    src/backend/x11/x11keyhandler.cpp
    src/backend/x11/x11keyhandler.h
    src/backend/x11/x11helper.cpp
    src/backend/wayland/treelandshortcutwrapper.cpp
    src/backend/wayland/treelandshortcutwrapper.h
    src/backend/wayland/waylandkeyhandler.cpp
    src/backend/wayland/waylandkeyhandler.h
    src/backend/wayland/waylandgesturehandler.cpp
    src/backend/wayland/waylandgesturehandler.h
)

# Wayland Protocol Generation
qt6_generate_wayland_protocol_client_sources(
    dde-shortcut-manager
    FILES 
        ${TREELAND_PROTOCOLS_DATA_DIR}/treeland-shortcut-manager-v2.xml
        ${CMAKE_CURRENT_SOURCE_DIR}/src/3rdparty/kde-keystate.xml
)

target_sources(dde-shortcut-manager PRIVATE
    ${CMAKE_BINARY_DIR}/wayland-treeland-shortcut-manager-v2-protocol.c
    ${CMAKE_BINARY_DIR}/wayland-kde-keystate-protocol.c
)

target_link_libraries(dde-shortcut-manager PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::WaylandClient
    Dtk6::Core
    ${XCB_LIBRARIES}
    ${X11_LIBRARIES}
    ${WAYLAND_CLIENT_LIBRARIES}
)

target_include_directories(dde-shortcut-manager PRIVATE
    src
    ${XCB_INCLUDE_DIRS}
    ${X11_INCLUDE_DIRS}
    ${WAYLAND_CLIENT_INCLUDE_DIRS}
)

install(TARGETS dde-shortcut-manager DESTINATION bin)

# 安装 i18n 提取工具
install(PROGRAMS tools/extract_shortcuts_i18n.py 
        DESTINATION bin 
        RENAME extract_shortcuts_i18n)

# 安装 CMake 助手模块
install(FILES cmake/DdeShortcutI18n.cmake 
        DESTINATION lib/${CMAKE_LIBRARY_ARCHITECTURE}/cmake/DdeShortcutI18n
        RENAME DdeShortcutI18nConfig.cmake)

# i18n integration
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
include(cmake/DdeShortcutI18n.cmake)

set(I18N_LANGUAGES 
    "zh_CN" "zh_HK" "zh_TW" "en_US" "ast" "az" "bg" "bo" "ca" "cs" "da" 
    "de" "el" "es" "et" "eu" "fa" "fi" "fr" "gl" "he" "hi" "hr" "hu" 
    "hy" "id" "it" "ja" "ka" "kk" "ko" "ky" "lt" "lv" "ms" "nb" "ne" 
    "nl" "pa" "pl" "pt_BR" "pt" "ro" "ru" "sk" "sl" "sq" "sr" "sv" "th" 
    "tr" "ug" "uk" "vi"
)

dde_shortcut_add_translations(dde-shortcut-manager
    APP_ID "dde-shortcut-manager"
    CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/configs"
    LANGUAGES ${I18N_LANGUAGES}
)

# 获取所有子目录
file(GLOB CONFIG_SUBDIRS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/configs" "configs/org.deepin.dde.keybinding.shortcut.*")

# 为每个子目录安装其 JSON 配置文件
foreach(SUBDIR ${CONFIG_SUBDIRS})
    dtk_add_config_meta_files(
        APPID "org.deepin.dde.keybinding"
        BASE "${SUBDIR}"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/configs/${SUBDIR}/org.deepin.shortcut.json"
    )
endforeach()

# 安装主配置 ini 文件
install(FILES configs/org.deepin.dde.keybinding.ini 
        DESTINATION share/deepin/org.deepin.dde.keybinding)

# 添加工具子目录
add_subdirectory(tools)
