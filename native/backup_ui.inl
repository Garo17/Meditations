// Included by app.cpp in namespace wiki.
namespace {
struct BackupActivity {
    HCURSOR previous=SetCursor(LoadCursorW(nullptr,IDC_WAIT));
    ULONGLONG started=GetTickCount64();
    ~BackupActivity(){SetCursor(previous);}
    void done(App& app,string notice) {
        app.message(std::move(notice));
        // ImGui's next frame includes the time spent writing the file.
        app.toastEnd+=double(GetTickCount64()-started)/1000;
    }
};
}

void App::openBackups() {
    auto path=backupFolder();
    fs::create_directories(path);
    if((INT_PTR)ShellExecuteW(window,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
        throw std::runtime_error("Cannot open the Backups folder.");
}

void App::quickBackup(bool beforeRestore) {
    BackupActivity activity;
    flush();
    saveTabs();
    auto backup=library.backupLibrary(backupFolder(),beforeRestore);
    error.clear();
    if(!beforeRestore)
        activity.done(*this,"Full backup saved · Backups\\"+utf8(backup.file.filename().wstring()));
}

// Check the local calendar even after a long idle or sleep. The dated files
// survive restarts and restoring an older set of database preferences.
DWORD App::checkDailyBackup(const SYSTEMTIME& local,ULONGLONG ticks) {
    constexpr DWORD minute=60000;
    char date[16];
    std::snprintf(date,sizeof(date),"%04u-%02u-%02u",local.wYear,local.wMonth,local.wDay);
    try {
        if(daily.work.valid()) {
            if(daily.work.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return 200;
            daily.work.get();
            daily.problem.clear();
            daily.retryAt=0;
            // Repaint the Settings status even if the window is idle.
            caretDelay=1;
        }
        if(daily.day==date && (daily.problem.empty() || ticks<daily.retryAt))return minute;
        if(pendingRestore)return 1000;
        daily.day=date;
        // Keystrokes already have a recovery draft. Don't commit a partial
        // title (and rename its incoming links) just because midnight passed.
        if(dirty && pending)db().checkpoint(editPage);
        saveTabs();
        daily.work=library.startDailyBackup(backupFolder(),daily.day);
        return 200;
    } catch(const std::exception& ex) {
        if(daily.problem.empty())message("Automatic backup needs attention · See Settings");
        daily.problem=ex.what();
        daily.retryAt=ticks+15*minute;
        return 1;
    }
}

void App::chooseRestore(fs::path path) {
    if(daily.work.valid())daily.work.wait();
    if(path.empty())path=choose(window,false,FileKind::Library,{},backupFolder());
    if(path.empty())return;
    BackupActivity activity;
    pendingRestore=Database::inspectBackup(path);
    error.clear();
    toastEnd=0;
}

void App::restoreBackup(const LibraryBackup& backup) {
    // Never replace a library we cannot first save. Discard the old UI state
    // only after the replacement transaction has committed.
    BackupActivity activity;
    quickBackup(true);
    library.restoreLibrary(backup);
    dirty=pending=tabsChanged=false;
    tabs.clear();
    contentsTrees.clear();
    folds={};
    fieldEditor={};
    selected=library;
    currentWiki=0;
    loadLibrary();
    if(error.empty())activity.done(*this,"All subwikis restored · Previous library saved in Backups");
}

void App::restorePrompt() {
    const float w=std::min(488.f,width-32),h=318;
    ui::SetNextWindowPos(pt((width-w)/2,(height-h)/2));
    ui::SetNextWindowSize(pt(w,h));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,12*scale);
    ui::PushStyleVar(ImGuiStyleVar_WindowRounding,12*scale);
    ui::PushStyleColor(ImGuiCol_PopupBg,c.paper);
    ui::PushStyleColor(ImGuiCol_ModalWindowDimBg,IM_COL32(10,19,14,115));
    if(ui::BeginPopupModal("##restore-library",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings)) {
        const auto& backup=*pendingRestore;
        auto pos=ui::GetWindowPos();
        float x=pos.x/scale+24,y=pos.y/scale+21,inner=w-48;
        text(x,y,f.serif,29,c.ink,"Restore all subwikis?");
        box({x,y+46,inner,86},c.tint,8);
        glyph(G::ArchiveRestore,x+14,y+59,19,c.accent);
        text(x+43,y+58,f.bold,17,c.ink,dateLabel(backup.created,true));
        text(x+14,y+84,f.sans,16,c.text,std::to_string(backup.wikis)+(backup.wikis==1?" subwiki":" subwikis")+
            "   ·   "+std::to_string(backup.pages)+(backup.pages==1?" page":" pages")+" including trash",inner-28);
        text(x+14,y+106,f.sans,15,c.muted,utf8(backup.file.filename().wstring()),inner-28);
        text(x,y+151,f.bold,17,c.danger,"All wikis, notes, events and settings will be replaced.",inner);
        paragraphs(x,y+179,inner,"Meditations will save your current library in Backups first. Restore that copy to undo this change.",
                   f.sans,17,23,c.secondary);
        bool cancel=flat({x+inner-236,y+236,86,38},"Cancel") || ui::IsKeyPressed(ImGuiKey_Escape,false);
        bool restore=button({x+inner-140,y+236,140,38},G::ArchiveRestore,"Restore all",true);
        if(cancel || restore) {
            if(!cancel)next=[this,backup]{restoreBackup(backup);};
            pendingRestore.reset();
            ui::CloseCurrentPopup();
        }
        ui::EndPopup();
    }
    ui::PopStyleColor(2);
    ui::PopStyleVar(2);
}
