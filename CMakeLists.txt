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

find_package(Qt6 6.5 REQUIRED COMPONENTS Core DBus Gui Network Qml Quick)
find_package(KF6NetworkManagerQt REQUIRED)
find_package(LayerShellQt REQUIRED)

# toml++, Use a system install if there is one, otherwise fetch it at configure time.
find_package(tomlplusplus 3.5.1 QUIET)
if(NOT tomlplusplus_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        tomlplusplus
        GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
        GIT_TAG        v3.5.3
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(tomlplusplus)
endif()

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

# Version header generated from git (see cmake/GenerateVersionHeader.cmake)
set(ASTRA_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(ASTRA_VERSION_HEADER "${ASTRA_GENERATED_DIR}/Version.hpp")
set(ASTRA_VERSION_ARGS
    -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DOUTPUT_FILE=${ASTRA_VERSION_HEADER}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateVersionHeader.cmake
)

# Generate once at configure time so the header exists for IDEs and clangd.
file(MAKE_DIRECTORY ${ASTRA_GENERATED_DIR})
execute_process(COMMAND ${CMAKE_COMMAND} ${ASTRA_VERSION_ARGS})

# Regenerate on every build. The script only rewrites the file when it changed.
add_custom_target(astra_version
    COMMAND ${CMAKE_COMMAND} ${ASTRA_VERSION_ARGS}
    BYPRODUCTS ${ASTRA_VERSION_HEADER}
    COMMENT "Generating version header from git"
    VERBATIM
)

# Everything except main.cpp goes into astra_lib, so the tests can link against it.
set(PROJECT_SOURCES
    src/cli/Args.cpp
    src/cli/ConfigCommand.cpp
    src/cli/PopupCommand.cpp
    src/compositor/CompositorFactory.cpp
    src/compositor/NullCompositor.hpp
    src/compositor/Hyprland.cpp
    src/core/Log.cpp
)

qt_add_library(astra_lib STATIC ${PROJECT_SOURCES})
add_dependencies(astra_lib astra_version)
target_include_directories(astra_lib PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/compositor"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ipc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/shell"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/system"
    "${ASTRA_GENERATED_DIR}"
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(astra_lib
    URI Astraeus
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Astraeus
    SOURCES
        src/core/Config.hpp
        src/core/Config.cpp
        src/compositor/Compositor.hpp
        src/compositor/Compositor.cpp
        src/ipc/Ipc.hpp
        src/ipc/Ipc.cpp
        src/shell/LayerShell.hpp
        src/shell/LayerShell.cpp
        src/system/AppLibrary.hpp
        src/system/AppLibrary.cpp
        src/system/Audio.hpp
        src/system/Audio.cpp
        src/system/Battery.hpp
        src/system/Battery.cpp
        src/system/Brightness.hpp
        src/system/Brightness.cpp
        src/system/Network.hpp
        src/system/Network.cpp
        src/system/Notifications.hpp
        src/system/Notifications.cpp
        src/system/PowerActions.hpp
        src/system/PowerActions.cpp
    QML_FILES
        qml/Shell.qml
        qml/Theme.qml
        qml/Bar/Bar.qml
        qml/Bar/Battery/BatteryWidget.qml
        qml/Bar/Battery/BatteryPopup.qml
        qml/Bar/Brightness/BrightnessWidget.qml
        qml/Bar/Brightness/BrightnessPopup.qml
        qml/Bar/Clock/Clock.qml
        qml/Bar/Network/NetworkWidget.qml
        qml/Bar/Network/NetworkPopup.qml
        qml/Bar/Notifications/NotificationCard.qml
        qml/Bar/Notifications/NotificationPopup.qml
        qml/Bar/Notifications/NotificationToasts.qml
        qml/Bar/Notifications/NotificationWidget.qml
        qml/Bar/Power/PowerWidget.qml
        qml/Bar/Power/PowerPopup.qml
        qml/Bar/Volume/Volume.qml
        qml/Bar/Volume/VolumePopup.qml
        qml/Bar/Workspaces/Workspaces.qml
        qml/Launcher/AppLauncher.qml
        qml/Components/BarPopup.qml
        qml/Components/BarWidget.qml
        qml/Components/HorizontalSlider.qml
        qml/Components/Buttons/ToggleButton.qml
)

target_link_libraries(astra_lib PUBLIC
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    KF6::NetworkManagerQt
    LayerShellQt::Interface
    tomlplusplus::tomlplusplus
)

qt_add_executable(astra src/main.cpp)
add_dependencies(astra astra_version)
# The plugin target carries the QML type registration and the embedded .qml files.
target_link_libraries(astra PRIVATE astra_lib astra_libplugin)

# Install layout. The QML module is static and embedded in the binary.
include(GNUInstallDirs)
install(TARGETS astra RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/astraeus)

include(CTest) # defines BUILD_TESTING, ON by default
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
