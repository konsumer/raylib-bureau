# raylib: the window, input, audio and everything drawn under the UI
# https://github.com/raysan5/raylib/releases

include(FetchContent)

FetchContent_Declare(raylib
  URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.zip
)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# Bureau's backend draws with OpenGL 3.3 or ES 3.0, and raylib's own default for these two is ES 2.0
if(ANDROID)
  set(PLATFORM Android CACHE STRING "" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
elseif(EMSCRIPTEN)
  set(PLATFORM Web CACHE STRING "" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
  # a Raspberry Pi has ES 3.1, but its other OpenGL stops at 3.1
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
endif()

FetchContent_MakeAvailable(raylib)
if(ANDROID)
  target_link_libraries(raylib PUBLIC GLESv3)  # it only links ES 2.0
endif()
set(raylib_FOUND TRUE)
