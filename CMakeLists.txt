cmake_minimum_required(VERSION 3.16)

# metadata.json is the single source of truth for the plugin id and version.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json" MODERNRECLOCK_METADATA)
string(REGEX MATCH "\"Id\"[ \t\r\n]*:[ \t\r\n]*\"([^\"]+)\"" _match "${MODERNRECLOCK_METADATA}")
set(MODERNRECLOCK_PLUGIN_ID "${CMAKE_MATCH_1}")
string(REGEX MATCH "\"Version\"[ \t\r\n]*:[ \t\r\n]*\"([^\"]+)\"" _match "${MODERNRECLOCK_METADATA}")
set(MODERNRECLOCK_VERSION "${CMAKE_MATCH_1}")

project(modernreclock VERSION ${MODERNRECLOCK_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Emit build/compile_commands.json so clangd/IDEs get real flags (Qt includes,
# defines, moc paths) instead of falling back to a bare `clang` invocation.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)

# Qt 6
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Qml Gui Quick Network DBus Concurrent)

# Zlib for CRC32 in zip archive
find_package(ZLIB REQUIRED)

# Fontconfig for font path resolution
find_package(PkgConfig REQUIRED)
pkg_check_modules(FONTCONFIG REQUIRED fontconfig)

# Plugin — keep default "lib" prefix so the .so is named libmodernreclock_backend.so
# which matches what qmldir expects (plugin <name> → lib<name>.so)
set(PLUGIN_NAME modernreclock_backend)

add_library(${PLUGIN_NAME} MODULE
    src/plugin.cpp
    src/timezonehelper.cpp
    src/wallpaperhelper.cpp
    src/wallpaperconfig.cpp
    src/logger.cpp
    src/thememanager.cpp
    src/previewrenderer.cpp
    src/mrtarchive.cpp
    src/fonthelper.cpp
    src/clockmodel.cpp
)
target_link_libraries(${PLUGIN_NAME} PRIVATE
    Qt6::Core
    Qt6::Qml
    Qt6::Gui
    Qt6::Quick
    Qt6::Network
    Qt6::DBus
    Qt6::Concurrent
    ${FONTCONFIG_LIBRARIES}
    ZLIB::ZLIB
)
target_include_directories(${PLUGIN_NAME} PRIVATE ${FONTCONFIG_INCLUDE_DIRS})
target_compile_definitions(${PLUGIN_NAME} PRIVATE MODERNRECLOCK_PLUGIN_ID="${MODERNRECLOCK_PLUGIN_ID}")

# Release mode: strip debug/info logs and qDebug noise at compile time
option(ENABLE_DEBUG_LOGS "Enable debug and info logs (default: OFF for release)" OFF)
if(NOT ENABLE_DEBUG_LOGS)
    target_compile_definitions(${PLUGIN_NAME} PRIVATE
        MODERNRECLOCK_RELEASE
        QT_NO_DEBUG_OUTPUT
        QT_NO_INFO_OUTPUT
    )
endif()

# Install plugin to KDE QML dir so plasma shell can find it
# KDE_INSTALL_QMLDIR may not resolve; use qt6 qml path as fallback
if(DEFINED KDE_INSTALL_QMLDIR AND NOT "${KDE_INSTALL_QMLDIR}" STREQUAL "")
    set(PLUGIN_INSTALL_DIR ${KDE_INSTALL_QMLDIR}/org/kde/plasma/private/modernreclock)
else()
    set(PLUGIN_INSTALL_DIR ${CMAKE_INSTALL_PREFIX}/lib64/qt6/qml/org/kde/plasma/private/modernreclock)
endif()

install(TARGETS ${PLUGIN_NAME}
    LIBRARY DESTINATION ${PLUGIN_INSTALL_DIR}
)

# Generate qmldir matching KDE convention (see containmentlayoutmanager, digitalclock, etc.)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/qmldir
    "module org.kde.plasma.private.modernreclock\n"
    "linktarget ${PLUGIN_NAME}\n"
    "optional plugin ${PLUGIN_NAME}\n"
    "classname ModernRecClockPlugin\n"
    "depends Qt6Core 6.4\n"
    "depends Qt6Qml 6.4\n"
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/qmldir
    DESTINATION ${PLUGIN_INSTALL_DIR}
)

# Unit tests for the pure logic (zip reader, clock formatting). The plugin is a
# MODULE library, so each test compiles the sources it needs instead of linking
# against it. Off by default: the widget build only needs the .so.
option(MODERNRECLOCK_BUILD_TESTS "Build and register the C++ unit tests" OFF)
if(MODERNRECLOCK_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)

    add_executable(tst_mrtarchive tests/tst_mrtarchive.cpp src/mrtarchive.cpp)
    target_include_directories(tst_mrtarchive PRIVATE src)
    target_link_libraries(tst_mrtarchive PRIVATE Qt6::Core Qt6::Test ZLIB::ZLIB)
    add_test(NAME mrtarchive COMMAND tst_mrtarchive)

    add_executable(tst_clockmodel tests/tst_clockmodel.cpp src/clockmodel.cpp)
    target_include_directories(tst_clockmodel PRIVATE src)
    target_link_libraries(tst_clockmodel PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME clockmodel COMMAND tst_clockmodel)

    add_executable(tst_thememanager tests/tst_thememanager.cpp
        src/thememanager.cpp src/mrtarchive.cpp src/logger.cpp src/previewrenderer.cpp)
    target_include_directories(tst_thememanager PRIVATE src ${FONTCONFIG_INCLUDE_DIRS})
    target_compile_definitions(tst_thememanager PRIVATE
        MODERNRECLOCK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        MODERNRECLOCK_PLUGIN_ID="${MODERNRECLOCK_PLUGIN_ID}")
    target_link_libraries(tst_thememanager PRIVATE
        Qt6::Gui Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Test
        ${FONTCONFIG_LIBRARIES} ZLIB::ZLIB)
    add_test(NAME thememanager COMMAND tst_thememanager)

    # The QML singleton lifetime test registers the backend the way the plugin
    # does, so it needs every source the plugin ships.
    add_executable(tst_qmlsingleton tests/tst_qmlsingleton.cpp
        src/timezonehelper.cpp src/wallpaperhelper.cpp src/wallpaperconfig.cpp
        src/logger.cpp src/thememanager.cpp src/previewrenderer.cpp
        src/mrtarchive.cpp src/fonthelper.cpp src/clockmodel.cpp)
    target_include_directories(tst_qmlsingleton PRIVATE src ${FONTCONFIG_INCLUDE_DIRS})
    target_compile_definitions(tst_qmlsingleton PRIVATE
        MODERNRECLOCK_PLUGIN_ID="${MODERNRECLOCK_PLUGIN_ID}")
    target_link_libraries(tst_qmlsingleton PRIVATE
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::DBus Qt6::Concurrent Qt6::Test
        ${FONTCONFIG_LIBRARIES} ZLIB::ZLIB)
    add_test(NAME qmlsingleton COMMAND tst_qmlsingleton)
endif()

# Precompile plasmoid QML to bytecode (.qmlc) so the QML engine skips parsing
# on first load. Outputs are written next to the sources in contents/ui/ —
# the install scripts / kpackagetool6 ship them alongside the .qml files.
find_program(QMLCACHEGEN_EXECUTABLE qmlcachegen)
if(QMLCACHEGEN_EXECUTABLE)
    file(GLOB MODERNRECLOCK_QML_FILES ${CMAKE_CURRENT_SOURCE_DIR}/contents/ui/*.qml)
    set(QMLC_OUTPUTS "")
    foreach(qml_file ${MODERNRECLOCK_QML_FILES})
        get_filename_component(qml_name ${qml_file} NAME_WE)
        set(qmlc_file ${CMAKE_CURRENT_SOURCE_DIR}/contents/ui/${qml_name}.qmlc)
        list(APPEND QMLC_OUTPUTS ${qmlc_file})
        add_custom_command(
            OUTPUT ${qmlc_file}
            COMMAND ${QMLCACHEGEN_EXECUTABLE} ${qml_file} -o ${qmlc_file}
            DEPENDS ${qml_file}
            COMMENT "Precompiling QML: ${qml_name}.qml"
            VERBATIM
        )
    endforeach()
    add_custom_target(qmlcache ALL DEPENDS ${QMLC_OUTPUTS})
else()
    message(STATUS "qmlcachegen not found — skipping QML precompilation")
endif()