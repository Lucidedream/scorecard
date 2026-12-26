add_executable(GolfGamesTest
  test_golf_games.cpp
  ${REPO_ROOT}/src/golf/GolfGames.cpp
  ${REPO_ROOT}/src/golf/GolfRecap.cpp
  ${REPO_ROOT}/src/golf/GolfStats.cpp
  ${REPO_ROOT}/src/golf/GolfPenalty.cpp
  ${REPO_ROOT}/src/golf/GolfRules.cpp
)

target_compile_definitions(GolfGamesTest PRIVATE CROSSPOINT_GOLF=1)
target_include_directories(GolfGamesTest PRIVATE ${REPO_ROOT}/src/golf)
target_link_libraries(GolfGamesTest PRIVATE crosspoint_test_common GTest::gtest_main)

gtest_discover_tests(GolfGamesTest)
