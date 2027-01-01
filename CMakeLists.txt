cmake_minimum_required(VERSION 3.26)
project(game LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/tools/cmake")
include(platform)
find_package(raylib REQUIRED)
find_package(bureau REQUIRED)
include(game)

# your C++ is in src/, your UI in src/ui/, and your assets in src/assets/
file(GLOB sources CONFIGURE_DEPENDS src/*.cpp)
add_game(${sources})
