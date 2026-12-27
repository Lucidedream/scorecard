#pragma once

#include <PersistableStore.h>

#include <memory>

#include "GolfArchiveMarker.h"
#include "GolfEditSession.h"
#include "GolfRound.h"

class GolfRoundStore : public PersistableStore<GolfRoundStore> {
  GolfRoundStore() { initializeGolfPlayerDefaults(round); }

  friend class PersistableStore<GolfRoundStore>;

 public:
  static const char* getFilePath() { return "/golf/state.json"; }

  static const char* getEditFilePath() { return "/golf/edit.json"; }
  const char* activeFilePath() const { return isEditing() ? getEditFilePath() : getFilePath(); }
  bool isEditing() const { return editOf[0] != '\0'; }
  const char* editedFilename() const { return editOf; }
  bool beginEdit(const char* filename, const GolfRound& source);
  bool loadEdit();
  bool cleanupSavedEdit();
  void releaseEdit();

  GolfRound& getRound() { return round; }
  const GolfRound& getRound() const { return round; }
  void setRound(const GolfRound& value) {
    round = value;
    clearGolfArchiveMarker(archiveMarker);
  }

  bool isArchived() const { return isGolfArchiveMarked(archiveMarker); }
  const char* archivedFilename() const { return golfArchivedFilename(archiveMarker); }
  bool markArchivedAs(const char* filename);

  bool saveToFile() const;
  bool loadFromFile();
#if FREEINK_DEVICE_X4PRO
  std::unique_ptr<GolfRound> previewLiveRound() const;
#endif
  bool clear();

  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

 private:
  char editOf[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  GolfRound round{};
  GolfArchiveMarker archiveMarker{};
};

#define GOLF_ROUND_STORE GolfRoundStore::getInstance()
