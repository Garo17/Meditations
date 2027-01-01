// Included in NativeCheck. Keep both directions off the user's Windows clipboard.
string clipboard;
void useTestClipboard() {
    require(clipboardLines("Café 🦆\nA\r\nB\rC")==L"Café 🦆\r\nA\r\nB\r\nC","Clipboard conversion broke Unicode or CRLF");
    auto& platform=ui::GetPlatformIO();
    platform.Platform_ClipboardUserData=&clipboard;
    platform.Platform_GetClipboardTextFn=[](ImGuiContext* ctx) {
        return static_cast<string*>(ctx->PlatformIO.Platform_ClipboardUserData)->c_str();
    };
    platform.Platform_SetClipboardTextFn=[](ImGuiContext* ctx,const char* text) {
        *static_cast<string*>(ctx->PlatformIO.Platform_ClipboardUserData)=text;
    };
}

void chooseTextCommand(int tick,float x,float y,int row) {
    if(n<tick-1 || n>tick+5)return;
    auto& io=ui::GetIO();
    if(n<=tick+1) {
        io.AddMousePosEvent(x,y);
        if(n>=tick)io.AddMouseButtonEvent(1,n==tick);
    } else if(n>=tick+3) {
        auto& popups=ui::GetCurrentContext()->OpenPopupStack;
        require(!popups.empty() && popups.back().Window,"Text menu did not open");
        auto pos=popups.back().Window->Pos;
        io.AddMousePosEvent(pos.x+32,pos.y+20+29*row);
        if(n>=tick+4)io.AddMouseButtonEvent(0,n==tick+4);
    }
}

void editClipboardInput(App& app) {
    auto& io=ui::GetIO();
    io.DeltaTime=.016f;
    app.scale=1;
    auto ctrl=[&](int tick,ImGuiKey key) {
        if(n==tick || n==tick+1) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
            io.AddKeyEvent(key,n==tick);
        }
    };
    if(n==1) {
        useTestClipboard();
        io.AddFocusEvent(true);
        app.edit({},"Notes");
        clipboard="Café 🌿\r\nSecond line";
    }
    static ImVec2 origin;
    if(n==5) {
        require(ui::GetActiveID()==app.bodyInput,"The editor did not receive focus");
        origin=ui::GetCurrentContext()->PlatformImeData.InputPos;
    }
    ctrl(5,ImGuiKey_V);
    if(n==8)require(app.editPage.body=="Café 🌿\nSecond line","Multiline paste lost Unicode or Windows line breaks");
    // Drag back from beyond the first line's last glyph to its start.
    if(n>=8 && n<=12)io.AddMousePosEvent(origin.x+(n<10?240:2),origin.y+12);
    if(n==9 || n==12)io.AddMouseButtonEvent(0,n==9);
    ctrl(14,ImGuiKey_C);
    if(n==17) {
        require(clipboard=="Café 🌿" && app.editPage.body=="Café 🌿\nSecond line","Drag and copy missed the editor selection");
        clipboard.clear();
    }
    ctrl(17,ImGuiKey_X);
    if(n==20)require(clipboard=="Café 🌿" && app.editPage.body=="\nSecond line","Cut affected text outside the selection");
    ctrl(20,ImGuiKey_V);
    if(n==23)require(app.editPage.body=="Café 🌿\nSecond line","Paste after cut used the wrong insertion point");
    ctrl(23,ImGuiKey_A);
    if(n==26)clipboard="Morning\r\nWalks";
    ctrl(26,ImGuiKey_V);
    if(n==29)require(app.editPage.body=="Morning\nWalks","Paste did not replace the body selection");
    if(n>=30 && n<=32)io.AddMousePosEvent((app.width+app.left)*.5f,app.bar+56);
    if(n==31 || n==32)io.AddMouseButtonEvent(0,n==31);
    ctrl(35,ImGuiKey_A);
    ctrl(38,ImGuiKey_V);
    if(n==41) {
        require(app.editPage.title=="Morning Walks","Single-line paste did not replace the selected title");
        app.flush();
        auto page=app.db().get(app.id);
        require(page && page->body=="Morning\nWalks" && page->title=="Morning Walks","Pasted text did not persist");
        clipboard="A 🌿\r\nB";
    }
    ctrl(42,ImGuiKey_A);
    chooseTextCommand(45,origin.x+24,app.bar+58,2);
    if(n==53)require(app.editPage.title=="A 🌿 B","Right-click paste did not replace title selection");
    chooseTextCommand(54,origin.x+1,origin.y+36,2);
    if(n==57)dashboardCapture="edit-menu";
    if(n==62)require(app.editPage.body=="Morning\nA 🌿\nBWalks","Right-click paste missed its location in an inactive editor");
    ctrl(63,ImGuiKey_Z);
    if(n==66)require(app.editPage.body=="Morning\nWalks","Undo missed menu paste");
    chooseTextCommand(67,origin.x+10,origin.y+10,3);
    chooseTextCommand(76,origin.x+20,origin.y+10,0);
    if(n==84) {
        require(clipboard=="Morning\nWalks" && app.editPage.body.empty(),"Menu Select all or Cut failed");
        log("PASS editor drag, copy, cut, Unicode, Windows line breaks, paste over body and title selections, save, context menus and undo.");
        closeRequested=true;
    }
}
