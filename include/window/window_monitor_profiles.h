#ifndef CATIME_WINDOW_MONITOR_PROFILES_H
#define CATIME_WINDOW_MONITOR_PROFILES_H

#include <windows.h>

void WindowMonitorProfiles_InitializeForStartup(void);
BOOL WindowMonitorProfiles_HandleDisplayChange(HWND hwnd);
BOOL WindowMonitorProfiles_SaveAfterEdit(HWND hwnd);
BOOL WindowMonitorProfiles_GetActiveMonitorInfo(MONITORINFOEXW* outInfo);

#endif
