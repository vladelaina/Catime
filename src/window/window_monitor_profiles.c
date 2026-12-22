#include "window_core_internal.h"
#include "window/window_monitor_profiles.h"
#include "window_monitor_profiles_topology.h"
#include "window_monitor_profiles_policy.h"

#include <math.h>
#include <stdlib.h>

#define ACTIVE_MONITOR_KEY "WINDOW_ACTIVE_MONITOR_ID"

typedef struct {
    char id[PROFILE_ID_SIZE];
    int posX, posY;
    int offsetX, offsetY;
    int axisRatio, crossOffset;
    BOOL manual, taskbarAnchored;
    float scale;
} MonitorProfile;

static ConnectedMonitor g_connected[PROFILE_LIMIT];
static int g_connectedCount;
static char g_activeId[PROFILE_ID_SIZE];
static BOOL g_initialized;

static void ConfigPath(char path[MAX_PATH]) {
    GetConfigPath(path, MAX_PATH);
}

static void ProfileSection(int slot, char section[32]) {
    snprintf(section, 32, "MonitorProfile%d", slot);
}

static int ProfileSlot(const char* path, const char* id, BOOL allowEmpty) {
    int empty = -1;
    for (int i = 0; i < PROFILE_LIMIT; ++i) {
        char section[32], storedId[PROFILE_ID_SIZE] = {0};
        ProfileSection(i, section);
        ReadIniString(section, WINDOW_MONITOR_ID_KEY, "", storedId,
                      sizeof(storedId), path);
        if (storedId[0] == '\0') {
            if (empty < 0) empty = i;
        } else if (WindowMonitorProfiles_SameId(storedId, id)) {
            return i;
        }
    }
    return allowEmpty ? empty : -1;
}

static float ValidScale(float scale) {
    if (!isfinite(scale) || scale < MIN_SCALE_FACTOR ||
        scale > MAX_SCALE_FACTOR) return 1.0f;
    return scale;
}

static BOOL ReadProfile(const char* path, const char* id,
                        MonitorProfile* profile) {
    int slot = ProfileSlot(path, id, FALSE);
    if (slot < 0) return FALSE;
    char section[32], scaleText[64] = {0};
    ProfileSection(slot, section);
    memset(profile, 0, sizeof(*profile));
    strncpy(profile->id, id, sizeof(profile->id) - 1);
    profile->posX = ReadIniInt(section, "CLOCK_WINDOW_POS_X", -1, path);
    profile->posY = ReadIniInt(section, "CLOCK_WINDOW_POS_Y",
                               CENTERED_WINDOW_POS_Y, path);
    profile->offsetX = ReadIniInt(section, WINDOW_MONITOR_OFFSET_X_KEY, 0, path);
    profile->offsetY = ReadIniInt(section, WINDOW_MONITOR_OFFSET_Y_KEY, 0, path);
    profile->axisRatio = ReadIniInt(section, WINDOW_TASKBAR_AXIS_RATIO_KEY, 0,
                                    path);
    profile->crossOffset = ReadIniInt(section, WINDOW_TASKBAR_CROSS_OFFSET_KEY,
                                      0, path);
    profile->manual = ReadIniBool(section, WINDOW_POSITION_MANUAL_KEY, FALSE,
                                   path);
    profile->taskbarAnchored = ReadIniBool(
        section, WINDOW_TASKBAR_ANCHORED_KEY, FALSE, path);
    ReadIniString(section, "WINDOW_SCALE", DEFAULT_WINDOW_SCALE, scaleText,
                  sizeof(scaleText), path);
    profile->scale = ValidScale(strtof(scaleText, NULL));
    return TRUE;
}

static void CenteredProfile(const char* id, MonitorProfile* profile) {
    memset(profile, 0, sizeof(*profile));
    strncpy(profile->id, id, sizeof(profile->id) - 1);
    profile->posX = -1;
    profile->posY = CENTERED_WINDOW_POS_Y;
    profile->scale = ValidScale(CLOCK_WINDOW_SCALE);
    MONITORINFOEXW info = {0};
    HMONITOR monitor = NULL;
    if (WindowCore_FindMonitorByIdUtf8(id, &monitor, &info)) {
        int width = info.rcWork.right - info.rcWork.left - 2 * WINDOW_VISIBLE_MARGIN;
        int height = info.rcWork.bottom - info.rcWork.top - 2 * WINDOW_VISIBLE_MARGIN;
        if (width > 0 && height > 0) {
            float limit = fminf((float)width / CLOCK_BASE_WINDOW_WIDTH,
                                (float)height / CLOCK_BASE_WINDOW_HEIGHT);
            if (limit >= MIN_SCALE_FACTOR && profile->scale > limit)
                profile->scale = limit;
        }
    }
}

