#ifndef CATIME_WINDOW_MIRROR_H
#define CATIME_WINDOW_MIRROR_H
#include <windows.h>
void WindowMirror_Sync(HWND mainWindow);
void WindowMirror_Present(HDC source, int width, int height);
void WindowMirror_SetEdit(BOOL editing);
void WindowMirror_Shutdown(void);
#endif
