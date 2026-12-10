cmake_minimum_required(VERSION 3.14)
project(TrakCraft VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.1
)
FetchContent_MakeAvailable(glm)

set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/include/imgui")

set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_glfw.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
)

add_executable(TrakCraft
    src/main.cpp
    src/glad.c
    src/chunk.cpp
    src/block.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(TrakCraft PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${CMAKE_SOURCE_DIR}/include/stb
    ${CMAKE_SOURCE_DIR}/src
    "$ENV{HOME}/libs/glm"
)

add_custom_command(TARGET TrakCraft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:TrakCraft>/shaders)

add_custom_command(TARGET TrakCraft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:TrakCraft>/assets)

if(WIN32)
    set(GLFW_WIN64_DIR "$ENV{HOME}/libs/glfw-win64" CACHE PATH "Path to extracted Windows 64-bit GLFW")
    target_include_directories(TrakCraft PRIVATE "${GLFW_WIN64_DIR}/include")
    target_link_libraries(TrakCraft PRIVATE
        "${GLFW_WIN64_DIR}/lib-mingw-w64/libglfw3dll.a"
        opengl32
        gdi32
        FastNoise2
        glm::glm
    )
else()
    find_package(glfw3 REQUIRED)
    find_package(OpenGL REQUIRED)
    target_link_libraries(TrakCraft PRIVATE glfw OpenGL::GL FastNoise2 glm::glm)
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()