/* Windows process-tree lifetime for build and test workers. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static bool stop_job(HANDLE job)
{
    if(!TerminateJobObject(job,124))return false;
    ULONGLONG until=GetTickCount64()+5000;
    do{
        JOBOBJECT_BASIC_ACCOUNTING_INFORMATION state={0};
        if(!QueryInformationJobObject(job,JobObjectBasicAccountingInformation,&state,sizeof(state),NULL))return false;
        if(!state.ActiveProcesses)return true;
        Sleep(20);
    }while(GetTickCount64()<until);
    return false;
}

static bool put(WCHAR **out,const WCHAR *end,WCHAR value)
{
    if(*out==end)return false;
    *(*out)++=value;
    return true;
}

static bool append_argument(WCHAR **out,const WCHAR *end,PCWSTR argument)
{
    if(!put(out,end,L'"'))return false;
    while(*argument){
        size_t slashes=0;
        while(*argument==L'\\'){++slashes;++argument;}
        if(*argument==L'"' || !*argument)slashes*=2;
        for(size_t i=0;i<slashes;++i)if(!put(out,end,L'\\'))return false;
        if(!*argument)break;
        if(*argument==L'"' && !put(out,end,L'\\'))return false;
        if(!put(out,end,*argument++))return false;
    }
    return put(out,end,L'"');
}

static int write_progress(PCWSTR name,PCWSTR json)
{
    int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,json,-1,NULL,0,NULL,NULL);
    if(size<=0)return 1;
    char *bytes=malloc((size_t)size);
    if(!bytes)return 1;
    int result=1;
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,json,-1,bytes,size,NULL,NULL)!=size)goto done;
    HANDLE file=CreateFileW(name,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,
                           CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD error=0;
    if(file==INVALID_HANDLE_VALUE)error=GetLastError();
    else{
        DWORD written=0;
        if(!WriteFile(file,bytes,(DWORD)size-1,&written,NULL))error=GetLastError();
        else if(written!=(DWORD)size-1)error=ERROR_WRITE_FAULT;
        CloseHandle(file);
    }
    if(!error)result=0;
    else if(error==ERROR_SHARING_VIOLATION || error==ERROR_LOCK_VIOLATION)result=77;
    else fprintf(stderr,"Progress update failed: %lu\n",error);
done:
    free(bytes);
    return result;
}

static int hold_progress(PCWSTR name)
{
    HANDLE file=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return 1;
    puts("PROGRESS LOCK READY");
    fflush(stdout);
    char release=0;
    DWORD read=0;
    BOOL ended=ReadFile(GetStdHandle(STD_INPUT_HANDLE),&release,1,&read,NULL);
    CloseHandle(file);
    return ended && read==1 ? 0 : 1;
}

int wmain(int argc,wchar_t **argv)
{
    if(argc==2 && !wcscmp(argv[1],L"--is-admin")){
        BYTE sid[SECURITY_MAX_SID_SIZE];
        DWORD size=sizeof(sid);
        BOOL member=FALSE;
        if(!CreateWellKnownSid(WinBuiltinAdministratorsSid,NULL,sid,&size) ||
           !CheckTokenMembership(NULL,sid,&member)){
            fprintf(stderr,"Cannot query administrator membership: %lu\n",GetLastError());
            return 1;
        }
        return member?0:77;
    }
    if(argc==4 && !wcscmp(argv[1],L"--write-progress"))return write_progress(argv[2],argv[3]);
    if(argc==3 && !wcscmp(argv[1],L"--hold-progress"))return hold_progress(argv[2]);
    if(argc==4 && !wcscmp(argv[1],L"--move-new")){
        if(MoveFileW(argv[2],argv[3]))return 0;
        fprintf(stderr,"Exclusive Windows move failed: %lu\n",GetLastError());
        return 1;
    }
    const bool direct=argc>=4 && !wcscmp(argv[2],L"--exec");
    if(argc!=3 && !direct)return 1;
    wchar_t *tail;
    unsigned long seconds=wcstoul(argv[1],&tail,10);
    if(!*argv[1] || *tail || seconds<(direct?1UL:20UL) || seconds>600)return 1;
    WCHAR system[32768],cmd[32768],command[32768];
    PCWSTR executable=cmd;
    if(direct){
        executable=argv[3];
        WCHAR *out=command;
        const WCHAR *end=command+ARRAYSIZE(command)-1;
        for(int i=3;i<argc;++i){
            if((i>3 && !put(&out,end,L' ')) || !append_argument(&out,end,argv[i]))return 1;
        }
        *out=0;
    }else{
        if(wcspbrk(argv[2],L"\"%\r\n"))return 1;
        UINT length=GetSystemDirectoryW(system,ARRAYSIZE(system));
        if(!length || length>=ARRAYSIZE(system) || swprintf(cmd,ARRAYSIZE(cmd),L"%ls\\cmd.exe",system)<=0 ||
           swprintf(command,ARRAYSIZE(command),L"\"%ls\" /d /s /c \"\"%ls\"\"",cmd,argv[2])<=0)return 1;
    }

    int result=1;
    HANDLE job=CreateJobObjectW(NULL,NULL);
    PROCESS_INFORMATION process={0};
    bool assigned=false;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!job || !SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))goto done;

    STARTUPINFOW startup={.cb=sizeof(startup),.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW,.wShowWindow=SW_HIDE,
        .hStdInput=GetStdHandle(STD_INPUT_HANDLE),.hStdOutput=GetStdHandle(STD_OUTPUT_HANDLE),
        .hStdError=GetStdHandle(STD_ERROR_HANDLE)};
    if(!CreateProcessW(executable,command,NULL,NULL,TRUE,CREATE_SUSPENDED,NULL,NULL,&startup,&process))goto done;
    assigned=AssignProcessToJobObject(job,process.hProcess)!=0;
    if(!assigned || ResumeThread(process.hThread)==(DWORD)-1)goto done;
    DWORD wait=WaitForSingleObject(process.hProcess,seconds*1000);
    if(wait==WAIT_TIMEOUT){
        if(stop_job(job))result=124;
    }else if(wait==WAIT_OBJECT_0){
        DWORD status;
        if(GetExitCodeProcess(process.hProcess,&status))result=(int)status;
    }
done:
    if(result==1)fprintf(stderr,"Build job failed or could not confirm cleanup: %lu\n",GetLastError());
    if(process.hProcess){
        if(!assigned)TerminateProcess(process.hProcess,1);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    if(job)CloseHandle(job);
    return result;
}
