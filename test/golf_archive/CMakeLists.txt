add_executable(golf_archive_tests test_golf_archive.cpp HostPersistence.cpp
  ${REPO_ROOT}/src/golf/RoundArchive.cpp
  ${REPO_ROOT}/src/golf/GolfRoundStore.cpp
  ${REPO_ROOT}/src/golf/GolfRoundFile.cpp
  ${REPO_ROOT}/src/golf/GolfArchiveMarker.cpp
  ${REPO_ROOT}/src/golf/GolfRoundRepairLog.cpp
  ${REPO_ROOT}/src/golf/GolfRoundDecode.cpp
  ${REPO_ROOT}/src/golf/GolfValidate.cpp
  ${REPO_ROOT}/src/golf/GolfCsv.cpp
  ${REPO_ROOT}/src/golf/GolfHistory.cpp
  ${REPO_ROOT}/src/golf/GolfMajorsScan.cpp
  ${REPO_ROOT}/src/golf/GolfCareerScan.cpp
  ${REPO_ROOT}/src/golf/GolfCareerStats.cpp
  ${REPO_ROOT}/src/golf/GolfTrends.cpp
  ${REPO_ROOT}/src/golf/GolfTrendsScan.cpp
  ${REPO_ROOT}/src/golf/GolfIndexMigrate.cpp
  ${REPO_ROOT}/src/golf/GolfStats.cpp
  ${REPO_ROOT}/src/golf/GolfPenalty.cpp
  ${REPO_ROOT}/src/golf/GolfRules.cpp
  ${REPO_ROOT}/src/golf/GolfPaths.cpp
)
target_link_libraries(golf_archive_tests PRIVATE GTest::gtest_main ArduinoJson crosspoint_test_common)
target_include_directories(golf_archive_tests PRIVATE stubs ${REPO_ROOT}/src/golf ${REPO_ROOT}/lib/Serialization ${REPO_ROOT}/lib/Memory)
target_compile_definitions(golf_archive_tests PRIVATE CROSSPOINT_GOLF=1 FREEINK_DEVICE_X4PRO=1)
gtest_discover_tests(golf_archive_tests)
