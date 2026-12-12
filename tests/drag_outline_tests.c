#include "../src/drag_scale_internal.h"
#include "config.h"
#include "drawing/drawing_render.h"
#include "log.h"
#include <stdio.h>

/* Run the actual input handlers against a deterministic clock and window. */
static HWND capture;
static POINT cursor, windowPos = {-500, 25};
static DWORD messagePosition;
static LONGLONG ticks;
static BOOL buttonDown;
static TIMERPROC timer;
static int moves, saves;
static BOOL fullWindows = TRUE, settingsReadable = TRUE;
static int settingReads, previews, previewEnds, previewCreates, positionRecords;
static BOOL previewStyleOk, previewCreationFails;
static WNDPROC previewProc;
static RECT previewCanvas;
static int previewRebases;
static BOOL rebaseFlagsOk, previewRebaseFails;

BOOL CLOCK_EDIT_MODE = TRUE, CLOCK_IS_DRAGGING;
POINT CLOCK_LAST_MOUSE_POS;
int CLOCK_WINDOW_POS_X, CLOCK_WINDOW_POS_Y;
BOOL g_dragAnchorValid, g_pendingScaleResizeAnchorValid;
POINT g_dragStartCursorPos;
RECT g_dragStartWindowRect;

static void SetTestCapture(HWND hwnd) { capture = hwnd; }
static BOOL TestGetCursor(POINT* value) { *value = cursor; return TRUE; }
static BOOL TestReadFullWindows(UINT action, UINT param, void* value, UINT flags) {
    if (action != SPI_GETDRAGFULLWINDOWS || param || flags) return FALSE;
    settingReads++;
    if (!settingsReadable) return FALSE;
    *(BOOL*)value = fullWindows;
    return TRUE;
}
static UINT_PTR TestSetTimer(HWND hwnd, UINT_PTR id, UINT delay, TIMERPROC callback) {
    (void)hwnd; (void)delay;
    timer = callback;
    return id;
}
static BOOL TestMove(HWND hwnd, HWND after, int x, int y, int w, int h, UINT flags) {
    (void)after;
    if (hwnd == (HWND)(UINT_PTR)2) {
        if (previewRebaseFails) return FALSE;
        rebaseFlagsOk = flags == (SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
        previewCanvas = (RECT){x,y,x+w,y+h};
        previewRebases++;
        return TRUE;
    }
    windowPos.x = x;
    windowPos.y = y;
    moves++;
    return TRUE;
}
BOOL SetDragAnchorFromCurrentWindow(HWND hwnd, POINT point) {
    (void)hwnd;
    g_dragStartCursorPos = point;
    g_dragStartWindowRect.left = windowPos.x;
    g_dragStartWindowRect.top = windowPos.y;
    g_dragStartWindowRect.right = windowPos.x + 148;
    g_dragStartWindowRect.bottom = windowPos.y + 44;
    return g_dragAnchorValid = TRUE;
}
void ClearDragAnchor(void) { g_dragAnchorValid = FALSE; }
BOOL IsValidDragScaleWindow(HWND hwnd) { return hwnd != NULL; }
BOOL IsLeftButtonPhysicallyDown(void) { return buttonDown; }
BOOL IsDragBlockedUntilLeftUp(void) { return FALSE; }
BOOL IsDragSuppressedAfterScale(void) { return FALSE; }
BOOL IsScaleWindowGestureActive(HWND hwnd) { (void)hwnd; return FALSE; }
void StopDrawingRenderAnimationTimer(HWND hwnd) { (void)hwnd; }
void ClearDragBlockUntilLeftUp(void) {}
void BlockDragUntilLeftUp(HWND hwnd) { (void)hwnd; }
void ForceClearPendingScaleResizeAnchor(void) {}
void RecordManualEditPosition(HWND hwnd, int x, int y) { (void)hwnd; (void)x; (void)y; positionRecords++; }
static ATOM TestRegisterClass(const WNDCLASSW* cls) { previewProc = cls->lpfnWndProc; return 1; }
static int TestMetric(int metric) {
    if (metric == SM_XVIRTUALSCREEN) return -1920;
    if (metric == SM_YVIRTUALSCREEN) return -120;
    return metric == SM_CXVIRTUALSCREEN ? 4480 : 1560;
}
static HWND TestCreateOutline(DWORD ex, DWORD style, int x, int y, int w, int h, HWND owner) {
    const DWORD needed = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    previewStyleOk = (ex & needed) == needed && style == WS_POPUP && owner == capture;
    previewCanvas = (RECT){x,y,x+w,y+h};
    previewCreates++;
    return previewCreationFails ? NULL : (HWND)(UINT_PTR)2;
}
static BOOL TestClientToScreen(POINT* p) { p->x += previewCanvas.left; p->y += previewCanvas.top; return TRUE; }
static BOOL TestOverlayRect(HWND h, RECT* rect) {
    if (h != (HWND)(UINT_PTR)2) return FALSE;
    *rect = previewCanvas;
    return TRUE;
}
static BOOL TestDestroyOutline(HWND h) { previewEnds++; previewProc(h, WM_NCDESTROY, 0, 0); return TRUE; }
void RefreshWindow(HWND hwnd, BOOL erase) { (void)hwnd; (void)erase; }
void MarkWindowSettingsDirty(UINT flags) { (void)flags; }
void ScheduleConfigSave(HWND hwnd) { (void)hwnd; saves++; }

#undef LOG_WARNING
#undef LOG_DEBUG
#define LOG_WARNING(...) ((void)0)
#define LOG_DEBUG(...) ((void)0)
#define SetCapture SetTestCapture
#define GetCapture() capture
#define ReleaseCapture() ((void)(capture = NULL))
#define GetMessagePos() messagePosition
#define GetCursorPos TestGetCursor
#define SystemParametersInfoW TestReadFullWindows
#define QueryPerformanceCounter(value) ((value)->QuadPart = ticks)
#define QueryPerformanceFrequency(value) ((value)->QuadPart = 60000)
#define SetTimer TestSetTimer
#define KillTimer(hwnd, id) ((void)(hwnd), (void)(id), (void)(timer = NULL))
#define SetWindowPos TestMove
#define GetWindowRect TestOverlayRect
#define RegisterClassW TestRegisterClass
#define GetModuleHandleW(name) ((void)(name), (HINSTANCE)(UINT_PTR)3)
#define GetSystemMetrics TestMetric
#define CreateWindowExW(ex, cls, text, style, x, y, w, h, owner, menu, inst, param) \
    ((void)(inst), TestCreateOutline(ex, style, x, y, w, h, owner))
#define SetLayeredWindowAttributes(hwnd, color, alpha, mode) ((hwnd) && (mode) == LWA_COLORKEY)
#define ClientToScreen(hwnd, point) ((void)(hwnd), TestClientToScreen(point))
#define InvalidateRect(hwnd, rect, erase) ((void)(hwnd), (void)(rect), (void)(erase))
#define ShowWindow(hwnd, cmd) ((void)(hwnd), (void)(cmd))
#define UpdateWindow(hwnd) ((void)(hwnd), (void)++previews)
#define DestroyWindow TestDestroyOutline
#define DefWindowProcW(hwnd, msg, wp, lp) ((void)(hwnd), (void)(msg), (void)(wp), (void)(lp), 0)
#include "../src/drag_scale_outline.c"
#include "../src/drag_scale_drag_core.c"
#include "../src/drag_scale_drag_api.c"

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

int main(void) {
    HWND hwnd = (HWND)(UINT_PTR)1;
    buttonDown = TRUE;
    cursor = (POINT){-300, 100};
    StartDragWindow(hwnd);
    cursor.x += 3;
    CHECK(HandleDragWindowWithButtonState(hwnd, TRUE));
    cursor.x += 4;
    CHECK(HandleDragWindowWithButtonState(hwnd, TRUE));
    CHECK(windowPos.x == -493 && moves == 2 && previewCreates == 0 && !timer);
    buttonDown = FALSE;
    EndDragWindow(hwnd);
    CHECK(!capture && !CLOCK_IS_DRAGGING && saves == 1);

    /* A failed settings query keeps the original full-content path. */
    fullWindows = FALSE;
    settingsReadable = FALSE;
    buttonDown = TRUE;
    int initialMoves = moves;
    StartDragWindow(hwnd);
    cursor.x++;
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CHECK(moves == initialMoves + 1 && previewCreates == 0);
    buttonDown = FALSE;
    EndDragWindow(hwnd);

    settingsReadable = TRUE;
    buttonDown = TRUE;
    windowPos = (POINT){-500, 25};
    messagePosition = MAKELONG((WORD)-300, 100);
    initialMoves = moves;
    int initialSaves = saves;
    StartDragWindow(hwnd);
    int queries = settingReads;
    for (int i = 1; i <= 24; ++i) {
        ticks += 1200;
        messagePosition = MAKELONG((WORD)(-300 + 2*i), (WORD)(100+i));
        CHECK(HandleDragWindowWithButtonState(hwnd, TRUE));
    }
    CHECK(settingReads == queries && previews == 24 && previewCreates == 1 && previewStyleOk);
    CHECK(moves == initialMoves && saves == initialSaves && previewRebases == 0);
    CHECK(previewCanvas.right - previewCanvas.left == 148 + 256);
    CHECK(previewProc(s_outline, WM_NCHITTEST, 0, 0) == HTTRANSPARENT);

    /* Two fast updates share a timer and apply just the latest screen position,
     * which is on the other side of the virtual desktop. */
    ticks += 10;
    messagePosition = MAKELONG(600, 250);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    messagePosition = MAKELONG(1020, 260);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CHECK(timer && previews == 24);
    TIMERPROC delayed = timer;
    ticks += 1200;
    delayed(hwnd, WM_TIMER, OUTLINE_TIMER_ID, 0);
    CHECK(previews == 25 && !timer && previewRebases == 1 && rebaseFlagsOk);
    CHECK(s_frame.left + s_origin.x == 820 && s_frame.top + s_origin.y == 185);
    CHECK(moves == initialMoves);
    cursor = (POINT){900, 750};  /* Live cursor has passed the queued release. */
    buttonDown = FALSE;
    messagePosition = MAKELONG(1000, 240);
    EndDragWindow(hwnd);
    CHECK(!s_outline && !capture && !CLOCK_IS_DRAGGING && previewEnds == 1);
    CHECK(moves == initialMoves + 1 && saves == initialSaves + 1);
    CHECK(windowPos.x == 800 && windowPos.y == 165 && positionRecords == moves);

    /* Cancelling capture or switching to a wheel gesture discards the preview. */
    buttonDown = TRUE;
    StartDragWindow(hwnd);
    messagePosition = MAKELONG(1010, 245);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    ticks += 30;
    messagePosition = MAKELONG(1040, 248);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CHECK(timer);
    capture = NULL;
    CancelWindowDrag(hwnd);
    delayed(hwnd, WM_TIMER, OUTLINE_TIMER_ID, 0);
    CHECK(!s_outline && !timer && !CLOCK_IS_DRAGGING && !IsDragOutlineActive());
    StartDragWindow(hwnd);
    messagePosition = MAKELONG(1050, 253);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CancelDragForScale(hwnd);
    CHECK(!s_outline && !capture && moves == initialMoves + 1 && saves == initialSaves + 1);

    /* Preview allocation failure still allows one release-position commit. */
    previewCreationFails = TRUE;
    StartDragWindow(hwnd);
    messagePosition = MAKELONG(1060, 263);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    EndDragWindow(hwnd);
    CHECK(!s_outline && windowPos.x == 810 && windowPos.y == 175);
    CHECK(moves == initialMoves + 2 && saves == initialSaves + 2);

    previewCreationFails = FALSE;
    StartDragWindow(hwnd);
    messagePosition = MAKELONG(1070, 265);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CHECK(s_outline);
    previewRebaseFails = TRUE;
    ticks += 1200;
    messagePosition = MAKELONG((WORD)-600, 240);
    HandleDragWindowWithButtonState(hwnd, TRUE);
    CHECK(!s_outline && moves == initialMoves + 2);
    CancelWindowDrag(hwnd);
    CHECK(!capture && saves == initialSaves + 2);
    return 0;
}
