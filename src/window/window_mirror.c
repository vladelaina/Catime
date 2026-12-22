#include "window_core_internal.h"
#include "window/window_mirror.h"
#include <windowsx.h>
#include <math.h>
#include <stdlib.h>

typedef struct { HWND hwnd, mainWindow; MONITORINFOEXW monitor; char id[256];
    int offsetX, offsetY; float scale; BOOL manual, editing, dragging; POINT drag; } MirrorState;
static MirrorState g_mirror;
static const wchar_t* MIRROR_CLASS = L"CatimeMirrorWindowClass";

static BOOL Same(const char* a,const char* b){return a&&b&&_stricmp(a,b)==0;}
static int ProfileSlot(const char* path,const char* id){
    for(int i=0;i<8;i++){char s[32],v[256]={0};snprintf(s,sizeof(s),"MonitorProfile%d",i);
        ReadIniString(s,WINDOW_MONITOR_ID_KEY,"",v,sizeof(v),path);if(Same(v,id))return i;}return -1;
}
static void SaveMirror(void){
    if(!IsWindow(g_mirror.hwnd)||!g_mirror.id[0])return; RECT r;if(!GetWindowRect(g_mirror.hwnd,&r))return;
    char p[MAX_PATH],s[32],x[24],y[24],ox[24],oy[24],sc[32];GetConfigPath(p,sizeof(p));
    int slot=ProfileSlot(p,g_mirror.id);if(slot<0)return;snprintf(s,sizeof(s),"MonitorProfile%d",slot);
    snprintf(x,sizeof(x),"%ld",r.left);snprintf(y,sizeof(y),"%ld",r.top);
    snprintf(ox,sizeof(ox),"%ld",r.left-g_mirror.monitor.rcMonitor.left);
    snprintf(oy,sizeof(oy),"%ld",r.top-g_mirror.monitor.rcMonitor.top);
    snprintf(sc,sizeof(sc),"%.9g",g_mirror.scale);
    IniKeyValue u[]={{s,"CLOCK_WINDOW_POS_X",x},{s,"CLOCK_WINDOW_POS_Y",y},
      {s,WINDOW_MONITOR_OFFSET_X_KEY,ox},{s,WINDOW_MONITOR_OFFSET_Y_KEY,oy},
      {s,WINDOW_POSITION_MANUAL_KEY,"TRUE"},{s,"WINDOW_SCALE",sc}};
    WriteIniMultipleAtomic(p,u,_countof(u));g_mirror.offsetX=atoi(ox);g_mirror.offsetY=atoi(oy);g_mirror.manual=TRUE;
}
static LRESULT CALLBACK MirrorProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_LBUTTONDOWN&&g_mirror.editing){g_mirror.dragging=TRUE;GetCursorPos(&g_mirror.drag);SetCapture(w);return 0;}
    if(m==WM_MOUSEMOVE&&g_mirror.dragging){POINT p;RECT r;if(GetCursorPos(&p)&&GetWindowRect(w,&r)){int x=r.left+p.x-g_mirror.drag.x,y=r.top+p.y-g_mirror.drag.y,wid=r.right-r.left,hei=r.bottom-r.top;RECT b=g_mirror.monitor.rcWork;if(x<b.left)x=b.left;if(y<b.top)y=b.top;if(x+wid>b.right)x=b.right-wid;if(y+hei>b.bottom)y=b.bottom-hei;SetWindowPos(w,0,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);g_mirror.drag=p;}return 0;}
    if((m==WM_LBUTTONUP||m==WM_CAPTURECHANGED)&&g_mirror.dragging){g_mirror.dragging=FALSE;if(m==WM_LBUTTONUP)ReleaseCapture();return 0;}
    if(m==WM_MOUSEWHEEL&&g_mirror.editing){float f=GET_WHEEL_DELTA_WPARAM(wp)>0?1.1f:0.90909f;float n=g_mirror.scale*f;if(n>=MIN_SCALE_FACTOR&&n<=MAX_SCALE_FACTOR){g_mirror.scale=n;InvalidateRect(g_mirror.mainWindow,0,FALSE);}return 0;}
    if(m==WM_NCHITTEST)return g_mirror.editing?HTCLIENT:HTTRANSPARENT;
    return DefWindowProcW(w,m,wp,lp);
}
static BOOL CALLBACK FindOther(HMONITOR hm,HDC dc,LPRECT rr,LPARAM lp){(void)dc;(void)rr;MirrorState* t=(MirrorState*)lp;MONITORINFOEXW i={0};i.cbSize=sizeof(i);wchar_t wid[256]={0};char id[256]={0};
    if(!GetMonitorInfoW(hm,(MONITORINFO*)&i)||!WindowCore_GetPersistentMonitorIdW(i.szDevice,wid,_countof(wid))||!WideCharToMultiByte(CP_UTF8,0,wid,-1,id,sizeof(id),0,0))return TRUE;
    char p[MAX_PATH],active[256]={0};GetConfigPath(p,sizeof(p));ReadIniString(INI_SECTION_DISPLAY,"WINDOW_ACTIVE_MONITOR_ID","",active,sizeof(active),p);if(Same(active,id))return TRUE;
    t->monitor=i;strcpy_s(t->id,sizeof(t->id),id);return FALSE;
}
void WindowMirror_Shutdown(void){HWND w=g_mirror.hwnd;ZeroMemory(&g_mirror,sizeof(g_mirror));if(IsWindow(w))DestroyWindow(w);}
void WindowMirror_Sync(HWND mainWindow){MirrorState t={0};EnumDisplayMonitors(0,0,FindOther,(LPARAM)&t);if(!t.id[0]){WindowMirror_Shutdown();return;}if(IsWindow(g_mirror.hwnd)&&Same(g_mirror.id,t.id)){g_mirror.monitor=t.monitor;return;}WindowMirror_Shutdown();g_mirror=t;g_mirror.mainWindow=mainWindow;g_mirror.scale=CLOCK_WINDOW_SCALE;char p[MAX_PATH];GetConfigPath(p,sizeof(p));int slot=ProfileSlot(p,t.id);if(slot>=0){char s[32],v[32]={0};snprintf(s,sizeof(s),"MonitorProfile%d",slot);ReadIniString(s,"WINDOW_SCALE","1",v,sizeof(v),p);g_mirror.scale=strtof(v,0);g_mirror.manual=ReadIniBool(s,WINDOW_POSITION_MANUAL_KEY,FALSE,p);g_mirror.offsetX=ReadIniInt(s,WINDOW_MONITOR_OFFSET_X_KEY,0,p);g_mirror.offsetY=ReadIniInt(s,WINDOW_MONITOR_OFFSET_Y_KEY,0,p);}
    WNDCLASSW c={0};c.lpfnWndProc=MirrorProc;c.hInstance=GetModuleHandleW(0);c.lpszClassName=MIRROR_CLASS;RegisterClassW(&c);DWORD ex=WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;if(CLOCK_WINDOW_EFFECTIVE_TOPMOST)ex|=WS_EX_TOPMOST;
    g_mirror.hwnd=CreateWindowExW(ex,MIRROR_CLASS,L"Catime Mirror",WS_POPUP,t.monitor.rcWork.left,t.monitor.rcWork.top,1,1,0,0,c.hInstance,0);if(g_mirror.hwnd){ShowWindow(g_mirror.hwnd,SW_SHOWNOACTIVATE);WindowMirror_SetEdit(CLOCK_EDIT_MODE);InvalidateRect(mainWindow,0,FALSE);}}
