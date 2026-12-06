#include "glass_source.h"
#include <dwmapi.h>
#include <string.h>

enum { reduction=2, blur_radius=2, print_render_full_content=2 };

typedef struct glass_scene {
    HWND target, proxy, shell;
    const RECT *bands;
    style_glass_window windows[STYLE_GLASS_MAX_THUMBNAILS];
    unsigned count;
    BOOL found, overflow, covered;
} glass_scene;

static BOOL CALLBACK collect(HWND window, LPARAM context)
{
    glass_scene *scene=(glass_scene *)context;
    if(window==scene->target){
        scene->found=TRUE;
        return TRUE;
    }
    if(!scene->found || window==scene->proxy || window==scene->shell ||
       !IsWindowVisible(window) || IsIconic(window))return TRUE;
    RECT bounds;
    DWORD cloaked=0;
    if(FAILED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&bounds,sizeof(bounds))) ||
       (SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked))return TRUE;
    for(unsigned i=0;i<STYLE_GLASS_BANDS;++i){
        RECT overlap;
        if(IntersectRect(&overlap,&bounds,&scene->bands[i])){
            if(scene->count==ARRAYSIZE(scene->windows)){
                scene->overflow=TRUE;
                return FALSE;
            }
            scene->windows[scene->count].window=window;
            scene->windows[scene->count++].bounds=bounds;
            if(!(GetWindowLongPtrW(window,GWL_EXSTYLE)&(WS_EX_LAYERED|WS_EX_NOREDIRECTIONBITMAP))){
                RECT interior=bounds;
                InflateRect(&interior,-16,-16);
                BOOL covered=TRUE;
                for(unsigned j=0;j<STYLE_GLASS_BANDS && covered;++j){
                    RECT hit;
                    covered=IsRectEmpty(&scene->bands[j]) ||
                        (IntersectRect(&hit,&interior,&scene->bands[j]) && EqualRect(&hit,&scene->bands[j]));
                }
                if(covered){
                    HRGN region=CreateRectRgn(0,0,0,0);
                    scene->covered=region && GetWindowRgn(window,region)==ERROR;
                    if(region)DeleteObject(region);
                    if(scene->covered)return FALSE;
                }
            }
            break;
        }
    }
    return TRUE;
}

static RECT reduced(RECT rect, RECT origin)
{
    OffsetRect(&rect,-origin.left,-origin.top);
    rect.left/=reduction;
    rect.top/=reduction;
    rect.right=(rect.right+reduction-1)/reduction;
    rect.bottom=(rect.bottom+reduction-1)/reduction;
    return rect;
}

static SIZE pack(style_glass_tile *tiles, const RECT *bands)
{
    for(unsigned i=0;i<STYLE_GLASS_BANDS;++i){
        tiles[i].screen=bands[i];
        tiles[i].atlas=IsRectEmpty(&bands[i])?(RECT){0}:reduced(bands[i],bands[i]);
    }
    OffsetRect(&tiles[1].atlas,0,tiles[0].atlas.bottom);
    OffsetRect(&tiles[2].atlas,0,tiles[1].atlas.bottom);
    OffsetRect(&tiles[3].atlas,tiles[2].atlas.right,tiles[1].atlas.bottom);
    return (SIZE){max(max(tiles[0].atlas.right,tiles[1].atlas.right),tiles[3].atlas.right),
        max(tiles[2].atlas.bottom,tiles[3].atlas.bottom)};
}

static void clear_thumbnails(style_glass_source *source)
{
    while(source->thumbnail_count)
        DwmUnregisterThumbnail(source->thumbnails[--source->thumbnail_count]);
}

