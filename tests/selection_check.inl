// Included in NativeCheck. Select through the rendered page, then paste the
// result into an ordinary editor using the same private clipboard.
void selectionInput(App& app) {
    auto& io=ui::GetIO();
    io.DeltaTime=.016f;
    app.scale=1;
    static const string body="! Morning notes\nCafé **green** [[river bank|Destination]] east.\n"
        "Small 🦆 here\n\n- First\n2. Second\n! Later\nHidden under the fold.";
    if(n==1) {
        useTestClipboard();
        io.AddFocusEvent(true);
        app.theme(false);
        app.saveSubwiki("Selection",false);
        app.db().save({"text","Walking",body});
        app.db().save({"link","Destination","End of the walk."});
        app.reload();app.go(View::Read,"text");
    }
    if(n<4)return;
    auto ctrl=[&](int tick,ImGuiKey key) {
        if(n==tick || n==tick+1) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
            io.AddKeyEvent(key,n==tick);
        }
    };
    auto drag=[&](int tick,float x,float y,float x2,float y2) {
        if(n<tick-1 || n>tick+3)return;
        bool start=n<=tick;
        io.AddMousePosEvent((start?x:x2)*app.scale,(start?y:y2)*app.scale);
        if(n==tick || n==tick+3)io.AddMouseButtonEvent(0,n==tick);
    };
    if(n<=53) {
        auto r=app.folds.sections.at(0).label;
        float x=r.x,y=r.y+r.h+19;
        float link=x+app.measure(app.f.sans,21,"Café  ")+app.measure(app.f.bold,21,"green");
        float duck=x+app.measure(app.f.sans,21,"Small 🦆");
        drag(5,x+app.measure(app.f.sans,21,"Café "),y,duck,y+31);
        if(n==9)dashboardCapture="selection";
        ctrl(10,ImGuiKey_C);
        if(n==13)require(clipboard=="green river bank east.\nSmall 🦆","Multiline drag included markup or split Unicode");
        drag(14,link+app.measure(app.f.bold,21,"river bank")-1,y,link+1,y);
        chooseTextCommand(18,link+8,y,0);
        if(n==21)dashboardCapture="reader-menu";
        if(n==24)require(app.id=="text" && clipboard=="river bank","A backward drag on a link navigated or the menu lost the label");
        drag(25,x+1,r.y+20,x+app.measure(app.f.serif,35,"Morning"),r.y+20);
        ctrl(29,ImGuiKey_Insert);
        if(n==31)require(!app.folds.sections[0].collapsed && clipboard=="Morning","Selecting a heading folded it or Ctrl+Insert missed");
        auto other=app.folds.sections.at(1).label;
        drag(32,x+30,other.y+12,x+30,other.y+12);
        ctrl(37,ImGuiKey_A);
        ctrl(40,ImGuiKey_C);
        if(n==42) {
            require(clipboard=="Walking\n\nMorning notes\nCafé green river bank east.\nSmall 🦆 here\n\n• First\n2. Second\nLater",
                "Select all included hidden text, metadata or markup, or lost the title or list");
            require(app.db().history("text").size()==1 && !app.dirty,"Reader selection changed page history");
        }
        if(n==43 || n==44)io.AddKeyEvent(ImGuiKey_Escape,n==43);
        if(n==45) {
            require(app.selection.selected().empty(),"Escape retained a selection");
            clipboard="unchanged";
        }
        ctrl(46,ImGuiKey_C);
        if(n==49)require(clipboard=="unchanged","Copy with no selection replaced the clipboard");
        drag(50,link+8,y,link+8,y);
    }
    if(n==55) {
        require(app.id=="link","Selecting text disabled ordinary links");
        app.edit("text");app.preview=true;
    }
    if(n>=57 && n<=68) {
        auto r=app.folds.sections.at(0).label;
        float y=r.y+r.h+18;
        drag(59,r.x+1,y,r.x+app.measure(app.f.sans,21,"Café"),y);
        ctrl(64,ImGuiKey_C);
        if(n==67) {
            require(clipboard=="Café","Preview did not copy visible text");
            app.edit({},"Excerpt");
        }
    }
    ctrl(72,ImGuiKey_V);
    if(n==75) {
        require(app.editPage.body=="Café","Could not paste preview selection into a new page");
        string lines="! Start\n";
        for(int i=0;i<90;++i)lines+="Line "+std::to_string(i)+" with a very long passage that will wrap across the narrow page.\n";
        app.db().save({"long","A long walk",lines});app.reload();app.go(View::Read,"long");
    }
    if(n>=76 && n<=111) {
        app.scale=1.25f;io.DisplaySize={950,805};app.theme(true);
        if(n>=78 && n<=100) {
            auto r=app.folds.sections.at(0).label;
            io.AddMousePosEvent((r.x+1)*app.scale,n<80?(r.y+r.h+17)*app.scale:io.DisplaySize.y-1);
            if(n==79 || n==100)io.AddMouseButtonEvent(0,n==79);
        }
        if(n==101)dashboardCapture="selection-dark";
        ctrl(102,ImGuiKey_C);
        if(n==105) {
            require(app.sheetScroll>30 && clipboard.starts_with("Line 0 with a very long passage that will wrap across the narrow page.\nLine 1"),
                "Selection failed to scroll or inserted soft wraps into copied text");
            app.go(View::Read,"link");
            clipboard="unchanged";
        }
        ctrl(108,ImGuiKey_C);
        if(n==111) {
            require(clipboard=="unchanged","Selection leaked to another page");
            app.go(View::History,"text");
            app.pick=0;
            app.go(View::Revision);
        }
    }
    ctrl(115,ImGuiKey_A);
    ctrl(118,ImGuiKey_C);
    if(n==121) {
        require(clipboard.starts_with("Walking\n\nMorning notes\nCafé") && clipboard.ends_with("Hidden under the fold."),
            "A full revision did not copy all of its rendered text");
        app.go(View::Read,"text");
    }
    ctrl(125,ImGuiKey_F);
    if(n==129)io.AddInputCharactersUTF8("Morning");
    ctrl(132,ImGuiKey_A);
    ctrl(135,ImGuiKey_C);
    if(n==138)require(clipboard=="Morning","Article intercepted the find box's clipboard shortcuts");
    if(n>=138 && n<=142) {
        auto r=app.folds.sections.at(0).label;
        drag(139,r.x+1,r.y+r.h+19,r.x+app.measure(app.f.sans,21,"Café"),r.y+r.h+19);
    }
    ctrl(144,ImGuiKey_C);
    if(n==147) {
        require(clipboard=="Café","The find box retained focus after selecting article text");
        log("PASS rendered selection, links, headings, folding, preview paste, UTF-8, scrolling at 125% DPI, navigation, revisions and find focus.");
        closeRequested=true;
    }
}
