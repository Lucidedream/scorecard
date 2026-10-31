#pragma once

#include <cstddef>
#include <cstdint>

// Adapted from ricmoo/QRCode v0.0.1 (MIT, license in GolfQrCode.cpp).
// Byte mode, versions 1..20 / ECC M. Workspace belongs to the activity.
namespace golfqr {
inline constexpr uint8_t MAX_VERSION = 20;
inline constexpr uint8_t SIZE = 97;
inline constexpr size_t MAX_PAYLOAD = 666;
struct Code {
  uint8_t modules[1177]{};
  uint8_t size = 0;
  uint8_t version = 0;
  uint8_t mask = 0;
};
struct Workspace {
  uint8_t codewords[1085]{};
  uint8_t correction[1085]{};
  uint8_t functions[1177]{};
};
bool encode(Code& code, Workspace& workspace, const char* payload, uint8_t minimumVersion = 1);
uint8_t versionForBytes(size_t length, uint8_t minimumVersion = 1);
bool module(const Code& code, uint8_t x, uint8_t y);
}  // namespace golfqr
