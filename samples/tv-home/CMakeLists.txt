CMAKE_MINIMUM_REQUIRED(VERSION 3.8.2)
PROJECT(tv-home.example)

SET(CMAKE_CXX_STANDARD 17)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
IF(NOT COMMAND DALI_ADD_SAMPLE)
  INCLUDE("${CMAKE_CURRENT_LIST_DIR}/../common.cmake")
ENDIF()

SET(TV_HOME_SOURCES home-model.cpp home-hub.cpp home-search.cpp home-scene.cpp hub-scene.cpp panel-scene.cpp)
DALI_ADD_SAMPLE(tv-home.example tv-home-example.cpp ${TV_HOME_SOURCES} audit.cpp)

# Reuse the foundation test doubles only when explicitly requested.
OPTION(TV_HOME_BUILD_MOCK "Run tv-home with the foundation test window on Linux" OFF)
IF(TV_HOME_BUILD_MOCK)
  GET_FILENAME_COMPONENT(UI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
  SET(TS "${UI_ROOT}/automated-tests/src")
  FILE(STRINGS "${TS}/dali-ui-foundation/CMakeLists.txt" TEST_UTILS
       REGEX "^[ ]+[.][.]/dali-test-suite-utils/.*[.]cpp")
  SET(MOCK_SOURCES "")
  FOREACH(LINE IN LISTS TEST_UTILS)
    STRING(REGEX MATCH "dali-test-suite-utils/[^ )]+[.]cpp" UNIT "${LINE}")
    LIST(APPEND MOCK_SOURCES "${TS}/${UNIT}")
  ENDFOREACH()
  ADD_EXECUTABLE(tv-home-mock tests/smoke.cpp ${TV_HOME_SOURCES} ${MOCK_SOURCES})
  # Match the foundation tests. ui-adaptor.cpp needs an out-of-line copy
  # of a helper defined inline in ui-window.cpp.
  TARGET_COMPILE_OPTIONS(tv-home-mock PRIVATE -O0)
  TARGET_INCLUDE_DIRECTORIES(tv-home-mock PRIVATE . "${UI_ROOT}" "${TS}/common"
    "${TS}/dali-test-suite-utils" "${TS}/dali-test-suite-utils/dali-ui")
  TARGET_COMPILE_DEFINITIONS(tv-home-mock PRIVATE ADDON_LIBS_PATH="./" RESOURCES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/res/")
  TARGET_LINK_LIBRARIES(tv-home-mock PRIVATE ${DALI_UI_SAMPLE_LIBRARIES} -lpthread -ldl -rdynamic)
ENDIF()
