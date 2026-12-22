#include "window_core_internal.h"
#include "window_monitor_profiles_topology.h"

typedef struct {
    ConnectedMonitor* items;
    int count;
} MonitorEnumeration;

BOOL WindowMonitorProfiles_SameId(const char* first, const char* second) {
    return first && second && _stricmp(first, second) == 0;
}

static BOOL CALLBACK CollectMonitor(HMONITOR monitor, HDC dc, LPRECT rect,
                                    LPARAM parameter) {
    (void)dc;
    (void)rect;
    MonitorEnumeration* enumeration = (MonitorEnumeration*)parameter;
    if (enumeration->count >= PROFILE_LIMIT) return TRUE;
    ConnectedMonitor* item = &enumeration->items[enumeration->count];
    memset(item, 0, sizeof(*item));
    item->info.cbSize = sizeof(item->info);
    wchar_t wideId[PROFILE_ID_SIZE] = {0};
    if (!GetMonitorInfoW(monitor, (MONITORINFO*)&item->info) ||
        !WindowCore_GetPersistentMonitorIdW(
            item->info.szDevice, wideId, _countof(wideId)) ||
        WideCharToMultiByte(CP_UTF8, 0, wideId, -1, item->id,
                            sizeof(item->id), NULL, NULL) <= 0) return TRUE;
    item->primary = (item->info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    ++enumeration->count;
    return TRUE;
}

int WindowMonitorProfiles_EnumerateConnected(
    ConnectedMonitor items[PROFILE_LIMIT]) {
    MonitorEnumeration enumeration = {items, 0};
    EnumDisplayMonitors(NULL, NULL, CollectMonitor, (LPARAM)&enumeration);
    return enumeration.count;
}

int WindowMonitorProfiles_ConnectedIndex(
    const ConnectedMonitor* items, int count, const char* id) {
    for (int i = 0; i < count; ++i)
        if (WindowMonitorProfiles_SameId(items[i].id, id)) return i;
    return -1;
}

int WindowMonitorProfiles_PrimaryIndex(
    const ConnectedMonitor* items, int count) {
    for (int i = 0; i < count; ++i)
        if (items[i].primary) return i;
    return count > 0 ? 0 : -1;
}
