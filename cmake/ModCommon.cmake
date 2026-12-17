# Shared build setup. Each folder in targets/ has its own mod.json (one per GD version)
# and a CMakeLists.txt that includes this file; the source code in src/ is shared.

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

set(BRIDGE_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
file(GLOB_RECURSE BRIDGE_SOURCES CONFIGURE_DEPENDS ${BRIDGE_ROOT}/src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${BRIDGE_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${BRIDGE_ROOT}/src)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
target_link_libraries(${PROJECT_NAME} geode-sdk)
