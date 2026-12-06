#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#include <stdlib.h>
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
    ULONGLONG deadline=GetTickCount64()+550;
    do{
        MSG message;
        if(PeekMessageW(&message,NULL,0,0,PM_REMOVE))DispatchMessageW(&message);
        DwmFlush();
        Sleep(12);
    }while(GetTickCount64()<deadline);
}

static BOOL frame_matches(HWND window,BOOL gradient,int max_split)
{
    RECT r;GetWindowRect(window,&r);
    POINT client={20,70};ClientToScreen(window,&client);
    HDC screen=GetDC(NULL);
    if(!screen)return FALSE;
    int mid=r.left+width/2, y=r.top+15;
    if(max_split){
        TITLEBARINFOEX title={.cbSize=sizeof(title)};
        SendMessageW(window,WM_GETTITLEBARINFOEX,0,(LPARAM)&title);
        mid=max_split;
        y=(title.rcTitleBar.top+title.rcTitleBar.bottom)/2;
    }
    COLORREF low=GetPixel(screen,mid-36,y),high=GetPixel(screen,mid+36,y);
    COLORREF transition=GetPixel(screen,mid-4,y),interior=GetPixel(screen,client.x,client.y);
    int difference=(int)GetRValue(high)-(int)GetRValue(low);
    int edge=0;
    if(gradient && difference>=40){
        int lower=GetRValue(low)+difference/10,upper=GetRValue(high)-difference/10;
        for(int dx=-36;dx<=36;++dx){
            COLORREF color=GetPixel(screen,mid+dx,y);
            if(color!=CLR_INVALID && GetRValue(color)>lower && GetRValue(color)<upper)++edge;
        }
    }
    ReleaseDC(NULL,screen);
    printf("GLASS FRAME gradient=%d maximized=%d edge=%d low=%06lx transition=%06lx high=%06lx client=%06lx\n",
        gradient,IsZoomed(window),edge,low,transition,high,interior);
    return interior==paper && low!=CLR_INVALID && high!=CLR_INVALID && transition!=CLR_INVALID &&
        (gradient?difference>=40 && edge>=3 && edge<=16:difference<5 && difference>-5);
}

static BOOL CALLBACK count_proxy(HWND window,LPARAM counter)
{
    RECT r;
    const LONG edge=GetSystemMetrics(SM_XVIRTUALSCREEN)+GetSystemMetrics(SM_CXVIRTUALSCREEN);
    if(GetWindowRect(window,&r) && r.left>edge && (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_NOACTIVATE))
        ++*(unsigned *)counter;
    return TRUE;
}

static BOOL maximized_title_centered(HWND window)
{
    TITLEBARINFOEX info={.cbSize=sizeof(info)};
    SendMessageW(window,WM_GETTITLEBARINFOEX,0,(LPARAM)&info);
    RECT band=info.rcTitleBar;
    UINT dpi=GetDpiForWindow(window);
    int left=band.left+MulDiv(24,(int)dpi,96);
    int columns=MulDiv(81,(int)dpi,96),rows=band.bottom-band.top;
    HDC screen=GetDC(NULL);
    if(!screen)return FALSE;
    HDC sample=CreateCompatibleDC(screen);
    HBITMAP bitmap=CreateCompatibleBitmap(screen,columns,rows);
    HGDIOBJ original=sample && bitmap?SelectObject(sample,bitmap):NULL;
    BOOL captured=original && BitBlt(sample,0,0,columns,rows,screen,left,band.top,SRCCOPY);
    ReleaseDC(NULL,screen);
    int top=rows,bottom=0;
    for(int y=0;captured && y<rows;++y){
        for(int x=0;x<columns;++x){
            COLORREF ink=GetPixel(sample,x,y);
            if(ink!=CLR_INVALID && GetRValue(ink)<12 && GetGValue(ink)<12 && GetBValue(ink)<12){
                top=min(top,y);
                bottom=max(bottom,y+1);
                break;
            }
        }
    }
    if(original)SelectObject(sample,original);
    if(bitmap)DeleteObject(bitmap);
    if(sample)DeleteDC(sample);
    printf("GLASS TITLE band=0..%d ink=%d..%d dpi=%u\n",rows,top,bottom,dpi);
    return bottom>top && abs(top+bottom-rows)<=MulDiv(6,(int)dpi,96);
}

