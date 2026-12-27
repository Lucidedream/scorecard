#pragma once

#include <cstddef>
#include <cstdint>

inline constexpr size_t GOLF_SLUG_BUFFER_SIZE = 41;
inline constexpr size_t GOLF_DATE_BUFFER_SIZE = 11;
inline constexpr size_t GOLF_ROUND_FILENAME_BUFFER_SIZE = 64;

bool golfSlug(const char* courseName, char* output, size_t outputSize);
bool golfFormatDate(uint16_t dateYmd, char* output, size_t outputSize);
bool golfParseDate(const char* date, uint16_t& dateYmd);
// Converts a system-clock Unix timestamp to the packed local calendar date used
// on disk. Years before 2020 are treated as an unset clock.
bool golfDateFromTimestamp(int64_t timestamp, int16_t utcOffsetMinutes, uint16_t& dateYmd);
// Uses the process timezone (including DST) configured by the clock settings.
bool golfDateFromLocalTimestamp(int64_t timestamp, uint16_t& dateYmd);
uint16_t golfToday();
uint16_t golfArchiveNumber(const char* filename);
bool golfRoundFilename(uint16_t roundSequence, const char* courseName, uint16_t collisionSuffix, char* output,
                       size_t outputSize);

struct GolfCourse;
bool golfCourseMapsDir(const GolfCourse& course, char* output, size_t outputSize);
