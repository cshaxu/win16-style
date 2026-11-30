#define COBJMACROS
#include "v4_atlas.h"
#include "v4_endian.h"
#include "classic_theme.h"
#include "lib-win32-style/application/window/caption_paint.h"
#include <stdlib.h>
#include <string.h>
#include <vssym32.h>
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

typedef struct frame_parts {
    unsigned top,left,right,caption_height,border,close_glyph,help_glyph,max_glyph,min_glyph,restore_glyph;
} frame_parts;

static COLORREF frame_backing(BOOL active)
{return active?RGB(191,215,237):RGB(223,230,237);}

static unsigned frame_value(const msstyles_v4_theme *theme,size_t cls,unsigned part,unsigned name)
{
    msstyles_v4_property p;
    if(FAILED(msstyles_v4_theme_property(theme,cls,part,0,name,&p)) ||
       p.part_id!=part || p.declared_size!=4 || !p.data)return 0;
    return msstyles_v4_read_word(p.data);
}

static unsigned part_height(const msstyles_v4_theme *theme,size_t cls,unsigned part,unsigned count)
{
    msstyles_v4_property rect;
    if(frame_value(theme,cls,part,image_count)!=count ||
       FAILED(msstyles_v4_theme_property(theme,cls,part,0,atlas_rectangle,&rect)) ||
       rect.part_id!=part || rect.type_id!=209 || rect.declared_size!=16 || !rect.data)return 0;
    unsigned top=msstyles_v4_read_word(rect.data+4),bottom=msstyles_v4_read_word(rect.data+12);
    return bottom>top && (bottom-top)%count==0?(bottom-top)/count:0;
}

static HRESULT resolve_frame_parts(const msstyles_v4_theme *theme,frame_parts *out)
{
    size_t dwm,metrics;
    if(FAILED(msstyles_v4_theme_class(theme,L"DWMWindow",&dwm)) ||
       FAILED(msstyles_v4_theme_class(theme,L"SysMetrics",&metrics)))
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    msstyles_v4_property atlas;
    HRESULT result=msstyles_v4_theme_property(theme,dwm,0,0,image_atlas,&atlas);
    if(FAILED(result))return result;
    msstyles_v4_bytes png; SIZE size;
    result=msstyles_v4_theme_png(theme,L"STREAM",atlas.short_value,&png,&size);
    if(FAILED(result))return result;
    unsigned height=frame_value(theme,metrics,0,TMT_CAPTIONBARHEIGHT);
    unsigned padding=frame_value(theme,metrics,0,TMT_PADDEDBORDERWIDTH);
    if(height<8 || height>128 || padding>32)return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    frame_parts parts={.caption_height=height+1,.border=2*padding};
    if(!parts.border)parts.border=2*frame_value(theme,metrics,0,TMT_SIZINGBORDERWIDTH);
    if(!parts.border || parts.border>64)return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    /* The numeric part schema is identified by the glyph and frame roles.
     * Modern tables use part 11 for the first close glyph; legacy tables reserve
     * it for the close glow and end the glyph group at part 32. */
    if(part_height(theme,dwm,11,4) && part_height(theme,dwm,31,2) && part_height(theme,dwm,33,2)){
        parts.left=31;parts.right=33;
        parts.top=part_height(theme,dwm,46,2)>=height?46:52;
        parts.close_glyph=11;parts.help_glyph=15;parts.max_glyph=19;parts.min_glyph=23;parts.restore_glyph=27;
    }else if(part_height(theme,dwm,12,4) && part_height(theme,dwm,32,4) &&
        part_height(theme,dwm,33,2) && part_height(theme,dwm,41,2)){
        parts.left=33;parts.right=41;
        parts.top=part_height(theme,dwm,56,2)>=height?56:57;
        parts.close_glyph=12;parts.help_glyph=17;parts.max_glyph=21;parts.min_glyph=25;parts.restore_glyph=29;
    }
    if(!parts.top || part_height(theme,dwm,parts.top,2)<height || !part_height(theme,dwm,1,2) ||
       !part_height(theme,dwm,3,4) || !part_height(theme,dwm,7,4))
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    *out=parts;
    return S_OK;
}

