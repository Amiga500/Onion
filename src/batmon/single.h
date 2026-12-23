#ifndef BATMON_SINGLE_H__
#define BATMON_SINGLE_H__

#include <stdbool.h>

#include "utils/file.h"

#ifndef BATMON_LOCK_KEY
#define BATMON_LOCK_KEY "/tmp/batmon"
#endif

// One batmon at a time. runtime.sh and keymon start it again when it is
// gone, and two of them wrote the battery log, the warnings and
// /tmp/percBat twice. file_lock()'s lock is close-on-exec, so axp_test,
// which batmon runs every 15 s, does not hold it on, and the kernel
// releases it when batmon ends, even after a crash. The descriptor stays
// open for batmon's whole life. False when another batmon holds it.
static inline bool batmon_takeOnlyLock(void)
{
    return file_lock(BATMON_LOCK_KEY, 0) >= 0;
}

#endif // BATMON_SINGLE_H__
