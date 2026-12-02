#ifndef WINDOW_MONITOR_PROFILES_TOPOLOGY_H
#define WINDOW_MONITOR_PROFILES_TOPOLOGY_H

#include <windows.h>

#define PROFILE_LIMIT 8
#define PROFILE_ID_SIZE 256

typedef struct {
    char id[PROFILE_ID_SIZE];
    MONITORINFOEXW info;
    BOOL primary;
} ConnectedMonitor;

BOOL WindowMonitorProfiles_SameId(const char* first, const char* second);
int WindowMonitorProfiles_EnumerateConnected(ConnectedMonitor items[PROFILE_LIMIT]);
int WindowMonitorProfiles_ConnectedIndex(
    const ConnectedMonitor* items, int count, const char* id);
int WindowMonitorProfiles_PrimaryIndex(
    const ConnectedMonitor* items, int count);

#endif