HRESULT msstyles_v4_frame_model(const msstyles_v4_theme *theme,classic_theme *out)
{
    frame_parts parts;
    HRESULT status=resolve_frame_parts(theme,&parts);
    if(FAILED(status))return status;
    COLORREF active=frame_backing(TRUE),inactive=frame_backing(FALSE);
    classic_theme model={
        .active={active,active,RGB(0,0,0)},.inactive={inactive,inactive,RGB(0,0,0)},
        .frame={.present=TRUE,.face=active,.light=active,.shadow=active,.edge=active},
        .dialog_policy={.window_provider=CLASSIC_WINDOW_PROVIDER_NONCLIENT,
            .color=CLASSIC_STOCK_NATIVE,.font=CLASSIC_STOCK_NATIVE,.find=CLASSIC_STOCK_NATIVE},
        .caption_presentation={.text_mode=STYLE_CAPTION_TEXT_LEFT_ELLIPSIS,.icon_mode=STYLE_CAPTION_ICON_NATIVE},
        .border_presentation={.fill=STYLE_BORDER_CLIPPED,
            /* Fixed frames have one less pixel of base frame at 96 DPI. */
            .geometry={.scale=STYLE_FRAME_LOGICAL,.sizeable=parts.border,
                .fixed=max(1u,parts.border-1),.dialog=max(1u,parts.border-1)}},
        .caption_metrics={.height=(int)parts.caption_height,.tool_height=18},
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
    for(unsigned i=0;i<ARRAYSIZE(sprites->glass);++i)dispose_strip(&sprites->glass[i]);
    dispose_strip(&sprites->close_alone);
    dispose_strip(&sprites->inactive_close_alone);
    for(unsigned i=0;i<ARRAYSIZE(sprites->buttons);++i)dispose_button(&sprites->buttons[i]);
    dispose_button(&sprites->restore);
    *sprites=(style_frame_sprites){0};
}

static HRESULT atlas_button_faces(const msstyles_v4_atlas *atlas,unsigned part,
    style_dib_strip *active,style_dib_strip *inactive)
{
    HRESULT result=msstyles_v4_atlas_strip(atlas,part,active);
    if(SUCCEEDED(result))result=msstyles_v4_atlas_strip(atlas,part+1,inactive);
    if(SUCCEEDED(result) && (!trim_strip(active,(RECT){0,1,0,1}) ||
       !trim_strip(inactive,(RECT){0,1,0,1})))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    return result;
}

static HRESULT atlas_button(const msstyles_v4_atlas *atlas,unsigned face,unsigned glyph,
    style_frame_sprite_button *button,BOOL minimize)
{
    HRESULT result=atlas_button_faces(atlas,face,&button->face,&button->inactive_face);
    button->selection=STYLE_GLYPH_DPI;
    const int dpi[]={96,120,144,192};
    for(unsigned i=0;i<ARRAYSIZE(dpi) && SUCCEEDED(result);++i){
        result=msstyles_v4_atlas_strip(atlas,glyph+i,&button->variants[i].image);
        button->variants[i].minimum_dpi=dpi[i];
    }
    button->content.bottom=2;
    if(minimize)button->content.left=2;
    return result;
}

static BOOL is_inner_ink(const BYTE *pixel)
{
    return pixel[3]<255 && pixel[0]<=32 && pixel[0]==pixel[1] && pixel[1]==pixel[2];
}

static BYTE blend_channel(BYTE ink,BYTE paper,unsigned alpha)
{
    return (BYTE)((ink*alpha+paper*(255-alpha)+127u)/255u);
}

static HRESULT flatten_frame(style_dib_strip *strip,RECT outer,COLORREF *inner_edge,style_dib_strip *glass)
{
    if(!trim_strip(strip,outer))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    BYTE *transparent=malloc((size_t)strip->height*strip->count*strip->stride);
    if(!transparent)return E_OUTOFMEMORY;
    *glass=*strip;
    glass->bits=transparent;
    for(unsigned state=0;state<strip->count;++state){
        COLORREF backing=frame_backing(!state);
        const BYTE under[]={GetBValue(backing),GetGValue(backing),GetRValue(backing)};
        if(inner_edge){
            const BYTE *ink=strip->bits+((size_t)state*strip->height+strip->height/2)*strip->stride+
                (strip->width-1)*4u;
            unsigned alpha=ink[3];
            inner_edge[state]=alpha && is_inner_ink(ink)?
                RGB(blend_channel(ink[2],under[2],alpha),blend_channel(ink[1],under[1],alpha),
                    blend_channel(ink[0],under[0],alpha)):CLR_INVALID;
        }
        for(unsigned y=0;y<strip->height;++y){
            BYTE *pixel=(BYTE *)strip->bits+((size_t)state*strip->height+y)*strip->stride;
            for(unsigned x=0;x<strip->width;++x,pixel+=4){
                unsigned alpha=pixel[3];
                /* The window paints the inner outline around the caption's content. */
                BOOL inner=outer.top?y+2>=strip->height:outer.bottom?y<2:
                    outer.left?x+2>=strip->width:x<2;
                if((outer.left && !x) || (outer.right && x+1==strip->width) ||
                   (outer.top && !y) || (outer.bottom && y+1==strip->height))
                    alpha=(alpha+2)/4;
                else if(inner && is_inner_ink(pixel))
                    alpha=0;
                BYTE *sample=transparent+(pixel-strip->bits);
                for(unsigned i=0;i<ARRAYSIZE(under);++i){
                    sample[i]=pixel[i];
                    pixel[i]=blend_channel(pixel[i],under[i],alpha);
                }
                sample[3]=(BYTE)alpha;
                pixel[3]=255;
            }
        }
    }
    return S_OK;
}

static unsigned corner_diameter(const style_dib_strip *caption,unsigned border)
{
    unsigned half=caption->width/2;
    unsigned threshold=(caption->bits[half*4+3]*94u+99)/100;
    unsigned cut=0;
    while(cut<min(half,border) && caption->bits[cut*4+3]<threshold)++cut;
    return cut*2;
}

HRESULT msstyles_v4_frame_sprites(const msstyles_v4_theme *theme,style_frame_sprites *out)
{
    frame_parts parts;
    HRESULT result=resolve_frame_parts(theme,&parts);
    if(FAILED(result))return result;
    HRESULT apartment=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(FAILED(apartment) && apartment!=RPC_E_CHANGED_MODE)return apartment;
    IWICImagingFactory *factory=NULL;
    result=CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void **)&factory);
    msstyles_v4_atlas atlas={0};
    if(SUCCEEDED(result))result=msstyles_v4_atlas_open(theme,factory,L"DWMWindow",&atlas);
    style_frame_sprites sprites={.border=parts.border,.right_inset=parts.border>2?parts.border-2:0,.button_top=1,
        .text_offset={-3,-5},.icon_offset={-2,-4}};
    struct { unsigned part; style_dib_strip *strip; RECT outer; } frames[]={
        {parts.top,&sprites.caption,{1,1,1,0}},{1,&sprites.bottom,{1,0,1,1}},
        {parts.left,&sprites.left,{1,0,0,0}},{parts.right,&sprites.right,{0,0,1,0}}
    };
    for(unsigned i=0;i<ARRAYSIZE(frames) && SUCCEEDED(result);++i){
        result=msstyles_v4_atlas_strip(&atlas,frames[i].part,frames[i].strip);
        if(SUCCEEDED(result) && i==0)sprites.corner_diameter=corner_diameter(frames[i].strip,sprites.border);
        if(SUCCEEDED(result))result=flatten_frame(frames[i].strip,frames[i].outer,
            frames[i].strip==&sprites.left?sprites.inner_edge:NULL,&sprites.glass[i]);
    }
    /* Stretch the middle column and keep the original corner samples. */
    if(!sprites.caption.margins.left && !sprites.caption.margins.right)
        sprites.caption.margins.left=sprites.caption.margins.right=(LONG)(sprites.caption.width-1)/2;
    sprites.caption.margins.top=3;
    if(!sprites.bottom.margins.left && !sprites.bottom.margins.right)
        sprites.bottom.margins.left=sprites.bottom.margins.right=(LONG)(sprites.bottom.width-1)/2;
    sprites.glass[0].margins=sprites.caption.margins;
    sprites.glass[1].margins=sprites.bottom.margins;
    const struct { unsigned face,glyph,role; style_frame_sprite_button *button; } buttons[]={
        {3,parts.min_glyph,CLASSIC_BUTTON_MINIMIZE,&sprites.buttons[CLASSIC_BUTTON_MINIMIZE]},
        {3,parts.max_glyph,CLASSIC_BUTTON_MAXIMIZE,&sprites.buttons[CLASSIC_BUTTON_MAXIMIZE]},
        {3,parts.help_glyph,CLASSIC_BUTTON_HELP,&sprites.buttons[CLASSIC_BUTTON_HELP]},
        {7,parts.close_glyph,CLASSIC_BUTTON_CLOSE,&sprites.buttons[CLASSIC_BUTTON_CLOSE]},
        {3,parts.restore_glyph,0,&sprites.restore}
    };
    for(unsigned i=0;i<ARRAYSIZE(buttons) && SUCCEEDED(result);++i){
        unsigned role=buttons[i].role;
        result=atlas_button(&atlas,buttons[i].face,buttons[i].glyph,buttons[i].button,role==CLASSIC_BUTTON_MINIMIZE);
        if(SUCCEEDED(result) && role){
            msstyles_v4_property content;
            result=msstyles_v4_theme_property(theme,atlas.cls,buttons[i].face,0,TMT_CONTENTMARGINS,&content);
            if(FAILED(result))break;
            const BYTE *m=content.data;
            if(content.type_id!=205 || content.declared_size!=16 || !m){result=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);break;}
            unsigned left=msstyles_v4_read_word(m),right=msstyles_v4_read_word(m+4);
            unsigned width=buttons[i].button->face.width;
            unsigned inset=right+(role==CLASSIC_BUTTON_CLOSE?left:role==CLASSIC_BUTTON_MINIMIZE?0:left/2);
            if(inset>=width){result=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);break;}
            sprites.button_width[role]=width-inset;
        }
    }
    if(SUCCEEDED(result) && part_height(theme,atlas.cls,9,4) && part_height(theme,atlas.cls,10,4))
        result=atlas_button_faces(&atlas,9,&sprites.close_alone,&sprites.inactive_close_alone);
    msstyles_v4_atlas_close(&atlas);
    if(factory)IWICImagingFactory_Release(factory);
    if(SUCCEEDED(apartment))CoUninitialize();
    if(FAILED(result)){msstyles_v4_frame_dispose(&sprites);return result;}
    sprites.button_height=sprites.buttons[CLASSIC_BUTTON_MINIMIZE].face.height;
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
