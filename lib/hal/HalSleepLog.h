#pragma once

#if GOLF_SLEEP_LOG
namespace HalSleepLog {
void wake();
void sleep(bool timeout);
}  // namespace HalSleepLog
#endif
