#pragma once
#include "wiki.h"
#include <windows.h>

namespace wiki {
// Serialize a command with the desktop editor. Only the wake-up signal is
// shared across processes. Page text stays in the caller's pipes and SQLite.
class WikiAccess {
    HANDLE gate,changed;
    void lock(DWORD timeout);
public:
    WikiAccess(const wstring& name,DWORD timeout);
    WikiAccess(const WikiAccess&)=delete;
    WikiAccess& operator=(const WikiAccess&)=delete;
    ~WikiAccess();
    void notify();
    bool waitForInput(DWORD delay,bool allowEdits);
};
fs::path home();
wstring instanceName();
}
