#include "window_monitor_profiles_policy.h"

#include <string.h>

static BOOL SameId(const char* first, const char* second) {
    return first && second && _stricmp(first, second) == 0;
}

static int Find(const ConnectedMonitor* items, int count, const char* id) {
    for (int i = 0; i < count; ++i)
        if (SameId(items[i].id, id)) return i;
    return -1;
}

static int Primary(const ConnectedMonitor* items, int count) {
    for (int i = 0; i < count; ++i)
        if (items[i].primary) return i;
    return count > 0 ? 0 : -1;
}

int WindowMonitorProfiles_SelectStartup(
    const ConnectedMonitor* current, int count, const BOOL* known,
    const char* lastActive, const char* legacyId) {
    for (int i = 0; i < count; ++i)
        if (!current[i].primary && !known[i]) return i;
    int target = Find(current, count, lastActive);
    if (target < 0) target = Find(current, count, legacyId);
    return target < 0 ? Primary(current, count) : target;
}

int WindowMonitorProfiles_SelectChange(
    const ConnectedMonitor* previous, int previousCount,
    const ConnectedMonitor* current, int count, const char* activeId) {
    for (int i = 0; i < count; ++i)
        if (!current[i].primary &&
            Find(previous, previousCount, current[i].id) < 0) return i;
    return Find(current, count, activeId) < 0
        ? Primary(current, count) : -1;
}
