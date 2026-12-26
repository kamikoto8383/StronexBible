cmake_minimum_required(VERSION 3.16)
project(StronexBible VERSION 1.9.139 LANGUAGES CXX)
# Executable binary remains "bibleapp" for deb path compatibility (/usr/share/bibleapp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Sql Multimedia)

set(SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/TitleBar.cpp
    src/Module.cpp
    src/ModuleManager.cpp
    src/Converter.cpp
    src/BibleView.cpp
    src/AudioPlayer.cpp
    src/ModuleManagerDialog.cpp
    src/SearchDialog.cpp
    src/Theme.cpp
    src/TouchpadScroll.cpp
)

set(HEADERS
    src/MainWindow.h
    src/TitleBar.h
    src/Module.h
    src/ModuleManager.h
    src/Converter.h
    src/BibleView.h
    src/AudioPlayer.h
    src/ModuleManagerDialog.h
    src/SearchDialog.h
    src/Theme.h
    src/TouchpadScroll.h
)

qt6_add_resources(BIBLEAPP_RES resources/icons.qrc)
add_executable(bibleapp ${SOURCES} ${HEADERS} ${BIBLEAPP_RES})

target_link_libraries(bibleapp
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::PrintSupport
    Qt6::Sql
    Qt6::Multimedia
)

install(TARGETS bibleapp DESTINATION bin)
