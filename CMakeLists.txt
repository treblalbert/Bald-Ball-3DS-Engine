cmake_minimum_required(VERSION 3.20)

project(ThreeDSEngine VERSION 0.1.0 LANGUAGES CXX)

option(THREEDS_BUILD_DEMO "Build the sample application" ON)
option(THREEDS_BUILD_TESTS "Build unit tests" ON)
option(THREEDS_PACKAGE_3DSX "Package 3DS executables as .3dsx files when targeting 3DS" ON)

include(cmake/ThreeDSHomebrew.cmake OPTIONAL)

add_library(three_ds_engine
    src/core/Application.cpp
    src/core/Logger.cpp
    src/platform/Platform.cpp
)

add_library(ThreeDSEngine::three_ds_engine ALIAS three_ds_engine)

target_include_directories(three_ds_engine
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(three_ds_engine PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(three_ds_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(three_ds_engine PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

if(THREEDS_TARGET_3DS)
    target_compile_definitions(three_ds_engine PUBLIC __3DS__)
    target_link_libraries(three_ds_engine PUBLIC citro2d citro3d ctru m)
endif()

if(THREEDS_BUILD_DEMO)
    add_executable(BaldBaller3D examples/hello_3ds/main.cpp)
    target_link_libraries(BaldBaller3D PRIVATE ThreeDSEngine::three_ds_engine)
    if(THREEDS_TARGET_3DS)
        threeds_compile_pica_shader(BaldBaller3D examples/hello_3ds/shaders/terrain.v.pica terrain_vshader)
    endif()
    if(THREEDS_TARGET_3DS AND THREEDS_PACKAGE_3DSX)
        threeds_add_3dsx(BaldBaller3D
            NAME "BaldBaller3D"
            DESCRIPTION "prototype v0.1"
            AUTHOR "ThreeDSEngine"
            ROMFS "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        )
    endif()
endif()

if(THREEDS_BUILD_TESTS AND NOT THREEDS_TARGET_3DS)
    enable_testing()
    add_executable(engine_tests tests/EngineTests.cpp)
    target_link_libraries(engine_tests PRIVATE ThreeDSEngine::three_ds_engine)
    add_test(NAME engine_tests COMMAND engine_tests)
endif()
