#define COBJMACROS
#include "v4_atlas.h"
#include "v4_endian.h"
#include "classic_theme.h"
#include "lib-win32-style/application/window/caption_paint.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum { image_atlas=213, atlas_rectangle=8002, image_count=2401, sizing_margins=3601 };

HRESULT msstyles_v4_atlas_open(const msstyles_v4_theme *theme,IWICImagingFactory *factory,
    PCWSTR cls,msstyles_v4_atlas *out)
{
    if(!factory || !out)return E_INVALIDARG;
    msstyles_v4_atlas atlas={.theme=theme};
    HRESULT result=msstyles_v4_theme_class(theme,cls,&atlas.cls);
    msstyles_v4_property property;
    if(SUCCEEDED(result))result=msstyles_v4_theme_property(theme,atlas.cls,0,0,image_atlas,&property);
    if(SUCCEEDED(result) && property.type_id!=image_atlas)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    msstyles_v4_bytes png;
    if(SUCCEEDED(result))result=msstyles_v4_theme_png(theme,L"STREAM",property.short_value,&png,&atlas.dimensions);
    if(FAILED(result))return result;

    IWICStream *stream=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    result=IWICImagingFactory_CreateStream(factory,&stream);
    if(SUCCEEDED(result))result=IWICStream_InitializeFromMemory(stream,(BYTE *)png.data,(DWORD)png.size);
    if(SUCCEEDED(result))result=IWICImagingFactory_CreateDecoderFromStream(factory,(IStream *)stream,
        &GUID_VendorMicrosoft,WICDecodeMetadataCacheOnDemand,&decoder);
    if(SUCCEEDED(result))result=IWICBitmapDecoder_GetFrame(decoder,0,&frame);
    if(SUCCEEDED(result))result=IWICImagingFactory_CreateFormatConverter(factory,&atlas.pixels);
    if(SUCCEEDED(result))result=IWICFormatConverter_Initialize(atlas.pixels,(IWICBitmapSource *)frame,
        &GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(stream)IWICStream_Release(stream);
    if(FAILED(result)){msstyles_v4_atlas_close(&atlas);return result;}
    *out=atlas;
    return S_OK;
}

typedef struct aero_frame_profile {
    unsigned top,caption_height,button_height,right_inset,minimize,maximize,close,corner_diameter;
} aero_frame_profile;

static COLORREF frame_backing(BOOL active)
{return active?RGB(191,215,237):RGB(223,230,237);}

static HRESULT frame_profile(const msstyles_v4_theme *theme,aero_frame_profile *out)
{
    size_t cls;
    HRESULT status=msstyles_v4_theme_class(theme,L"DWMWindow",&cls);
    if(FAILED(status))return status;
    msstyles_v4_property atlas;
    status=msstyles_v4_theme_property(theme,cls,0,0,image_atlas,&atlas);
    if(FAILED(status))return status;
    msstyles_v4_bytes png;
    SIZE size;
    status=msstyles_v4_theme_png(theme,L"STREAM",atlas.short_value,&png,&size);
    if(FAILED(status))return status;
    /* The two supported DWM schemas use different part numbers and frame metrics. */
    /* Match the outer curve of the retained 96-DPI highlight after trimming bleed. */
    if(size.cx==1199 && size.cy==774)*out=(aero_frame_profile){57,20,18,7,26,25,43,10};
    else if(size.cx==1357 && size.cy==780)*out=(aero_frame_profile){56,22,20,6,28,27,49,12};
    else return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    return S_OK;
}

HRESULT msstyles_v4_frame_model(const msstyles_v4_theme *theme,classic_theme *out)
{
    aero_frame_profile profile;
    HRESULT status=frame_profile(theme,&profile);
    if(FAILED(status))return status;
    COLORREF active=frame_backing(TRUE),inactive=frame_backing(FALSE);
    classic_theme model={
        .active={active,active,RGB(0,0,0)},.inactive={inactive,inactive,RGB(0,0,0)},
        .frame={.present=TRUE,.face=active,.light=active,.shadow=active,.edge=active},
        .dialog_policy={.window_provider=CLASSIC_WINDOW_PROVIDER_NONCLIENT,
            .color=CLASSIC_STOCK_NATIVE,.font=CLASSIC_STOCK_NATIVE,.find=CLASSIC_STOCK_NATIVE},
        .caption_presentation={.text_mode=STYLE_CAPTION_TEXT_LEFT_ELLIPSIS,.icon_mode=STYLE_CAPTION_ICON_NATIVE},
        .border_presentation={.fill=STYLE_BORDER_CLIPPED,
            .geometry={.scale=STYLE_FRAME_LOGICAL,.sizeable=8,.fixed=8,.dialog=8}},
        .caption_metrics={.height=(int)profile.caption_height,.tool_height=18},
        .caption_font={.points=9,.logical={.lfWeight=FW_NORMAL}},
    };
    wcscpy(model.caption_font.logical.lfFaceName,L"Segoe UI");
    model.small_caption_font=model.caption_font;
    *out=model;
    return S_OK;
}

static void dispose_strip(style_dib_strip *strip)
{
    free((void *)strip->bits);
    *strip=(style_dib_strip){0};
}

static void dispose_button(style_frame_sprite_button *button)
{
    dispose_strip(&button->face);
    dispose_strip(&button->inactive_face);
    dispose_strip(&button->glyph);
    for(unsigned i=0;i<ARRAYSIZE(button->variants);++i)dispose_strip(&button->variants[i].image);
}

/* Remove the atlas bleed before scaling. Keep the retained edge samples
 * fixed at the source DPI and stretch only the interior. */
static BOOL trim_strip(style_dib_strip *strip,RECT crop)
{
    if(strip->width<=(unsigned)(crop.left+crop.right) ||
       strip->height<=(unsigned)(crop.top+crop.bottom))return FALSE;
    unsigned width=strip->width-crop.left-crop.right,height=strip->height-crop.top-crop.bottom;
    BYTE *pixels=(BYTE *)strip->bits;
    for(unsigned i=0;i<strip->count;++i){
        for(unsigned y=0;y<height;++y){
            memmove(pixels+((size_t)i*height+y)*strip->stride,
                pixels+((size_t)i*strip->height+y+crop.top)*strip->stride+crop.left*4,width*4);
        }
    }
    strip->width=width;strip->height=height;
    strip->margins.left=max(0,strip->margins.left-crop.left);
    strip->margins.top=max(0,strip->margins.top-crop.top);
    strip->margins.right=max(0,strip->margins.right-crop.right);
    strip->margins.bottom=max(0,strip->margins.bottom-crop.bottom);
    return TRUE;
}

void msstyles_v4_frame_dispose(style_frame_sprites *sprites)
{
    dispose_strip(&sprites->caption);
    dispose_strip(&sprites->left);
    dispose_strip(&sprites->right);
    dispose_strip(&sprites->bottom);
    for(unsigned i=0;i<ARRAYSIZE(sprites->buttons);++i)dispose_button(&sprites->buttons[i]);
    dispose_button(&sprites->restore);
    *sprites=(style_frame_sprites){0};
}

static HRESULT atlas_button(const msstyles_v4_atlas *atlas,unsigned face,unsigned glyph,
    style_frame_sprite_button *button)
{
    HRESULT result=msstyles_v4_atlas_strip(atlas,face,&button->face);
    if(SUCCEEDED(result))result=msstyles_v4_atlas_strip(atlas,face+1,&button->inactive_face);
    button->selection=STYLE_GLYPH_DPI;
    const int dpi[]={96,120,144,192};
    for(unsigned i=0;i<ARRAYSIZE(dpi) && SUCCEEDED(result);++i){
        result=msstyles_v4_atlas_strip(atlas,glyph+i,&button->variants[i].image);
        button->variants[i].minimum_dpi=dpi[i];
    }
    if(SUCCEEDED(result)){
        RECT crop={0,1,0,1};
        if(!trim_strip(&button->face,crop) || !trim_strip(&button->inactive_face,crop))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        button->content.bottom=2;
        if(glyph==25)button->content.left=2;
    }
    return result;
}

static HRESULT flatten_frame(style_dib_strip *strip,RECT outer)
{
    if(!trim_strip(strip,outer))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    for(unsigned state=0;state<strip->count;++state){
        COLORREF backing=frame_backing(!state);
        const BYTE under[]={GetBValue(backing),GetGValue(backing),GetRValue(backing)};
        for(unsigned y=0;y<strip->height;++y){
            BYTE *pixel=(BYTE *)strip->bits+((size_t)state*strip->height+y)*strip->stride;
            for(unsigned x=0;x<strip->width;++x,pixel+=4){
                unsigned alpha=pixel[3];
                /* This edge is the glass shadow. On an opaque frame give it
                 * a light tinted rim while retaining the inner bevel. */
                if((outer.left && !x) || (outer.right && x+1==strip->width) ||
                   (outer.top && !y) || (outer.bottom && y+1==strip->height))
                    alpha=(alpha+2)/4;
                for(unsigned i=0;i<ARRAYSIZE(under);++i)
                    pixel[i]=(BYTE)((pixel[i]*alpha+under[i]*(255-alpha)+127u)/255u);
                pixel[3]=255;
            }
        }
    }
    return S_OK;
}

HRESULT msstyles_v4_frame_sprites(const msstyles_v4_theme *theme,style_frame_sprites *out)
{
    aero_frame_profile profile;
    HRESULT result=frame_profile(theme,&profile);
    if(FAILED(result))return result;
    HRESULT apartment=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(FAILED(apartment) && apartment!=RPC_E_CHANGED_MODE)return apartment;
    IWICImagingFactory *factory=NULL;
    result=CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void **)&factory);
    msstyles_v4_atlas atlas={0};
    if(SUCCEEDED(result))result=msstyles_v4_atlas_open(theme,factory,L"DWMWindow",&atlas);
    style_frame_sprites sprites={.border=8,.corner_diameter=profile.corner_diameter,
        .right_inset=profile.right_inset,.button_top=1,.button_height=profile.button_height,
        .text_offset={-3,-5},.icon_offset={-2,-4}};
    sprites.button_width[CLASSIC_BUTTON_MINIMIZE]=profile.minimize;
    sprites.button_width[CLASSIC_BUTTON_MAXIMIZE]=profile.maximize;
    sprites.button_width[CLASSIC_BUTTON_HELP]=profile.maximize;
    sprites.button_width[CLASSIC_BUTTON_CLOSE]=profile.close;
    struct { unsigned part; style_dib_strip *strip; RECT outer; } frames[]={
        {profile.top,&sprites.caption,{1,1,1,0}},{33,&sprites.left,{1,0,0,0}},
        {41,&sprites.right,{0,0,1,0}},{1,&sprites.bottom,{1,0,1,1}}
    };
    for(unsigned i=0;i<ARRAYSIZE(frames) && SUCCEEDED(result);++i){
        result=msstyles_v4_atlas_strip(&atlas,frames[i].part,frames[i].strip);
        if(SUCCEEDED(result))result=flatten_frame(frames[i].strip,frames[i].outer);
    }
    /* Stretch the middle column and keep the original corner samples. */
    sprites.caption.margins.left=sprites.caption.margins.right=(LONG)sprites.caption.width/2;
    sprites.caption.margins.top=3;
    sprites.bottom.margins.left=sprites.bottom.margins.right=(LONG)sprites.bottom.width/2;
    const struct { unsigned face,glyph; style_frame_sprite_button *button; } buttons[]={
        {3,25,&sprites.buttons[CLASSIC_BUTTON_MINIMIZE]},{3,21,&sprites.buttons[CLASSIC_BUTTON_MAXIMIZE]},
        {3,17,&sprites.buttons[CLASSIC_BUTTON_HELP]},{7,12,&sprites.buttons[CLASSIC_BUTTON_CLOSE]},
        {3,29,&sprites.restore}
    };
    for(unsigned i=0;i<ARRAYSIZE(buttons) && SUCCEEDED(result);++i)
        result=atlas_button(&atlas,buttons[i].face,buttons[i].glyph,buttons[i].button);
    msstyles_v4_atlas_close(&atlas);
    if(factory)IWICImagingFactory_Release(factory);
    if(SUCCEEDED(apartment))CoUninitialize();
    if(FAILED(result)){msstyles_v4_frame_dispose(&sprites);return result;}
    sprites.maximized=sprites.caption;
    *out=sprites;
    return S_OK;
}

