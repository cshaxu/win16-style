#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

static HWND owner;
static int result=1;
static unsigned parent_queries;

static BOOL legible(HWND button)
{
    RECT bounds;
    if(!GetClientRect(button,&bounds))return FALSE;
    HDC dc=GetDC(button);
    if(!dc)return FALSE;
    int x=bounds.right/2,y=bounds.bottom/2;
    COLORREF edge=GetPixel(dc,x,0);
    unsigned ink=0,blank=0;
    for(int row=y-5;row<=y+5;++row){
        for(int column=x-7;column<=x+7;++column){
            COLORREF pixel=GetPixel(dc,column,row);
            if(pixel==CLR_INVALID)continue;
            if(GetRValue(pixel)<70 && GetGValue(pixel)<70 && GetBValue(pixel)<70)++ink;
            if(GetRValue(pixel)>180 && GetGValue(pixel)>180 && GetBValue(pixel)>180)++blank;
        }
    }
    ReleaseDC(button,dc);
    printf("BUTTON LABEL ink=%u background=%u top_edge=%06lx\n",ink,blank,edge);
    return ink>=8 && blank>=30 && GetRValue(edge)>=100 && GetGValue(edge)>=100 &&
        GetBValue(edge)>=100 && edge!=CLR_INVALID;
}

static BOOL close_geometry(HWND dialog)
{
    RECT outer;
    TITLEBARINFOEX title={.cbSize=sizeof(title)};
    SendMessageW(dialog,WM_GETTITLEBARINFOEX,0,(LPARAM)&title);
    if(!GetWindowRect(dialog,&outer))return FALSE;
    UINT dpi=GetDpiForWindow(dialog);
    RECT close=title.rgrect[5];
    int edge=MulDiv(3,(int)dpi,96),size=MulDiv(21,(int)dpi,96);
    int top=close.top-outer.top,right=outer.right-close.right;
    LRESULT hit=SendMessageW(dialog,WM_NCHITTEST,0,
        MAKELPARAM((close.left+close.right)/2,(close.top+close.bottom)/2));
    printf("DIALOG CLOSE dpi=%u top=%d right=%d size=%ld x %ld hit=%lld\n",dpi,top,right,
        close.right-close.left,close.bottom-close.top,(long long)hit);
    return top==edge+GetSystemMetricsForDpi(SM_CYEDGE,dpi) &&
        right==edge+GetSystemMetricsForDpi(SM_CXEDGE,dpi) &&
        close.right-close.left==size && close.bottom-close.top==size && hit==HTCLOSE;
}

static BOOL CALLBACK inspect_about(HWND dialog,LPARAM ignored)
{
    (void)ignored;
    if(GetWindow(dialog,GW_OWNER)!=owner || !IsWindowVisible(dialog))return TRUE;
    HWND button=GetDlgItem(dialog,IDOK);
    if(!button)return TRUE;
    RedrawWindow(button,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    BOOL readable=legible(button);
    result=close_geometry(dialog) && readable?0:1;
    PostMessageW(dialog,WM_COMMAND,IDOK,(LPARAM)button);
    return FALSE;
}

static void CALLBACK inspect_timer(HWND window,UINT message,UINT_PTR id,DWORD time)
{
    (void)window;(void)message;(void)id;(void)time;
    EnumThreadWindows(GetCurrentThreadId(),inspect_about,0);
}

static LRESULT CALLBACK owner_proc(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_CTLCOLORSTATIC){
        ++parent_queries;
        SetBkMode((HDC)wp,OPAQUE);
        SetBkColor((HDC)wp,RGB(0,0,0));
        SetTextColor((HDC)wp,RGB(0,0,0));
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }
    return DefWindowProcW(window,message,wp,lp);
}

int main(void)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW type={.lpfnWndProc=owner_proc,.hInstance=GetModuleHandleW(NULL),
        .lpszClassName=L"Run16s.SpriteButton",.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1)};
    if(!RegisterClassW(&type))return 1;
    owner=CreateWindowExW(WS_EX_TOPMOST,type.lpszClassName,L"Button rendering",
        WS_OVERLAPPEDWINDOW|WS_VISIBLE,80,80,280,180,NULL,NULL,type.hInstance,NULL);
    if(!owner)return 1;
    HWND button=CreateWindowExW(0,L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,
        30,30,100,30,owner,(HMENU)IDOK,type.hInstance,NULL);
    if(!button)return 1;
    SendMessageW(button,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),FALSE);
    RedrawWindow(button,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    BOOL custom=parent_queries && legible(button);
    printf("PARENT BRUSH queries=%u\n",parent_queries);
    if(!SetTimer(owner,1,250,inspect_timer))return 1;
    ShellAboutW(owner,L"Solitaire",NULL,NULL);
    KillTimer(owner,1);
    DestroyWindow(owner);
    if(!custom || result)return 1;
    puts("SPRITE BUTTON PASS parent brush and ShellAbout");
    return 0;
}
