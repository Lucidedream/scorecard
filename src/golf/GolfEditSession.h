#pragma once

#include <cstring>

#include "GolfPaths.h"

enum class GolfEditEntry { Start, Resume, LiveBlocked, OtherPending };

inline bool golfEditFilenameValid(const char* filename) {
  if (filename == nullptr) return false;
  const size_t length = strlen(filename);
  return filename[0] != '.' && length > 5 && length < GOLF_ROUND_FILENAME_BUFFER_SIZE &&
         strcmp(filename + length - 5, ".json") == 0 && strchr(filename, '/') == nullptr &&
         strchr(filename, '\\') == nullptr && strchr(filename, '\r') == nullptr && strchr(filename, '\n') == nullptr;
}

inline GolfEditEntry golfDecideEditEntry(bool liveResumable, const char* pending, const char* requested) {
  if (liveResumable) return GolfEditEntry::LiveBlocked;
  if (pending == nullptr || pending[0] == '\0') return GolfEditEntry::Start;
  return requested != nullptr && strcmp(pending, requested) == 0 ? GolfEditEntry::Resume : GolfEditEntry::OtherPending;
}
