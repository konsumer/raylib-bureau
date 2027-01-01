# Bureau: the UI, React in TypeScript, drawn by the game
# https://github.com/explodi/bureau/releases
#
# This gives the targets bureau_js & bureau_opengl, BUREAU_DIR, and bureau_deno() to run its tools.

include(FetchContent)
# its deps look for things of their own, which cmake would warn about in here
set(FPHSA_NAME_MISMATCHED TRUE)

set(BUREAU_VERSION 1.0.60)

find_program(DENO_EXECUTABLE deno REQUIRED DOC "Deno, which runs Bureau's TypeScript tools: https://deno.com")
find_package(Git REQUIRED)

# Every build shares one copy, outside of build/, because:
#  - Hermes (the JS engine) lands inside it, and is slow to build where it is not prebuilt
#  - deno.json & tools/ need a path that does not change
set(BUREAU_DIR "${CMAKE_SOURCE_DIR}/.deps/bureau")
set(bureau_stamp "${CMAKE_SOURCE_DIR}/.deps/bureau.version")
set(bureau_hermes_kept "${CMAKE_SOURCE_DIR}/.deps/hermes")
file(LOCK "${CMAKE_SOURCE_DIR}/.deps/lock" GUARD FILE TIMEOUT 3600)

set(bureau_have "")
if(EXISTS "${bureau_stamp}")
  file(READ "${bureau_stamp}" bureau_have)
endif()

if(bureau_have STREQUAL BUREAU_VERSION)
  set(FETCHCONTENT_SOURCE_DIR_BUREAU "${BUREAU_DIR}")
elseif(EXISTS "${BUREAU_DIR}/third_party/hermes" AND NOT EXISTS "${bureau_hermes_kept}")
  # another version is about to replace the folder. Hermes has a folder per version, so it can stay
  file(RENAME "${BUREAU_DIR}/third_party/hermes" "${bureau_hermes_kept}")
endif()

# only downloaded here: it can't be configured until it has Hermes, so SOURCE_SUBDIR names nothing
FetchContent_Declare(bureau
  URL https://github.com/explodi/bureau/archive/refs/tags/${BUREAU_VERSION}.zip
  SOURCE_DIR "${BUREAU_DIR}"
  SOURCE_SUBDIR not-yet
)
FetchContent_MakeAvailable(bureau)

if(EXISTS "${bureau_hermes_kept}")
  file(RENAME "${bureau_hermes_kept}" "${BUREAU_DIR}/third_party/hermes")
endif()
file(WRITE "${bureau_stamp}" "${BUREAU_VERSION}")

# Bureau builds for Linux on x64. All of that works on arm64 (like a Raspberry Pi) too, once it has the name.
# It has no compiler for it either, so tools/hermes.ts builds that, where the x64 one would be
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  file(READ "${BUREAU_DIR}/third_party/hermes.cmake" bureau_text)
  if(NOT bureau_text MATCHES "aarch64")
    string(REPLACE "^(x86_64|amd64|AMD64)$" "^(x86_64|amd64|AMD64|aarch64)$" bureau_text "${bureau_text}")
    file(WRITE "${BUREAU_DIR}/third_party/hermes.cmake" "${bureau_text}")
  endif()
endif()

# Bureau git-clones its own deps. The first declaration wins, so these get the same commits as zips
foreach(bureau_file third_party/dependencies.cmake CMakeLists.txt)
  file(READ "${BUREAU_DIR}/${bureau_file}" bureau_text)
  string(REGEX MATCHALL "FetchContent_Declare\\([^)]*\\)" bureau_declarations "${bureau_text}")
  foreach(bureau_declaration IN LISTS bureau_declarations)
    if(NOT bureau_declaration MATCHES "\\(([a-z_]+)[ \n]+GIT_REPOSITORY (https://github.com/[^ \n]+)\\.git[ \n]+GIT_TAG ([0-9a-f]+)")
      message(WARNING "Bureau declares a dependency in a new way, so it will be cloned: ${bureau_declaration}")
      continue()
    endif()
    set(bureau_dep ${CMAKE_MATCH_1})
    set(bureau_dep_args URL ${CMAKE_MATCH_2}/archive/${CMAKE_MATCH_3}.zip)
    if(bureau_declaration MATCHES "SOURCE_SUBDIR ([a-z]+)")
      list(APPEND bureau_dep_args SOURCE_SUBDIR ${CMAKE_MATCH_1})
    endif()
    if(bureau_declaration MATCHES "patch_yoga")
      # without the ceiling, `git apply` finds this project's repo and silently patches nothing
      list(APPEND bureau_dep_args PATCH_COMMAND
        ${CMAKE_COMMAND} -E env "GIT_CEILING_DIRECTORIES=${FETCHCONTENT_BASE_DIR}"
        ${CMAKE_COMMAND} "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DSOURCE_DIR=<SOURCE_DIR>"
        "-DPATCH_DIR=${BUREAU_DIR}/third_party" -P "${BUREAU_DIR}/third_party/patch_yoga.cmake")
    endif()
    FetchContent_Declare(${bureau_dep} ${bureau_dep_args})
  endforeach()
