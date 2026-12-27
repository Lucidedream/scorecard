#pragma once

#include <chrono>
#include <cstdint>

namespace golfseason {

// Print indices follow the Clubhouse artwork catalog. Persisted choices start at 1.
enum class Major : uint8_t { Masters, Pga, UsOpen, Open, Count };
inline constexpr uint8_t AUTOMATIC = 0;
inline constexpr uint8_t ROTATE = static_cast<uint8_t>(Major::Count) + 1;

constexpr uint8_t choice(const Major major) { return static_cast<uint8_t>(major) + 1; }

struct Edition {
  Major major;
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t openingDay = 0;
  int16_t daysToStart = 0;

  constexpr bool tournamentWeek() const { return year != 0 && daysToStart <= 7; }
  constexpr int round() const { return year && daysToStart <= 0 ? 1 - daysToStart : 0; }
};

// Match Clubhouse's projected Sundays, including the 2028 Olympic schedule change.
constexpr std::chrono::sys_days finalSunday(const Major major, const std::chrono::year year) {
  using namespace std::chrono;
  constexpr month_day ANCHORS[] = {April / 8, May / 17, June / 15, July / 17};
  static_assert(sizeof(ANCHORS) / sizeof(ANCHORS[0]) == static_cast<unsigned>(Major::Count));
  if (major == Major::Open && year == std::chrono::year{2028}) return sys_days{year / August / 6};
  auto date = ANCHORS[static_cast<unsigned>(major)];
  if (int(year) == 2020) {
    if (major == Major::Masters) date = November / 15;
    if (major == Major::Pga) date = August / 9;
    if (major == Major::UsOpen) date = September / 20;
  } else if (major == Major::Pga && int(year) <= 2018) {
    date = int(year) <= 2006 && int(year) != 2005 ? August / 15 : August / 10;
    if (int(year) == 2016) date = July / 31;
  }
  const sys_days anchor{year / date};
  return anchor + (Sunday - weekday{anchor});
}

constexpr std::chrono::year_month_day calendarDay(const uint16_t dateYmd) {
  using namespace std::chrono;
  return {year{2000 + (dateYmd >> 9)}, month{(dateYmd >> 5) & 15u}, day{dateYmd & 31u}};
}

// Stamps cover Monday through Sunday, not the longer promotional artwork window.
constexpr Major stampWeek(const uint16_t dateYmd, const uint16_t today) {
  using namespace std::chrono;
  const auto date = calendarDay(dateYmd);
  if (!date.ok() || dateYmd > today) return Major::Count;
  const sys_days played{date};
  const auto sunday = played + (Sunday - weekday{played});
  for (unsigned i = 0; i < static_cast<unsigned>(Major::Count); ++i) {
    const auto major = static_cast<Major>(i);
    if (major == Major::Open && int(date.year()) == 2020) continue;
    if (sunday == finalSunday(major, date.year())) return major;
  }
  return Major::Count;
}

constexpr Edition select(const uint16_t dateYmd, const uint8_t preference, const Major rotation) {
  using namespace std::chrono;
  const bool manual = preference > AUTOMATIC && preference < ROTATE;
  Major selected = manual ? static_cast<Major>(preference - 1) : rotation;
  const auto local = calendarDay(dateYmd);
  if (preference == ROTATE || !local.ok() || local.year() < year{2021}) return {selected};

  const sys_days today{local};
  if (!manual) {
    // Distance to the nearest tournament day. Later editions win ties.
    days best = days::max();
    for (int offset = -1; offset <= 1; ++offset) {
      for (unsigned i = 0; i < static_cast<unsigned>(Major::Count); ++i) {
        const auto major = static_cast<Major>(i);
        const days delta = finalSunday(major, local.year() + years{offset}) - today;
        const days distance = delta < days{0} ? -delta : (delta > days{3} ? delta - days{3} : days{0});
        if (distance <= best) {
          best = distance;
          selected = major;
        }
      }
    }
  }

  // A past tournament can still be closest. Count down to its next edition.
  auto sunday = finalSunday(selected, local.year());
  if (sunday < today) sunday = finalSunday(selected, local.year() + years{1});
  const auto first = sunday - days{3};
  const year_month_day opening{first};
  return {selected, static_cast<uint16_t>(int(opening.year())), static_cast<uint8_t>(unsigned(opening.month())),
          static_cast<uint8_t>(unsigned(opening.day())), static_cast<int16_t>((first - today).count())};
}

}  // namespace golfseason
