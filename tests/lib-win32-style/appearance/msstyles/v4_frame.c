#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"AERO FRAME FAIL line=%d error=%lu\n",__LINE__,GetLastError());return 1;} } while(0)

static unsigned native_paints,native_mouse_moves;

static LRESULT CALLBACK window_proc(HWND window,UINT message,WPARAM wp,LPARAM lp)
{
    if(message==WM_NCPAINT)++native_paints;
    if(message==WM_NCMOUSEMOVE)++native_mouse_moves;
    return DefWindowProcW(window,message,wp,lp);
}

static BOOL save_frame(HWND window,PCWSTR path)
{
    RECT rect;
    if(!GetWindowRect(window,&rect))return FALSE;
    LONG width=rect.right-rect.left,height=rect.bottom-rect.top;
    HDC source=GetWindowDC(window);
    HDC target=source?CreateCompatibleDC(source):NULL;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=width,.biHeight=-height,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    BYTE *pixels=NULL;
    HBITMAP bmp=target?CreateDIBSection(target,&info,DIB_RGB_COLORS,(void **)&pixels,NULL,0):NULL;
    HGDIOBJ old=bmp?SelectObject(target,bmp):NULL;
    BOOL ok=old && old!=HGDI_ERROR && BitBlt(target,0,0,width,height,source,0,0,SRCCOPY);
    if(ok){
        GdiFlush();
        DWORD size=(DWORD)width*(DWORD)height*4u;
        for(DWORD i=3;i<size;i+=4)pixels[i]=255;
        BITMAPFILEHEADER file={.bfType=0x4d42,.bfOffBits=sizeof(file)+sizeof(info.bmiHeader),
            .bfSize=sizeof(file)+sizeof(info.bmiHeader)+size};
        FILE *output=_wfopen(path,L"wb");
        ok=output && fwrite(&file,sizeof(file),1,output)==1 &&
            fwrite(&info.bmiHeader,sizeof(info.bmiHeader),1,output)==1 &&
            fwrite(pixels,1,size,output)==size;
        if(output && fclose(output))ok=FALSE;
    }
    if(old && old!=HGDI_ERROR)SelectObject(target,old);
    if(bmp)DeleteObject(bmp);
    if(target)DeleteDC(target);
    if(source)ReleaseDC(window,source);
    return ok;
}

static COLORREF sample(HWND window,LONG x,LONG y)
{
    HDC dc=GetWindowDC(window);
    if(!dc)return CLR_INVALID;
    COLORREF pixel=GetPixel(dc,x,y);
    ReleaseDC(window,dc);
    return pixel;
}

static BOOL thin_inner_frame(HWND window,LONG caption_bottom)
{
    RECT outer,client;
    POINT origin={0};
    if(!GetWindowRect(window,&outer) || !GetClientRect(window,&client) || !ClientToScreen(window,&origin))
        return FALSE;
    OffsetRect(&client,origin.x-outer.left,origin.y-outer.top);
    LONG x=(client.left+client.right)/2,y=(client.top+client.bottom)/2;
    const POINT edge[]={{x,caption_bottom-outer.top-1},{client.left-1,y},
        {client.right,y},{x,client.bottom}};
    const POINT step[]={{0,-1},{-1,0},{1,0},{0,1}};
    int dpi=(int)GetDpiForWindow(window);
    int keyline=max(1,MulDiv(1,dpi,96)),depth=MulDiv(2,dpi,96);
    LONG top=edge[0].y,left=edge[1].x,right=edge[2].x,bottom=edge[3].y;
    COLORREF ink=sample(window,x,top);
    if(sample(window,left,top)!=ink || sample(window,right,top)!=ink ||
       sample(window,left,bottom)!=ink || sample(window,right,bottom)!=ink ||
       sample(window,left,top-keyline)==ink || sample(window,right,top-keyline)==ink){
        fprintf(stderr,"INNER FRAME FAIL outline corners or caption intrusion\n");
        return FALSE;
    }
    for(unsigned i=0;i<ARRAYSIZE(edge);++i){
        for(int j=0;j<depth;++j){
            COLORREF pixel=sample(window,edge[i].x+j*step[i].x,edge[i].y+j*step[i].y);
            BOOL dark=GetRValue(pixel)<160 && GetGValue(pixel)<185 && GetBValue(pixel)<205;
            if(pixel==CLR_INVALID || (j==0 && !dark) || (j>=keyline && dark)){
                fprintf(stderr,"INNER FRAME FAIL band=%u offset=%d RGB=%02x%02x%02x\n",i,j,
                    (unsigned)GetRValue(pixel),(unsigned)GetGValue(pixel),(unsigned)GetBValue(pixel));
                return FALSE;
            }
        }
    }
    return TRUE;
}

