#include <HalStorage.h>
#include <PersistableStore.h>
#include <gtest/gtest.h>

#include <array>
#include <sstream>

#include "GolfCareerStats.h"
#include "GolfIndexMigrate.h"
#include "GolfPenalty.h"
#include "GolfRoundFile.h"
#include "GolfRoundStore.h"
#include "GolfStats.h"
#include "RoundArchive.h"
#include "src/activities/golf/GolfNavigation.h"
#include "src/activities/golf/GolfRoundMenuRows.h"

namespace {
std::string faultOp, faultPath, faultTo;
int faultOccurrence = 1;
bool injectFault(const char* op, const char* path, const char* to) {
  if (op != faultOp || std::string(path).find(faultPath) == std::string::npos ||
      (!faultTo.empty() && std::string(to).find(faultTo) == std::string::npos))
    return false;
  return --faultOccurrence == 0;
}
class GolfEditTest : public ::testing::Test {
 protected:
  std::array<std::array<char, GOLF_ROUND_FILENAME_BUFFER_SIZE>, 3> names{};
  GolfRound original{};
  GolfRound edited{};
  void SetUp() override {
    golfTestStorageRoot =
        std::filesystem::temp_directory_path() / (std::string("crosspoint-golf-edit-synthetic-") +
                                                  ::testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::remove_all(golfTestStorageRoot);
    std::filesystem::create_directories(golfTestStorageRoot / "golf");
    golfStorageFault = nullptr;
    ASSERT_TRUE(GOLF_ROUND_STORE.clear());
    for (int index = 0; index < 3; ++index) {
      GolfRound round{};
      initializeGolfPlayerDefaults(round);
      snprintf(round.courseName, sizeof(round.courseName), "Synthetic Course %d", index);
      round.holeCount = 9;
      round.nines[0] = 2;
      round.nines[1] = GOLF_NO_NINE;
      round.hasSi = true;
      for (int hole = 0; hole < 9; ++hole) {
        round.par[hole] = 4;
        round.si[hole] = hole + 1;
      }
      for (int slot : {0, 2}) {
        snprintf(round.players[slot].name, sizeof(round.players[slot].name), "Synthetic %d", slot);
        golfSetTee(round.players[slot], slot == 0 ? "Blue" : "White");
        for (int hole = 0; hole < 9; ++hole) {
          round.players[slot].yards[hole] = 400 + hole + slot;
          round.players[slot].score.in100[hole] = 3;
          round.players[slot].score.out100[hole] = 1;
          round.players[slot].score.putts[hole] = 2;
        }
      }
      ASSERT_EQ(RoundArchive::archive(round, names[index].data()), RoundArchiveResult::Complete);
    }
    ASSERT_TRUE(loadGolfRoundFile(primary().c_str(), original));
    edited = original;
    edited.players[0].score.in100[0] = 4;
    edited.players[2].score.putts[0] = 1;
    golfSetFairwayState(edited.players[0].score, 0, GolfFairwayState::Hit);
    golfSetGreensideBunker(edited.players[2].score, 0, true);
    ASSERT_TRUE(GOLF_ROUND_STORE.beginEdit(names[1].data(), edited));
  }
  void TearDown() override {
    golfStorageFault = nullptr;
    GOLF_ROUND_STORE.clear();
    std::filesystem::remove_all(golfTestStorageRoot);
  }
  std::string primary() const { return "/golf/rounds/" + std::string(names[1].data()); }
  std::string backup() const { return "/golf-backup/rounds/" + std::string(names[1].data()); }
  std::string read(const std::string& path) {
    std::ifstream file(golfTestStorageRoot / path.substr(1));
    return {std::istreambuf_iterator<char>(file), {}};
  }
  void write(const std::string& path, const std::string& body) {
    std::ofstream file(golfTestStorageRoot / path.substr(1));
    file << body;
  }
  std::vector<GolfIndexRow> rows() {
    std::ifstream file(golfTestStorageRoot / "golf/rounds/index.csv");
    std::string line;
    std::getline(file, line);
    std::vector<GolfIndexRow> result;
    result.reserve(8);
    while (std::getline(file, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      GolfIndexRow row{};
      EXPECT_TRUE(golfParseIndexRow(line.c_str(), row));
      result.push_back(row);
    }
    return result;
  }
  std::string editedJson() {
    JsonDocument doc;
    GOLF_ROUND_STORE.toJson(doc);
    doc.remove("editOf");
    std::string json;
    serializeJson(doc, json);
    return json;
  }
  void recover() {
    GolfIndexMigrator scratch;
    ASSERT_TRUE(RoundArchive::recoverIndex(scratch));
    const auto entries = rows();
    ASSERT_EQ(entries.size(), 6u);
    for (const auto& entry : entries) {
      GolfRound loaded{};
      ASSERT_TRUE(loadGolfRoundFile(("/golf/rounds/" + std::string(entry.file)).c_str(), loaded));
      EXPECT_EQ(entry.strokes, golfScore(loaded, loaded.players[entry.playerSlot].score));
    }
  }
};

TEST_F(GolfEditTest, ReplacePreservesMetadataOrderAndRotatesEveryBackup) {
  const std::string originalBackup = read(backup());
  const auto originalRows = rows();
  // A caller cannot smuggle metadata changes through the score-only operation.
  strcpy(edited.courseName, "Forbidden metadata change");
  edited.dateYmd = 0;
  edited.players[0].yards[0] = 1;
  strcpy(edited.players[2].name, "Changed");
  ASSERT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::Complete);
  EXPECT_FALSE(Storage.exists(GolfRoundStore::getEditFilePath()));
  const auto changedRows = rows();
  ASSERT_EQ(changedRows.size(), originalRows.size());
  for (size_t i = 0; i < changedRows.size(); ++i) EXPECT_STREQ(changedRows[i].file, originalRows[i].file);
  EXPECT_EQ(changedRows[2].strokes, originalRows[2].strokes + 1);
  EXPECT_EQ(changedRows[2].fairways, 1);
  EXPECT_EQ(changedRows[2].fairwayHoles, 1);
  EXPECT_EQ(changedRows[3].putts, originalRows[3].putts - 1);
  GolfRound loaded{};
  ASSERT_TRUE(loadGolfRoundFile(primary().c_str(), loaded));
  EXPECT_EQ(memcmp(loaded.courseName, original.courseName, sizeof(original.courseName)), 0);
  EXPECT_EQ(loaded.dateYmd, original.dateYmd);
  EXPECT_EQ(loaded.holeCount, original.holeCount);
  EXPECT_EQ(memcmp(loaded.par, original.par, sizeof(original.par)), 0);
  EXPECT_EQ(memcmp(loaded.si, original.si, sizeof(original.si)), 0);
  EXPECT_EQ(memcmp(loaded.nines, original.nines, sizeof(original.nines)), 0);
  for (int slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    EXPECT_EQ(memcmp(loaded.players[slot].name, original.players[slot].name, sizeof(original.players[slot].name)), 0);
    EXPECT_EQ(memcmp(loaded.players[slot].tee, original.players[slot].tee, sizeof(original.players[slot].tee)), 0);
    EXPECT_EQ(memcmp(loaded.players[slot].yards, original.players[slot].yards, sizeof(original.players[slot].yards)),
              0);
  }
  const std::string stem = std::string(names[1].data()).substr(0, strlen(names[1].data()) - 5);
  EXPECT_EQ(read("/golf-backup/rounds/edits/" + stem + ".1.json"), originalBackup);
  const std::string firstEdit = read(backup());
  edited = loaded;
  edited.players[0].score.in100[0]++;
  ASSERT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::Complete);
  EXPECT_EQ(read("/golf-backup/rounds/edits/" + stem + ".2.json"), firstEdit);
  EXPECT_EQ(read("/golf-backup/rounds/edits/" + stem + ".1.json"), originalBackup);
  EXPECT_EQ(read(primary()), read(backup()));
}

TEST_F(GolfEditTest, CareerStatsIncludesPlayerAfterLastHoleIsEdited) {
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  snprintf(round.courseName, sizeof(round.courseName), "Synthetic Eighteen");
  round.holeCount = 18;
  for (uint8_t hole = 0; hole < 18; ++hole) round.par[hole] = 4;
  for (const uint8_t slot : {0, 2}) {
    golfSetTee(round.players[slot], "Blue");
    for (uint8_t hole = 0; hole < 18; ++hole) {
      round.players[slot].score.in100[hole] = 2;
      round.players[slot].score.out100[hole] = 3;
      round.players[slot].score.putts[hole] = 2;
    }
  }
  round.players[0].score.in100[4] = 0;
  round.players[0].score.out100[4] = 0;
  round.players[0].score.putts[4] = 0;

  ASSERT_TRUE(GOLF_ROUND_STORE.clear());
  char filename[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  ASSERT_EQ(RoundArchive::archive(round, filename), RoundArchiveResult::Complete);
  const std::string path = "/golf/rounds/" + std::string(filename);
  GolfRound loaded{};
  ASSERT_TRUE(loadGolfRoundFile(path.c_str(), loaded));
  GolfCareerTally incomplete{}, otherPlayer{};
  golfFoldCareerRound(loaded, 0, incomplete);
  golfFoldCareerRound(loaded, 2, otherPlayer);
  EXPECT_EQ(incomplete.rounds, 0u);
  EXPECT_EQ(otherPlayer.rounds, 1u);
  EXPECT_EQ(otherPlayer.strokes, 90u);

  loaded.players[0].score.in100[4] = 2;
  loaded.players[0].score.out100[4] = 3;
  loaded.players[0].score.putts[4] = 2;
  ASSERT_EQ(RoundArchive::replace(filename, loaded), RoundArchiveResult::Complete);
  GolfRound reopened{};
  ASSERT_TRUE(loadGolfRoundFile(path.c_str(), reopened));
  GolfCareerTally afterEdit{};
  golfFoldCareerRound(reopened, 0, afterEdit);
  EXPECT_EQ(afterEdit.rounds, 1u);
  EXPECT_EQ(afterEdit.strokes, 90u);
  EXPECT_EQ(afterEdit.holesPlayed, 18u);
}

TEST_F(GolfEditTest, SessionPersistsEditOfHolePlayerAndLeavesLiveStateUntouched) {
  write("/golf/state.json", "synthetic live sentinel");
  auto& round = GOLF_ROUND_STORE.getRound();
  round.currentHole = 7;
  round.currentPlayer = 2;
  ASSERT_TRUE(GOLF_ROUND_STORE.saveToFile());
  round.currentHole = 0;
  round.currentPlayer = 0;
  JsonDocument coldBoot;
  GOLF_ROUND_STORE.toJson(coldBoot);
  coldBoot.remove("editOf");
  ASSERT_TRUE(GOLF_ROUND_STORE.fromJson(coldBoot.as<JsonVariantConst>()));
  EXPECT_FALSE(GOLF_ROUND_STORE.isEditing());
  ASSERT_TRUE(GOLF_ROUND_STORE.loadEdit());
  EXPECT_TRUE(GOLF_ROUND_STORE.isEditing());
  EXPECT_FALSE(GOLF_ROUND_STORE.isArchived());
  EXPECT_STREQ(GOLF_ROUND_STORE.editedFilename(), names[1].data());
  EXPECT_EQ(round.currentHole, 7);
  EXPECT_EQ(round.currentPlayer, 2);
  EXPECT_EQ(read("/golf/state.json"), "synthetic live sentinel");
  EXPECT_FALSE(GOLF_ROUND_STORE.loadFromFile());
  ASSERT_TRUE(GOLF_ROUND_STORE.clear());
  EXPECT_EQ(read("/golf/state.json"), "synthetic live sentinel");
}

TEST_F(GolfEditTest, InvalidEditDocumentCannotOverwriteTheSession) {
  const auto before = GOLF_ROUND_STORE.getRound();
  write("/golf/edit.json", R"({"editOf":"../escape.json","v":6})");
  EXPECT_FALSE(GOLF_ROUND_STORE.loadEdit());
  EXPECT_TRUE(GOLF_ROUND_STORE.isEditing());
  EXPECT_EQ(memcmp(&GOLF_ROUND_STORE.getRound(), &before, sizeof(before)), 0);
}

TEST_F(GolfEditTest, SaveFailureAfterIndexDropRetainsPrimaryAndSessionAndIsRebuildable) {
  const auto before = read(primary());
  const std::array<std::array<const char*, 3>, 6> faults{{{{"open", ".json.new", ""}},
                                                          {{"write", ".json.new", ""}},
                                                          {{"sync", ".json.new", ""}},
                                                          {{"read", ".json.new", ""}},
                                                          {{"rename", ".json", ".json.old"}},
                                                          {{"rename", ".json.new", ".json"}}}};
  for (const auto& fault : faults) {
    faultOp = fault[0];
    faultPath = fault[1];
    faultTo = fault[2];
    faultOccurrence = 1;
    golfStorageFault = injectFault;
    EXPECT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::FailedBeforeCommit)
        << faultOp << " " << faultPath;
    golfStorageFault = nullptr;
    EXPECT_EQ(read(primary()), before);
    EXPECT_EQ(read(backup()), before);
    EXPECT_FALSE(Storage.exists("/golf-backup/rounds/edits"));
    EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
    recover();
  }
  ASSERT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::Complete);
  recover();
}

