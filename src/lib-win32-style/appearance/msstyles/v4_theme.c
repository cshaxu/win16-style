#include "v4_theme.h"
#include "v4_endian.h"
#include "v4_tables.h"
#include <string.h>

static msstyles_v4_bytes resource(HMODULE module,PCWSTR type,PCWSTR name)
{
    HRSRC entry=FindResourceW(module,name,type);
    HGLOBAL handle=entry?LoadResource(module,entry):NULL;
    return handle?(msstyles_v4_bytes){LockResource(handle),SizeofResource(module,entry)}:
        (msstyles_v4_bytes){0};
}

static BOOL matches(msstyles_v4_name name,PCWSTR text)
{
    return CompareStringOrdinal((PCWSTR)name.bytes,(int)name.units-1,text,-1,TRUE)==CSTR_EQUAL;
}

static HRESULT variant(HMODULE module,PCWSTR size,PCWSTR color,msstyles_v4_bytes *out)
{
    msstyles_v4_bytes table=resource(module,L"VMAP",L"VMAP");
    msstyles_v4_bytes selected={0};
    if(!table.data || !table.size)return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    for(size_t offset=0;offset<table.size;){
        msstyles_v4_variant item;
        size_t used;
        if(!msstyles_v4_variant_read(table.data+offset,table.size-offset,&item,&used))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if(matches(item.size,size) && matches(item.color,color)){
            if(selected.data)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            selected=resource(module,L"VARIANT",(PCWSTR)item.record.bytes);
            if(!selected.data || !selected.size)return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
        }
        offset+=used;
    }
    if(!selected.data)return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    *out=selected;
    return S_OK;
}

static size_t base_of(const msstyles_v4_theme *view,size_t cls)
{
    if(!view->bases.data)return SIZE_MAX;
    size_t count=msstyles_v4_read_word(view->bases.data);
    size_t first=view->class_count-count;
    if(cls<first)return SIZE_MAX;
    uint32_t parent=msstyles_v4_read_word(view->bases.data+4*(cls-first+1));
    return parent<count?first+parent:SIZE_MAX;
}

static bool standard_property(const msstyles_v4_theme *view,size_t offset,
    msstyles_v4_property *entry,size_t *used)
{
    const BYTE *data=view->properties.data+offset;
    size_t remaining=view->properties.size-offset;
    BYTE header[32];
    /* Short records borrow no payload. Win7 leaves the unused word set in some. */
    if(remaining>=sizeof(header) && msstyles_v4_read_word(data+20) &&
       msstyles_v4_read_word(data+24)){
        memcpy(header,data,sizeof(header));
        msstyles_v4_write_word(header+24,0);
        return msstyles_v4_property_read(header,sizeof(header),view->class_count,entry,used);
    }
    return msstyles_v4_property_read(data,remaining,view->class_count,entry,used);
}

HRESULT msstyles_v4_theme_read(HMODULE module,PCWSTR size,PCWSTR color,msstyles_v4_theme *out)
{
    if(!module || !size || !color || !out)return E_INVALIDARG;
    msstyles_v4_bytes version=resource(module,L"PACKTHEM_VERSION",MAKEINTRESOURCEW(1));
    if(!version.data || version.size!=2 || version.data[0]!=4 || version.data[1])
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    msstyles_v4_theme view={.module=module,.classes=resource(module,L"CMAP",L"CMAP"),
        .bases=resource(module,L"BCMAP",L"BCMAP"),.globals=SIZE_MAX};
    if(!view.classes.data || !view.classes.size)return HRESULT_FROM_WIN32(ERROR_RESOURCE_DATA_NOT_FOUND);
    for(size_t offset=0;offset<view.classes.size;++view.class_count){
        msstyles_v4_name entry;
        size_t used;
        if(!msstyles_v4_class_read(view.classes.data+offset,view.classes.size-offset,&entry,&used))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if(matches(entry,L"globals"))view.globals=view.class_count;
        offset+=used;
    }
    if(view.bases.data){
        if(view.bases.size<4 || view.bases.size%4)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        size_t count=msstyles_v4_read_word(view.bases.data);
        if(count!=view.bases.size/4-1 || count>view.class_count)
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        for(size_t i=1;i<=count;++i){
            uint32_t parent=msstyles_v4_read_word(view.bases.data+i*4);
            if(parent!=UINT32_MAX && parent>=count)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        }
    }
    HRESULT result=variant(module,size,color,&view.properties);
    if(FAILED(result))return result;
    for(size_t offset=0;offset<view.properties.size;){
        msstyles_v4_property entry;
        size_t used;
        if(!standard_property(&view,offset,&entry,&used))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        offset+=used;
    }
    *out=view;
    return S_OK;
}

HRESULT msstyles_v4_theme_class(const msstyles_v4_theme *view,PCWSTR name,size_t *out)
{
    if(!view || !name || !out)return E_INVALIDARG;
    for(size_t offset=0,index=0;offset<view->classes.size;++index){
        msstyles_v4_name entry;
        size_t used;
        if(!msstyles_v4_class_read(view->classes.data+offset,view->classes.size-offset,&entry,&used))
            return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        if(matches(entry,name)){*out=index;return S_OK;}
        offset+=used;
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT msstyles_v4_theme_property(const msstyles_v4_theme *view,size_t cls,
    uint32_t part,uint32_t state,uint32_t name,msstyles_v4_property *out)
{
    if(!view || cls>=view->class_count || !name || !out)return E_INVALIDARG;
    for(size_t visits=0;cls!=SIZE_MAX;++visits){
        if(visits>=view->class_count)return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
        msstyles_v4_property best;
        unsigned rank=0;
        for(size_t offset=0;offset<view->properties.size;){
            msstyles_v4_property entry;
            size_t used;
            if(!standard_property(view,offset,&entry,&used))return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            offset+=used;
            if(entry.class_id!=cls || entry.name_id!=name)continue;
            if((entry.part_id && entry.part_id!=part) || (entry.state_id && entry.state_id!=state))continue;
            unsigned score=1+2*(entry.part_id!=0)+(entry.state_id!=0);
            if(score>rank){best=entry;rank=score;}
        }
        if(rank){*out=best;return S_OK;}
        size_t parent=base_of(view,cls);
        cls=parent==SIZE_MAX && cls!=view->globals?view->globals:parent;
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static DWORD be32(const BYTE *bytes)
{
    return ((DWORD)bytes[0]<<24)|((DWORD)bytes[1]<<16)|((DWORD)bytes[2]<<8)|bytes[3];
}

HRESULT msstyles_v4_theme_png(const msstyles_v4_theme *view,PCWSTR type,uint32_t id,
    msstyles_v4_bytes *out,SIZE *dimensions)
{
    if(!view || !type || !id || id>UINT16_MAX || !out || !dimensions)return E_INVALIDARG;
    const BYTE prefix[]={137,'P','N','G',13,10,26,10,0,0,0,13,'I','H','D','R'};
    msstyles_v4_bytes image=resource(view->module,type,MAKEINTRESOURCEW(id));
    if(!image.data)return HRESULT_FROM_WIN32(ERROR_RESOURCE_NAME_NOT_FOUND);
    if(image.size<33 || memcmp(image.data,prefix,sizeof(prefix)))
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    DWORD width=be32(image.data+16), height=be32(image.data+20);
    if(!width || !height || width>INT32_MAX || height>INT32_MAX)
        return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    *out=image;
    *dimensions=(SIZE){(LONG)width,(LONG)height};
    return S_OK;
}
