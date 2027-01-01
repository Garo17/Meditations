// Exercise the actual inputs, then reopen the same disposable library.
void notepadInput(App& app) {
    auto& io=ui::GetIO();
    io.DeltaTime=.016f;
    app.scale=1;
    auto& pad=app.pad;
    auto click=[&](int tick,float x,float y) {
        if(n<tick-1 || n>tick+1)return;
        io.AddMousePosEvent(x,y);
        if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
    };
    auto stroke=[&](int tick,ImGuiKey key,bool ctrl=false,bool shift=false) {
        if(n!=tick && n!=tick+1)return;
        if(ctrl)io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
        if(shift)io.AddKeyEvent(ImGuiMod_Shift,n==tick);
        io.AddKeyEvent(key,n==tick);
    };
    if(n==1)io.AddFocusEvent(true);
    const string first="Café by the river",second="Bring the map";
    if(mode.find("--notepad-reopen")!=string::npos) {
        io.DisplaySize={720,510};
        if(n==1) {
            require(pad.open && pad.notes.size()==2 && pad.current==1,"Notepad tab selection lost across restart");
            require(pad.notes[0].body==first && pad.notes[1].title=="Weekend","Note text or title lost across restart");
            require(pad.notes[1].body==second+"\nWater 水!",("Unexpected final text: "+pad.notes[1].body).c_str());
            app.setAppearance(Appearance::Dark);
            originalBackup=app.library.backupLibrary(app.backupFolder());
        }
        if(n==4) {
            for(int i=0;i<9;++i)app.selectNote(pad.notes.size());
        }
        if(n==7) {
            require(app.firstNote>0 && pad.current==10,"Active note fell outside the overflow strip");
            dashboardCapture="notepad-small";
        }
        click(9,app.width-38,82);
        click(13,app.width-184,130);
        if(n==17) {
            require(pad.current==0,"Overflow menu did not switch to the first note");
            app.selectNote(10);
        }
        click(20,app.width-58,148);
        if(n==24) {
            require(app.library.loadNotepad().notes.size()==10,"Empty tab deletion was not persisted");
            app.toggleNotepad();
            app.restoreBackup(originalBackup);
            require(pad.open && pad.notes.size()==2 && pad.current==1 && pad.notes[0].body==first &&
                pad.notes[1].body==second+"\nWater 水!","Restoring the full library lost the notepad");
        }
        if(n==27) {
            log("PASS notepad across restart, immediate close, overflow, deletion and full restore.");
            closeRequested=true;
        }
        return;
    }
    if(n==1) {
        app.setAppearance(Appearance::Light);
        app.go(View::All);
        require(!pad.open && pad.notes.size()==1,"Expected one empty initial note");
    }
    if(n==2)dashboardCapture="notepad-sidebar";
    click(4,80,app.height-175);
    if(n==9) {
        require(pad.open,"Sidebar did not open the notepad");
        io.AddInputCharactersUTF8(first.c_str());
    }
    if(n==11)require(app.library.loadNotepad().notes[0].body==first,"First note did not autosave while typing");
    click(12,app.width-80,30);
    click(16,app.width/2,175);
    if(n==19)io.AddInputCharactersUTF8("Weekend");
    stroke(21,ImGuiKey_Enter);
    if(n==24)io.AddInputCharactersUTF8(second.c_str());
    stroke(26,ImGuiKey_Enter);
    if(n==29)io.AddInputCharactersUTF8("Water 水");
    if(n==31) {
        require(pad.current==1 && pad.notes.size()==2,"New note failed");
        require(pad.notes[1].title=="Weekend","Note title failed");
        require(pad.notes[1].body==second+"\nWater 水","Multiline editing failed");
        dashboardCapture="notepad";
    }
    stroke(32,ImGuiKey_Tab,true);
    if(n==35)require(pad.current==0 && pad.notes[0].body==first,"Ctrl+Tab mixed note contents");
    stroke(36,ImGuiKey_T,true);
    if(n==39)require(pad.current==2 && pad.notes.size()==3,"Ctrl+T missed the notepad");
    click(40,app.width/2+452,175);
    if(n==43)require(pad.current==1 && pad.notes.size()==2,"Delete did not select the adjacent note");
    stroke(44,ImGuiKey_Escape);
    if(n==47) {
        require(!pad.open && app.view==View::All && app.db().backup().find(second)==string::npos,
            "Escape lost the wiki context or single-wiki export included notes");
        app.saveSubwiki("Other",false);
        app.side=false;
    }
    stroke(49,ImGuiKey_N,true,true);
    if(n==54) {
        require(pad.open && pad.current==1 && pad.notes[1].body==second+"\nWater 水" &&
            app.pages.empty() && app.db().history().empty(),"Notepad was scoped to a wiki or created pages");
        io.AddInputCharactersUTF8("!");
        closeRequested=true;
    }
}
