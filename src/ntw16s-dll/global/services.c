#include "session.h"
#include "lib-win32-style/access/global/manager.h"
#include <stdio.h>
#include <wchar.h>
static void report(const style_global_report *detail,void *context)
{
    (void)context;WCHAR message[128];
    switch(detail->kind){
    case STYLE_GLOBAL_PROCESS_SCAN:
        if(swprintf(message,ARRAYSIZE(message),L"run16s: global process %lu scan failed (%lu)\n",detail->pid,detail->error)>0)OutputDebugStringW(message);
        break;
    case STYLE_GLOBAL_TRACE_UNAVAILABLE:
        OutputDebugStringW(L"run16s: global process events unavailable; using window discovery\n");break;
    case STYLE_GLOBAL_LOADER_RETAINED:
        fwprintf(stderr,L"run16s: global target %lu/%lu loader still running; remote path retained until target exit\n",detail->pid,detail->thread);break;
    case STYLE_GLOBAL_TARGET_STOP:
        fwprintf(stderr,L"run16s: global target %lu/%lu stop failed (%lu), worker=%lu loader=%lu phase=%lu\n",
            detail->pid,detail->thread,detail->error,detail->worker,detail->loader,detail->phase);break;
    case STYLE_GLOBAL_MONITOR_STOP:fwprintf(stderr,L"run16s: global monitor stop failed (%lu)\n",detail->error);break;
    case STYLE_GLOBAL_DISCOVERY_STOP:fwprintf(stderr,L"run16s: global discovery stop failed (%lu)\n",detail->error);break;
    case STYLE_GLOBAL_TARGETS_STOP:fwprintf(stderr,L"run16s: global targets stop failed (%lu)\n",detail->error);break;
    }
}
const style_global_manager_config ntw16s_global_manager_config={&ntw16s_global_attach_config,
    NTW16S_GLOBAL_TRACE_PREFIX,report,NULL};
