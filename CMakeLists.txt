cmake_minimum_required(VERSION 3.16)

project(MeshCache VERSION 0.1.0 LANGUAGES CXX)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)

add_executable(mesh-cache
    src/main.cpp
)

target_compile_features(mesh-cache PRIVATE cxx_std_17)
target_compile_definitions(mesh-cache PRIVATE MESH_CACHE_VERSION="${PROJECT_VERSION}")
target_link_libraries(mesh-cache PRIVATE OpenSSL::Crypto)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mesh-cache PRIVATE -Wall -Wextra -Wpedantic)
endif()
