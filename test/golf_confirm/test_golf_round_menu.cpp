#include <gtest/gtest.h>

#include "src/activities/golf/GolfRoundMenuRows.h"

TEST(GolfRoundMenuRows, MapIsSecondAndDestructiveActionsKeepTheirIdentity) {
  EXPECT_EQ(golfmenu::ROW_COUNT, 7);
  EXPECT_EQ(golfmenu::rowAt(0), golfmenu::VIEW_CARD);
  EXPECT_EQ(golfmenu::rowAt(1), golfmenu::HOLE_MAP);
  EXPECT_EQ(golfmenu::rowAt(2), golfmenu::ABANDON);
  EXPECT_EQ(golfmenu::rowAt(3), golfmenu::FINISH);
  EXPECT_EQ(golfmenu::rowAt(4), golfmenu::SEND);
  EXPECT_EQ(golfmenu::rowAt(5), golfmenu::TIPS);
  EXPECT_EQ(golfmenu::rowAt(6), golfmenu::GAMES);
}

TEST(GolfRoundMenuRows, InvalidRowsDoNotSelectAnAction) {
  for (int index : {-100, -1, 7, 100}) EXPECT_EQ(golfmenu::rowAt(index), golfmenu::ROW_COUNT);
}

TEST(GolfRoundMenuRows, TouchToolsPrecedeConfirmedActionsAndEditNeverOffersLiveActions) {
  using namespace golfmenu;
  constexpr Row live[] = {VIEW_CARD, HOLE_MAP, SEND, TIPS, GAMES, FINISH, ABANDON};
  constexpr Row edit[] = {VIEW_CARD, HOLE_MAP, TIPS, SAVE_CHANGES, DISCARD_CHANGES};
  for (const bool editing : {false, true}) {
    for (int index = 0; index < rowCount(editing); ++index) {
      EXPECT_EQ(actionAt(index, editing, true), editing ? edit[index] : live[index]);
      EXPECT_EQ(actionAt(index, editing, false), rowAt(index, editing));
    }
    EXPECT_EQ(actionAt(-1, editing, true), ROW_COUNT);
    EXPECT_EQ(actionAt(rowCount(editing), editing, true), ROW_COUNT);
  }
}
