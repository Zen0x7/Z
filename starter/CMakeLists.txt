cmake_minimum_required(VERSION 3.16)
project(zlang_starter LANGUAGES C)

if(NOT ZLANG_EXECUTABLE)
    find_program(ZLANG_EXECUTABLE NAMES zlang REQUIRED)
endif()

add_custom_target(zlang_app ALL
    COMMAND "${ZLANG_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/app/app.zlang"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Compiling Zlang starter"
    VERBATIM
    SOURCES
        app/app.zlang
        app/math.zlang
        mathutil/bridge/api.zlang
        mathutil/bridge/mathutil.c
        bootstrap/bootstrap.h
        bootstrap/bootstrap.c
        zlang.yaml
)

file(GLOB_RECURSE ZLANG_RUNTIME_HEADERS CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/build/include/zlang/*.h")

add_library(zlang_starter_ide INTERFACE)
target_include_directories(zlang_starter_ide INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/build/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/mathutil/bridge")
target_sources(zlang_starter_ide INTERFACE
    ${ZLANG_RUNTIME_HEADERS}
    "${CMAKE_CURRENT_SOURCE_DIR}/app/app.zlang"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/math.zlang"
    "${CMAKE_CURRENT_SOURCE_DIR}/mathutil/api.zlang"
    "${CMAKE_CURRENT_SOURCE_DIR}/bootstrap/bootstrap.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/bootstrap/bootstrap.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mathutil/bridge/mathutil.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/mathutil/bridge/mathutil.c")
