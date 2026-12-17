cmake_minimum_required(VERSION 3.21)
project(GmdGdlvlBridge VERSION 1.0.0)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/ModCommon.cmake)

setup_geode_mod(${PROJECT_NAME} EXTERNALS geode.node-ids:1.22.0)
