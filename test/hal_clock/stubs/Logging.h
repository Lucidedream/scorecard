#pragma once
inline void clockTestLog(const char*, const char*, ...) {}
#define LOG_INF(...) clockTestLog(__VA_ARGS__)
#define LOG_ERR(...) clockTestLog(__VA_ARGS__)