void msstyles_v4_atlas_close(msstyles_v4_atlas *atlas)
{
    if(atlas->pixels)IWICFormatConverter_Release(atlas->pixels);
    *atlas=(msstyles_v4_atlas){0};
}

HRESULT msstyles_v4_atlas_strip(const msstyles_v4_atlas *atlas,uint32_t part,style_dib_strip *out)
{
    if(!atlas || !atlas->pixels || !part || !out)return E_INVALIDARG;
    msstyles_v4_property property;
    HRESULT result=msstyles_v4_theme_property(atlas->theme,atlas->cls,part,0,atlas_rectangle,&property);
    if(FAILED(result))return result;
    if(property.type_id!=209 || property.declared_size!=16 || !property.data)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    const BYTE *data=property.data;
    DWORD left=msstyles_v4_read_word(data),top=msstyles_v4_read_word(data+4);
    DWORD right=msstyles_v4_read_word(data+8),bottom=msstyles_v4_read_word(data+12);
    if(right<=left || bottom<=top || right>(DWORD)atlas->dimensions.cx || bottom>(DWORD)atlas->dimensions.cy)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    DWORD width=right-left,height=bottom-top;
    if(width>8192 || height>8192)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);

    style_dib_strip strip={.width=width,.height=height,.stride=width*4u,.count=1,.depth=32,.top_down=TRUE};
    result=msstyles_v4_theme_property(atlas->theme,atlas->cls,part,0,image_count,&property);
    if(SUCCEEDED(result)){
        if(property.type_id!=202 || property.declared_size!=4 || !property.data)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        strip.count=msstyles_v4_read_word(property.data);
        if(!strip.count || height%strip.count)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        strip.height=height/strip.count;
    }else if(result!=HRESULT_FROM_WIN32(ERROR_NOT_FOUND))return result;

    result=msstyles_v4_theme_property(atlas->theme,atlas->cls,part,0,sizing_margins,&property);
    if(SUCCEEDED(result)){
        if(property.type_id!=205 || property.declared_size!=16 || !property.data)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        data=property.data;
        DWORD l=msstyles_v4_read_word(data),r=msstyles_v4_read_word(data+4);
        DWORD t=msstyles_v4_read_word(data+8),b=msstyles_v4_read_word(data+12);
        if(l>width || r>width-l || t>strip.height || b>strip.height-t)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        strip.margins=(RECT){l,t,r,b};
    }else if(result!=HRESULT_FROM_WIN32(ERROR_NOT_FOUND))return result;

    WICRect source={(INT)left,(INT)top,(INT)width,(INT)height};
    DWORD bytes=strip.stride*height;
    BYTE *pixels=malloc(bytes);
    if(!pixels)return E_OUTOFMEMORY;
    result=IWICFormatConverter_CopyPixels(atlas->pixels,&source,strip.stride,bytes,pixels);
    if(FAILED(result)){free(pixels);return result;}
    strip.bits=pixels;
    *out=strip;
    return S_OK;
}
