cmake_minimum_required(VERSION 3.20)
project(YuTask VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "YuTask MVP is Windows-only and requires Win32 APIs.")
endif()

file(GLOB_RECURSE YUTASK_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
    src/*.h
)

add_executable(YuTask WIN32 ${YUTASK_SOURCES})

target_include_directories(YuTask PRIVATE src)

target_compile_definitions(YuTask PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(YuTask PRIVATE
    user32
    gdi32
    shell32
    comctl32
    dwmapi
    advapi32
)

if(MSVC)
    target_compile_options(YuTask PRIVATE /W4 /permissive- /utf-8)
endif()

add_custom_command(TARGET YuTask POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:YuTask>/data"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:YuTask>/lang"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/data/settings.json" "$<TARGET_FILE_DIR:YuTask>/data/settings.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/data/tasks.json" "$<TARGET_FILE_DIR:YuTask>/data/tasks.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/data/history.json" "$<TARGET_FILE_DIR:YuTask>/data/history.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/lang/en.json" "$<TARGET_FILE_DIR:YuTask>/lang/en.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/lang/pt.json" "$<TARGET_FILE_DIR:YuTask>/lang/pt.json"
)
