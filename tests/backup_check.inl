// Included by NativeCheck. Only runs in a fresh, disposable installation.
LibraryBackup originalBackup;
void backupInput(App& app) {
    auto& io=ui::GetIO();
    io.DeltaTime=.016f;
    app.scale=1;
    const string newText="! Notes\nA heron at dawn. 水\n[[Main::A new name]]";
    auto copies=[&] {
        vector<fs::path> files;
        for(const auto& entry:fs::directory_iterator(app.backupFolder())) {
            require(entry.is_regular_file() && entry.path().extension()==L".meditations","Unexpected backup sidecar");
            files.push_back(entry.path());
        }
        return files;
    };
    auto checkRestored=[&] {
        require(app.subwikis.size()==3 && app.subwikis[1].name=="Empty" &&
            app.library.subwiki(app.subwikis[1].id).all().empty(),"Missing empty subwiki or changed order");
        require(app.currentWiki==2 && app.subwikis[2].name=="Wetlands" && app.view==View::Read &&
            app.id=="sketch" && app.find("sketch") && app.find("sketch")->body==newText &&
            app.db().history("sketch").size()==2,"Active tab, current editor text or history not restored");
        auto original=app.library.get("sketch");
        require(original && original->title=="A new name" && original->aliases==Strings{"First name"} &&
            original->favorite && original->fields.at("Zone")=="B" && original->tags==Strings{"TableOfContents"} &&
            original->tiddlyFields.at("due")=="2030" && app.library.history("sketch").size()==2 &&
            app.library.contentsOrder()==Strings{"sketch"} && app.library.get("removed")->deleted,
            "Lost page metadata, order or trash in the other subwiki");
        require(app.appearance==Appearance::Light && app.caret.pixels==4 && !app.caret.blink &&
            app.discovery.saved.size()==1 && app.discovery.saved[0].name=="Wildlife" &&
            app.db().setting(foldSetting("sketch"))=="kept" && app.linkState("Main::A new name")==App::LinkState::Found,
            "Preferences, saved searches or cross-wiki links were not restored");
    };
    if(reopeningBackup) {
        app.scale=1.25f;
        io.DisplaySize={910,660};
        if(n==4) {
            checkRestored();
            auto draft=app.library.recover();
            require(draft && draft->body=="Field notes from an inactive wiki","An inactive draft was lost");
            log("PASS restored full library after restart, including active tabs and an inactive recovery draft.");
            app.go(View::Settings);
            app.sheetScroll=617;app.top=true;
        }
        if(n==8)dashboardCapture="backup-small";
        if(n==9)app.chooseRestore(copies().front());
        if(n==13)dashboardCapture="backup-small-confirm";
        if(n==14 || n==15)io.AddKeyEvent(ImGuiKey_Escape,n==14);
        if(n==17)closeRequested=true;
        return;
    }
    auto click=[&](int tick,float x,float y) {
        if(n<tick-1 || n>tick+1)return;
        io.AddMousePosEvent(x,y);
        if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
    };
    auto fails=[&](auto action,const char* message) {
        bool rejected=false;
        try {action();}catch(const std::exception&){rejected=true;}
        require(rejected,message);
    };
    if(n==1) {
        io.AddFocusEvent(true);
        app.setAppearance(Appearance::Light);app.setCaret({false,800,4});
        Page p{"sketch","First name","From a different subwiki."};
        p.tags={"TableOfContents"};p.fields={{"Zone","B"}};p.favorite=true;p.tiddlyFields={{"due","2030"}};
        p=app.db().save(p);p.title="A new name";app.db().save(p);
        app.db().setContentsOrder({"sketch"});
        Page trash{"removed","Discarded","In the bin"};trash.deleted=true;app.db().save(trash);
        app.saveSubwiki("Empty",false);
        app.saveSubwiki("Wetlands",false);
        app.library.checkpoint({"draft","Recovered","Field notes from an inactive wiki"});
        app.db().save({"sketch","Bird hide","Old notes"});
        app.db().setting(foldSetting("sketch"),"kept");
        app.storeSearches({{"Wildlife",{}}});
        app.reload(true);
        app.edit("sketch");
    }
    if(n==2) {app.editPage.body=newText;app.checkpoint();}
    click(4,88,app.height-138);
    if(n==7) {
        auto files=copies();
        require(files.size()==1 && !app.dirty && app.view==View::Edit,"Quick backup did not flush and stay in the editor");
        originalBackup=Database::inspectBackup(files.front());
        require(originalBackup.wikis==3 && originalBackup.revisions>=5 && originalBackup.pages>=3,"Bad backup counts");
        app.quickBackup();
        require(copies().size()==2 && Database::inspectBackup(originalBackup.file).checksum==originalBackup.checksum,
                "Another quick backup replaced the first file");
        app.editPage.body="Work after the snapshot";app.checkpoint();app.flush();
        app.saveSubwiki("Later addition",false);
        app.db().save({"later","Later","Keep me in the safety copy"});
        app.reload(true);
        app.setAppearance(Appearance::Dark);app.setCaret({true,1200,1});
        app.go(View::Settings);
        app.sheetScroll=480;app.top=true;
        app.toastEnd=0;
    }
    if(n==10)dashboardCapture="backup-settings";
    if(n==12) {
        auto bytes=readFile(originalBackup.file);
        auto damaged=home()/L"partial.meditations";
        writeFile(damaged,bytes.substr(0,bytes.size()/2));
        fails([&]{app.chooseRestore(damaged);},"Truncated file reached restore confirmation");
        auto changed=originalBackup;
        changed.file=home()/L"modified.meditations";
        bytes.at(bytes.find("heron"))='x';
        writeFile(changed.file,bytes);
        fails([&]{app.chooseRestore(changed.file);},"Checksum mismatch accepted");
        fails([&]{app.library.restoreLibrary(changed);},"Mid-restore damage did not roll back");
        require(!app.pendingRestore && app.db().get("later") && copies().size()==2,"Failed restore changed the library");
        auto single=home()/L"one.json";
        writeFile(single,app.db().backup());
        fails([&]{app.chooseRestore(single);},"Accepted a single-subwiki backup as a full library");
        auto savedFolder=app.folder;
        app.folder=single/L"Data";
        fails([&]{app.restoreBackup(originalBackup);},"Restored without a safety backup");
        app.folder=savedFolder;
        require(app.db().get("later").has_value(),"Failed safety backup did not preserve local data");
        Database old(home()/L"incomplete",{});
        auto legacy=uuid();
        old.addSubwiki({legacy,"Unavailable"});old.setting("legacy:"+legacy,"1");
        fails([&]{old.backupLibrary(home()/L"partial-copies");},"Backup omitted an unavailable legacy subwiki");
        auto portable=home()/L"水 - Saved copy.meditations";
        fs::copy_file(originalBackup.file,portable);
        originalBackup.file=portable;
        app.chooseRestore(portable);
    }
    if(n==15)dashboardCapture="backup-confirm";
    if(n==16 || n==17)io.AddKeyEvent(ImGuiKey_Escape,n==16);
    if(n==19) {
        require(!app.pendingRestore && copies().size()==2 && app.subwikis.size()==4 && app.db().get("later"),
            "Cancel changed the library");
        app.chooseRestore(originalBackup.file);
    }
    click(23,app.width*.5f+150,app.height*.5f+117);
    if(n==27) {
        checkRestored();
        require(!app.pendingRestore && copies().size()==3,"Missing recovery file after restore");
        fs::path recovery;
        for(auto& path:copies())if(path.filename().wstring().starts_with(L"Meditations-before-restore-"))recovery=path;
        Database saved(home()/L"previous",{});
        saved.restoreLibrary(Database::inspectBackup(recovery));
        auto all=saved.subwikis();
        require(all.size()==4 && saved.subwiki(all[3].id).get("later") &&
            saved.subwiki(all[2].id).get("sketch")->body=="Work after the snapshot",
            "Safety copy did not contain the pre-restore library");
        log("PASS sidebar quick backup, independent full snapshots, corruption rollback, cancel, restore, safety copy and legacy guard.");
        closeRequested=true;
    }
}
