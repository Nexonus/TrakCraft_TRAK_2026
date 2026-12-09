cmake_minimum_required(VERSION 3.14)
project(TrakCraft VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3 REQUIRED)
find_package(OpenGL REQUIRED)

# FastNoise2 for terrain generation:
include(FetchContent)
set(FASTNOISE2_NOISETOOL OFF CACHE BOOL "" FORCE)
set(FASTNOISE2_TESTS     OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    FastNoise2
    GIT_REPOSITORY https://github.com/Auburn/FastNoise2.git
    GIT_TAG        v1.1.1
)
FetchContent_MakeAvailable(FastNoise2)

add_executable(TrakCraft
    src/main.cpp
    src/glad.c
    src/chunk.cpp
)

target_link_libraries(TrakCraft PRIVATE glfw OpenGL::GL FastNoise2)
target_include_directories(TrakCraft PRIVATE include)

add_custom_command(TARGET TrakCraft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:TrakCraft>/shaders)

add_custom_command(TARGET TrakCraft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:TrakCraft>/assets)
        
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()