static BOOL place(style_glass_source *source, HWND window, RECT bounds, const style_glass_tile *tile)
{
    RECT overlap;
    if(!IntersectRect(&overlap,&bounds,&tile->screen))return TRUE;
    if(source->thumbnail_count==ARRAYSIZE(source->thumbnails))return FALSE;
    HTHUMBNAIL thumb;
    if(FAILED(DwmRegisterThumbnail(source->proxy,window,&thumb)))return FALSE;
    source->thumbnails[source->thumbnail_count++]=thumb;
    SIZE size;
    if(FAILED(DwmQueryThumbnailSourceSize(thumb,&size)))return FALSE;
    RECT crop=overlap;
    OffsetRect(&crop,-bounds.left,-bounds.top);
    const LONG width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
    crop=(RECT){MulDiv(crop.left,size.cx,width),MulDiv(crop.top,size.cy,height),
        MulDiv(crop.right,size.cx,width),MulDiv(crop.bottom,size.cy,height)};
    RECT dest=reduced(overlap,tile->screen);
    OffsetRect(&dest,tile->atlas.left,tile->atlas.top);
    DWM_THUMBNAIL_PROPERTIES properties={
        .dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_RECTSOURCE|DWM_TNP_VISIBLE,
        .rcDestination=dest,.rcSource=crop,.fVisible=TRUE};
    return SUCCEEDED(DwmUpdateThumbnailProperties(thumb,&properties));
}

static void blur_pass(const style_bitmap *from, style_bitmap *to, RECT area, BOOL horizontal)
{
    int low=horizontal?area.left:area.top,high=horizontal?area.right:area.bottom;
    int first=horizontal?area.top:area.left,last=horizontal?area.bottom:area.right;
    size_t advance=horizontal?4:(size_t)from->size.cx*4;
    for(int row=first;row<last;++row){
        size_t start=4*(horizontal?((size_t)row*from->size.cx+low):((size_t)low*from->size.cx+row));
        const BYTE *in=from->pixels+start;
        BYTE *out=to->pixels+start;
        int length=high-low;
        unsigned totals[3]={0};
        for(int i=-blur_radius;i<=blur_radius;++i){
            const BYTE *pixel=in+min(max(i,0),length-1)*advance;
            for(unsigned c=0;c<3;++c)totals[c]+=pixel[c];
        }
        for(int i=0;i<length;++i){
            const BYTE *leaving=in+max(0,i-blur_radius)*advance;
            const BYTE *entering=in+min(length-1,i+blur_radius+1)*advance;
            for(unsigned c=0;c<3;++c){
                out[i*advance+c]=(BYTE)(totals[c]/(2*blur_radius+1));
                totals[c]=totals[c]+entering[c]-leaving[c];
            }
        }
    }
}

static BOOL configure_proxy(style_glass_source *source, SIZE size)
{
    if(size.cx<=0 || size.cy<=0 || size.cx>4096 || size.cy>4096)return FALSE;
    DPI_AWARENESS_CONTEXT previous=SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int off_x=GetSystemMetrics(SM_XVIRTUALSCREEN)+GetSystemMetrics(SM_CXVIRTUALSCREEN)+8;
    int off_y=GetSystemMetrics(SM_YVIRTUALSCREEN)+GetSystemMetrics(SM_CYVIRTUALSCREEN)+8;
    BOOL ready;
    if(!source->proxy){
        source->proxy=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",
            WS_POPUP|WS_VISIBLE,off_x,off_y,size.cx,size.cy,NULL,NULL,GetModuleHandleW(NULL),NULL);
        ready=source->proxy!=NULL;
    }else ready=SetWindowPos(source->proxy,NULL,off_x,off_y,size.cx,size.cy,SWP_NOACTIVATE|SWP_NOZORDER);
    if(previous)SetThreadDpiAwarenessContext(previous);
    return ready && style_bitmap_ensure(&source->capture,NULL,size) && style_bitmap_ensure(&source->blurred,NULL,size);
}

static BOOL configure_thumbnails(style_glass_source *source, const glass_scene *scene)
{
    clear_thumbnails(source);
    source->count=0;
    if(!configure_proxy(source,pack(source->tiles,scene->bands)))return FALSE;
    for(unsigned i=scene->count;i>0;--i){
        HWND window=scene->windows[i-1].window;
        for(unsigned j=0;j<STYLE_GLASS_BANDS;++j){
            if(!place(source,window,scene->windows[i-1].bounds,&source->tiles[j])){
                clear_thumbnails(source);
                return FALSE;
            }
        }
    }
    if(FAILED(DwmFlush()))return FALSE;
    memcpy(source->windows,scene->windows,scene->count*sizeof(*source->windows));
    source->count=scene->count;
    return TRUE;
}

