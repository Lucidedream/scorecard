#pragma once
#include <fcntl.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

inline std::filesystem::path golfTestStorageRoot;
using GolfStorageFault = bool (*)(const char*, const char*, const char*);
inline GolfStorageFault golfStorageFault = nullptr;
inline bool golfStorageFails(const char* op, const std::string& path, const char* to = "") {
  return golfStorageFault && golfStorageFault(op, path.c_str(), to);
}
class HalFile {
  std::string logical;
  std::filesystem::path path;
  std::shared_ptr<std::fstream> stream;
  std::vector<std::filesystem::path> children;
  size_t child = 0;
  bool directory = false;

 public:
  HalFile() = default;
  explicit HalFile(const char* p, int flags = O_RDONLY) : logical(p), path(golfTestStorageRoot / (p + 1)) {
    if (golfStorageFails("open", logical)) return;
    directory = std::filesystem::is_directory(path);
    if (directory) {
      children.reserve(32);
      for (const auto& entry : std::filesystem::directory_iterator(path)) children.push_back(entry.path());
      std::sort(children.begin(), children.end());
    } else {
      auto mode = std::ios::binary | ((flags & O_WRONLY) ? std::ios::out : std::ios::in);
      if (flags & O_TRUNC) mode |= std::ios::trunc;
      stream = std::make_shared<std::fstream>(path, mode);
    }
  }
  explicit operator bool() const { return directory || (stream && stream->is_open()); }
  bool isDirectory() const { return directory; }
  HalFile openNextFile() {
    if (child >= children.size()) return {};
    const auto relative = children[child++].lexically_relative(golfTestStorageRoot);
    return HalFile(("/" + relative.string()).c_str());
  }
  size_t getName(char* out, size_t size) {
    const auto name = path.filename().string();
    if (name.size() >= size) return 0;
    memcpy(out, name.c_str(), name.size() + 1);
    return name.size();
  }
  int available() { return stream && stream->peek() != EOF; }
  int read(void* out, size_t size) {
    if (!stream || golfStorageFails("read", logical)) return -1;
    stream->read(static_cast<char*>(out), size);
    return static_cast<int>(stream->gcount());
  }
  size_t write(const void* data, size_t size) {
    if (!stream || golfStorageFails("write", logical)) return 0;
    stream->write(static_cast<const char*>(data), size);
    return *stream ? size : 0;
  }
  bool sync() {
    if (!stream || golfStorageFails("sync", logical)) return false;
    stream->flush();
    return bool(*stream);
  }
  void close() {
    stream.reset();
    directory = false;
  }
};
class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage instance;
    return instance;
  }
  bool exists(const char* p) { return std::filesystem::exists(golfTestStorageRoot / (p + 1)); }
  bool ensureDirectoryExists(const char* p) {
    if (golfStorageFails("mkdir", p)) return false;
    std::filesystem::create_directories(golfTestStorageRoot / (p + 1));
    return true;
  }
  bool remove(const char* p) {
    if (golfStorageFails("remove", p)) return false;
    return std::filesystem::remove(golfTestStorageRoot / (p + 1));
  }
  bool rename(const char* p, const char* to) {
    if (golfStorageFails("rename", p, to) || exists(to)) return false;
    std::error_code error;
    std::filesystem::rename(golfTestStorageRoot / (p + 1), golfTestStorageRoot / (to + 1), error);
    return !error;
  }
  HalFile open(const char* p, int flags = O_RDONLY) { return HalFile(p, flags); }
  bool openFileForRead(const char*, const char* p, HalFile& out) {
    out = open(p);
    return bool(out);
  }
};
#define Storage HalStorage::getInstance()
