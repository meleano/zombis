cmake_minimum_required(VERSION 3.22.1)
project(hordaszombis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(hordaszombis SHARED
    jni_bridge.cpp
    math3d.h
    types.h
    spatial_grid.h
    mesh_builder.h
    mesh_builder.cpp
    shader_program.h
    shader_program.cpp
    audio_engine.h
    audio_engine.cpp
    game_engine.h
    game_engine.cpp
    renderer.h
    renderer.cpp
)

target_include_directories(hordaszombis PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

find_library(log-lib log)
find_library(gles3-lib GLESv3)
find_library(aaudio-lib aaudio)

target_link_libraries(hordaszombis
    ${gles3-lib}
    ${aaudio-lib}
    ${log-lib}
    android
)
