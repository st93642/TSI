cmake_minimum_required(VERSION 3.21)

project(individualProject LANGUAGES C CXX)

if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(core STATIC
    src/core/library.cpp
    src/core/textUtils.cpp
    src/core/fileStorage.cpp
    src/core/dataTypes.h
    src/core/library.h
    src/core/textUtils.h
    src/core/fileStorage.h
)
target_include_directories(core PUBLIC src/core)

if(MSVC)
    set(PROJECT_WARNING_FLAGS /W4)
else()
    set(PROJECT_WARNING_FLAGS -Wall -Wextra -Wpedantic)
endif()
target_compile_options(core PRIVATE ${PROJECT_WARNING_FLAGS})

option(USE_VENDORED_GLFW "Build the bundled GLFW 3.4 even if a system GLFW is found" OFF)
if(NOT WIN32 AND NOT USE_VENDORED_GLFW)
    find_package(glfw3 3.3 QUIET)
endif()
if(NOT glfw3_FOUND)
    set(BUILD_SHARED_LIBS OFF)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
endif()
set(OpenGL_GL_PREFERENCE GLVND)
find_package(OpenGL REQUIRED)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    ${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp
)
target_include_directories(imgui SYSTEM PUBLIC
    ${IMGUI_DIR} ${IMGUI_DIR}/backends ${IMGUI_DIR}/misc/cpp)
if(MSVC)
    target_compile_options(imgui PRIVATE /W0)
else()
    target_compile_options(imgui PRIVATE -w)
endif()
target_link_libraries(imgui PUBLIC glfw OpenGL::GL ${CMAKE_DL_LIBS})

add_executable(individualProjectGui
    src/gui/guiMain.cpp
    src/gui/guiRecords.cpp
    src/gui/guiApp.h
)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT individualProjectGui)
set_property(TARGET individualProjectGui PROPERTY
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_property(TARGET individualProjectGui PROPERTY
    VS_DEBUGGER_COMMAND_ARGUMENTS "data_demo")
target_include_directories(individualProjectGui PRIVATE src/gui)
target_link_libraries(individualProjectGui PRIVATE core imgui)
target_compile_options(individualProjectGui PRIVATE ${PROJECT_WARNING_FLAGS})
if(MINGW)
    target_link_options(individualProjectGui PRIVATE -static)
endif()

file(GLOB_RECURSE FORMAT_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/*.c
    ${CMAKE_SOURCE_DIR}/src/*.cpp
    ${CMAKE_SOURCE_DIR}/src/*.h)
find_program(CLANG_FORMAT_TOOL NAMES clang-format-18 clang-format)
if(CLANG_FORMAT_TOOL)
    add_custom_target(format-check
        COMMAND ${CLANG_FORMAT_TOOL} --dry-run -Werror --style=file ${FORMAT_SOURCES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "clang-format dry run"
        VERBATIM)
else()
    add_custom_target(format-check
        COMMAND ${CMAKE_COMMAND} -E echo "clang-format-18 or clang-format was not found"
        COMMAND ${CMAKE_COMMAND} -E false
        COMMENT "clang-format is missing")
endif()
