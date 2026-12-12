/* Screen-coordinate bounds for the edit-drag preview. */
#ifndef CATIME_DRAG_SCALE_OUTLINE_CANVAS_H
#define CATIME_DRAG_SCALE_OUTLINE_CANVAS_H

#include <windows.h>

#define DRAG_OUTLINE_PADDING_PX 128

static inline BOOL DragOutlineFits(RECT canvas, RECT desktop, RECT frame) {
    RECT visible;
    if (!IntersectRect(&visible, &desktop, &frame)) return TRUE;
    return visible.left >= canvas.left && visible.top >= canvas.top &&
           visible.right <= canvas.right && visible.bottom <= canvas.bottom;
}

static inline void DragOutlineAxis(LONG low, LONG high, LONG edge0, LONG edge1,
                                   LONG* start, LONG* end) {
    LONGLONG size = (LONGLONG)high - low + 2 * DRAG_OUTLINE_PADDING_PX;
    LONGLONG available = (LONGLONG)edge1 - edge0;
    if (size > available) size = available;
    LONGLONG origin = (LONGLONG)low - DRAG_OUTLINE_PADDING_PX;
    if (origin < edge0) origin = edge0;
    if (origin + size > edge1) origin = edge1 - size;
    *start = (LONG)origin;
    *end = (LONG)(origin + size);
}

static inline RECT DragOutlineCanvasFor(RECT frame, RECT desktop) {
    RECT canvas;
    DragOutlineAxis(frame.left, frame.right, desktop.left, desktop.right, &canvas.left, &canvas.right);
    DragOutlineAxis(frame.top, frame.bottom, desktop.top, desktop.bottom, &canvas.top, &canvas.bottom);
    return canvas;
}

#endif
