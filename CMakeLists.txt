cmake_minimum_required(VERSION 3.20)
project(CarillonAndroid LANGUAGES C CXX)
if(NOT ANDROID)
  message(FATAL_ERROR "This is the Android version. Build it with build.ps1.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(raylib STATIC raylib/rcore.c raylib/rshapes.c raylib/rtextures.c raylib/rtext.c raylib/rmodels.c raylib/utils.c raylib/raudio.c raylib/android_native_app_glue.c)
target_include_directories(raylib PUBLIC raylib)
target_compile_definitions(raylib PUBLIC PLATFORM_ANDROID GRAPHICS_API_OPENGL_ES3)
target_compile_options(raylib PRIVATE -w -std=gnu99)

set(SHADER_DIR ${CMAKE_SOURCE_DIR}/assets/shaders)
set(SHADER_HEADER ${CMAKE_BINARY_DIR}/generated/EmbeddedShaders.h)
file(GLOB SHADERS CONFIGURE_DEPENDS ${SHADER_DIR}/*)
add_custom_command(OUTPUT ${SHADER_HEADER}
  COMMAND ${CMAKE_COMMAND} "-DSRC=${SHADER_DIR}" "-DDST=${SHADER_HEADER}" -P ${CMAKE_SOURCE_DIR}/cmake_embed.cmake
  DEPENDS ${SHADERS} ${CMAKE_SOURCE_DIR}/cmake_embed.cmake VERBATIM)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(carillon SHARED ${SOURCES} ${SHADER_HEADER})
target_include_directories(carillon PRIVATE src ${CMAKE_BINARY_DIR}/generated)
target_compile_options(carillon PRIVATE -Wall -Wextra -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-unused-parameter)
target_link_libraries(carillon PRIVATE raylib android log EGL GLESv3 OpenSLES m)
# ANativeActivity_onCreate is called by Android, not by us; 16 KB pages are needed by newer phones.
target_link_options(carillon PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -Wl,--gc-sections)
