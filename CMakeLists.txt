# CMakeLists.txt

cmake_minimum_required(VERSION 3.23)
project(Astraeus LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Network Qml Quick)
find_package(LayerShellQt REQUIRED)
qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

set(PROJECT_SOURCES
    src/main.cpp
)

add_executable(astra ${PROJECT_SOURCES})
target_include_directories(astra PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/shell"
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(astra
    URI Astraeus
    SOURCES
        src/shell/LayerShell.hpp
        src/shell/LayerShell.cpp
        src/shell/Hyprland.hpp
        src/shell/Hyprland.cpp
    QML_FILES
        qml/Shell.qml
        qml/Theme.qml
        qml/Bar/Bar.qml
        qml/Bar/Clock.qml
        qml/Bar/Workspaces.qml
)

target_link_libraries(astra PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    LayerShellQt::Interface
)

