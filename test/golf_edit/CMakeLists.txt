add_executable(golf_edit_tests test_golf_edit.cpp ${REPO_ROOT}/test/golf_archive/HostPersistence.cpp
  ${REPO_ROOT}/src/golf/RoundArchive.cpp
  ${REPO_ROOT}/src/golf/GolfRoundStore.cpp
  ${REPO_ROOT}/src/golf/GolfRoundFile.cpp
  ${REPO_ROOT}/src/golf/GolfArchiveMarker.cpp
  ${REPO_ROOT}/src/golf/GolfRoundRepairLog.cpp
  ${REPO_ROOT}/src/golf/GolfRoundDecode.cpp
  ${REPO_ROOT}/src/golf/GolfValidate.cpp
  ${REPO_ROOT}/src/golf/GolfCsv.cpp
  ${REPO_ROOT}/src/golf/GolfIndexMigrate.cpp
  ${REPO_ROOT}/src/golf/GolfStats.cpp
  ${REPO_ROOT}/src/golf/GolfCareerStats.cpp
  ${REPO_ROOT}/src/golf/GolfPenalty.cpp
  ${REPO_ROOT}/src/golf/GolfRules.cpp
  ${REPO_ROOT}/src/golf/GolfPaths.cpp
)
target_link_libraries(golf_edit_tests PRIVATE GTest::gtest_main ArduinoJson crosspoint_test_common)
target_include_directories(golf_edit_tests PRIVATE ${REPO_ROOT}/test/golf_archive/stubs ${REPO_ROOT}/src/golf ${REPO_ROOT}/lib/Serialization ${REPO_ROOT}/lib/Memory)
target_compile_definitions(golf_edit_tests PRIVATE CROSSPOINT_GOLF=1)
gtest_discover_tests(golf_edit_tests)
