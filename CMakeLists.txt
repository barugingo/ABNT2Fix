cmake_minimum_required(VERSION 3.21)
project(ABNT2Fix VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED ENV{COMMONLIB_SSE_FOLDER})
  message(FATAL_ERROR "Set COMMONLIB_SSE_FOLDER to your CommonLibSSE-NG folder")
endif()

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
add_subdirectory("$ENV{COMMONLIB_SSE_FOLDER}" CommonLibSSE EXCLUDE_FROM_ALL)
include("$ENV{COMMONLIB_SSE_FOLDER}/cmake/CommonLibSSE.cmake")

add_commonlibsse_plugin(${PROJECT_NAME}
  SOURCES src/Plugin.cpp src/Keyboard.cpp src/Menu.cpp src/Icons.cpp)

# CommonLib headers need the standard library included first.
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)
# These two use <windows.h> and must not see the CommonLib headers.
set_source_files_properties(src/Keyboard.cpp src/Menu.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

target_include_directories(${PROJECT_NAME} PRIVATE include)
target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8)
target_link_libraries(${PROJECT_NAME} PRIVATE user32)
