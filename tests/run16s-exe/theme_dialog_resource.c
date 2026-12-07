/* Edit the packed policy in an owned copy of a test theme. */
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static unsigned digit(wchar_t ch)
{
    if(ch>=L'0' && ch<=L'9')return (unsigned)(ch-L'0');
    if(ch>=L'a' && ch<=L'f')return (unsigned)(ch-L'a'+10);
    return 16;
}

static uint16_t word(const BYTE *data)
{
    return (uint16_t)(data[0]|(unsigned)data[1]<<8);
}

static uint32_t dword(const BYTE *data)
{
    return (uint32_t)data[0]|(uint32_t)data[1]<<8|(uint32_t)data[2]<<16|(uint32_t)data[3]<<24;
}

static bool replace_record(BYTE *data,DWORD size,unsigned kind,const BYTE *bytes,size_t length)
{
    if(size<16 || memcmp(data,"CSTY",4))return false;
    DWORD cursor=16,count=dword(data+12);
    for(DWORD index=0;index<count;++index){
        if(size-cursor<8)return false;
        const BYTE *record=data+cursor;
        const DWORD value=dword(record+4);
        cursor+=8;
        if(value>size-cursor)return false;
        if(word(record)==kind){
            if(word(record+2)!=(kind==9 ? 1 : 0) || value!=length)return false;
            memcpy(data+cursor,bytes,length);
            return true;
        }
        cursor+=value;
    }
    return false;
}

int wmain(int argc,wchar_t **argv)
{
    if(argc!=4 || (wcscmp(argv[2],L"9") && wcscmp(argv[2],L"21"))){
        fputs("usage: theme-dialog-resource FILE 9|21 HEX-BYTES\n",stderr);
        return 2;
    }
    const unsigned kind=(unsigned)wcstoul(argv[2],NULL,10);
    const size_t length=kind==9 ? 4 : 3;
    BYTE bytes[4];
    if(wcslen(argv[3])!=length*2)return 2;
    for(size_t i=0;i<length;++i){
        unsigned high=digit(argv[3][i*2]),low=digit(argv[3][i*2+1]);
        if(high>=16 || low>=16)return 2;
        bytes[i]=(BYTE)(high*16+low);
    }

    HMODULE module=LoadLibraryExW(argv[1],NULL,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if(!module){
        fprintf(stderr,"Cannot open test theme as data: %lu\n",GetLastError());
        return 1;
    }
    HRSRC resource=FindResourceW(module,L"CLASSIC_STYLE",MAKEINTRESOURCEW(10));
    DWORD size=resource ? SizeofResource(module,resource) : 0;
    HGLOBAL loaded=size ? LoadResource(module,resource) : NULL;
    const BYTE *data=loaded ? LockResource(loaded) : NULL;
    BYTE *copy=data ? malloc(size) : NULL;
    if(copy)memcpy(copy,data,size);
    bool closed=FreeLibrary(module)!=0;
    if(!closed || !copy || !replace_record(copy,size,kind,bytes,length)){
        free(copy);
        fputs("Test theme lacks the expected packed policy record\n",stderr);
        return 1;
    }

    HANDLE update=BeginUpdateResourceW(argv[1],FALSE);
    if(!update){
        free(copy);
        fprintf(stderr,"Cannot begin test theme update: %lu\n",GetLastError());
        return 1;
    }
    BOOL written=UpdateResourceW(update,MAKEINTRESOURCEW(10),L"CLASSIC_STYLE",0,copy,size);
    DWORD write_error=written ? 0 : GetLastError();
    BOOL saved=EndUpdateResourceW(update,!written);
    free(copy);
    if(!written || !saved){
        fprintf(stderr,"Cannot update test theme policy: %lu\n",written ? GetLastError() : write_error);
        return 1;
    }
    return 0;
}
