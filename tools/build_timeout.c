/* Windows process-tree lifetime for the CMD build worker. */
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

int wmain(int argc,wchar_t **argv)
{
    if(argc!=3)return 1;
    wchar_t *tail;
    unsigned long seconds=wcstoul(argv[1],&tail,10);
    if(!*argv[1] || *tail || seconds<20 || seconds>600 || wcspbrk(argv[2],L"\"%\r\n"))return 1;
    WCHAR system[32768],cmd[32768],command[32768];
    UINT length=GetSystemDirectoryW(system,ARRAYSIZE(system));
    if(!length || length>=ARRAYSIZE(system) || swprintf(cmd,ARRAYSIZE(cmd),L"%ls\\cmd.exe",system)<=0 ||
       swprintf(command,ARRAYSIZE(command),L"\"%ls\" /d /s /c \"\"%ls\"\"",cmd,argv[2])<=0)return 1;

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
    if(!CreateProcessW(cmd,command,NULL,NULL,TRUE,CREATE_SUSPENDED,NULL,NULL,&startup,&process))goto done;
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