endforeach()

# the command that runs one of Bureau's tools, or ours that import them
set(BUREAU_DENO ${DENO_EXECUTABLE} run -A --config "${BUREAU_DIR}/deno.json")

# Hermes: downloaded for mac, built from source (once) for the rest
set(bureau_hermes_args native)
if(EMSCRIPTEN)
  set(bureau_hermes_args web "${CMAKE_TOOLCHAIN_FILE}")
elseif(ANDROID)
  if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Bureau's Hermes is only for arm64-v8a on Android, not ${ANDROID_ABI}")
  endif()
  set(bureau_hermes_args android "${ANDROID_NDK}" "${ANDROID_PLATFORM_LEVEL}")
endif()
execute_process(
  COMMAND ${BUREAU_DENO} "${CMAKE_SOURCE_DIR}/tools/hermes.ts" ${bureau_hermes_args}
  WORKING_DIRECTORY "${BUREAU_DIR}"
  COMMAND_ERROR_IS_FATAL ANY
)

# Bureau has no web target of its own, but takes a bureau_hermes that is already here
if(EMSCRIPTEN)
  file(READ "${BUREAU_DIR}/third_party/hermes.pin.json" bureau_pin)
  string(JSON bureau_hermes_version GET "${bureau_pin}" version)
  string(JSON bureau_hermes_commit GET "${bureau_pin}" commit)
  set(bureau_hermes_base "${BUREAU_DIR}/third_party/hermes/${bureau_hermes_version}")
  set(bureau_hermes_source "${bureau_hermes_base}/source/hermes-${bureau_hermes_commit}")
  set(bureau_hermes_build "${bureau_hermes_base}/web-wasm32/release")

  # what Hermes asks of Unicode, answered by the browser (see tools/hermes.ts)
  add_library(hermes_unicode_web STATIC "${CMAKE_SOURCE_DIR}/src/lib/web/unicode.cpp")
  target_include_directories(hermes_unicode_web SYSTEM PRIVATE
    "${bureau_hermes_source}/include"
    "${bureau_hermes_source}/external/llvh/include"
    "${bureau_hermes_source}/external/llvh/gen/include"
    "${bureau_hermes_build}/external/llvh/include")

  add_library(bureau_hermes INTERFACE)
  target_include_directories(bureau_hermes SYSTEM INTERFACE
    "${bureau_hermes_source}/API"
    "${bureau_hermes_source}/API/jsi"
    "${bureau_hermes_source}/public")
  target_link_libraries(bureau_hermes INTERFACE
    "${bureau_hermes_build}/lib/libhermesvmlean_a.a"
    "${bureau_hermes_build}/jsi/libjsi.a"
    hermes_unicode_web)
endif()

add_subdirectory("${BUREAU_DIR}" "${CMAKE_BINARY_DIR}/_deps/bureau-build" EXCLUDE_FROM_ALL)
if(NOT TARGET bureau_js)
  message(FATAL_ERROR "Bureau has no Hermes for ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}")
endif()
if(APPLE)
  # Bureau gives the linker this folder without quotes, which breaks on a path with a space
  get_target_property(bureau_links bureau_hermes INTERFACE_LINK_LIBRARIES)
  list(FILTER bureau_links EXCLUDE REGEX "^-F")
  set_target_properties(bureau_hermes PROPERTIES INTERFACE_LINK_LIBRARIES "${bureau_links}")
  target_link_options(bureau_hermes INTERFACE "-F${BUREAU_HERMES_FRAMEWORKS}")
endif()
if(NOT MSVC)
  # a new compiler's warning about Bureau's code is not a reason to stop your build
  target_compile_options(bureau_core PRIVATE -Wno-error)
  target_compile_options(bureau_js PRIVATE -Wno-error)
endif()
set(bureau_FOUND TRUE)
