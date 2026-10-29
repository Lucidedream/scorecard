#include <PersistableStore.h>
#include <HalStorage.h>

bool PersistableStoreBase::writeDocToFile(const char* path, const JsonDocument& doc) {
  if (doc.overflowed() || golfStorageFails("persist", path)) return false;
  std::ofstream file(golfTestStorageRoot / (path + 1));
  return file && serializeJson(doc, file) > 0 && bool(file);
}
bool PersistableStoreBase::readDocFromFile(const char* path, JsonDocument& doc) {
  std::ifstream file(golfTestStorageRoot / (path + 1));
  return file && !deserializeJson(doc, file);
}
