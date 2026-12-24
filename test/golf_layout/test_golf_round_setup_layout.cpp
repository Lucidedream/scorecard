#include <gtest/gtest.h>

#include <array>

#include "GolfRoundSetupLayout.h"

namespace {
namespace fui = freeink::ui;

constexpr fui::Insets BEZEL{7, 9, 11, 13};
constexpr golfui::HintEdge HINT_EDGES[] = {golfui::HintEdge::Top, golfui::HintEdge::Right, golfui::HintEdge::Bottom,
                                           golfui::HintEdge::Left};

void expectInside(const fui::Rect outer, const fui::Rect inner) {
  EXPECT_GE(inner.x, outer.x);
  EXPECT_GE(inner.y, outer.y);
  EXPECT_LE(inner.right(), outer.right());
  EXPECT_LE(inner.bottom(), outer.bottom());
  EXPECT_GE(inner.width, 0);
  EXPECT_GE(inner.height, 0);
}

void expectDisjoint(const fui::Rect a, const fui::Rect b) { EXPECT_TRUE(golfui::intersect(a, b).empty()); }

TEST(GolfRoundSetupLayout, FourPlayersAndStartFitAcrossAllHintEdges) {
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    for (const auto edge : HINT_EDGES) {
      for (const bool error : {false, true}) {
        const auto safe =
            golfui::makeChromeLayout(golfui::inset(screen, BEZEL), golfui::reserveHintEdge(screen, edge, 40), 5, 46)
                .body;
        const auto layout = golfui::makeRoundSetupLayout(safe, 24, 18, 8, error);
        EXPECT_EQ(layout.landscape, screen.width > screen.height);
        EXPECT_EQ(layout.start.bottom(), safe.bottom() - layout.gap);
        EXPECT_GE(layout.start.height, 60);
        const std::array<fui::Rect, 7> sections = {layout.summary,     layout.nines,  layout.countLabel, layout.counts,
                                                   layout.rosterLabel, layout.roster, layout.start};
        for (size_t i = 0; i < sections.size(); ++i) {
          expectInside(safe, sections[i]);
          for (size_t j = i + 1; j < sections.size(); ++j) expectDisjoint(sections[i], sections[j]);
          if (error) expectDisjoint(sections[i], layout.error);
        }
        const auto fixed = golfui::setupNineCell(layout, 1, 0);
        EXPECT_EQ(fixed.width, layout.nines.width);
        const auto front = golfui::setupNineCell(layout, 2, 0);
        const auto back = golfui::setupNineCell(layout, 2, 1);
        expectDisjoint(front, back);
        expectInside(safe, front);
        expectInside(safe, back);
        for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
          const auto count = golfui::setupCountCell(layout, slot);
          expectInside(safe, count);
          EXPECT_GE(count.width, 44);
          EXPECT_GE(count.height, 44);
          if (slot) expectDisjoint(count, golfui::setupCountCell(layout, slot - 1));
          const auto name = golfui::setupPlayerCell(layout, slot, false);
          const auto tee = golfui::setupPlayerCell(layout, slot, true);
          EXPECT_GE(name.height, 44);
          EXPECT_GE(tee.height, 44);
          EXPECT_GT(tee.width, name.width);
          expectInside(safe, name);
          expectInside(safe, tee);
          expectDisjoint(name, tee);
          if (slot) {
            expectDisjoint(name, golfui::setupPlayerCell(layout, slot - 1, false));
            expectDisjoint(tee, golfui::setupPlayerCell(layout, slot - 1, true));
          }
        }
      }
    }
  }
}

TEST(GolfRoundSetupLayout, UpToSixChoicesStayInsideSafeBody) {
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    for (const auto edge : HINT_EDGES) {
      const auto safe =
          golfui::makeChromeLayout(golfui::inset(screen, BEZEL), golfui::reserveHintEdge(screen, edge, 40), 5, 46).body;
      for (uint8_t count = 1; count <= 6; ++count) {
        const auto layout = golfui::makeRoundSetupChoiceLayout(safe, count, 24, 8);
        expectInside(safe, layout.panel);
        expectInside(layout.panel, layout.title);
        expectInside(layout.panel, layout.choices);
        expectDisjoint(layout.title, layout.choices);
        for (uint8_t index = 0; index < count; ++index) {
          const auto row = golfui::evenRow(layout.choices, count, index);
          EXPECT_GE(row.height, 44);
          expectInside(layout.panel, row);
          if (index) expectDisjoint(row, golfui::evenRow(layout.choices, count, index - 1));
        }
      }
    }
  }
}
}  // namespace
