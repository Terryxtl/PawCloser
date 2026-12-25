#pragma once
#include <windows.h>
#include <string>

namespace paw {
// Start a child inside a private kill-on-close job. It inherits the given
// standard handles and nothing else.
inline bool launchChild(HANDLE job,const std::wstring& exe,std::wstring command,
                        HANDLE input,HANDLE output,HANDLE error,DWORD* id=nullptr) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) return false;
    STARTUPINFOEXW si{};
    si.StartupInfo.cb=sizeof(si);
    si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=input;
    si.StartupInfo.hStdOutput=output;
    si.StartupInfo.hStdError=error;
    // The list must not name a handle twice.
    HANDLE allowed[3]{};
    SIZE_T count=0;
    for(HANDLE h:{input,output,error}) {
        bool seen=false;
        for(SIZE_T i=0;i<count;i++) seen|=allowed[i]==h;
        if(!seen) allowed[count++]=h;
    }
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    auto list=static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(),0,bytes));
    if(!list) return false;
    PROCESS_INFORMATION pi{};
    bool started=false;
    if(InitializeProcThreadAttributeList(list,1,0,&bytes)) {
        si.lpAttributeList=list;
        if(UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,allowed,count*sizeof(HANDLE),nullptr,nullptr))
            started=CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,
                CREATE_NO_WINDOW|CREATE_SUSPENDED|EXTENDED_STARTUPINFO_PRESENT,
                nullptr,nullptr,&si.StartupInfo,&pi)!=FALSE;
        DeleteProcThreadAttributeList(list);
    }
    HeapFree(GetProcessHeap(),0,list);
    if(!started) return false;
    bool ok=AssignProcessToJobObject(job,pi.hProcess) && ResumeThread(pi.hThread)!=DWORD(-1);
    if(!ok) TerminateProcess(pi.hProcess,1);
    if(id) *id=pi.dwProcessId;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return ok;
}
} // namespace paw
