cmake_minimum_required(VERSION 3.11)
project(iron_grid_psp)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

add_executable(${PROJECT_NAME} src/main.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE ${SDL2_INCLUDE_DIRS})
target_link_directories(${PROJECT_NAME} PRIVATE ${SDL2_LIBRARY_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE
    SDL2main
    ${SDL2_LIBRARIES}
    GL
    pspvram
    pspvfpu
    pspdisplay
    pspgu
    pspge
    pspaudio
    pspctrl
    psphprm
    psppower
)

create_pbp_file(
    TARGET ${PROJECT_NAME}
    ICON_PATH NULL
    BACKGROUND_PATH NULL
    PREVIEW_PATH NULL
    TITLE "Embedded Levels"
    VERSION 01.00
)