TEST_F(GolfEditTest, LaterSaveFailuresAlsoRollBackAndPermitRetry) {
  struct Fault {
    const char* op;
    const char* path;
    const char* to;
    int occurrence;
  };
  const Fault faults[] = {
      {"sync", "index.csv.new", "", 2},
      {"rename", "index.csv", "index.csv.bak", 2},
      {"rename", "index.csv.new", "index.csv", 2},
  };
  const auto before = read(primary());
  for (const auto& fault : faults) {
    faultOp = fault.op;
    faultPath = fault.path;
    faultTo = fault.to;
    faultOccurrence = fault.occurrence;
    golfStorageFault = injectFault;
    EXPECT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::FailedBeforeCommit)
        << fault.op << " " << fault.path;
    golfStorageFault = nullptr;
    EXPECT_EQ(read(primary()), before);
    EXPECT_EQ(read(backup()), before);
    EXPECT_FALSE(Storage.exists("/golf-backup/rounds/edits"));
    EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
    recover();
  }
  ASSERT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::Complete);
  recover();
}

TEST_F(GolfEditTest, BackupRotationFailuresAfterCommitAreCompletedByRecovery) {
  const std::array<std::array<const char*, 3>, 6> faults{{
      {{"mkdir", "/edits", ""}},
      {{"rename", "/golf-backup/rounds/round-", "/edits/"}},
      {{"open", "/golf-backup/rounds/round-", ""}},
      {{"write", "/golf-backup/rounds/round-", ""}},
      {{"sync", "/golf-backup/rounds/round-", ""}},
      {{"read", "/golf-backup/rounds/round-", ""}},
  }};
  for (const auto& fault : faults) {
    const auto before = read(backup());
    edited.players[0].score.in100[0]++;
    if (GOLF_ROUND_STORE.isEditing()) {
      GOLF_ROUND_STORE.setRound(edited);
      ASSERT_TRUE(GOLF_ROUND_STORE.saveToFile());
    } else {
      ASSERT_TRUE(GOLF_ROUND_STORE.beginEdit(names[1].data(), edited));
    }
    faultOp = fault[0];
    faultPath = fault[1];
    faultTo = fault[2];
    faultOccurrence = 1;
    golfStorageFault = injectFault;
    EXPECT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::CommittedCleanupPending)
        << faultOp << " " << faultPath;
    golfStorageFault = nullptr;
    EXPECT_NE(read(primary()), before);
    EXPECT_EQ(read(primary() + ".old"), before);
    EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
    recover();
    EXPECT_EQ(read(backup()), read(primary()));
    EXPECT_FALSE(Storage.exists((primary() + ".old").c_str()));
    bool originalRetained = false;
    for (const auto& entry : std::filesystem::directory_iterator(golfTestStorageRoot / "golf-backup/rounds/edits")) {
      std::ifstream file(entry.path());
      const std::string contents{std::istreambuf_iterator<char>(file), {}};
      originalRetained |= contents == before;
    }
    EXPECT_TRUE(originalRetained);
    EXPECT_TRUE(GOLF_ROUND_STORE.cleanupSavedEdit());
    EXPECT_FALSE(Storage.exists(GolfRoundStore::getEditFilePath()));
  }
}

