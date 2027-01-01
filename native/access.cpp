#include "commands.h"
#include <algorithm>
#include <stdexcept>

namespace wiki {
using std::runtime_error;

fs::path home() {
    wchar_t name[32768];GetModuleFileNameW(nullptr,name,32768);
    return fs::path(name).parent_path();
}
wstring instanceName() {
    auto name=L"Local\\Meditations-"+home().wstring();
    std::replace(name.begin()+6,name.end(),L'\\',L'_');
    CharUpperBuffW(name.data()+6,(DWORD)name.size()-6);
    return name;
}

void WikiAccess::lock(DWORD timeout) {
    auto result=WaitForSingleObject(gate,timeout);
    if(result==WAIT_TIMEOUT)
        throw runtime_error("Meditations is busy. Finish editing with Done or close any dialog, then retry.");
    if(result!=WAIT_OBJECT_0 && result!=WAIT_ABANDONED)
        throw runtime_error("Cannot lock the library for editing.");
}
WikiAccess::WikiAccess(const wstring& name,DWORD timeout) {
    gate=CreateMutexW(nullptr,FALSE,(name+L"-write").c_str());
    changed=CreateEventW(nullptr,TRUE,FALSE,(name+L"-changed").c_str());
    try {
        if(!gate || !changed)throw runtime_error("Cannot coordinate edits with Meditations.");
        lock(timeout);
    } catch(...) {
        if(gate)CloseHandle(gate);
        if(changed)CloseHandle(changed);
        throw;
    }
}
WikiAccess::~WikiAccess() {
    ReleaseMutex(gate);
    CloseHandle(gate);
    CloseHandle(changed);
}
void WikiAccess::notify() {SetEvent(changed);}
bool WikiAccess::waitForInput(DWORD delay,bool allowEdits) {
    // Only yield between frames. A command cannot race a transition into
    // the editor, a confirmation dialog, or a restore in progress.
    if(!allowEdits) {
        MsgWaitForMultipleObjectsEx(0,nullptr,delay,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        return false;
    }
    ReleaseMutex(gate);
    MsgWaitForMultipleObjectsEx(1,&changed,delay,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    lock(INFINITE);
    if(WaitForSingleObject(changed,0)!=WAIT_OBJECT_0)return false;
    ResetEvent(changed);
    return true;
}

} // namespace wiki
