#pragma once
inline constexpr int WL_CONNECTED = 3;
struct TestWifi {
  int status() const { return WL_CONNECTED; }
};
inline TestWifi WiFi;
