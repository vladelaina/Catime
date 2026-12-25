/** Paint edit-drag feedback in a small window that follows only when its border no longer fits. */
#include "drag_scale_internal.h"
#include "drag_scale_outline_canvas.h"
#include "window/window_core.h"
#include "log.h"

static const wchar_t s_className[] = L"CatimeDragOutline";
static HWND s_outline;
static POINT s_origin;
static RECT s_frame;
static BOOL s_attempted;
static BOOL s_active;
static HWND s_timerHwnd;
static RECT s_latest;
static LONGLONG s_nextTick, s_frameTicks;

#define OUTLINE_TIMER_ID 42436u
#define OUTLINE_INTERVAL_MS 17u

BOOL BeginDragOutline(void) {
    BOOL fullWindow = TRUE;
    s_active = SystemParametersInfoW(SPI_GETDRAGFULLWINDOWS, 0, &fullWindow, 0) && !fullWindow;
    return s_active;
}

BOOL IsDragOutlineActive(void) { return s_active; }

static LRESULT CALLBACK OutlineProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        FillRect(dc, &paint.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
        RECT inner = s_frame;
        FrameRect(dc, &s_frame, (HBRUSH)GetStockObject(WHITE_BRUSH));
        InflateRect(&inner, -1, -1);
        if (!IsRectEmpty(&inner)) {
            FrameRect(dc, &inner, (HBRUSH)GetStockObject(DKGRAY_BRUSH));
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_NCDESTROY:
        if (hwnd == s_outline) s_outline = NULL;
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static RECT VirtualDesktopBounds(void) {
    LONG x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    return (RECT){x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}

static BOOL UpdateOutlineOrigin(void) {
    POINT origin = {0, 0};
    if (!ClientToScreen(s_outline, &origin)) return FALSE;
    s_origin = origin;
    return TRUE;
}

static BOOL CreateOutline(HWND owner, RECT frame, RECT desktop) {
    static ATOM atom;
    HINSTANCE instance = GetModuleHandleW(NULL);
    if (!atom) {
        WNDCLASSW cls = {0};
        cls.hInstance = instance;
        cls.lpfnWndProc = OutlineProc;
        cls.lpszClassName = s_className;
        atom = RegisterClassW(&cls);
        if (!atom) return FALSE;
    }
    RECT canvas = DragOutlineCanvasFor(g_dragStartWindowRect, desktop);
    if (!DragOutlineFits(canvas, desktop, frame)) canvas = DragOutlineCanvasFor(frame, desktop);
    s_outline = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        s_className, L"", WS_POPUP, canvas.left, canvas.top, canvas.right - canvas.left,
        canvas.bottom - canvas.top, owner, NULL, instance, NULL);
    if (!s_outline) return FALSE;
    if (!SetLayeredWindowAttributes(s_outline, RGB(0, 0, 0), 0, LWA_COLORKEY) ||
        !UpdateOutlineOrigin()) {
        DestroyWindow(s_outline);
        return FALSE;
    }
    return TRUE;
}

static BOOL FitOutlineToFrame(RECT frame, RECT desktop) {
    RECT canvas;
    if (!GetWindowRect(s_outline, &canvas)) return FALSE;
    if (DragOutlineFits(canvas, desktop, frame)) return TRUE;

    canvas = DragOutlineCanvasFor(frame, desktop);
    SetRectEmpty(&s_frame);
    if (!SetWindowPos(s_outline, NULL, canvas.left, canvas.top, canvas.right - canvas.left,
            canvas.bottom - canvas.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS) ||
        !UpdateOutlineOrigin()) return FALSE;
    /* Discard any pixels drawn at the previous client origin, including on a DPI boundary. */
    InvalidateRect(s_outline, NULL, FALSE);
    return TRUE;
}

static void InvalidateFrame(const RECT* r) {
    if (IsRectEmpty(r)) return;
    if (r->right - r->left < 4 || r->bottom - r->top < 4) {
        InvalidateRect(s_outline, r, FALSE);
        return;
    }
    RECT edges[] = {
        { r->left, r->top, r->right, r->top + 2 },
        { r->left, r->bottom - 2, r->right, r->bottom },
        { r->left, r->top + 2, r->left + 2, r->bottom - 2 },
        { r->right - 2, r->top + 2, r->right, r->bottom - 2 }
    };
    for (size_t i = 0; i < _countof(edges); ++i) InvalidateRect(s_outline, &edges[i], FALSE);
}

static void PaintDragOutline(HWND owner, const RECT* screenRect) {
    BOOL first = !s_outline;
    RECT desktop = VirtualDesktopBounds();
    if (first) {
        if (s_attempted || EqualRect(screenRect, &g_dragStartWindowRect)) return;
        s_attempted = TRUE;
        if (!CreateOutline(owner, *screenRect, desktop)) {
            LOG_WARNING("Could not create edit-drag outline (error=%lu)", GetLastError());
            return;
        }
    } else if (!FitOutlineToFrame(*screenRect, desktop)) {
        LOG_WARNING("Could not reframe edit-drag outline (error=%lu)", GetLastError());
        DestroyWindow(s_outline);
        return; /* The release handler still commits the actual clock position. */
    }
    RECT next = *screenRect;
    OffsetRect(&next, -s_origin.x, -s_origin.y);
    if (!first && EqualRect(&next, &s_frame)) return;
    if (!first) InvalidateFrame(&s_frame);
    s_frame = next;
    InvalidateFrame(&s_frame);
    if (first) ShowWindow(s_outline, SW_SHOWNOACTIVATE);
    UpdateWindow(s_outline);
}

static void StopOutlineTimer(void) {
    if (s_timerHwnd) KillTimer(s_timerHwnd, OUTLINE_TIMER_ID);
    s_timerHwnd = NULL;
}

static void PresentLatestOutline(HWND hwnd);

static VOID CALLBACK FlushOutline(HWND hwnd, UINT msg, UINT_PTR id, DWORD tick) {
    (void)tick;
    if (msg == WM_TIMER && id == OUTLINE_TIMER_ID && hwnd == s_timerHwnd) {
        StopOutlineTimer();
        if (s_active && CLOCK_IS_DRAGGING && GetCapture() == hwnd) PresentLatestOutline(hwnd);
    }
}

static void PresentLatestOutline(HWND hwnd) {
    LARGE_INTEGER now;
    if (!s_frameTicks) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        s_frameTicks = (frequency.QuadPart + 59) / 60;
    }
    QueryPerformanceCounter(&now);
    if (now.QuadPart < s_nextTick) {
        if (!s_timerHwnd && SetTimer(hwnd, OUTLINE_TIMER_ID, OUTLINE_INTERVAL_MS, FlushOutline)) s_timerHwnd = hwnd;
        return;
    }
    StopOutlineTimer();
    s_nextTick = now.QuadPart + s_frameTicks;
    PaintDragOutline(hwnd, &s_latest);
}

void RequestDragOutline(HWND hwnd, POINT cursor) {
    s_latest = g_dragStartWindowRect;
    OffsetRect(&s_latest, cursor.x - g_dragStartCursorPos.x, cursor.y - g_dragStartCursorPos.y);
    PresentLatestOutline(hwnd);
}

void EndDragOutline(void) {
    s_active = FALSE;
    StopOutlineTimer();
    s_nextTick = 0;
    if (s_outline) DestroyWindow(s_outline);
    s_attempted = FALSE;
    SetRectEmpty(&s_frame);
}
