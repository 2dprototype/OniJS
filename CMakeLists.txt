# OniJS - CMake build (alternative to the Makefile; the Makefile is the one tested in CI here).
#   cmake -S . -B build -DONI_SDL=ON          # windowed (needs SDL3: installed, or ONI_SDL_SOURCE=/path/to/SDL-main)
#   cmake -S . -B build -DONI_SDL=OFF         # headless only, zero dependencies
cmake_minimum_required(VERSION 3.16)
project(OniJS C)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(ONI_SDL "Build the windowed SDL3 backend" ON)
set(ONI_SDL_SOURCE "" CACHE PATH "Optional path to an SDL3 source tree to build in-tree")

# ---- embed tool + generated sources (fonts, bootstrap.js)
add_executable(oni_embed tools/embed.c)
function(oni_embed_file input output symbol)
  add_custom_command(OUTPUT ${output} COMMAND oni_embed ${CMAKE_CURRENT_SOURCE_DIR}/${input} ${output} ${symbol}
                     DEPENDS oni_embed ${CMAKE_CURRENT_SOURCE_DIR}/${input})
endfunction()
oni_embed_file(assets/fonts/LiberationSans-Regular.ttf ${CMAKE_BINARY_DIR}/gen_fonts_regular.c oni_font_regular)
oni_embed_file(assets/fonts/LiberationSans-Bold.ttf    ${CMAKE_BINARY_DIR}/gen_fonts_bold.c    oni_font_bold)
oni_embed_file(src/js/bootstrap.js                     ${CMAKE_BINARY_DIR}/gen_bootstrap.c     oni_bootstrap_js)
oni_embed_file(third_party/certs/cacert.pem            ${CMAKE_BINARY_DIR}/gen_cacert.c        oni_cacert_pem)

# ---- QuickJS (vendored)
add_library(quickjs STATIC third_party/quickjs/quickjs.c third_party/quickjs/dtoa.c
            third_party/quickjs/libregexp.c third_party/quickjs/libunicode.c)
target_include_directories(quickjs PUBLIC third_party/quickjs)
target_compile_definitions(quickjs PRIVATE _GNU_SOURCE)
if(NOT MSVC)
  target_compile_options(quickjs PRIVATE -w)
endif()

# ---- mbedTLS (vendored)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/mbedtls EXCLUDE_FROM_ALL)

# ---- Mongoose (vendored)
add_library(mongoose STATIC third_party/mongoose/mongoose.c)
target_include_directories(mongoose PUBLIC third_party/mongoose)
target_compile_definitions(mongoose PUBLIC MG_TLS=MG_TLS_MBED MG_ENABLE_IPV6=1)
target_link_libraries(mongoose PUBLIC mbedtls mbedx509 mbedcrypto)
if(NOT MSVC)
  target_compile_options(mongoose PRIVATE -w)
endif()

# ---- OniJS
add_executable(oni
  src/main.c src/runtime.c src/js_canvas.c src/js_sdl.c src/js_win32.c src/js_net.c src/js_fs_os.c src/js_ffi.c src/image_io.c
  src/canvas/path.c src/canvas/stroke.c src/canvas/raster.c src/canvas/paint.c src/canvas/context.c src/canvas/font.c
  src/platform/platform_null.c src/platform/platform_sdl.c
  ${CMAKE_BINARY_DIR}/gen_fonts_regular.c ${CMAKE_BINARY_DIR}/gen_fonts_bold.c ${CMAKE_BINARY_DIR}/gen_bootstrap.c ${CMAKE_BINARY_DIR}/gen_cacert.c)
target_include_directories(oni PRIVATE src src/canvas third_party/stb)
target_link_libraries(oni PRIVATE quickjs mongoose mbedtls mbedx509 mbedcrypto)
if(NOT MSVC)
  target_link_libraries(oni PRIVATE m pthread)
  target_compile_options(oni PRIVATE -Wall -Wno-misleading-indentation -Wno-unused-function)
endif()
if(WIN32)
  target_link_libraries(oni PRIVATE user32 gdi32 comctl32 comdlg32 shell32 ole32 uxtheme dwmapi winmm advapi32 uuid ws2_32 iphlpapi crypt32 bcrypt)
endif()
target_compile_definitions(oni PRIVATE _GNU_SOURCE)

if(ONI_SDL)
  if(ONI_SDL_SOURCE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    add_subdirectory(${ONI_SDL_SOURCE} sdl3 EXCLUDE_FROM_ALL)
    target_link_libraries(oni PRIVATE SDL3::SDL3-static)
  else()
    if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/sdl3")
      list(APPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/third_party/sdl3")
    endif()
    find_package(SDL3 REQUIRED CONFIG)
    target_link_libraries(oni PRIVATE SDL3::SDL3)
  endif()
  target_compile_definitions(oni PRIVATE ONI_WITH_SDL)
endif()

enable_testing()
add_test(NAME api    COMMAND oni --headless ${CMAKE_SOURCE_DIR}/tests/api_test.mjs)
add_test(NAME robust COMMAND oni --headless ${CMAKE_SOURCE_DIR}/tests/robust_test.mjs)

if(WIN32)
  add_library(oni_gl SHARED plugins/oni_gl.c)
  set_target_properties(oni_gl PROPERTIES PREFIX "" OUTPUT_NAME "oni_gl")
  target_include_directories(oni_gl PRIVATE include)
  target_link_libraries(oni_gl PRIVATE opengl32 gdi32)
  if(NOT MSVC)
    target_compile_options(oni_gl PRIVATE -Wall -Wno-unused-function)
  endif()
  if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/mesa/opengl32.dll")
    add_custom_command(TARGET oni_gl POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/third_party/mesa/opengl32.dll"
        "${CMAKE_SOURCE_DIR}/third_party/mesa/libgallium_wgl.dll"
        "$<TARGET_FILE_DIR:oni_gl>")
  endif()
endif()
