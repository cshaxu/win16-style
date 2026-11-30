#include <stdio.h>
#include <wchar.h>
#include <windows.h>

#define CHECK(test) do { if(!(test)){fprintf(stderr,"RESIZE FAIL line=%d\n",__LINE__);return 1;} } while(0)

static const COLORREF content=RGB(17,117,213),background=RGB(239,25,40);
static BOOL tracking,painting;
static unsigned early_erases,paint_erases,paints,layouts;

static void fill(HDC dc,const RECT *rect,COLORREF color)
{
    SetDCBrushColor(dc,color);
    FillRect(dc,rect,(HBRUSH)GetStockObject(DC_BRUSH));
}

static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(tracking && message==WM_NCCALCSIZE && wp)++layouts;
    if(message==WM_ERASEBKGND){
        RECT client;
        HDC dc=(HDC)wp;
        if(tracking && PtVisible(dc,100,100)){
            if(painting)++paint_erases;
            else ++early_erases;
        }
        GetClientRect(window,&client);
        fill(dc,&client,background);
        return 1;
    }
    if(message==WM_PAINT){
        PAINTSTRUCT ps;
        painting=TRUE;
        HDC dc=BeginPaint(window,&ps);
        if(tracking && PtVisible(dc,100,100))++paints;
        fill(dc,&ps.rcPaint,content);
        EndPaint(window,&ps);
        painting=FALSE;
        return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}

static COLORREF center(HWND window)
{
    HDC dc=GetDC(window);
    if(!dc)return CLR_INVALID;
    COLORREF pixel=GetPixel(dc,100,100);
    ReleaseDC(window,dc);
    return pixel;
}

int wmain(int argc,WCHAR **argv)
{
    BOOL native=argc==2 && !wcscmp(argv[1],L"native");
    BOOL aero=argc==2 && !wcscmp(argv[1],L"aero");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW type={.lpfnWndProc=window_proc,.hInstance=GetModuleHandleW(NULL),
        .lpszClassName=L"Run16s.ResizeTarget",.style=CS_HREDRAW|CS_VREDRAW};
    CHECK(RegisterClassW(&type));
    HMENU menu=CreateMenu();
    CHECK(menu && AppendMenuW(menu,MF_STRING,1,L"&File"));
    RECT work;
    CHECK(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0));
    HWND window=CreateWindowExW(WS_EX_TOPMOST,type.lpszClassName,L"Resize Probe",WS_OVERLAPPEDWINDOW,
        work.left+30,work.top+30,440,320,NULL,menu,type.hInstance,NULL);
    CHECK(window);
    ShowWindow(window,SW_SHOWNORMAL);
    MSG message;
    while(PeekMessageW(&message,NULL,0,0,PM_REMOVE)){
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CHECK(RedrawWindow(window,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW|RDW_FRAME));
    CHECK(center(window)==content);
    RECT outer;
    CHECK(GetWindowRect(window,&outer));
    HRGN region=CreateRectRgn(0,0,0,0);
    CHECK(region && (!aero || GetWindowRgn(window,region)==COMPLEXREGION));
    int width=outer.right-outer.left,height=outer.bottom-outer.top;
    tracking=TRUE;
    SendMessageW(window,WM_ENTERSIZEMOVE,0,0);
    RECT proposed=outer;
    SendMessageW(window,WM_SIZING,WMSZ_BOTTOMRIGHT,(LPARAM)&proposed);
    CHECK(!aero || GetWindowRgn(window,region)==ERROR);
    unsigned exposed=0;
    for(int i=0;i<24;++i){
        int delta=i%3==0?20:i%3==1?-10:0;
        int offset=i%2?delta:0;
        unsigned previous=layouts;
        CHECK(SetWindowPos(window,NULL,outer.left-offset,outer.top-offset,width+delta,height+delta,SWP_NOZORDER|SWP_NOACTIVATE));
        CHECK(layouts==previous+1);
        COLORREF before=center(window);
        CHECK(before==content || before==background);
        exposed+=before==background;
        if(i==23)SendMessageW(window,WM_EXITSIZEMOVE,0,0);
        UpdateWindow(window);
        CHECK(center(window)==content);
    }
    CHECK(!aero || GetWindowRgn(window,region)==COMPLEXREGION);
    DeleteObject(region);
    printf("RESIZE %ls bits=%zu dpi=%u exposed=%u early=%u merged=%u paint=%u\n",
        native?L"native":L"styled",sizeof(void *)*8,GetDpiForWindow(window),exposed,early_erases,paint_erases,paints);
    CHECK(paints==24);
    CHECK(native?(exposed==24 && early_erases>=24):(exposed==0 && early_erases==0 && paint_erases==24));
    CHECK(SetWindowPos(window,NULL,0,0,width+20,height+20,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE));
    CHECK(center(window)==background);
    UpdateWindow(window);
    CHECK(center(window)==content);
    CHECK(DestroyWindow(window));
    return 0;
}
