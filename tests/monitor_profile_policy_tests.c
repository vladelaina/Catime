#include "window_monitor_profiles_policy.h"

#include <assert.h>
#include <string.h>

static ConnectedMonitor Display(const char* id, BOOL primary, int left) {
    ConnectedMonitor result = {0};
    strcpy(result.id, id);
    result.primary = primary;
    result.info.rcMonitor.left = left;
    result.info.rcMonitor.right = left + 1920;
    return result;
}

int main(void) {
    ConnectedMonitor laptop = Display("laptop", TRUE, 0);
    ConnectedMonitor hdmi = Display("hdmi", FALSE, -1920);
    ConnectedMonitor dual[2] = {laptop, hdmi};
    ConnectedMonitor single[1] = {laptop};
    BOOL firstUse[2] = {TRUE, FALSE};
    BOOL bothKnown[2] = {TRUE, TRUE};

    assert(WindowMonitorProfiles_SelectStartup(
        dual, 2, firstUse, "laptop", "laptop") == 1);
    assert(WindowMonitorProfiles_SelectStartup(
        dual, 2, bothKnown, "laptop", "hdmi") == 0);
    assert(WindowMonitorProfiles_SelectStartup(
        dual, 2, bothKnown, "hdmi", "laptop") == 1);
    assert(WindowMonitorProfiles_SelectStartup(
        single, 1, bothKnown, "hdmi", "laptop") == 0);

    assert(WindowMonitorProfiles_SelectChange(
        single, 1, dual, 2, "laptop") == 1);
    assert(WindowMonitorProfiles_SelectChange(
        dual, 2, single, 1, "hdmi") == 0);
    assert(WindowMonitorProfiles_SelectChange(
        dual, 2, dual, 2, "hdmi") == -1);
    assert(WindowMonitorProfiles_SelectChange(
        dual, 2, dual, 2, "laptop") == -1);
    return 0;
}