TEST_F(GolfEditTest, FinalSessionCleanupFailureReportsCommittedAndHomeCleansItSilently) {
  faultOp = "remove";
  faultPath = "/golf/edit.json";
  faultTo.clear();
  faultOccurrence = 1;
  golfStorageFault = injectFault;
  EXPECT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::CommittedCleanupPending);
  golfStorageFault = nullptr;
  EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
  GolfRound loaded{};
  ASSERT_TRUE(loadGolfRoundFile(primary().c_str(), loaded));
  EXPECT_EQ(loaded.players[0].score.in100[0], edited.players[0].score.in100[0]);
  recover();
  EXPECT_TRUE(GOLF_ROUND_STORE.cleanupSavedEdit());
  EXPECT_FALSE(GOLF_ROUND_STORE.isEditing());
  EXPECT_FALSE(Storage.exists(GolfRoundStore::getEditFilePath()));
}

TEST_F(GolfEditTest, CommittedPrimaryOrIndexCleanupFailuresNeverRotateAgain) {
  for (bool oldPrimary : {true, false}) {
    if (!GOLF_ROUND_STORE.isEditing()) ASSERT_TRUE(GOLF_ROUND_STORE.beginEdit(names[1].data(), edited));
    faultOp = "remove";
    faultPath = oldPrimary ? ".json.old" : "index.csv.bak";
    faultTo.clear();
    faultOccurrence = oldPrimary ? 1 : 2;
    golfStorageFault = injectFault;
    EXPECT_EQ(RoundArchive::replace(names[1].data(), edited), RoundArchiveResult::CommittedCleanupPending);
    golfStorageFault = nullptr;
    EXPECT_TRUE(GOLF_ROUND_STORE.cleanupSavedEdit());
    recover();
    EXPECT_FALSE(Storage.exists(GolfRoundStore::getEditFilePath()));
    EXPECT_FALSE(Storage.exists((primary() + ".old").c_str()));
  }
}

