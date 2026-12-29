cmake_minimum_required(VERSION 3.14)
project(TrakCraft VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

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

if(NOT WIN32)
    find_package(glfw3 3.3 QUIET)
endif()

set(GLFW_FETCHED OFF)
if(NOT glfw3_FOUND)
    set(GLFW_FETCHED ON)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
    )
    set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
    if(WIN32)
        set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
    endif()
    FetchContent_MakeAvailable(glfw)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
endif()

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
    src/chunk_generation.cpp
    src/block.cpp
    src/hotbar.cpp
    src/write_npy.cpp
    ${IMGUI_SOURCES}
)

find_package(Threads REQUIRED)
target_link_libraries(TrakCraft PRIVATE Threads::Threads)

target_include_directories(TrakCraft PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${CMAKE_SOURCE_DIR}/include/stb
    ${CMAKE_SOURCE_DIR}/src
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
    target_link_libraries(TrakCraft PRIVATE glfw opengl32 gdi32 FastNoise2 glm::glm)
    # Bundle the compiler runtime, keep GLFW as a DLL
    target_link_options(TrakCraft PRIVATE -static-libgcc -static-libstdc++)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(TrakCraft PRIVATE glfw OpenGL::GL FastNoise2 glm::glm)
endif()

if(GLFW_FETCHED AND WIN32)
    add_custom_command(TARGET TrakCraft POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:glfw> $<TARGET_FILE_DIR:TrakCraft>)
endif()
