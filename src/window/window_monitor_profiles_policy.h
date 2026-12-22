#ifndef WINDOW_MONITOR_PROFILES_POLICY_H
#define WINDOW_MONITOR_PROFILES_POLICY_H

#include "window_monitor_profiles_topology.h"

int WindowMonitorProfiles_SelectStartup(
    const ConnectedMonitor* current, int count, const BOOL* known,
    const char* lastActive, const char* legacyId);
int WindowMonitorProfiles_SelectChange(
    const ConnectedMonitor* previous, int previousCount,
    const ConnectedMonitor* current, int count, const char* activeId);

#endif
