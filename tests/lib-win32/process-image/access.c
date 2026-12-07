#include "lib-win32/process-image/file_handle.h"
#include "lib-win32/process-image/remote.h"
#include <stdio.h>
#include <stdint.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"IMAGE_ACCESS_FAIL line=%d error=%lu\n",__LINE__,GetLastError()); result=1; goto cleanup; } } while (0)
static BOOL reset(HANDLE file)
{
    return SetFilePointerEx(file,(LARGE_INTEGER){0},NULL,FILE_BEGIN);
}

static BOOL test_contents(void)
{
    WCHAR folder[MAX_PATH],first[MAX_PATH]={0},second[MAX_PATH]={0};
    WCHAR link[MAX_PATH]={0},moved[MAX_PATH]={0};
    HANDLE left=INVALID_HANDLE_VALUE,right=INVALID_HANDLE_VALUE,alias=INVALID_HANDLE_VALUE;
    HANDLE replacement=INVALID_HANDLE_VALUE;
    BOOL same=FALSE,owns_link=FALSE;
    DWORD done;
    BYTE contents[16385]={0};
    DWORD length=GetTempPathW(ARRAYSIZE(folder),folder);
    if(!length || length>=ARRAYSIZE(folder) ||
       !GetTempFileNameW(folder,L"ie1",0,first) || !GetTempFileNameW(folder,L"ie2",0,second) ||
       !GetTempFileNameW(folder,L"ie3",0,link))goto cleanup;
    owns_link=TRUE;
    if(!DeleteFileW(link))goto cleanup;
    owns_link=FALSE;
    if(!CreateHardLinkW(link,first,NULL))goto cleanup;
    owns_link=TRUE;
    left=CreateFileW(first,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,0,NULL);
    right=CreateFileW(second,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,0,NULL);
    alias=CreateFileW(link,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,0,NULL);
    if(left==INVALID_HANDLE_VALUE || right==INVALID_HANDLE_VALUE || alias==INVALID_HANDLE_VALUE)goto cleanup;
    if(!win32_process_image_equal_file_contents(left,right,TRUE) ||
       win32_process_image_equal_file_contents(left,right,FALSE))goto cleanup;
    if(!WriteFile(left,contents,sizeof(contents),&done,NULL) || done!=sizeof(contents) ||
       !WriteFile(right,contents,sizeof(contents),&done,NULL) || done!=sizeof(contents) ||
       !reset(left) || !reset(right) ||
       !win32_process_image_equal_file_contents(left,right,FALSE) ||
       !reset(left) || !win32_process_image_equal_file_contents(left,alias,FALSE))goto cleanup;
    if(!SetFilePointerEx(right,(LARGE_INTEGER){.QuadPart=sizeof(contents)-1},NULL,FILE_BEGIN) ||
       !WriteFile(right,"a",1,&done,NULL) || done!=1 || !reset(left) || !reset(right) ||
       win32_process_image_equal_file_contents(left,right,FALSE))goto cleanup;
    if(!GetTempFileNameW(folder,L"ie4",0,moved) ||
       !MoveFileExW(second,moved,MOVEFILE_REPLACE_EXISTING))goto cleanup;
    replacement=CreateFileW(second,GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);
    if(replacement==INVALID_HANDLE_VALUE ||
       !WriteFile(replacement,contents,sizeof(contents),&done,NULL) || done!=sizeof(contents) ||
       !reset(left) || !reset(right) || !reset(replacement) ||
       win32_process_image_equal_file_contents(left,right,FALSE) || !reset(left) ||
       !win32_process_image_equal_file_contents(left,replacement,FALSE))goto cleanup;
    same=!win32_process_image_equal_file_contents(left,INVALID_HANDLE_VALUE,FALSE);
cleanup:
    if(replacement!=INVALID_HANDLE_VALUE)CloseHandle(replacement);
    if(alias!=INVALID_HANDLE_VALUE)CloseHandle(alias);
    if(right!=INVALID_HANDLE_VALUE)CloseHandle(right);
    if(left!=INVALID_HANDLE_VALUE)CloseHandle(left);
    if(first[0])DeleteFileW(first);
    if(second[0])DeleteFileW(second);
    if(owns_link)DeleteFileW(link);
    if(moved[0])DeleteFileW(moved);
    return same;
}

int main(void)
{
    IMAGE_NT_HEADERS header;
    IMAGE_DOS_HEADER dos, invalid={0};
    HANDLE self=GetCurrentProcess(),file=INVALID_HANDLE_VALUE;
    BYTE *base=(BYTE *)GetModuleHandleW(NULL);
    WCHAR path[MAX_PATH];
    int result=0;
    CHECK(win32_process_image_remote_header(self,base,&header)==ERROR_SUCCESS);
    CHECK(win32_process_image_remote_header(self,&invalid,&header)==ERROR_BAD_EXE_FORMAT);
    CHECK(win32_process_image_remote_header(self,base,&header)==ERROR_SUCCESS);
    CHECK(win32_process_image_remote_read(self,base,0,&dos,sizeof(dos),header.OptionalHeader.SizeOfImage)==ERROR_SUCCESS);
    CHECK(dos.e_magic==IMAGE_DOS_SIGNATURE);
    CHECK(!win32_process_image_remote_range(UINT32_MAX,2,header.OptionalHeader.SizeOfImage));
    CHECK(win32_process_image_remote_range(header.OptionalHeader.SizeOfImage,0,header.OptionalHeader.SizeOfImage));
    CHECK(win32_process_image_remote_read(self,base,header.OptionalHeader.SizeOfImage,&dos,1,header.OptionalHeader.SizeOfImage)==ERROR_BAD_EXE_FORMAT);
    CHECK(win32_process_image_remote_executable(self,(const void *)main,base));
    CHECK(!win32_process_image_remote_executable(self,&invalid,base));
    CHECK(win32_process_image_validate_dll_handle(INVALID_HANDLE_VALUE)==ERROR_INVALID_HANDLE);
    CHECK(test_contents());
    CHECK(GetModuleFileNameW(GetModuleHandleW(L"kernel32.dll"),path,MAX_PATH));
    file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);
    CHECK(win32_process_image_validate_dll_handle(file)==ERROR_SUCCESS);
    CloseHandle(file);file=INVALID_HANDLE_VALUE;
    CHECK(GetModuleFileNameW(NULL,path,MAX_PATH));
    file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);
    CHECK(win32_process_image_validate_dll_handle(file)==ERROR_BAD_EXE_FORMAT);
    CloseHandle(file);file=INVALID_HANDLE_VALUE;
    file=CreateFileW(path,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    CHECK(file!=INVALID_HANDLE_VALUE);
    CHECK(win32_process_image_validate_dll_handle(file)==ERROR_ACCESS_DENIED);
cleanup:
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    if(!result)puts("IMAGE_ACCESS_PASS remote=1 bounds=1 executable=1 dll_handle=1 equality=1 hardlink=1 empty_policy=1 replaced_path=1");
    return result;
}
