cmake_minimum_required(VERSION 3.16)
project(MeshCache VERSION 1.0.0 LANGUAGES CXX)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(Threads REQUIRED)

add_library(mesh_core src/cache.cpp src/network.cpp)
target_include_directories(mesh_core PUBLIC include)
target_compile_features(mesh_core PUBLIC cxx_std_17)
target_link_libraries(mesh_core PUBLIC OpenSSL::Crypto Threads::Threads)

add_executable(mesh-cache src/main.cpp)
target_link_libraries(mesh-cache PRIVATE mesh_core)
target_compile_definitions(mesh-cache PRIVATE MESH_CACHE_VERSION="${PROJECT_VERSION}")

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mesh_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(mesh-cache PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME mesh-integration
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.py"
                    "$<TARGET_FILE:mesh-cache>")
        set_tests_properties(mesh-integration PROPERTIES TIMEOUT 90)
    endif()
endif()