static void LegacyProfile(const char* path, const char* id,
                          MonitorProfile* profile) {
    memset(profile, 0, sizeof(*profile));
    strncpy(profile->id, id, sizeof(profile->id) - 1);
    profile->posX = ReadIniInt(INI_SECTION_DISPLAY, "CLOCK_WINDOW_POS_X",
                                DEFAULT_WINDOW_POS_X, path);
    profile->posY = ReadIniInt(INI_SECTION_DISPLAY, "CLOCK_WINDOW_POS_Y",
                                DEFAULT_WINDOW_POS_Y, path);
    profile->offsetX = ReadIniInt(INI_SECTION_DISPLAY,
                                   WINDOW_MONITOR_OFFSET_X_KEY, 0, path);
    profile->offsetY = ReadIniInt(INI_SECTION_DISPLAY,
                                   WINDOW_MONITOR_OFFSET_Y_KEY, 0, path);
    profile->axisRatio = ReadIniInt(INI_SECTION_DISPLAY,
                                    WINDOW_TASKBAR_AXIS_RATIO_KEY, 0, path);
    profile->crossOffset = ReadIniInt(INI_SECTION_DISPLAY,
                                      WINDOW_TASKBAR_CROSS_OFFSET_KEY, 0, path);
    profile->manual = ReadIniBool(INI_SECTION_DISPLAY,
                                   WINDOW_POSITION_MANUAL_KEY, FALSE, path);
    profile->taskbarAnchored = ReadIniBool(INI_SECTION_DISPLAY,
                                            WINDOW_TASKBAR_ANCHORED_KEY,
                                            FALSE, path);
    profile->scale = ValidScale(CLOCK_WINDOW_SCALE);
}

/* A profile and the legacy Display snapshot always commit as one INI update. */
static BOOL WriteProfile(const char* path, const MonitorProfile* profile) {
    int slot = ProfileSlot(path, profile->id, TRUE);
    if (slot < 0) {
        LOG_WARNING("No free monitor profile slot for %s", profile->id);
        return FALSE;
    }
    char section[32];
    ProfileSection(slot, section);
    char posX[24], posY[24], offsetX[24], offsetY[24];
    char ratio[24], cross[24], scale[64];
    snprintf(posX, sizeof(posX), "%d", profile->posX);
    snprintf(posY, sizeof(posY), "%d", profile->posY);
    snprintf(offsetX, sizeof(offsetX), "%d", profile->offsetX);
    snprintf(offsetY, sizeof(offsetY), "%d", profile->offsetY);
    snprintf(ratio, sizeof(ratio), "%d", profile->axisRatio);
    snprintf(cross, sizeof(cross), "%d", profile->crossOffset);
    snprintf(scale, sizeof(scale), "%.9g", ValidScale(profile->scale));
    IniKeyValue updates[23];
    size_t count = 0;
#define ADD(S, K, V) updates[count++] = (IniKeyValue){(S), (K), (V)}
#define ADD_COMMON(S) do { \
    ADD(S, WINDOW_MONITOR_ID_KEY, profile->id); \
    ADD(S, "CLOCK_WINDOW_POS_X", posX); \
    ADD(S, "CLOCK_WINDOW_POS_Y", posY); \
    ADD(S, WINDOW_MONITOR_OFFSET_X_KEY, offsetX); \
    ADD(S, WINDOW_MONITOR_OFFSET_Y_KEY, offsetY); \
    ADD(S, WINDOW_POSITION_MANUAL_KEY, profile->manual ? "TRUE" : "FALSE"); \
    ADD(S, WINDOW_TASKBAR_ANCHORED_KEY, \
        profile->taskbarAnchored ? "TRUE" : "FALSE"); \
    ADD(S, WINDOW_TASKBAR_AXIS_RATIO_KEY, ratio); \
    ADD(S, WINDOW_TASKBAR_CROSS_OFFSET_KEY, cross); \
    ADD(S, "WINDOW_SCALE", scale); \
} while (0)
    ADD_COMMON(section);
    ADD_COMMON(INI_SECTION_DISPLAY);
    ADD(INI_SECTION_DISPLAY, ACTIVE_MONITOR_KEY, profile->id);
#undef ADD_COMMON
#undef ADD
    return WriteIniMultipleAtomic(path, updates, count);
}

static BOOL ApplyProfile(const char* path, const char* id, HWND hwnd) {
    MonitorProfile profile;
    if (!ReadProfile(path, id, &profile)) CenteredProfile(id, &profile);
    if (!WriteProfile(path, &profile)) return FALSE;
    strncpy(g_activeId, profile.id, sizeof(g_activeId) - 1);
    g_activeId[sizeof(g_activeId) - 1] = '\0';
    CLOCK_WINDOW_SCALE = profile.scale;
    CLOCK_FONT_SCALE_FACTOR = profile.scale;
    CLOCK_WINDOW_POS_X = profile.posX;
    CLOCK_WINDOW_POS_Y = profile.posY;
    CLOCK_WINDOW_POSITION_MANUAL = profile.manual;
    CLOCK_WINDOW_TASKBAR_ANCHORED = profile.taskbarAnchored;
    if (hwnd && IsWindow(hwnd)) {
        InvalidateRect(hwnd, NULL, FALSE);
    }
    return TRUE;
}

