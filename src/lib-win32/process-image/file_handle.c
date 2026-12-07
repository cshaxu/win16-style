#include "file_handle.h"
#include <string.h>

DWORD win32_process_image_validate_dll_handle(HANDLE file)
{
    IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS nt;LARGE_INTEGER pos,size;DWORD read=0;
    BY_HANDLE_FILE_INFORMATION info;
    if(!GetFileInformationByHandle(file,&info))return GetLastError();
    if(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return ERROR_ACCESS_DENIED;
    if(!GetFileSizeEx(file,&size))return GetLastError();
    if(!ReadFile(file,&dos,sizeof(dos),&read,NULL))return GetLastError();
    if(read!=sizeof(dos) || dos.e_magic!=IMAGE_DOS_SIGNATURE || dos.e_lfanew<64 || dos.e_lfanew>1024*1024)return ERROR_BAD_EXE_FORMAT;
    pos.QuadPart=dos.e_lfanew;
    if(size.QuadPart<pos.QuadPart+(LONGLONG)sizeof(nt))return ERROR_BAD_EXE_FORMAT;
    if(!SetFilePointerEx(file,pos,NULL,FILE_BEGIN))return GetLastError();
    if(!ReadFile(file,&nt,sizeof(nt),&read,NULL))return GetLastError();
    if(read!=sizeof(nt))return ERROR_BAD_EXE_FORMAT;
    if(nt.Signature!=IMAGE_NT_SIGNATURE || !(nt.FileHeader.Characteristics&IMAGE_FILE_DLL) ||
       nt.FileHeader.Machine!=(sizeof(void*)==8?IMAGE_FILE_MACHINE_AMD64:IMAGE_FILE_MACHINE_I386) ||
       nt.FileHeader.SizeOfOptionalHeader<sizeof(IMAGE_OPTIONAL_HEADER) ||
       nt.OptionalHeader.Magic!=(sizeof(void*)==8?IMAGE_NT_OPTIONAL_HDR64_MAGIC:IMAGE_NT_OPTIONAL_HDR32_MAGIC))return ERROR_BAD_EXE_FORMAT;
    return ERROR_SUCCESS;
}

BOOL win32_process_image_equal_file_contents(HANDLE left,HANDLE right,BOOL allow_empty)
{
    LARGE_INTEGER left_size,right_size;
    if(!GetFileSizeEx(left,&left_size) || !GetFileSizeEx(right,&right_size) ||
       left_size.QuadPart!=right_size.QuadPart || (!allow_empty && left_size.QuadPart<=0))
        return FALSE;
    BYTE left_bytes[16384],right_bytes[16384];
    DWORD left_read,right_read;
    do{
        if(!ReadFile(left,left_bytes,sizeof(left_bytes),&left_read,NULL) ||
           !ReadFile(right,right_bytes,sizeof(right_bytes),&right_read,NULL) ||
           left_read!=right_read || memcmp(left_bytes,right_bytes,left_read))
            return FALSE;
    }while(left_read);
    return TRUE;
}
