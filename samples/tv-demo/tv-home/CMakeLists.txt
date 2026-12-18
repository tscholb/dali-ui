CMAKE_MINIMUM_REQUIRED(VERSION 3.8.2)
PROJECT(tv-home.example)

SET(CMAKE_CXX_STANDARD 17)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
IF(NOT COMMAND DALI_ADD_SAMPLE)
  INCLUDE("${CMAKE_CURRENT_LIST_DIR}/../../common.cmake")
ENDIF()

SET(TV_HOME_SOURCES home-model.cpp home-measurement.cpp home-hub.cpp home-search.cpp home-scene.cpp hub-scene.cpp gaming-hub.cpp panel-scene.cpp usb-media.cpp profiles.cpp channel-list.cpp app-options.cpp multi-view.cpp art-library.cpp media-options.cpp)
DALI_ADD_SAMPLE(tv-home.example tv-home-example.cpp ${TV_HOME_SOURCES} audit.cpp)
INCLUDE("${CMAKE_CURRENT_LIST_DIR}/../memory.cmake")

# Reuse the foundation test doubles only when explicitly requested.
OPTION(TV_HOME_BUILD_MOCK "Run tv-home with the foundation test window on Linux" OFF)
IF(TV_HOME_BUILD_MOCK)
  INCLUDE("${CMAKE_CURRENT_LIST_DIR}/../mock.cmake")
  ADD_TV_MOCK(tv-home-mock "${CMAKE_CURRENT_SOURCE_DIR}/res" tests/smoke.cpp ${TV_HOME_SOURCES})
ENDIF()
