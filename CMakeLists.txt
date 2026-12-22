cmake_minimum_required(VERSION 3.11)
project(iron_grid_psp)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE
    SDL2main
    SDL2-static
    pspdisplay
    pspgu
    pspge
    pspaudio
    pspctrl
    psppower
)

create_pbp_file(
    TARGET ${PROJECT_NAME}
    ICON_PATH NULL
    BACKGROUND_PATH NULL
    PREVIEW_PATH NULL
    TITLE "Iron Grid"
    VERSION 01.00
)