void WindowMonitorProfiles_InitializeForStartup(void) {
    ConnectedMonitor current[PROFILE_LIMIT] = {0};
    int count = WindowMonitorProfiles_EnumerateConnected(current);
    if (count <= 0) return;
    char path[MAX_PATH] = {0}, legacyId[PROFILE_ID_SIZE] = {0};
    char lastActive[PROFILE_ID_SIZE] = {0};
    ConfigPath(path);
    ReadIniString(INI_SECTION_DISPLAY, WINDOW_MONITOR_ID_KEY, "", legacyId,
                  sizeof(legacyId), path);
    ReadIniString(INI_SECTION_DISPLAY, ACTIVE_MONITOR_KEY, "", lastActive,
                  sizeof(lastActive), path);
    if (legacyId[0] && ProfileSlot(path, legacyId, FALSE) < 0) {
        MonitorProfile migrated;
        LegacyProfile(path, legacyId, &migrated);
        if (!WriteProfile(path, &migrated))
            LOG_WARNING("Could not migrate legacy monitor settings");
    }
    BOOL known[PROFILE_LIMIT] = {0};
    for (int i = 0; i < count; ++i)
        known[i] = ProfileSlot(path, current[i].id, FALSE) >= 0;
    int target = WindowMonitorProfiles_SelectStartup(
        current, count, known, lastActive, legacyId);
    if (target >= 0 && !ApplyProfile(path, current[target].id, NULL))
        LOG_WARNING("Could not select startup monitor profile");
    memcpy(g_connected, current, (size_t)count * sizeof(current[0]));
    g_connectedCount = count;
    g_initialized = TRUE;
}

BOOL WindowMonitorProfiles_HandleDisplayChange(HWND hwnd) {
    if (!g_initialized) return FALSE;
    ConnectedMonitor current[PROFILE_LIMIT] = {0};
    int count = WindowMonitorProfiles_EnumerateConnected(current);
    if (count <= 0) return FALSE;
    int target = WindowMonitorProfiles_SelectChange(
        g_connected, g_connectedCount, current, count, g_activeId);
    BOOL changed = FALSE;
    if (target >= 0 && !WindowMonitorProfiles_SameId(current[target].id, g_activeId)) {
        char path[MAX_PATH] = {0};
        ConfigPath(path);
        changed = ApplyProfile(path, current[target].id, hwnd);
        if (!changed) LOG_WARNING("Could not switch monitor profile");
    }
    memcpy(g_connected, current, (size_t)count * sizeof(current[0]));
    g_connectedCount = count;
    return changed;
}

BOOL WindowMonitorProfiles_SaveAfterEdit(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return FALSE;
    RECT rect = {0};
    MonitorProfile profile;
    BOOL taskbarAvailable = FALSE;
    memset(&profile, 0, sizeof(profile));
    if (!GetWindowRect(hwnd, &rect) ||
        !WindowCore_GetMonitorPlacementData(
            &rect, profile.id, sizeof(profile.id),
            &profile.offsetX, &profile.offsetY,
            &taskbarAvailable, &profile.taskbarAnchored,
            &profile.axisRatio, &profile.crossOffset)) return FALSE;
    if (!taskbarAvailable) {
        profile.taskbarAnchored = FALSE;
        profile.axisRatio = 0;
        profile.crossOffset = 0;
    }
    profile.posX = rect.left;
    profile.posY = rect.top;
    profile.manual = TRUE;
    profile.scale = ValidScale(CLOCK_WINDOW_SCALE);
    char path[MAX_PATH] = {0};
    ConfigPath(path);
    if (!WriteProfile(path, &profile)) return FALSE;
    strncpy(g_activeId, profile.id, sizeof(g_activeId) - 1);
    g_activeId[sizeof(g_activeId) - 1] = '\0';
    CLOCK_WINDOW_POS_X = profile.posX;
    CLOCK_WINDOW_POS_Y = profile.posY;
    CLOCK_WINDOW_POSITION_MANUAL = TRUE;
    CLOCK_WINDOW_TASKBAR_ANCHORED = profile.taskbarAnchored;
    return TRUE;
}

BOOL WindowMonitorProfiles_GetActiveMonitorInfo(MONITORINFOEXW* outInfo) {
    if (!outInfo || !g_activeId[0]) return FALSE;
    HMONITOR monitor = NULL;
    MONITORINFOEXW info = {0};
    if (!WindowCore_FindMonitorByIdUtf8(g_activeId, &monitor, &info))
        return FALSE;
    *outInfo = info;
    return TRUE;
}
