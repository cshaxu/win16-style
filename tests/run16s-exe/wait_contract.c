/* Run the console wait contract without synthesizing keyboard input. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define PATH_CAPACITY 32768
#define CASE_CHECK(condition) do { \
    if(!(condition)){ \
        fprintf(stderr,"WAIT CASE FAIL case=%u condition=%s error=%lu\n",index,#condition,GetLastError()); \
        goto done; \
    } \
} while(0)

int _dowildcard=0;

typedef struct witness {
    DWORD target;
    DWORD launcher;
    unsigned long long window;
    DWORD count;
    DWORD members[64];
    size_t listed;
} witness;

static bool parse_witness(PCWSTR path,witness *data)
{
    FILE *file=_wfopen(path,L"rt");
    if(!file)return false;
    bool ok=fscanf(file,"%lu %lu %llu %lu",&data->target,&data->launcher,&data->window,&data->count)==4;
    while(ok && data->listed<ARRAYSIZE(data->members) && fscanf(file,"%lu",&data->members[data->listed])==1)
        ++data->listed;
    fclose(file);
    return ok;
}

static int compare_pids(const void *left,const void *right)
{
    DWORD a=*(const DWORD *)left,b=*(const DWORD *)right;
    return (a>b)-(a<b);
}

static bool contains(const witness *data,DWORD pid)
{
    return bsearch(&pid,data->members,data->listed,sizeof(data->members[0]),compare_pids)!=NULL;
}

static bool write_identity(PCWSTR path,const witness *data,DWORD cmd)
{
    FILE *file=_wfopen(path,L"wt");
    if(!file)return false;
    fprintf(file,"{\"target\":%lu,\"launcher\":%lu,\"cmd\":%lu,\"console_window\":%llu,\"members\":[",
            data->target,data->launcher,cmd,data->window);
    for(size_t i=0;i<data->listed;++i)fprintf(file,"%s%lu",i?",":"",data->members[i]);
    bool written=fputs("]}\n",file)>=0;
    return fclose(file)==0 && written;
}

static bool run_case(PCWSTR folder,PCWSTR cmd,PCWSTR launcher,PCWSTR probe,unsigned index)
{
    const bool blocking=index<2;
    bool passed=false;
    WCHAR current[PATH_CAPACITY],report[PATH_CAPACITY],after[PATH_CAPACITY],buffer[PATH_CAPACITY];
    WCHAR ready_name[100],release_name[100];
    HANDLE ready=NULL,release=NULL,target=NULL,out=INVALID_HANDLE_VALUE,err=INVALID_HANDLE_VALUE,
           input=INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION proc={0};
    SECURITY_ATTRIBUTES inherit={.nLength=sizeof(inherit),.bInheritHandle=TRUE};
    witness observation={0};
    DWORD code=0,target_code=0;

    CASE_CHECK(swprintf(current,ARRAYSIZE(current),L"%ls\\%u",folder,index)>0 && CreateDirectoryW(current,NULL));
    CASE_CHECK(swprintf(report,ARRAYSIZE(report),L"%ls\\ready.txt",current)>0);
    CASE_CHECK(swprintf(after,ARRAYSIZE(after),L"%ls\\returned.txt",current)>0);
    CASE_CHECK(swprintf(ready_name,ARRAYSIZE(ready_name),L"Local\\Win16WaitReady-%lu-%u",GetCurrentProcessId(),index)>0);
    CASE_CHECK(swprintf(release_name,ARRAYSIZE(release_name),L"Local\\Win16WaitRelease-%lu-%u",GetCurrentProcessId(),index)>0);
    ready=CreateEventW(NULL,TRUE,FALSE,ready_name);
    CASE_CHECK(ready && GetLastError()!=ERROR_ALREADY_EXISTS);
    release=CreateEventW(NULL,TRUE,FALSE,release_name);
    CASE_CHECK(release && GetLastError()!=ERROR_ALREADY_EXISTS);
    CASE_CHECK(swprintf(buffer,ARRAYSIZE(buffer),L"%ls\\stdout.log",current)>0);
    out=CreateFileW(buffer,GENERIC_WRITE,FILE_SHARE_READ,&inherit,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    CASE_CHECK(out!=INVALID_HANDLE_VALUE);
    CASE_CHECK(swprintf(buffer,ARRAYSIZE(buffer),L"%ls\\stderr.log",current)>0);
    err=CreateFileW(buffer,GENERIC_WRITE,FILE_SHARE_READ,&inherit,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    CASE_CHECK(err!=INVALID_HANDLE_VALUE);
    input=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&inherit,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CASE_CHECK(input!=INVALID_HANDLE_VALUE);
    CASE_CHECK(swprintf(buffer,ARRAYSIZE(buffer),
        L"\"%ls\" /d /v:on /s /c \"\"%ls\" Win16 \"%ls\" \"%ls\" \"%ls\" \"%ls\""
        L" & set \"code=!errorlevel!\" & echo returned>\"%ls\" & exit /b !code!\"",
        cmd,launcher,probe,report,ready_name,release_name,after)>0);
    STARTUPINFOW start={.cb=sizeof(start),.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES,
        .wShowWindow=SW_HIDE,.hStdInput=input,.hStdOutput=out,.hStdError=err};
    CASE_CHECK(CreateProcessW(cmd,buffer,NULL,NULL,TRUE,0,NULL,NULL,&start,&proc));
    CASE_CHECK(WaitForSingleObject(ready,10000)==WAIT_OBJECT_0);
    CASE_CHECK(parse_witness(report,&observation));
    target=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,observation.target);
    CASE_CHECK(target && WaitForSingleObject(target,0)==WAIT_TIMEOUT);
    qsort(observation.members,observation.listed,sizeof(observation.members[0]),compare_pids);
    CASE_CHECK(swprintf(buffer,ARRAYSIZE(buffer),L"%ls\\identity.json",current)>0);
    CASE_CHECK(write_identity(buffer,&observation,proc.dwProcessId));
    if(blocking){
        CASE_CHECK(WaitForSingleObject(proc.hProcess,1000)==WAIT_TIMEOUT && GetFileAttributesW(after)==INVALID_FILE_ATTRIBUTES);
        CASE_CHECK(observation.count>=3 && contains(&observation,observation.target) &&
            contains(&observation,observation.launcher) && contains(&observation,proc.dwProcessId));
    }else{
        CASE_CHECK(WaitForSingleObject(proc.hProcess,5000)==WAIT_OBJECT_0 && GetFileAttributesW(after)!=INVALID_FILE_ATTRIBUTES);
        CASE_CHECK(WaitForSingleObject(target,0)==WAIT_TIMEOUT && !observation.window && !observation.count);
    }
    CASE_CHECK(SetEvent(release));
    CASE_CHECK(WaitForSingleObject(proc.hProcess,10000)==WAIT_OBJECT_0 && GetExitCodeProcess(proc.hProcess,&code));
    CASE_CHECK(code==(blocking?42u:0u));
    CASE_CHECK(WaitForSingleObject(target,10000)==WAIT_OBJECT_0 && GetExitCodeProcess(target,&target_code) && target_code==42);
    printf("WAIT CASE PASS case=%u console=%s blocking=%s cmd=%lu target=%lu members=%lu code=%lu\n",
           index,blocking?"True":"False",blocking?"True":"False",proc.dwProcessId,observation.target,observation.count,code);
    passed=true;
done:
    if(!passed && release)SetEvent(release);
    if(proc.hProcess){
        if(!passed && WaitForSingleObject(proc.hProcess,25000)==WAIT_TIMEOUT){
            TerminateProcess(proc.hProcess,1);
            WaitForSingleObject(proc.hProcess,5000);
        }
        CloseHandle(proc.hProcess);
        CloseHandle(proc.hThread);
    }
    if(target)CloseHandle(target);
    if(release)CloseHandle(release);
    if(ready)CloseHandle(ready);
    if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);
    if(err!=INVALID_HANDLE_VALUE)CloseHandle(err);
    if(input!=INVALID_HANDLE_VALUE)CloseHandle(input);
    return passed;
}

int wmain(int argc,WCHAR **argv)
{
    if(argc!=5)return 2;
    WCHAR capture[PATH_CAPACITY],cmd[PATH_CAPACITY],windows[PATH_CAPACITY],root[PATH_CAPACITY];
    DWORD got=GetEnvironmentVariableW(L"WIN16STYLE_CAPTURE_DIR",capture,ARRAYSIZE(capture));
    if(!got || got>=ARRAYSIZE(capture) || wcspbrk(capture,L"\"%!\r\n"))return 2;
    got=GetWindowsDirectoryW(windows,ARRAYSIZE(windows));
    if(!got || got>=ARRAYSIZE(windows) || swprintf(cmd,ARRAYSIZE(cmd),L"%ls\\System32\\cmd.exe",windows)<=0)return 2;
    if(swprintf(root,ARRAYSIZE(root),L"%ls\\wait-contract",capture)<=0 || !CreateDirectoryW(root,NULL))return 2;
    WCHAR launcher[PATH_CAPACITY];
    got=GetFullPathNameW(argv[1],ARRAYSIZE(launcher),launcher,NULL);
    if(!got || got>=ARRAYSIZE(launcher) || wcspbrk(launcher,L"\"%!\r\n"))return 2;
    for(unsigned index=0;index<3;++index){
        WCHAR probe[PATH_CAPACITY];
        got=GetFullPathNameW(argv[index+2],ARRAYSIZE(probe),probe,NULL);
        if(!got || got>=ARRAYSIZE(probe) || wcspbrk(probe,L"\"%!\r\n") || !run_case(root,cmd,launcher,probe,index))return 1;
    }
    puts("WAIT CONTRACT PASS 3 cases: x86/x64 console sync42, GUI async0, shared console, injected target");
    return 0;
}