TEST_F(GolfEditTest, HomeKeepsSessionWhenItDiffersFromPrimary) {
  EXPECT_FALSE(GOLF_ROUND_STORE.cleanupSavedEdit());
  EXPECT_TRUE(GOLF_ROUND_STORE.isEditing());
  EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
}

TEST_F(GolfEditTest, PublishedPrimaryRecoveryCompletesBackupRotationBeforeSessionCleanup) {
  const auto before = read(primary());
  const auto after = editedJson();
  write(primary() + ".new", after);
  write("/golf/rounds/index.csv", GOLF_INDEX_HEADER);
  ASSERT_TRUE(Storage.rename(primary().c_str(), (primary() + ".old").c_str()));
  ASSERT_TRUE(Storage.rename((primary() + ".new").c_str(), primary().c_str()));
  ASSERT_TRUE(GOLF_ROUND_STORE.cleanupSavedEdit());
  EXPECT_EQ(read(primary()), after);
  EXPECT_EQ(read(backup()), after);
  const auto stem = std::string(names[1].data()).substr(0, strlen(names[1].data()) - 5);
  EXPECT_EQ(read("/golf-backup/rounds/edits/" + stem + ".1.json"), before);
  EXPECT_FALSE(Storage.exists(GolfRoundStore::getEditFilePath()));
  EXPECT_FALSE(GOLF_ROUND_STORE.isEditing());
  recover();
  EXPECT_FALSE(Storage.exists((primary() + ".old").c_str()));
  EXPECT_FALSE(Storage.exists(("/golf-backup/rounds/edits/" + stem + ".2.json").c_str()));
}