static BOOL corners_clear(HWND window)
{
    RECT outer={0};
    HRGN shape=CreateRectRgn(0,0,0,0);
    if(!shape)return FALSE;
    int kind=GetWindowRgn(window,shape);
    BOOL ok=GetWindowRect(window,&outer) && kind==COMPLEXREGION;
    if(ok){
        int x=outer.right-outer.left-1,y=outer.bottom-outer.top-1;
        ok=!PtInRegion(shape,0,0) && !PtInRegion(shape,x,0) &&
            !PtInRegion(shape,0,y) && !PtInRegion(shape,x,y) &&
            PtInRegion(shape,x/2,0) && PtInRegion(shape,0,y/2) &&
            PtInRegion(shape,x,y/2) && PtInRegion(shape,x/2,y);
    }
    DeleteObject(shape);
    return ok;
}

int wmain(int argc,WCHAR **argv)
{
    CHECK(argc>=2 && argc<=3);
    static const struct expectation {
        PCWSTR name;
        int caption,button,widths[3];
        BOOL rounded;
    } cases[]={
        {L"vista",20,18,{25,24,43},TRUE},
        {L"win7",22,20,{28,27,48},TRUE},
        {L"modern",23,20,{48,47,48},FALSE},
        {L"light",23,20,{40,39,44},FALSE},
        {L"round",23,20,{28,27,48},TRUE},
        {L"square",23,20,{28,27,48},FALSE}
    };
    const struct expectation *expected=NULL;
    for(unsigned i=0;i<ARRAYSIZE(cases);++i)if(!lstrcmpW(argv[1],cases[i].name))expected=&cases[i];
    CHECK(expected);
    BOOL vista=expected==&cases[0];
    if(argc==3)SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
    else SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW type={.lpfnWndProc=window_proc,.hInstance=GetModuleHandleW(NULL),
        .hIcon=LoadIconW(NULL,IDI_APPLICATION),.hbrBackground=(HBRUSH)(COLOR_WINDOW+1),
        .lpszClassName=L"Run16s.AeroFrameProbe"};
    CHECK(RegisterClassW(&type));
    RECT work;
    CHECK(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0));
    HMENU menu=CreateMenu(),game=CreatePopupMenu();
    CHECK(menu && game && AppendMenuW(game,MF_STRING,1,L"&New Game") &&
        AppendMenuW(menu,MF_POPUP,(UINT_PTR)game,L"&Game") &&
        AppendMenuW(menu,MF_STRING,2,L"&Help"));
    HWND window=CreateWindowExW(WS_EX_TOPMOST,type.lpszClassName,L"Untitled - Notepad",WS_OVERLAPPEDWINDOW,
        work.left+16,work.top+16,vista?508:640,vista?384:480,NULL,menu,type.hInstance,NULL);
    CHECK(window);
    ShowWindow(window,SW_SHOWNORMAL);
    MSG msg;
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    CHECK(GetPropW(window,L"Win2kStyle.Frame"));
    UINT dpi=GetDpiForWindow(window);
    CHECK(dpi && (argc!=3 || dpi==96));
    SendMessageW(window,WM_NCACTIVATE,TRUE,0);
    unsigned paints=native_paints;
    RedrawWindow(window,NULL,NULL,RDW_FRAME|RDW_INVALIDATE|RDW_UPDATENOW);
    CHECK(native_paints==paints);
    RECT rect,client_rect;
    POINT client={0};
    CHECK(GetWindowRect(window,&rect) && GetClientRect(window,&client_rect) && ClientToScreen(window,&client));
    TITLEBARINFOEX title={.cbSize=sizeof(title)};
    SendMessageW(window,WM_GETTITLEBARINFOEX,0,(LPARAM)&title);
    unsigned slots[]={2,3,5};
    int hits[]={HTMINBUTTON,HTMAXBUTTON,HTCLOSE};
    LONG first=title.rgrect[slots[0]].left;
    LONG right=title.rgrect[5].right;
    CHECK(client.x-rect.left==MulDiv(8,dpi,96));
    CHECK(rect.right-client.x-client_rect.right==MulDiv(8,dpi,96));
    CHECK(rect.bottom-client.y-client_rect.bottom==MulDiv(8,dpi,96));
    int title_height=MulDiv(8,dpi,96)+MulDiv(expected->caption,dpi,96);
    CHECK(client.y-rect.top>title_height);
    CHECK(rect.right-right==MulDiv(6,dpi,96));
    CHECK(!!corners_clear(window)==expected->rounded);
    if(expected->rounded)CHECK(thin_inner_frame(window,title.rcTitleBar.bottom));
    LONG seam=title.rcTitleBar.bottom-rect.top;
    LONG width=rect.right-rect.left;
    for(int i=0;i<MulDiv(8,dpi,96);++i){
        LONG columns[]={i,width-i-1};
        for(unsigned j=0;j<ARRAYSIZE(columns);++j){
            COLORREF before=sample(window,columns[j],seam-1),after=sample(window,columns[j],seam);
            CHECK(before!=CLR_INVALID && after!=CLR_INVALID);
            CHECK(abs(GetRValue(before)-GetRValue(after))<=3 &&
                abs(GetGValue(before)-GetGValue(after))<=3 && abs(GetBValue(before)-GetBValue(after))<=3);
        }
    }
    POINT cursor={rect.left+120,rect.top+MulDiv(10,dpi,96)};
    LPARAM position=MAKELPARAM(cursor.x,cursor.y);
    unsigned moves=native_mouse_moves;
    COLORREF still=sample(window,120,MulDiv(10,dpi,96));
    for(unsigned i=0;i<24;++i){
        SendMessageW(window,WM_NCMOUSEMOVE,HTCAPTION,position);
        SendMessageW(window,WM_NCMOUSEMOVE,HTTOP,MAKELPARAM(cursor.x,rect.top+1));
        SendMessageW(window,WM_NCMOUSELEAVE,0,0);
        CHECK(still==sample(window,120,MulDiv(10,dpi,96)));
    }
    CHECK(native_mouse_moves==moves);
    /* An untouched caption pixel must survive cross-button hover changes.
     * The old full repaint erased it even when before/after RGB matched. */
    HDC caption_dc=GetWindowDC(window);
    CHECK(caption_dc && SetPixelV(caption_dc,120,12,RGB(37,211,89)));
    ReleaseDC(window,caption_dc);
    for(unsigned step=0;step<24;++step){
        unsigned index=step%ARRAYSIZE(slots);
        RECT button=title.rgrect[slots[index]];
        LPARAM point=MAKELPARAM((button.left+button.right)/2,(button.top+button.bottom)/2);
        CHECK(SendMessageW(window,WM_NCHITTEST,0,point)==hits[index]);
        SendMessageW(window,WM_NCMOUSEMOVE,hits[index],point);
        CHECK(sample(window,120,12)==RGB(37,211,89));
    }
    SendMessageW(window,WM_NCMOUSELEAVE,0,0);
    CHECK(sample(window,120,12)==RGB(37,211,89));
    RedrawWindow(window,NULL,NULL,RDW_FRAME|RDW_INVALIDATE|RDW_UPDATENOW);
    CHECK(sample(window,120,12)!=RGB(37,211,89));
    const POINT rim[]={{250,0},{0,125},{rect.right-rect.left-1,125},{250,rect.bottom-rect.top-1}};
    for(unsigned i=0;i<ARRAYSIZE(rim);++i){
        COLORREF edge=sample(window,rim[i].x,rim[i].y);
        CHECK(edge!=CLR_INVALID);
        if(expected->rounded)CHECK(GetRValue(edge)>=125 && GetGValue(edge)>=145 && GetBValue(edge)>=160);
    }
    for(unsigned i=0;i<ARRAYSIZE(slots);++i){
        RECT box=title.rgrect[slots[i]];
        CHECK(box.top-rect.top==MulDiv(1,dpi,96) && box.right-box.left==MulDiv(expected->widths[i],dpi,96));
        CHECK(box.bottom-box.top==MulDiv(expected->button,dpi,96));
        POINT point={(box.left+box.right)/2,(box.top+box.bottom)/2};
        LPARAM position=MAKELPARAM(point.x,point.y);
        CHECK(SendMessageW(window,WM_NCHITTEST,0,position)==hits[i]);
        SendMessageW(window,WM_NCMOUSEMOVE,hits[i],position);
        TITLEBARINFOEX hover={.cbSize=sizeof(hover)};
        SendMessageW(window,WM_GETTITLEBARINFOEX,0,(LPARAM)&hover);
        CHECK(hover.rgstate[slots[i]]&STATE_SYSTEM_HOTTRACKED);
        SendMessageW(window,WM_NCLBUTTONDOWN,hits[i],position);
        CHECK(GetCapture()==window);
        SendMessageW(window,WM_CANCELMODE,0,0);
        SendMessageW(window,WM_NCMOUSELEAVE,0,0);
        CHECK(!GetCapture());
    }
    COLORREF active=sample(window,250,12);
    SendMessageW(window,WM_NCACTIVATE,FALSE,0);
    COLORREF inactive=sample(window,250,12);
    CHECK(active!=CLR_INVALID && inactive!=CLR_INVALID && active!=inactive);
    if(expected->rounded)CHECK(thin_inner_frame(window,title.rcTitleBar.bottom));
    SendMessageW(window,WM_NCACTIVATE,TRUE,0);
    if(argc==3)CHECK(save_frame(window,argv[2]));
    HWND dialog=CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_TOPMOST,type.lpszClassName,L"About Solitaire",
        WS_CAPTION|WS_SYSMENU,work.left+20,work.top+20,400,240,window,NULL,type.hInstance,NULL);
    CHECK(dialog);
    ShowWindow(dialog,SW_SHOWNORMAL);
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    CHECK(GetPropW(dialog,L"Win2kStyle.Frame"));
    RECT dialog_rect,dialog_client;
    POINT dialog_origin={0};
    int dialog_border=MulDiv(7,dpi,96);
    CHECK(GetWindowRect(dialog,&dialog_rect) && GetClientRect(dialog,&dialog_client) &&
        ClientToScreen(dialog,&dialog_origin));
    CHECK(dialog_origin.x-dialog_rect.left==dialog_border);
    CHECK(dialog_rect.right-dialog_origin.x-dialog_client.right==dialog_border);
    CHECK(dialog_rect.bottom-dialog_origin.y-dialog_client.bottom==dialog_border);
    CHECK(dialog_origin.y-dialog_rect.top==dialog_border+MulDiv(expected->caption,dpi,96));
    TITLEBARINFOEX only_close={.cbSize=sizeof(only_close)};
    SendMessageW(dialog,WM_GETTITLEBARINFOEX,0,(LPARAM)&only_close);
    if(expected->rounded)CHECK(thin_inner_frame(dialog,only_close.rcTitleBar.bottom));
    CHECK((only_close.rgstate[2]&STATE_SYSTEM_INVISIBLE) && (only_close.rgstate[3]&STATE_SYSTEM_INVISIBLE) &&
        !(only_close.rgstate[5]&STATE_SYSTEM_INVISIBLE));
    RECT close_button=only_close.rgrect[5];
    LPARAM close_point=MAKELPARAM((close_button.left+close_button.right)/2,(close_button.top+close_button.bottom)/2);
    CHECK(SendMessageW(dialog,WM_NCHITTEST,0,close_point)==HTCLOSE);
    SendMessageW(dialog,WM_NCMOUSEMOVE,HTCLOSE,close_point);
    SendMessageW(dialog,WM_NCMOUSELEAVE,0,0);
    CHECK(DestroyWindow(dialog));
    CHECK(SetWindowPos(window,NULL,0,0,width-40,rect.bottom-rect.top-30,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE));
    CHECK(!!corners_clear(window)==expected->rounded);
    HRGN shape=CreateRectRgn(0,0,0,0);
    CHECK(shape);
    ShowWindow(window,SW_MAXIMIZE);
    RECT maximized;
    CHECK(IsZoomed(window) && GetWindowRect(window,&maximized));
    int kind=GetWindowRgn(window,shape);
    RECT region_bounds;
    GetRgnBox(shape,&region_bounds);
    CHECK(kind==ERROR ||
        (kind==SIMPLEREGION && region_bounds.right-region_bounds.left>=work.right-work.left &&
         region_bounds.bottom-region_bounds.top>=work.bottom-work.top));
    ShowWindow(window,SW_RESTORE);
    CHECK(!IsZoomed(window) && !!corners_clear(window)==expected->rounded);
    HMODULE runtime=GetModuleHandleW(sizeof(void *)==8?L"ntwshk64.dll":L"ntwshk32.dll");
    CHECK(runtime);
    typedef BOOL (__cdecl *remove_frame)(HWND);
    remove_frame remove=(remove_frame)(uintptr_t)GetProcAddress(runtime,"Ntw2ksWindowRemove");
    HRGN owned=CreateRectRgn(0,0,0,0);
    CHECK(owned && (!expected->rounded || GetWindowRgn(window,owned)==COMPLEXREGION));
    CHECK(remove && remove(window) && !GetPropW(window,L"Win2kStyle.Frame"));
    CHECK(!expected->rounded || GetWindowRgn(window,shape)==ERROR || !EqualRgn(shape,owned));
    DeleteObject(owned);
    HRGN app_shape=CreateRectRgn(2,2,300,200),saved=CreateRectRgn(2,2,300,200);
    CHECK(app_shape && saved && SetWindowRgn(window,app_shape,TRUE));
    remove_frame attach=(remove_frame)(uintptr_t)GetProcAddress(runtime,"Ntw2ksWindowAttach");
    CHECK(attach && attach(window));
    RedrawWindow(window,NULL,NULL,RDW_FRAME|RDW_INVALIDATE|RDW_UPDATENOW);
    CHECK(GetWindowRgn(window,shape)==SIMPLEREGION && EqualRgn(shape,saved));
    CHECK(remove(window) && GetWindowRgn(window,shape)==SIMPLEREGION && EqualRgn(shape,saved));
    DeleteObject(saved);
    DeleteObject(shape);
    CHECK(DestroyWindow(window));
    printf("AERO FRAME PASS %ls bits=%u dpi=%u left=%ld top=%ld buttons_left=%ld right=%ld\n",
        expected->name,(unsigned)(sizeof(void *)*8),dpi,client.x-rect.left,client.y-rect.top,
        first-rect.left,rect.right-right);
    return 0;
}
