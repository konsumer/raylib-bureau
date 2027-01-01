# add_game(<sources>) makes the target `game`. What a player needs ends up in GAME_DIR: the program,
# the UI and the assets.

set(GAME_DIR "${CMAKE_BINARY_DIR}/game" CACHE PATH "Where the finished game goes")

set(cjk_default ON)
if(EMSCRIPTEN OR ANDROID)
  set(cjk_default OFF)
endif()
option(GAME_CJK_FONTS "Ship Bureau's Chinese, Japanese and Korean fonts (33 MB)" ${cjk_default})

function(add_game)
  file(GLOB lib CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/lib/*.cpp")
  if(ANDROID)
    # android loads the game as a library
    add_library(game SHARED ${ARGN} ${lib})
    target_link_options(game PRIVATE -u ANativeActivity_onCreate)
    target_link_libraries(game PRIVATE android log)
  else()
    add_executable(game ${ARGN} ${lib})
  endif()
  target_include_directories(game PRIVATE "${CMAKE_SOURCE_DIR}/src/lib")
  target_link_libraries(game PRIVATE bureau_js bureau_opengl raylib)
  if(NOT ANDROID AND NOT EMSCRIPTEN)
    # src/lib/input.cpp uses the GLFW that is inside raylib
    target_include_directories(game PRIVATE "${raylib_SOURCE_DIR}/src/external/glfw/include")
  endif()

  add_game_assets()
  add_game_ui()
  if(EMSCRIPTEN)
    finish_web()
  elseif(NOT ANDROID)
    finish_desktop()
  endif()
endfunction()

# Bureau's fonts and icons, and then yours, which can replace them
function(add_game_assets)
  set(theirs "${BUREAU_DIR}/assets")
  file(GLOB fonts "${theirs}/fonts/*")
  if(NOT GAME_CJK_FONTS)
    list(FILTER fonts EXCLUDE REGEX "WDXLLubrifont|IBMPlexSansKR")
  endif()
  add_custom_target(game_assets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GAME_DIR}/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${fonts} "${GAME_DIR}/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${theirs}/bureau" "${GAME_DIR}/assets/bureau"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${theirs}/icons" "${GAME_DIR}/assets/icons"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${theirs}/keyboards" "${GAME_DIR}/assets/keyboards"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_SOURCE_DIR}/src/assets" "${GAME_DIR}/assets"
    COMMENT "Copying the assets"
    VERBATIM)
endfunction()

# the TSX as bytecode, and the looks as JSON
function(add_game_ui)
  set(ui "${CMAKE_SOURCE_DIR}/src/ui")
  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${ui}/*" "${CMAKE_SOURCE_DIR}/src/lib/*.ts" "${CMAKE_SOURCE_DIR}/src/lib/*.tsx")
  add_custom_command(
    OUTPUT "${GAME_DIR}/ui/bundle.hbc" "${GAME_DIR}/tokens.json"
    COMMAND ${BUREAU_DENO} tools/bundle.ts "${ui}/main.tsx" "${CMAKE_BINARY_DIR}/ui" --looks "${ui}/looks.ts"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GAME_DIR}/ui"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/ui/bundle.hbc" "${GAME_DIR}/ui/bundle.hbc"
    COMMAND ${BUREAU_DENO} tools/tokens.ts "${GAME_DIR}/tokens.json" --looks "${ui}/looks.ts"
    WORKING_DIRECTORY "${BUREAU_DIR}"
    DEPENDS ${sources} "${BUREAU_DIR}/../bureau.version"
    COMMENT "Bundling the UI"
    VERBATIM)
  # with live-reload, tools/dev.ts makes the bundle
  set(all ALL)
  if(BUREAU_INSPECTOR)
    set(all "")
  endif()
  add_custom_target(ui ${all} DEPENDS "${GAME_DIR}/ui/bundle.hbc")
endfunction()

function(finish_desktop)
  # a generator expression, so that Visual Studio adds no folder for the configuration
  set_target_properties(game PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<1:${GAME_DIR}>")
  if(APPLE)
    # Hermes is a framework there, and lies beside the game
    set_target_properties(game PROPERTIES BUILD_RPATH "@executable_path")
    add_custom_command(TARGET game POST_BUILD
      COMMAND ditto "${BUREAU_HERMES_FRAMEWORKS}/hermesvm.framework" "${GAME_DIR}/hermesvm.framework")
  elseif(MSVC)
    if(NOT BUREAU_INSPECTOR)
      # a player's game opens no console
      target_link_options(game PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
    # Windows has no copy of the C++ runtime
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    include(InstallRequiredSystemLibraries)
    add_custom_command(TARGET game POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} "${GAME_DIR}")
  endif()
endfunction()

function(finish_web)
  set(web "${CMAKE_SOURCE_DIR}/src/web")
  file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/assets/*")
  set_target_properties(game PROPERTIES
    OUTPUT_NAME index
    SUFFIX .html
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/site"
    LINK_DEPENDS "${web}/shell.html;${GAME_DIR}/ui/bundle.hbc;${GAME_DIR}/tokens.json;${assets}")
  add_dependencies(game game_assets ui)
  configure_file("${web}/coi.js" "${CMAKE_BINARY_DIR}/site/coi.js" COPYONLY)
  target_link_options(game PRIVATE
    --shell-file "${web}/shell.html"
    --preload-file "${GAME_DIR}@/"
    -sUSE_GLFW=3
    -sMIN_WEBGL_VERSION=2
    -sMAX_WEBGL_VERSION=2
    -sGL_ENABLE_GET_PROC_ADDRESS
    # threads that exist before they are asked for: the UI, its file reader, and Hermes' own
    -sPTHREAD_POOL_SIZE=6
    -sDEFAULT_PTHREAD_STACK_SIZE=2MB
    -sSTACK_SIZE=1MB
    -sINITIAL_MEMORY=128MB
    -sMAXIMUM_MEMORY=2GB
    -sALLOW_MEMORY_GROWTH
    -Wno-pthreads-mem-growth
    -sEXPORTED_RUNTIME_METHODS=HEAPF32,stringToNewUTF8
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_game_paste)
endfunction()