TEST_F(GolfEditTest, UnchangedSessionCleanupRecoversCrashAfterIndexDrop) {
  GOLF_ROUND_STORE.setRound(original);
  ASSERT_TRUE(GOLF_ROUND_STORE.saveToFile());
  write("/golf/rounds/index.csv", GOLF_INDEX_HEADER);
  EXPECT_TRUE(GOLF_ROUND_STORE.cleanupSavedEdit());
  EXPECT_FALSE(GOLF_ROUND_STORE.isEditing());
  EXPECT_EQ(rows().size(), 6u);
}

TEST_F(GolfEditTest, RecoveryAtEachPublicationCrashPointKeepsPrimaryAndRebuildsIndex) {
  const auto before = read(primary());
  const auto after = editedJson();
  for (int crashPoint = -1; crashPoint < 4; ++crashPoint) {
    write(primary(), before);
    if (crashPoint >= 0) write(primary() + ".new", after);
    write("/golf/rounds/index.csv", GOLF_INDEX_HEADER);
    if (crashPoint >= 1) ASSERT_TRUE(Storage.rename(primary().c_str(), (primary() + ".old").c_str()));
    if (crashPoint >= 2) ASSERT_TRUE(Storage.rename((primary() + ".new").c_str(), primary().c_str()));
    // After re-append, .old remains until cleanup. Rebuilding is idempotent.
    if (crashPoint == 3) {
      GolfIndexMigrator scratch;
      // A well-formed but stale index is also replaced on artifact recovery.
      ASSERT_TRUE(RoundArchive::recoverIndex(scratch));
      write(primary() + ".old", before);
    }
    recover();
    EXPECT_EQ(read(primary()), crashPoint >= 2 ? after : before);
    EXPECT_FALSE(Storage.exists((primary() + ".new").c_str()));
    EXPECT_FALSE(Storage.exists((primary() + ".old").c_str()));
    EXPECT_TRUE(Storage.exists(GolfRoundStore::getEditFilePath()));
  }
}

