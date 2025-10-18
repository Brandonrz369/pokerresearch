cmake_minimum_required(VERSION 3.16)
project(grandma_poker_overlay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_library(poker_overlay STATIC
    src/models.cpp
    src/io.cpp
    src/strategy.cpp
    src/llm.cpp
    src/interface.cpp
)

target_include_directories(poker_overlay
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

find_package(CURL QUIET)
if (CURL_FOUND)
    target_link_libraries(poker_overlay PUBLIC CURL::libcurl)
    target_compile_definitions(poker_overlay PUBLIC POKER_OVERLAY_HAVE_CURL)
endif()

add_executable(grandma_poker src/main.cpp)
target_link_libraries(grandma_poker PRIVATE poker_overlay)

if (MSVC)
    target_compile_options(poker_overlay PRIVATE /W4 /permissive-)
    target_compile_options(grandma_poker PRIVATE /W4 /permissive-)
else()
    target_compile_options(poker_overlay PRIVATE -Wall -Wextra -pedantic)
    target_compile_options(grandma_poker PRIVATE -Wall -Wextra -pedantic)
endif()
