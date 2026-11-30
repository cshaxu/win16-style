#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#include <wchar.h>

enum { width=420, height=230, separation=25 };
static int split=235;
static const COLORREF paper=RGB(54,108,138);

static LRESULT CALLBACK background(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_PAINT){
        PAINTSTRUCT paint;RECT client;
        HDC dc=BeginPaint(window,&paint);
        GetClientRect(window,&client);
        RECT dark=client;dark.right=split;
        FillRect(dc,&dark,GetStockObject(BLACK_BRUSH));
        client.left=split;
        FillRect(dc,&client,GetStockObject(WHITE_BRUSH));
        EndPaint(window,&paint);
        return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}

static LRESULT CALLBACK application(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_PAINT){
        PAINTSTRUCT paint;HDC dc=BeginPaint(window,&paint);
        SetDCBrushColor(dc,paper);
        FillRect(dc,&paint.rcPaint,GetStockObject(DC_BRUSH));
        EndPaint(window,&paint);
        return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}

static void settle(void)
{
    for(unsigned i=0;i<40;++i){
        MSG message;
        while(PeekMessageW(&message,NULL,0,0,PM_REMOVE))DispatchMessageW(&message);
        DwmFlush();
        Sleep(12);
    }
}

static BOOL frame_matches(HWND window,BOOL gradient)
{
    RECT r;GetWindowRect(window,&r);
    POINT client={20,70};ClientToScreen(window,&client);
    HDC screen=GetDC(NULL);
    if(!screen)return FALSE;
    int mid=r.left+width/2, y=r.top+15;
    COLORREF low=GetPixel(screen,mid-36,y),high=GetPixel(screen,mid+36,y);
    COLORREF transition=GetPixel(screen,mid-4,y),interior=GetPixel(screen,client.x,client.y);
    ReleaseDC(NULL,screen);
    printf("GLASS FRAME gradient=%d low=%06lx transition=%06lx high=%06lx client=%06lx\n",
        gradient,low,transition,high,interior);
    int difference=(int)GetRValue(high)-(int)GetRValue(low);
    return interior==paper && low!=CLR_INVALID && high!=CLR_INVALID && transition!=CLR_INVALID &&
        (gradient?difference>=40 && GetRValue(transition)>GetRValue(low)+8 &&
        GetRValue(transition)+8<GetRValue(high):difference<5 && difference>-5);
}

static BOOL CALLBACK count_proxy(HWND window,LPARAM counter)
{
    RECT r;
    const LONG edge=GetSystemMetrics(SM_XVIRTUALSCREEN)+GetSystemMetrics(SM_CXVIRTUALSCREEN);
    if(GetWindowRect(window,&r) && r.left>edge && (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_NOACTIVATE))
        ++*(unsigned *)counter;
    return TRUE;
}

typedef BOOL (__cdecl *remove_style)(HWND);

int wmain(int argc,WCHAR **argv)
{
    BOOL opaque=argc==2 && !wcscmp(argv[1],L"--opaque");
    if(argc>2 || (argc==2 && !opaque))return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HINSTANCE app=GetModuleHandleW(NULL);
    WNDCLASSW bg={.hInstance=app,.lpfnWndProc=background,.lpszClassName=L"Run16s.Test.AeroBackdrop"};
    WNDCLASSW fg={.hInstance=app,.lpfnWndProc=application,.lpszClassName=L"Run16s.Test.AeroGlass"};
    RECT work;
    if(!RegisterClassW(&bg) || !RegisterClassW(&fg) || !SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0))return 2;
    int x=work.left+85,y=work.top+85;
    DWORD ex=WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
    HWND back=CreateWindowExW(ex,bg.lpszClassName,L"",WS_POPUP|WS_VISIBLE,x-separation,y-separation,
        width+115,height+90,NULL,NULL,app,NULL);
    HWND front=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,fg.lpszClassName,L"",
        WS_OVERLAPPEDWINDOW|WS_VISIBLE,x,y,width,height,NULL,NULL,app,NULL);
    if(!back || !front)return 2;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL first=GetPropW(front,L"Win2kStyle.Frame") && frame_matches(front,!opaque);
    split+=60;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL changed=frame_matches(front,FALSE);

    SetWindowPos(front,NULL,x+30,y+6,width+10,height+10,SWP_NOZORDER|SWP_NOACTIVATE);
    split=separation+30+width/2;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL moved=frame_matches(front,!opaque);

    BOOL excluded=SetWindowDisplayAffinity(back,WDA_EXCLUDEFROMCAPTURE);
    settle();
    BOOL fallback=excluded && frame_matches(front,FALSE);
    if(excluded)SetWindowDisplayAffinity(back,WDA_NONE);
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL recovered=frame_matches(front,!opaque);

    unsigned before=0,after=0;
    EnumThreadWindows(GetCurrentThreadId(),count_proxy,(LPARAM)&before);
    HMODULE product=GetModuleHandleW(sizeof(void *)==8?L"ntwshk64.dll":L"ntwshk32.dll");
    remove_style remove=product?(remove_style)(UINT_PTR)GetProcAddress(product,"Ntw2ksWindowRemove"):NULL;
    BOOL restored=remove && remove(front) && !GetPropW(front,L"Win2kStyle.Frame");
    settle();
    EnumThreadWindows(GetCurrentThreadId(),count_proxy,(LPARAM)&after);
    DestroyWindow(front);
    DestroyWindow(back);
    printf("GLASS LIFECYCLE bits=%u opaque=%d first=%d follows=%d moved=%d protected=%d recovered=%d restored=%d proxy=%u/%u\n",
        (unsigned)(sizeof(void *)*8),opaque,first,changed,moved,fallback,recovered,restored,before,after);
    return first && changed && moved && fallback && recovered && restored &&
        before==(opaque?0u:1u) && !after?0:1;
}
