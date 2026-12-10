cmake_minimum_required(VERSION 3.24)
project(StreamdelayV2 VERSION 2.4.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "This build targets Windows x64 with MSVC.")
endif()

set(OBS_SOURCE_DIR "" CACHE PATH "OBS Studio 33.0.3 source checkout")
set(OBS_IMPORT_DIR "" CACHE PATH "Directory containing obs.lib and obs-frontend-api.lib")
if(NOT EXISTS "${OBS_SOURCE_DIR}/libobs/obs.h" OR NOT EXISTS "${OBS_IMPORT_DIR}/obs.lib")
  message(FATAL_ERROR "Set OBS_SOURCE_DIR and OBS_IMPORT_DIR to the OBS 33.0.3 headers and import libraries.")
endif()

find_package(Qt6 6.11 REQUIRED COMPONENTS Widgets)
set(OBS_RELEASE_CANDIDATE 0)
set(OBS_BETA 0)
configure_file("${OBS_SOURCE_DIR}/libobs/obsconfig.h.in" "${CMAKE_CURRENT_BINARY_DIR}/obsconfig.h")

add_library(streamdelay-v2 MODULE src/plugin.cpp src/delay-buffer.cpp)
target_compile_features(streamdelay-v2 PRIVATE cxx_std_20)
target_compile_definitions(streamdelay-v2 PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(streamdelay-v2 PRIVATE /W4 /permissive- /utf-8)
target_link_options(streamdelay-v2 PRIVATE /DEBUG:NONE)
target_include_directories(streamdelay-v2 PRIVATE
  "${OBS_SOURCE_DIR}/libobs"
  "${OBS_SOURCE_DIR}/frontend/api"
  "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(streamdelay-v2 PRIVATE
  "${OBS_IMPORT_DIR}/obs.lib"
  "${OBS_IMPORT_DIR}/obs-frontend-api.lib"
  Qt6::Widgets
)

install(TARGETS streamdelay-v2 LIBRARY DESTINATION streamdelay-v2 RUNTIME DESTINATION streamdelay-v2)
install(FILES README.md COPYING DESTINATION .)
