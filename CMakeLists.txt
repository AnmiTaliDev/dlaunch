cmake_minimum_required(VERSION 3.20)

project(dlaunch VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)

find_package(SDL3 3.2 REQUIRED CONFIG COMPONENTS SDL3)
find_package(SDL3_ttf 3.2 REQUIRED CONFIG)

add_executable(dlaunch
    src/main.c
    src/app.c
    src/util.c
    src/ini.c
    src/wad.c
    src/ports.c
    src/config.c
    src/profile.c
    src/library.c
    src/records.c
    src/launch.c
    src/dialogs.c
    src/font.c
    src/ui.c
    src/titlebar.c
    src/icon.c
    src/view_launch.c
    src/view_library.c
    src/view_ports.c
    src/view_demos.c
    src/view_settings.c
    src/notices.c
)

target_compile_definitions(dlaunch PRIVATE
    DLAUNCH_VERSION="${PROJECT_VERSION}"
    DLAUNCH_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}/dlaunch"
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dlaunch PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wno-unused-parameter)
endif()

target_link_libraries(dlaunch PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)

install(TARGETS dlaunch RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY assets/fonts/ DESTINATION ${CMAKE_INSTALL_DATADIR}/dlaunch/fonts)
install(DIRECTORY assets/licenses/ DESTINATION ${CMAKE_INSTALL_DATADIR}/dlaunch/licenses)
install(FILES data/dlaunch.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/dlaunch.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
