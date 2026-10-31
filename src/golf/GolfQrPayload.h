#pragma once

#include "GolfRoundExport.h"

// The fragment is base64url; the only network-visible portion is this constant.
inline constexpr char GOLF_REPORT_BASE_URL[] = "https://lucidedream.github.io/scorecard/r/#";
inline constexpr size_t GOLF_QR_LINK_CAPACITY = 667;
inline constexpr size_t GOLF_QR_BINARY_CAPACITY = 468;

// Pure, allocation-free format-2 encoder. Yardages are packed once per tee;
// if they do not fit, retry without them. Caller owns the scratch and output buffers.
// Nine names are the selected nines, in round order; nullptr means unavailable.
// On failure written is zero and link is empty. Input is never modified.
bool golfEncodeQrLink(const GolfExportData& data, const char* const (&nineNames)[2], uint8_t* scratch,
                      size_t scratchCapacity, char* link, size_t linkCapacity, size_t& written);