BOOL style_glass_source_update(style_glass_source *source, HWND target, const RECT bands[STYLE_GLASS_BANDS], BOOL *changed)
{
    glass_scene scene={.target=target,.proxy=source->proxy,.shell=GetShellWindow(),.bands=bands};
    BOOL enumerated=EnumWindows(collect,(LPARAM)&scene);
    if((!enumerated && !scene.covered) || !scene.found || scene.overflow)goto unavailable;
    if(!scene.covered && scene.shell!=target && scene.shell){
        RECT desktop;
        if(scene.count==ARRAYSIZE(scene.windows))goto unavailable;
        if(SUCCEEDED(DwmGetWindowAttribute(scene.shell,DWMWA_EXTENDED_FRAME_BOUNDS,&desktop,sizeof(desktop))))
            scene.windows[scene.count++]=(style_glass_window){scene.shell,desktop};
    }
    if(!scene.count)goto unavailable;
    BOOL layout_changed=source->count!=scene.count;
    for(unsigned i=0;i<STYLE_GLASS_BANDS && !layout_changed;++i)
        layout_changed=!EqualRect(&source->tiles[i].screen,&bands[i]);
    for(unsigned i=0;i<scene.count;++i){
        DWORD affinity=0;
        HWND window=scene.windows[i].window;
        if(GetWindowDisplayAffinity(window,&affinity) && affinity)goto unavailable;
        if(!layout_changed)
            layout_changed=source->windows[i].window!=window ||
                !EqualRect(&source->windows[i].bounds,&scene.windows[i].bounds);
    }
    if(layout_changed && !configure_thumbnails(source,&scene))goto unavailable;
    if(!PrintWindow(source->proxy,source->capture.dc,print_render_full_content))goto unavailable;
    GdiFlush();
    ULONGLONG signature=14695981039346656037ULL;
    for(unsigned i=0;i<STYLE_GLASS_BANDS;++i){
        RECT tile=source->tiles[i].atlas;
        if(IsRectEmpty(&tile))continue;
        for(LONG y=tile.top;y<tile.bottom;++y){
            const BYTE *row=source->capture.pixels+(size_t)y*source->capture.size.cx*4u;
            for(LONG x=tile.left;x<tile.right;++x){
                const BYTE *p=row+(size_t)x*4u;
                signature=(signature^(p[0]|(p[1]<<8)|(p[2]<<16)))*1099511628211ULL;
            }
        }
    }
    *changed=layout_changed || signature!=source->signature;
    if(!*changed)return TRUE;
    for(unsigned i=0;i<STYLE_GLASS_BANDS;++i){
        RECT tile=source->tiles[i].atlas;
        if(IsRectEmpty(&tile))continue;
        blur_pass(&source->capture,&source->blurred,tile,TRUE);
        blur_pass(&source->blurred,&source->capture,tile,FALSE);
    }
    /* Keep the completed blur intact when the next capture is unchanged. */
    style_bitmap previous=source->blurred;
    source->blurred=source->capture;
    source->capture=previous;
    source->signature=signature;
    return TRUE;
unavailable:
    clear_thumbnails(source);
    source->count=0;
    return FALSE;
}

BOOL style_glass_source_paint(const style_glass_source *source, HDC dc, RECT to, unsigned index,
    COLORREF tint, BYTE alpha)
{
    if(index>=STYLE_GLASS_BANDS)return FALSE;
    const style_glass_tile *tile=&source->tiles[index];
    RECT from=tile->atlas;
    if(IsRectEmpty(&from))return TRUE;
    int width=to.right-to.left,height=to.bottom-to.top;
    if(!StretchBlt(dc,to.left,to.top,width,height,source->blurred.dc,from.left,from.top,
        from.right-from.left,from.bottom-from.top,SRCCOPY))return FALSE;
    RECT pixel={0,0,1,1};
    SetDCBrushColor(source->capture.dc,tint);
    if(!FillRect(source->capture.dc,&pixel,GetStockObject(DC_BRUSH)))return FALSE;
    BLENDFUNCTION blend={AC_SRC_OVER,0,alpha,0};
    return AlphaBlend(dc,to.left,to.top,width,height,source->capture.dc,0,0,1,1,blend);
}

void style_glass_source_close(style_glass_source *source)
{
    clear_thumbnails(source);
    if(source->proxy)DestroyWindow(source->proxy);
    style_bitmap_dispose(&source->capture);
    style_bitmap_dispose(&source->blurred);
    *source=(style_glass_source){0};
}
