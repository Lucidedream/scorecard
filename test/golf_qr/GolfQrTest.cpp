#include <gtest/gtest.h>

#include <array>
#include <fstream>
#include <string>

#include "GolfExportNavigation.h"
#include "GolfQrCode.h"
#include "GolfQrPayload.h"

TEST(GolfQrVersions, ByteBoundariesAndCapacity) {
  EXPECT_EQ(golfqr::versionForBytes(14), 1);
  EXPECT_EQ(golfqr::versionForBytes(15), 2);
  EXPECT_EQ(golfqr::versionForBytes(84), 5);
  EXPECT_EQ(golfqr::versionForBytes(85), 6);
  EXPECT_EQ(golfqr::versionForBytes(666), 20);
  EXPECT_EQ(golfqr::versionForBytes(667), 0);
  EXPECT_EQ(golfqr::versionForBytes(1, 5), 5);
  EXPECT_EQ(golfqr::versionForBytes(1, 0), 0);
}
TEST(GolfQrVersions, FullLargeMatrixMatchesIndependentNayukiVector) {
  // Nayuki C QR-Code-generator, byte segment, ECC M, v20, mask 1, 666 ASCII a's.
  golfqr::Code code{};
  golfqr::Workspace workspace{};
  ASSERT_TRUE(golfqr::encode(code, workspace, std::string(666, 'a').c_str()));
  ASSERT_EQ(code.version, 20);
  ASSERT_EQ(code.mask, 1);
  std::ifstream reference(QR_REFERENCE_PATH);
  ASSERT_TRUE(reference);
  std::string row;
  for (uint8_t y = 0; y < code.size; ++y) {
    ASSERT_TRUE(std::getline(reference, row));
    ASSERT_EQ(row.size(), code.size);
    for (uint8_t x = 0; x < code.size; ++x) ASSERT_EQ(golfqr::module(code, x, y), row[x] == '1') << +x << "," << +y;
  }
}
TEST(GolfQrPayload, LongNamesFourPlayersSizeAndFailureIsEmpty) {
  GolfExportData data{};
  data.round.holeCount = 18;
  memset(data.round.courseName, 'C', 39);
  for (auto& p : data.round.players) {
    memset(p.name, 'P', 23);
    memset(p.tee, 'T', 11);
    for (int h = 0; h < 18; ++h) {
      p.score.in100[h] = 3;
      p.score.out100[h] = 2;
      p.score.putts[h] = 2;
    }
  }
  for (auto& par : data.round.par) par = 4;
  data.round.hasSi = true;
  for (int h = 0; h < 18; ++h) data.round.si[h] = h + 1;
  const char* nines[2] = {"ABCDEFGHIJK", "LMNOPQRSTUV"};
  std::array<uint8_t, GOLF_QR_BINARY_CAPACITY> scratch{};
  std::array<char, GOLF_QR_LINK_CAPACITY> link{};
  size_t bytes;
  ASSERT_TRUE(golfEncodeQrLink(data, nines, scratch.data(), scratch.size(), link.data(), link.size(), bytes));
  RecordProperty("binary_bytes", static_cast<int>(bytes));
  EXPECT_LT(bytes, 480u);
  EXPECT_LE(strlen(link.data()), 666u);
  const auto original = data;
  for (auto& p : data.round.players)
    for (int h = 0; h < 18; ++h) p.score.in100[h] = 255;
  EXPECT_FALSE(golfEncodeQrLink(data, nines, scratch.data(), scratch.size(), link.data(), link.size(), bytes));
  EXPECT_EQ(bytes, 0u);
  EXPECT_EQ(link[0], 0);
  data = original;
  EXPECT_FALSE(golfEncodeQrLink(data, nines, scratch.data(), 1, link.data(), link.size(), bytes));
  EXPECT_FALSE(golfEncodeQrLink(data, nines, scratch.data(), scratch.size(), link.data(), 12, bytes));
  data.detailed = false;
  EXPECT_FALSE(golfEncodeQrLink(data, nines, scratch.data(), scratch.size(), link.data(), link.size(), bytes));
}

TEST(GolfQrNavigation, DirectionalPagesClampAndFallbackSkipsQr) {
  using P = GolfExportPage;
  EXPECT_EQ(golfExportPageAfterSwipe(P::Qr, -1, true), P::Qr);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Qr, 1, true), P::Join);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Join, -1, true), P::Qr);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Join, 1, true), P::Report);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Report, -1, true), P::Join);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Report, 1, true), P::Report);
  EXPECT_EQ(golfExportPageAfterSwipe(P::Join, -1, false), P::Join);
}
