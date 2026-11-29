#define COBJMACROS
#include "lib-win32-style/appearance/msstyles/v4_atlas.h"
#include "lib-win32-style/application/graphics/bitmap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)){ fprintf(stderr,"AERO ATLAS FAIL line=%d\n",__LINE__);return 1; } } while(0)

static int draw_sample(IWICImagingFactory *factory,PCWSTR path,BOOL vista)
{
    HMODULE module=LoadLibraryExW(path,NULL,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(module);
    msstyles_v4_theme theme={0};
    CHECK(msstyles_v4_theme_read(module,L"NormalSize",L"NormalColor",&theme)==S_OK);
    msstyles_v4_atlas atlas={0};
    CHECK(msstyles_v4_atlas_open(&theme,factory,L"DWMWindow",&atlas)==S_OK);
    /* DWMWindow's ordinary frame and the 96-DPI caption glyphs. */
    const unsigned parts[]={vista?57u:56u,33,41,1,3,4,7,8,12,21,25,29};
    const unsigned counts[]={2,2,2,2,4,4,4,4,4,4,4,4};
    style_bitmap work={0};
    HDC reference=GetDC(NULL);
    CHECK(reference && style_bitmap_ensure(&work,reference,(SIZE){384,48}));
    for(unsigned i=0;i<ARRAYSIZE(parts);++i){
        style_dib_strip strip={0};
        HRESULT result=msstyles_v4_atlas_strip(&atlas,parts[i],&strip);
        if(FAILED(result))fprintf(stderr,"part=%u HRESULT=%08lx\n",parts[i],(unsigned long)result);
        CHECK(result==S_OK && strip.count==counts[i]);
        size_t frame_bytes=(size_t)strip.stride*strip.height;
        if(parts[i]==7)CHECK(memcmp(strip.bits,strip.bits+frame_bytes,frame_bytes)!=0);
        RECT target={0,0,i==0 || i==3?384:(LONG)strip.width,(LONG)strip.height};
        GdiFlush();
        memset(work.pixels,0x40,384*48*4);
        CHECK(style_dib_strip_draw(work.dc,target,&strip,0,96));
        GdiFlush();
        BOOL changed=FALSE;
        for(LONG y=0;y<target.bottom;++y)
            for(LONG x=0;x<target.right;++x){
                const BYTE *p=work.pixels+((size_t)y*384+x)*4;
                if(p[0]!=0x40 || p[1]!=0x40 || p[2]!=0x40)changed=TRUE;
            }
        CHECK(changed);
        free((void *)strip.bits);
    }
    style_dib_strip absent={0};
    CHECK(FAILED(msstyles_v4_atlas_strip(&atlas,65535,&absent)) && !absent.bits);
    style_bitmap_dispose(&work);
    ReleaseDC(NULL,reference);
    msstyles_v4_atlas_close(&atlas);
    CHECK(FreeLibrary(module));
    printf("AERO ATLAS PASS %s bits=%u parts=%u compose_dpi=96\n",
        vista?"Vista":"Win7",(unsigned)(sizeof(void *)*8),(unsigned)ARRAYSIZE(parts));
    return 0;
}

int wmain(int argc,WCHAR **argv)
{
    CHECK(argc==3);
    CHECK(SUCCEEDED(CoInitializeEx(NULL,COINIT_MULTITHREADED)));
    IWICImagingFactory *factory=NULL;
    CHECK(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void **)&factory)==S_OK);
    int result=draw_sample(factory,argv[1],TRUE);
    if(!result)result=draw_sample(factory,argv[2],FALSE);
    IWICImagingFactory_Release(factory);
    CoUninitialize();
    return result;
}
