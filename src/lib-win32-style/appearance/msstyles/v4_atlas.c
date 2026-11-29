#define COBJMACROS
#include "v4_atlas.h"
#include "v4_endian.h"
#include <stdlib.h>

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
