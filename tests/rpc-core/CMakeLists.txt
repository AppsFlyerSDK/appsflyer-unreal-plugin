cmake_minimum_required(VERSION 3.20)
project(af_rpc_core_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(AF_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(AF_PRIVATE "${AF_REPO_ROOT}/AppsFlyerSDK/Source/AppsFlyerSDK/Private")

include("${AF_REPO_ROOT}/tools/cmake/FetchNlohmannJson.cmake")
find_package(Threads REQUIRED)

# T-CORE-28: the core and the generated method table build with no Unreal include paths.
set(AF_RPC_CORE_SOURCES
    "${AF_PRIVATE}/RpcCore/RpcClient.cpp"
    "${AF_PRIVATE}/RpcCore/RpcDeepLink.cpp"
    "${AF_PRIVATE}/RpcCore/RpcJson.cpp"
    "${AF_PRIVATE}/RpcCore/RpcSerialWorker.cpp"
    "${AF_PRIVATE}/RpcCore/RpcTask.cpp"
    "${AF_PRIVATE}/Generated/AppsFlyerRpcMethods.cpp")

set(AF_WARNINGS -Wall -Wextra -Wshadow -Werror)

add_library(af_rpc_core STATIC ${AF_RPC_CORE_SOURCES})
target_include_directories(af_rpc_core PUBLIC "${AF_PRIVATE}")
target_compile_options(af_rpc_core PRIVATE ${AF_WARNINGS})
target_link_libraries(af_rpc_core PUBLIC Threads::Threads)

# Unreal may build without exceptions; the core must compile that way too.
add_library(af_rpc_core_noexceptions OBJECT ${AF_RPC_CORE_SOURCES})
target_include_directories(af_rpc_core_noexceptions PRIVATE "${AF_PRIVATE}")
target_compile_options(af_rpc_core_noexceptions PRIVATE ${AF_WARNINGS} -fno-exceptions)

file(STRINGS "${AF_REPO_ROOT}/schema/rpc-schema.version" AF_PINNED_SCHEMA_VERSION LIMIT_COUNT 1)
string(STRIP "${AF_PINNED_SCHEMA_VERSION}" AF_PINNED_SCHEMA_VERSION)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AF_REPO_ROOT}/schema/rpc-schema.version")

add_executable(af-rpc-core-tests
    rpc_core_tests.cpp
    support/test_support.cpp)
target_include_directories(af-rpc-core-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(af-rpc-core-tests PRIVATE AF_PINNED_SCHEMA_VERSION="${AF_PINNED_SCHEMA_VERSION}")
target_compile_options(af-rpc-core-tests PRIVATE -Wall -Wextra)
target_link_libraries(af-rpc-core-tests PRIVATE af_rpc_core nlohmann_json::nlohmann_json)
add_dependencies(af-rpc-core-tests af_rpc_core_noexceptions)

enable_testing()
add_test(NAME af-rpc-core-tests COMMAND af-rpc-core-tests)
