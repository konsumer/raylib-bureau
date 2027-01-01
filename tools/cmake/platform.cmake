# What each platform needs before anything is built

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

if(APPLE)
  # raylib's window is Objective-C, and Bureau uses Objective-C++
  enable_language(OBJC)
  enable_language(OBJCXX)
elseif(MSVC)
  # Hermes is built for the release runtime, so everything is, in Debug as well
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
  add_compile_options(/utf-8)
elseif(EMSCRIPTEN)
  # the UI has its own thread, and throws C++ exceptions. Hermes is built with the same (tools/hermes.ts)
  add_compile_options(-pthread -fwasm-exceptions -sSUPPORT_LONGJMP=wasm)
  add_link_options(-pthread -fwasm-exceptions -sSUPPORT_LONGJMP=wasm)
endif()