void WindowMirror_SetEdit(BOOL editing){if(!IsWindow(g_mirror.hwnd))return;if(g_mirror.editing&&!editing)SaveMirror();g_mirror.editing=editing;LONG_PTR ex=GetWindowLongPtrW(g_mirror.hwnd,GWL_EXSTYLE);if(editing)ex&=~WS_EX_TRANSPARENT;else ex|=WS_EX_TRANSPARENT;SetWindowLongPtrW(g_mirror.hwnd,GWL_EXSTYLE,ex);}
void WindowMirror_Present(HDC src,int width,int height){if(!IsWindow(g_mirror.hwnd)||!src||width<1||height<1)return;RECT b=g_mirror.monitor.rcWork;float ratio=(CLOCK_WINDOW_SCALE>0?g_mirror.scale/CLOCK_WINDOW_SCALE:1);int w=(int)(width*ratio),h=(int)(height*ratio);int bw=b.right-b.left,bh=b.bottom-b.top;if(w>bw){h=h*bw/w;w=bw;}if(h>bh){w=w*bh/h;h=bh;}
    HDC screen=GetDC(0),dc=CreateCompatibleDC(screen);BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;void* bits=0;HBITMAP bm=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,0,0);if(!bm){DeleteDC(dc);ReleaseDC(0,screen);return;}HBITMAP old=SelectObject(dc,bm);ZeroMemory(bits,(size_t)w*h*4);SetStretchBltMode(dc,HALFTONE);BLENDFUNCTION a={AC_SRC_OVER,0,255,AC_SRC_ALPHA};if(AlphaBlend(dc,0,0,w,h,src,0,0,width,height,a)){int x=g_mirror.manual?g_mirror.monitor.rcMonitor.left+g_mirror.offsetX:b.left+(bw-w)/2,y=g_mirror.manual?g_mirror.monitor.rcMonitor.top+g_mirror.offsetY:b.top+(bh-h)/2;if(!g_mirror.editing&&!g_mirror.dragging){if(x<b.left)x=b.left;if(y<b.top)y=b.top;if(x+w>b.right)x=b.right-w;if(y+h>b.bottom)y=b.bottom-h;}POINT pt={x,y},org={0};SIZE sz={w,h};a.SourceConstantAlpha=(BYTE)(CLOCK_WINDOW_OPACITY*255/100);UpdateLayeredWindow(g_mirror.hwnd,screen,&pt,&sz,dc,&org,0,&a,ULW_ALPHA);}SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);ReleaseDC(0,screen);}
