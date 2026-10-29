#include "HalSleepLog.h"

#if GOLF_SLEEP_LOG
#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Rtc.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <esp_system.h>

#include <cstring>

#include "SleepLogFormat.h"

#if !FREEINK_DEVICE_X4PRO || !CROSSPOINT_GOLF
#error GOLF_SLEEP_LOG requires golf-x4pro
#endif

namespace {
constexpr char PATH[] = "/.crosspoint/sleep-log.csv";
constexpr char ROTATED_PATH[] = "/.crosspoint/sleep-log.1.csv";
constexpr uint32_t MAGIC = 0x534C4F47;
RTC_DATA_ATTR uint32_t sleepMagic = 0;
RTC_DATA_ATTR int64_t sleepTime = -1;
// Used only synchronously at boot/sleep, never from a render task.
static char rowBuffer[240];

int64_t rtcNow() {
  Rtc rtc;
  Rtc::DateTime dt;
  if (!rtc.begin() || !rtc.now(dt)) return -1;
  return SleepLogFormat::seconds(dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
}

void append(const char* event, int64_t now, const char* note) {
  if (!Storage.ready()) return;
  const BatteryMonitor battery;
  const auto status = battery.readStatus();
  const size_t length =
      SleepLogFormat::row(rowBuffer, sizeof(rowBuffer), event, now, status.percentageKnown ? status.percentage : -1,
                          status.millivoltsKnown ? status.millivolts : -1, status.chargingKnown ? status.charging : -1,
                          esp_sleep_get_wakeup_cause(), esp_reset_reason(), millis(), note);
  if (!length || !Storage.ensureDirectoryExists("/.crosspoint")) {
    LOG_ERR("SLPLOG", "Cannot prepare sleep log row");
    return;
  }
  bool rotate = false;
  {
    auto file = Storage.open(PATH, O_RDONLY);
    if (file) rotate = SleepLogFormat::shouldRotate(file.size());
  }
  if (rotate) {
    if ((Storage.exists(ROTATED_PATH) && !Storage.remove(ROTATED_PATH)) || !Storage.rename(PATH, ROTATED_PATH)) {
      LOG_ERR("SLPLOG", "Sleep log rotation failed");
      return;
    }
  }
  auto file = Storage.open(PATH, O_WRONLY | O_CREAT | O_APPEND);
  if (!file ||
      (file.size() == 0 &&
       file.write(SleepLogFormat::HEADER, sizeof(SleepLogFormat::HEADER) - 1) != sizeof(SleepLogFormat::HEADER) - 1) ||
      file.write(rowBuffer, length) != length || !file.sync()) {
    LOG_ERR("SLPLOG", "Sleep log append failed");
  }
}

void elapsedNote(char* out, size_t capacity, int64_t now) {
  const int64_t elapsed = sleepMagic == MAGIC ? SleepLogFormat::duration(sleepTime, now) : -1;
  snprintf(out, capacity, "asleep_s=%lld", static_cast<long long>(elapsed));
}
}  // namespace

void HalSleepLog::wake() {
  const int64_t now = rtcNow();
  char note[128];
  elapsedNote(note, sizeof(note), now);
  // Address-only transactions: no register writes or IMU configuration.
  constexpr uint8_t ADDRESSES[] = {0x18, 0x19, 0x68, 0x69, 0x6A, 0x6B};
  auto& bus = BoardConfig::ACTIVE.sensors.i2cBus == 1 ? Wire1 : Wire;
  size_t used = strlen(note);
  for (const uint8_t addr : ADDRESSES) {
    bus.beginTransmission(addr);
    const bool ack = bus.endTransmission() == 0;
    used += snprintf(note + used, sizeof(note) - used, ";imu_%02x=%u", addr, ack);
  }
  append("wake", now, note);
  sleepMagic = 0;
  sleepTime = -1;
}

void HalSleepLog::sleep(bool timeout) {
  sleepTime = rtcNow();
  sleepMagic = MAGIC;
  append("sleep", sleepTime, timeout ? "timeout" : "button");
}
#endif