typedef BOOL (__cdecl *remove_style)(HWND);

int wmain(int argc,WCHAR **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    BOOL opaque=argc==2 && !wcscmp(argv[1],L"--opaque");
    BOOL max_glass=argc==2 && !wcscmp(argv[1],L"--max-glass");
    if(argc>2 || (argc==2 && !opaque && !max_glass))return 2;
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
    HWND front=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,fg.lpszClassName,L"HHHHHHHH",
        WS_OVERLAPPEDWINDOW|WS_VISIBLE,x,y,width,height,NULL,NULL,app,NULL);
    if(!back || !front)return 2;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    RedrawWindow(front,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL first=GetPropW(front,L"Win2kStyle.Frame") && frame_matches(front,!opaque,0);
    RedrawWindow(front,NULL,NULL,RDW_INVALIDATE|RDW_FRAME|RDW_UPDATENOW);
    settle();
    BOOL static_repaint=frame_matches(front,!opaque,0);
    split+=60;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL changed=frame_matches(front,FALSE,0);

    SetWindowPos(front,NULL,x+30,y+6,width+10,height+10,SWP_NOZORDER|SWP_NOACTIVATE);
    split=separation+30+width/2;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL moved=frame_matches(front,!opaque,0);

    int mid=(work.left+work.right)/2;
    SetWindowPos(back,NULL,work.left-separation,work.top-separation,
        work.right-work.left+2*separation,work.bottom-work.top+2*separation,SWP_NOZORDER|SWP_NOACTIVATE);
    split=mid-work.left+separation;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    ShowWindow(front,SW_MAXIMIZE);
    settle();
    BOOL maximized=IsZoomed(front) && frame_matches(front,max_glass,mid);
    BOOL title=maximized_title_centered(front);
    split+=60;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    maximized=maximized && frame_matches(front,FALSE,mid);
    ShowWindow(front,SW_RESTORE);
    SetWindowPos(front,NULL,x+30,y+6,width+10,height+10,SWP_NOZORDER|SWP_NOACTIVATE);
    SetWindowPos(back,NULL,x-separation,y-separation,width+115,height+90,SWP_NOZORDER|SWP_NOACTIVATE);
    split=separation+30+width/2;
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL unmaximized=!IsZoomed(front) && frame_matches(front,!opaque,0);

    BOOL excluded=SetWindowDisplayAffinity(back,WDA_EXCLUDEFROMCAPTURE);
    settle();
    BOOL fallback=excluded && frame_matches(front,FALSE,0);
    if(excluded)SetWindowDisplayAffinity(back,WDA_NONE);
    RedrawWindow(back,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    settle();
    BOOL recovered=frame_matches(front,!opaque,0);

    unsigned before=0,after=0;
    EnumThreadWindows(GetCurrentThreadId(),count_proxy,(LPARAM)&before);
    HMODULE product=GetModuleHandleW(sizeof(void *)==8?L"ntwshk64.dll":L"ntwshk32.dll");
    remove_style remove=product?(remove_style)(UINT_PTR)GetProcAddress(product,"Ntw2ksWindowRemove"):NULL;
    BOOL restored=remove && remove(front) && !GetPropW(front,L"Win2kStyle.Frame");
    settle();
    EnumThreadWindows(GetCurrentThreadId(),count_proxy,(LPARAM)&after);
    DestroyWindow(front);
    DestroyWindow(back);
    printf("GLASS LIFECYCLE bits=%u opaque=%d first=%d follows=%d moved=%d max=%d unmax=%d protected=%d recovered=%d restored=%d proxy=%u/%u static_repaint=%d\n",
        (unsigned)(sizeof(void *)*8),opaque,first,changed,moved,maximized,unmaximized,fallback,recovered,restored,before,after,static_repaint);
    return first && static_repaint && changed && moved && maximized && title && unmaximized && fallback && recovered && restored &&
        before==(opaque?0u:1u) && !after?0:1;
}
