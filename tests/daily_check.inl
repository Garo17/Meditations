// Simulate local calendar changes without changing the computer's clock.
void dailyInput(App& app) {
    auto& io=ui::GetIO();
    app.scale=1;
    io.DeltaTime=.016f;
    if(n>1) {
        if(n==6)dashboardCapture="daily-status";
        if(n==8)closeRequested=true;
        return;
    }
    const auto root=app.backupFolder(),automatic=root/L"Automatic";
    auto day=[&](int month,int date,ULONGLONG now=1000) {
        SYSTEMTIME time{};
        time.wYear=2024;time.wMonth=WORD(month);time.wDay=WORD(date);
        auto delay=app.checkDailyBackup(time,now);
        require(delay<=60000,"Daily check would sleep through the next day");
        if(app.daily.work.valid()) {
            app.daily.work.wait();
            app.checkDailyBackup(time,now+1);
        }
        require(!app.daily.work.valid(),"Daily check started a second backup on the same day");
    };
    auto dates=[&] {
        Strings found;
        for(auto& file:fs::directory_iterator(automatic)) {
            if(file.path().extension()!=L".meditations")continue;
            auto copy=Database::inspectBackup(file.path());
            if(!copy.automaticDay.empty())found.push_back(copy.automaticDay);
        }
        std::sort(found.begin(),found.end());
        return found;
    };
    auto march=automatic/L"Meditations-auto-2024-03-01.meditations";
    if(reopenDaily) {
        auto previous=readFile(march);
        day(3,1);
        require(readFile(march)==previous && dates()==Strings{"2024-02-28","2024-02-29","2024-03-01"},
            "Restart duplicated the current day's backup");
        day(3,4);
        require(dates()==Strings{"2024-02-29","2024-03-01","2024-03-04"},
            "Reopening after days away missed today or invented backups for closed days");
        log("PASS daily deduplication after restart and catch-up on the next day of use.");
    } else {
        app.library.save({"path","Lakeside","Across the water."});
        app.saveSubwiki("Marsh notes",false);
        app.db().save({"path","Reeds","The first entry."});
        app.reload(true);
        auto manual=app.library.backupLibrary(root);
        auto safety=app.library.backupLibrary(root,true);
        fs::create_directories(automatic);
        auto renamed=automatic/L"Meditations-auto-2024-02-28.meditations";
        auto orphan=automatic/L"keep.txt";
        fs::copy_file(manual.file,renamed);
        writeFile(orphan,"unrelated");
        app.edit("path");
        app.editPage.body="Latest unsaved passage";
        app.editPage.title="Partially typed title";
        app.checkpoint();
        day(2,27);
        require(app.daily.problem.empty() && app.dirty && app.db().get("path")->title=="Reeds",
                "Automatic backup committed the active editor");
        auto first=automatic/L"Meditations-auto-2024-02-27.meditations";
        auto saved=Database::inspectBackup(first);
        Database restored(home()/L"restored-daily",{});
        restored.restoreLibrary(saved);
        auto other=restored.subwiki(app.db().subwikiId());
        auto recovered=other.recover();
        require(restored.get("path")->title=="Lakeside" && recovered && recovered->body==app.editPage.body &&
                other.history("path").size()==2,"Daily backup lost another subwiki, draft or history");
        app.flush();
        day(2,27);
        require(Database::inspectBackup(first).checksum==saved.checksum,"Same day backup was overwritten");
        day(2,28);
        day(2,29);
        const Strings february={"2024-02-27","2024-02-28","2024-02-29"};
        require(dates()==february,"Missed daily rollover or overwritten a manual copy");
        // A regular file in place of the parent directory forces a write failure.
        auto data=app.folder;
        app.folder=orphan/L"Data";
        day(3,1);
        app.folder=data;
        require(!app.daily.problem.empty() && dates()==february,"Failed creation pruned an earlier backup");
        day(3,1,5000);
        require(!fs::exists(march),"Backup failure retried continuously");
        day(3,1,902000);
        require(app.daily.problem.empty() && dates()==Strings{"2024-02-28","2024-02-29","2024-03-01"},
            "Retry failed to keep exactly the newest three automatic backups");
        require(Database::inspectBackup(manual.file).checksum==manual.checksum &&
            Database::inspectBackup(safety.file).checksum==safety.checksum &&
            Database::inspectBackup(renamed).checksum==manual.checksum && readFile(orphan)=="unrelated",
            "Automatic retention modified a manual backup, safety copy or unrelated file");
        log("PASS daily background backup, full restore, unsaved draft, rollover, safe retries, last three and manual protection.");
    }
    app.go(View::Settings);
    app.sheetScroll=480;app.top=true;
    app.toastEnd=0;
}