TEST(GolfEditPolicy, OneSessionAndHomeResume) {
  EXPECT_EQ(golfDecideEditEntry(true, "", "a.json"), GolfEditEntry::LiveBlocked);
  EXPECT_EQ(golfDecideEditEntry(false, "a.json", "b.json"), GolfEditEntry::OtherPending);
  EXPECT_EQ(golfDecideEditEntry(false, "a.json", "a.json"), GolfEditEntry::Resume);
  EXPECT_EQ(golfDecideEditEntry(false, "", "a.json"), GolfEditEntry::Start);
  const auto edit = golfHomeWithEdit(golfDecideHomeEntry(false, true, false, false, 0), true);
  EXPECT_TRUE(edit.resumeEdit);
  EXPECT_TRUE(edit.showResume);
  EXPECT_FALSE(edit.showNew);
  const auto live = golfHomeWithEdit(golfDecideHomeEntry(false, true, true, true, 9), true);
  EXPECT_FALSE(live.resumeEdit);
  EXPECT_TRUE(live.showResume);
  EXPECT_TRUE(live.showNew);
  EXPECT_FALSE(golfEditFilenameValid("../bad.json"));
}
TEST(GolfEditPolicy, EditMenuOnlyOffersItsFiveActions) {
  EXPECT_EQ(golfmenu::rowCount(true), 5);
  const golfmenu::Row expected[] = {golfmenu::VIEW_CARD, golfmenu::HOLE_MAP, golfmenu::SAVE_CHANGES,
                                    golfmenu::DISCARD_CHANGES, golfmenu::TIPS};
  for (int i = 0; i < 5; ++i) EXPECT_EQ(golfmenu::rowAt(i, true), expected[i]);
  EXPECT_EQ(golfmenu::rowAt(-1, true), golfmenu::ROW_COUNT);
  EXPECT_EQ(golfmenu::rowAt(5, true), golfmenu::ROW_COUNT);
}
}  // namespace
