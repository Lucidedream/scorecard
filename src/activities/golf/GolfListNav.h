#pragma once

#include <components/lists/list.h>

namespace golfui {

// Custom tile/card layouts still consume the SDK's input requests and publish
// their measured page size; they do not call the SDK list renderer.
inline void syncWindowedNav(freeink::ui::ListNav& nav, const int count, const int pageRows) {
  // Builders run on the single render task; reuse the large SDK props off-stack.
  static freeink::ui::ListProps props;
  const int16_t rows = static_cast<int16_t>(pageRows > 0 ? pageRows : 1);
  nav.syncToProps({0, 0, 1, rows}, 1, 0, count, props);
  nav.drawnCount = count;
  nav.onListRendered(static_cast<uint16_t>(nav.top), rows, true);
}

}  // namespace golfui
