// Included in NativeCheck for --find. All input goes through the UI.
void findInput(App& app) {
    auto& io=ui::GetIO();
    auto& find=app.articleFind;
    io.DeltaTime=.016f;
    if(n==1) {
        io.AddFocusEvent(true);
        app.saveSubwiki("Find test",false);
        Page page{"map","Walks by the river",
            "! Café **Noir**\nA [[short walk|Café Noir]] leads to the gardens.\n"};
        for(int i=0;i<60;++i)page.body+="Follow the old trail past a small bridge.\n";
        page.body+="🦆 The [[café noir|Old ferry#Times]] is open.\n";
        page.body+="\x60\x60\x60\nCafé noir\n\x60\x60\x60\n";
        app.db().save(page);app.reload();app.go(View::Read,page.id);
    }
    auto stroke=[&](int tick,ImGuiKey name,ImGuiKey mod=ImGuiKey_None) {
        if(n==tick || n==tick+1) {
            if(mod!=ImGuiKey_None)io.AddKeyEvent(mod,n==tick);
            io.AddKeyEvent(name,n==tick);
        }
    };
    stroke(4,ImGuiKey_F,ImGuiMod_Ctrl);
    if(n==8)io.AddInputCharactersUTF8("CAFÉ noir");
    if(n==11) {
        require(find.open && find.index==0 && find.matches.size()==3 && !find.jump,
            "Find missed rendered Unicode, a formatted heading, a link label or code, or counted a hidden link target");
    }
    stroke(12,ImGuiKey_Enter);
    if(n==16)require(find.index==1 && app.sheetScroll>900,"Enter missed a distant match");
    stroke(17,ImGuiKey_Enter,ImGuiMod_Shift);
    if(n==21)require(find.index==0 && app.sheetScroll<500,"Shift+Enter did not return to the first match");
    stroke(22,ImGuiKey_F3,ImGuiMod_Shift);
    if(n==25)require(find.index==2 && app.sheetScroll>900,"Previous match did not wrap to the end");
    stroke(26,ImGuiKey_Escape);
    if(n==29) {
        require(!find.open && app.view==View::Read,"Escape did not close find in place");
        app.edit("map");
    }
    stroke(34,ImGuiKey_F,ImGuiMod_Ctrl);
    if(n==38)io.AddInputCharactersUTF8("is open");
    if(n==42)require(find.open && find.matches.size()==1 && app.sheetScroll>900,"Find missed the editor text");
    stroke(43,ImGuiKey_Escape);
    if(n==49) {
        auto state=ui::GetInputTextState(app.bodyInput);
        auto start=app.editPage.body.find("is open");
        require(!find.open && app.view==View::Edit && state && state->GetSelectionStart()==int(start) &&
            state->GetSelectionEnd()==int(start+7),"Leaving find lost the editor selection");
        require(!app.dirty && app.db().history("map").size()==1,"Find made an edit");
        log("PASS Ctrl+F, formatted and Unicode matches, navigation, wraparound, editor selection and unchanged history.");
        closeRequested=true;
    }
}
