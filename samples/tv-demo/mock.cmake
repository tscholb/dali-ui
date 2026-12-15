FUNCTION(ADD_TV_MOCK TARGET_NAME RESOURCE_DIR)
  GET_FILENAME_COMPONENT(UI_ROOT "${DALI_UI_SAMPLE_COMMON_DIR}/.." ABSOLUTE)
  SET(TS "${UI_ROOT}/automated-tests/src")
  FILE(STRINGS "${TS}/dali-ui-foundation/CMakeLists.txt" TEST_UTILS
       REGEX "^[ ]+[.][.]/dali-test-suite-utils/.*[.]cpp")
  SET(MOCK_SOURCES "")
  FOREACH(LINE IN LISTS TEST_UTILS)
    STRING(REGEX MATCH "dali-test-suite-utils/[^ )]+[.]cpp" UNIT "${LINE}")
    LIST(APPEND MOCK_SOURCES "${TS}/${UNIT}")
  ENDFOREACH()
  ADD_EXECUTABLE(${TARGET_NAME} ${ARGN} ${MOCK_SOURCES})
  # Match the foundation tests. ui-adaptor.cpp needs an out-of-line copy
  # of a helper defined inline in ui-window.cpp.
  TARGET_COMPILE_OPTIONS(${TARGET_NAME} PRIVATE -O0)
  TARGET_INCLUDE_DIRECTORIES(${TARGET_NAME} PRIVATE . "${UI_ROOT}" "${TS}/common"
    "${TS}/dali-test-suite-utils" "${TS}/dali-test-suite-utils/dali-ui")
  TARGET_COMPILE_DEFINITIONS(${TARGET_NAME} PRIVATE ADDON_LIBS_PATH="./" RESOURCES_DIR="${RESOURCE_DIR}/")
  TARGET_LINK_LIBRARIES(${TARGET_NAME} PRIVATE ${DALI_UI_SAMPLE_LIBRARIES} -lpthread -ldl -rdynamic)
ENDFUNCTION()
