#include "lib-win32-style/appearance/msstyles/v4_theme.h"
#include "lib-win32-style/appearance/msstyles/v4_endian.h"
#include "lib-win32-style/appearance/msstyles/theme_file.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if(!(x)){ fprintf(stderr,"AERO V4 FAIL line=%d\n",__LINE__);return 1; } } while(0)

static int check_sample(PCWSTR descriptor,PCWSTR path,BOOL vista)
{
    FILE *file=_wfopen(descriptor,L"rb");
    CHECK(file);
    msstyles_theme_descriptor theme;
    BOOL parsed=msstyles_theme_file_read(file,&theme);
    CHECK(!fclose(file) && parsed && !_stricmp(theme.file,"aero.msstyles"));
    WCHAR size[MSSTYLES_THEME_TOKEN_CAPACITY],color[MSSTYLES_THEME_TOKEN_CAPACITY];
    CHECK(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,theme.size,-1,size,ARRAYSIZE(size)));
    CHECK(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,theme.color,-1,color,ARRAYSIZE(color)));
    HMODULE module=LoadLibraryExW(path,NULL,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(module);
    msstyles_v4_theme view={0};
    CHECK(msstyles_v4_theme_read(module,L"NormalSize",L"InvalidColor",&view)<0 && !view.module);
    HRESULT status=msstyles_v4_theme_read(module,size,color,&view);
    if(FAILED(status))fprintf(stderr,"Aero load HRESULT=%08lx\n",(unsigned long)status);
    CHECK(status==S_OK);
    CHECK(view.class_count==(vista?251u:257u));
    size_t window,dwm,composited;
    CHECK(msstyles_v4_theme_class(&view,L"Window",&window)==S_OK);
    CHECK(msstyles_v4_theme_class(&view,L"DWMWindow",&dwm)==S_OK);
    CHECK(msstyles_v4_theme_class(&view,L"CompositedWindow::Window",&composited)==S_OK);
    CHECK(FAILED(msstyles_v4_theme_class(&view,L"MissingClass",&composited)));
    msstyles_v4_property caption,atlas,margins,rect;
    CHECK(msstyles_v4_theme_property(&view,window,1,1,3001,&caption)==S_OK &&
        caption.type_id==206 && caption.short_value!=0);
    CHECK(msstyles_v4_theme_property(&view,composited,1,1,3001,&rect)==S_OK &&
        rect.class_id==window && rect.short_value==caption.short_value);
    CHECK(msstyles_v4_theme_property(&view,dwm,0,0,213,&atlas)==S_OK &&
        atlas.type_id==213 && atlas.short_value==(vista?850u:971u));
    CHECK(msstyles_v4_theme_property(&view,dwm,3,1,3601,&margins)==S_OK &&
        margins.type_id==205 && margins.declared_size==16 && margins.data);
    CHECK(msstyles_v4_theme_property(&view,dwm,3,1,8002,&rect)==S_OK &&
        rect.type_id==209 && rect.declared_size==16 && rect.data);
    msstyles_v4_bytes png;
    SIZE image,stream;
    CHECK(msstyles_v4_theme_png(&view,L"IMAGE",caption.short_value,&png,&image)==S_OK);
    CHECK(image.cx>0 && image.cy>0);
    CHECK(msstyles_v4_theme_png(&view,L"STREAM",atlas.short_value,&png,&stream)==S_OK);
    CHECK(stream.cx==(vista?1199:1357) && stream.cy==(vista?774:780));
    CHECK(msstyles_v4_read_word(rect.data)<msstyles_v4_read_word(rect.data+8) &&
        msstyles_v4_read_word(rect.data+4)<msstyles_v4_read_word(rect.data+12) &&
        msstyles_v4_read_word(rect.data+8)<=(DWORD)stream.cx &&
        msstyles_v4_read_word(rect.data+12)<=(DWORD)stream.cy);
    CHECK(FAILED(msstyles_v4_theme_png(&view,L"IMAGE",0xffff,&png,&image)));
    CHECK(FreeLibrary(module));
    printf("AERO V4 PASS %s bits=%u classes=%zu caption=%ldx%ld stream=%ldx%ld\n",
        vista?"Vista":"Win7",(unsigned)(sizeof(void *)*8),view.class_count,
        image.cx,image.cy,stream.cx,stream.cy);
    return 0;
}

int wmain(int argc,WCHAR **argv)
{
    CHECK(argc==5);
    if(check_sample(argv[1],argv[2],TRUE))return 1;
    return check_sample(argv[3],argv[4],FALSE);
}
