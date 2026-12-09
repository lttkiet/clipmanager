cmake_minimum_required(VERSION 3.21)
project(clipmanager VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(CLIPMANAGER_ENABLE_TESTS "Build the headless unit tests" ON)
option(CLIPMANAGER_ENABLE_PASTE_SIM "Build simulated ClipboardModel paste support (Ctrl+V synthesis)" ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Sql Svg)

qt_standard_project_setup()

set(CLIPMANAGER_COMMON_SOURCES
    src/db/Item.cpp
    src/db/Database.cpp
    src/format/TextFormatDetector.cpp
)

set(CLIPMANAGER_APP_SOURCES
    ${CLIPMANAGER_COMMON_SOURCES}
    src/main.cpp
    src/app/ClipboardMonitor.cpp
    src/app/TrayController.cpp
    src/app/HotkeyManager.cpp
    src/app/HotkeyParser.cpp
    src/ui/HistoryWindow.cpp
    src/ui/HistoryModel.cpp
    src/ui/HistoryDelegate.cpp
    src/ui/SettingsDialog.cpp
    src/util/KeySender.cpp
    src/util/AutoStart.cpp
    src/util/AppPaths.cpp
    src/util/NativeKeyMapping.cpp
    resources/resources.qrc
)

set(CLIPMANAGER_APP_HEADERS
    src/db/Item.h
    src/format/TextFormatDetector.h
    src/app/ClipboardMonitor.h
    src/app/TrayController.h
    src/app/HotkeyManager.h
    src/app/HotkeyParser.h
    src/ui/HistoryWindow.h
    src/ui/HistoryModel.h
    src/ui/HistoryDelegate.h
    src/ui/SettingsDialog.h
    src/util/KeySender.h
    src/util/AutoStart.h
    src/util/AppPaths.h
    src/util/NativeKeyMapping.h
)

qt_add_executable(clipmanager WIN32 ${CLIPMANAGER_APP_SOURCES})
target_link_libraries(clipmanager PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Svg)

include(GNUInstallDirs)
install(TARGETS clipmanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/icon.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME clipmanager.svg)
install(FILES resources/clipmanager.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(WIN32)
    target_link_libraries(clipmanager PRIVATE user32 shell32)
    target_compile_definitions(clipmanager PRIVATE _WIN32_WINNT=0x0601 NOMINMAX)
elseif(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    find_package(X11 REQUIRED)
    target_link_libraries(clipmanager PRIVATE ${X11_LIBRARIES})
    # conda toolchains don't search the host /usr/include for X11 headers
    target_include_directories(clipmanager PRIVATE ${X11_INCLUDE_DIR})
    if(CLIPMANAGER_ENABLE_PASTE_SIM)
        find_path(XTST_INCLUDE_DIR X11/extensions/XTest.h
                  PATHS /usr/include /usr/local/include NO_CMAKE_FIND_ROOT_PATH)
        find_library(XTST_LIBRARY NAMES Xtst
                     PATHS /usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}
                           /usr/lib/${CMAKE_SYSTEM_PROCESSOR}-linux-gnu
                           /usr/lib /usr/lib64
                     NO_CMAKE_FIND_ROOT_PATH)
        if(XTST_INCLUDE_DIR AND XTST_LIBRARY)
            target_compile_options(clipmanager PRIVATE "-I${XTST_INCLUDE_DIR}")
            target_link_libraries(clipmanager PRIVATE ${XTST_LIBRARY})
        else()
            message(WARNING "XTEST not found - paste simulation disabled")
            target_compile_definitions(clipmanager PRIVATE CLIPMANAGER_NO_PASTE_SIM=1)
        endif()
    else()
        target_compile_definitions(clipmanager PRIVATE CLIPMANAGER_NO_PASTE_SIM=1)
    endif()
    target_compile_definitions(clipmanager PRIVATE CLIPMANAGER_X11=1)
endif()

if(CLIPMANAGER_ENABLE_TESTS)
    enable_testing()
    add_executable(clipmanager_tests
        ${CLIPMANAGER_COMMON_SOURCES}
        src/app/ClipboardMonitor.cpp
        tests/test_main.cpp tests/test_database.cpp tests/test_format.cpp tests/test_monitor.cpp)
    target_include_directories(clipmanager_tests PRIVATE src)
    target_link_libraries(clipmanager_tests PRIVATE Qt6::Core Qt6::Gui Qt6::Sql)
    if(WIN32)
        target_link_libraries(clipmanager_tests PRIVATE user32)
    endif()
    add_executable(clipmanager_history_tests
        ${CLIPMANAGER_COMMON_SOURCES}
        src/ui/HistoryWindow.cpp src/ui/HistoryModel.cpp src/ui/HistoryDelegate.cpp
        src/ui/SettingsDialog.cpp src/app/HotkeyParser.cpp tests/test_history.cpp)
    target_include_directories(clipmanager_history_tests PRIVATE src)
    target_link_libraries(clipmanager_history_tests PRIVATE Qt6::Widgets Qt6::Sql)
    add_test(NAME clipmanager_history_tests COMMAND clipmanager_history_tests)
    set_tests_properties(clipmanager_history_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    if(UNIX AND NOT APPLE AND CLIPMANAGER_ENABLE_PASTE_SIM AND XTST_INCLUDE_DIR AND XTST_LIBRARY)
        add_executable(clipmanager_x11_tests
            src/app/HotkeyManager.cpp src/app/HotkeyParser.cpp
            src/util/KeySender.cpp src/util/NativeKeyMapping.cpp tests/test_x11.cpp)
        target_include_directories(clipmanager_x11_tests PRIVATE src ${X11_INCLUDE_DIR} ${XTST_INCLUDE_DIR})
        target_compile_definitions(clipmanager_x11_tests PRIVATE CLIPMANAGER_X11=1)
        target_link_libraries(clipmanager_x11_tests PRIVATE Qt6::Widgets ${X11_LIBRARIES} ${XTST_LIBRARY})
        find_package(Python3 QUIET COMPONENTS Interpreter)
        find_program(XVFB_EXECUTABLE Xvfb)
        if(Python3_Interpreter_FOUND AND XVFB_EXECUTABLE)
            add_test(NAME clipmanager_x11_tests COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_x11.py ${XVFB_EXECUTABLE}
                $<TARGET_FILE:clipmanager_x11_tests>)
            set_tests_properties(clipmanager_x11_tests PROPERTIES TIMEOUT 30)
        endif()
    endif()

    add_test(NAME clipmanager_tests COMMAND clipmanager_tests)
    set_tests_properties(clipmanager_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

set(CPACK_PACKAGE_NAME "clipmanager")
set(CPACK_PACKAGE_VENDOR "ClipManager")
set(CPACK_PACKAGE_CONTACT "ClipManager maintainers")
if(NOT DEFINED CPACK_PACKAGE_VERSION)
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
endif()
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
include(CPack)
