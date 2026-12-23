cmake_minimum_required(VERSION 3.16)
project(af_schema_compiler LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/FetchNlohmannJson.cmake)

# Engine-agnostic schema model.
add_library(af_schema_model STATIC src/model/schema_model.cpp)
target_include_directories(af_schema_model PUBLIC src)
target_link_libraries(af_schema_model PUBLIC nlohmann_json::nlohmann_json)

# Unreal emitter and the command-line flow.
add_library(af_emit_unreal STATIC src/emit_unreal/unreal_emitter.cpp src/app/compiler_app.cpp)
target_link_libraries(af_emit_unreal PUBLIC af_schema_model)

add_executable(af-schema-compiler src/main.cpp)
target_link_libraries(af-schema-compiler PRIVATE af_emit_unreal)

if(MSVC)
    target_compile_options(af_schema_model PRIVATE /W4)
    target_compile_options(af_emit_unreal PRIVATE /W4)
else()
    target_compile_options(af_schema_model PRIVATE -Wall -Wextra)
    target_compile_options(af_emit_unreal PRIVATE -Wall -Wextra)
endif()

option(AF_SCHEMA_COMPILER_TESTS "Build generator tests" ON)
if(AF_SCHEMA_COMPILER_TESTS)
    enable_testing()
    add_executable(af-schema-compiler-tests tests/generator_tests.cpp)
    target_link_libraries(af-schema-compiler-tests PRIVATE af_emit_unreal)
    if(MSVC)
        target_compile_options(af-schema-compiler-tests PRIVATE /W4)
    else()
        target_compile_options(af-schema-compiler-tests PRIVATE -Wall -Wextra)
    endif()
    get_filename_component(AF_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
    add_test(NAME af-schema-compiler-tests COMMAND af-schema-compiler-tests "${AF_REPO_ROOT}")
endif()
