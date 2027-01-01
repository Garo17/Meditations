// Included by app.cpp. The notepad overlays the current workspace without
// adding a location to any subwiki's navigation history.
void App::saveNotes() {
    if(!padDirty)return;
    library.saveNotepad(pad,bodyChanged,removedNote);
    padDirty=bodyChanged=false;
    removedNote.clear();
    error.clear();
}

void App::toggleNotepad() {
    if(pad.notes.empty())throw std::runtime_error("Could not read the saved notepad.");
    flush();
    ui::ClearActiveID();
    if(!pad.open) {
        saveTabs();
        selection={};
    } else if(view==View::Edit && query.empty()) {
        focusEditor=true;
        restoreCaret=bodyCaret;
    }
    pad.open=!pad.open;
    focusNote=pad.open;
    updateCaption();
    padDirty=true;
    saveNotes();
}

void App::selectNote(size_t index) {
    saveNotes();
    if(index==pad.notes.size())pad.notes.emplace_back();
    pad.current=index;
    focusNote=padDirty=true;
    saveNotes();
}

static string noteLabel(const Notepad::Note& item,size_t index) {
    auto title=trim(item.title);
    if(!title.empty())return title;
    auto start=item.body.find_first_not_of(" \t\r\n");
    if(start==string::npos)return "Note "+std::to_string(index+1);
    auto line=string_view(item.body).substr(start);
    return string(line.substr(0,line.find_first_of("\r\n")));
}

void App::deleteNote() {
    saveNotes();
    auto& item=pad.notes[pad.current];
    if(!item.title.empty() || !item.body.empty()) {
        auto label=fit(f.sans,17,noteLabel(item,pad.current),350);
        if(!confirm(wide("Permanently delete “"+label+"”?\n\nThis note won’t go to the wiki Trash.").c_str()))return;
    }
    removedNote=item.id;
    pad.notes.erase(pad.notes.begin()+pad.current);
    if(pad.notes.empty())pad.notes.emplace_back();
    pad.current=std::min(pad.current,pad.notes.size()-1);
    focusNote=padDirty=true;
    saveNotes();
}

void App::notepad() {
    ui::PushID("notepad");
    auto& io=ui::GetIO();
    size_t total=pad.notes.size();
    auto add=[this,total]{selectNote(total);};
    auto leave=[this]{toggleNotepad();};
    if(!menu) {
        auto press=[](ImGuiKey key){return ui::IsKeyPressed(key,false);};
        if(press(ImGuiKey_Escape)) {
            // Don't let InputText revert the entire autosaved editing session.
            ui::ClearActiveID();
            next=leave;
        } else if(io.KeyCtrl) {
            if(press(ImGuiKey_W) || (io.KeyShift && press(ImGuiKey_N)))next=leave;
            else if(press(ImGuiKey_T) || press(ImGuiKey_N))next=add;
            else if(press(ImGuiKey_Tab) && total>1)
                next=[this,total,back=io.KeyShift]{selectNote((pad.current+(back?total-1:1))%total);};
        }
    }
    if(button({16,12,148,36},G::ArrowLeft,"Back to wiki",false,"Back to wiki (Esc)"))next=leave;
    line(178,18,178,42,c.line);
    glyph(G::Pencil,199,20,20,c.accent);
    text(229,17,f.bold,22,c.ink,"Notepad");
    bool saved=!padDirty;
    glyph(saved?G::CheckCircle2:G::Info,width-268,22,16,saved?c.accent:c.danger);
    text(width-244,20,f.sans,16,saved?c.secondary:c.danger,saved?"Saved":"Unsaved");
    if(button({width-160,11,138,38},G::Plus,"New note",true,"New note (Ctrl+T)"))next=add;

    const float space=std::max(1.f,width-40);
    bool overflow=total*148>space;
    float area=std::max(1.f,space-(overflow?44:0));
    size_t count=overflow?std::max<size_t>(1,size_t(area/148)):total;
    firstNote=std::min({firstNote,total-count,pad.current});
    if(pad.current>=firstNote+count)firstNote=pad.current-count+1;
    float span=std::min(232.f,std::floor(area/count));
    box({0,60,width,46},c.side);
    line(0,60,width,60,c.line);
    line(0,105,width,105,c.line);
    for(size_t slot=0;slot<count;++slot) {
        auto i=firstNote+slot;
        float x=20+slot*span;
        bool active=i==pad.current,over;
        auto label=noteLabel(pad.notes[i],i);
        auto tip=fit(f.sans,17,label,420);
        if(hit({x,65,span-4,39},&over,tip.c_str()))next=[this,i]{selectNote(i);};
        if(active || over)box({x,66,span-4,active?40.f:34.f},active?c.paper:c.hover,7);
        if(active) {
            box({x,92,span-4,14},c.paper);
            line(x+6,66,x+span-10,66,c.accent,2);
        }
        text(x+15,74,active?f.bold:f.sans,17,active?c.accent:c.secondary,label,span-34);
    }
    if(overflow) {
        if(button({width-54,66,34,34},G::ChevronDown,{},false,"All notes"))ui::OpenPopup("##notes");
        ui::SetNextWindowPos(pt(width-332,106));
        ui::SetNextWindowSize(pt(312,std::min({height-126,350.f,14+total*36.f})));
        if(ui::BeginPopup("##notes",ImGuiWindowFlags_NoMove)) {
            auto pos=ui::GetWindowPos();
            float x=pos.x/scale+7,y=pos.y/scale+7-ui::GetScrollY()/scale;
            for(size_t i=0;i<total;++i,y+=36) {
                bool over;
                if(hit({x,y,284,36},&over)) {
                    next=[this,i]{selectNote(i);};
                    ui::CloseCurrentPopup();
                }
                if(!ui::IsItemVisible())continue;
                if(over || i==pad.current)box({x,y,284,36},i==pad.current?c.active:c.hover,6);
                text(x+10,y+8,f.sans,17,c.text,noteLabel(pad.notes[i],i),264);
            }
            finish(x,y+6);
            ui::EndPopup();
        }
    }

    auto& item=pad.notes[pad.current];
    ui::PushID(item.id.c_str());
    float w=std::clamp(width-80,1.f,940.f),x=std::round((width-w)*.5f);
    float y=height<650?122:149;
    // Enter deactivates a single-line field, so check ownership before drawing it.
    auto titleId=ui::GetID("##title");
    if(ui::GetActiveID()==titleId && (ui::IsKeyPressed(ImGuiKey_Enter,0,titleId) ||
        ui::IsKeyPressed(ImGuiKey_KeypadEnter,0,titleId)))focusNote=true;
    padDirty|=field("##title",{x,y,w-56,55},item.title,"Untitled note",f.serif,38);
    if(button({x+w-36,y+10,36,36},G::Trash2,{},false,"Delete note"))next=[this]{deleteNote();};
    line(x,y+68,x+w,y+68,c.line);
    y+=90;
    cursor(x,y);
    ui::PushFont(f.sans,24*scale);
    if(focusNote)ui::SetKeyboardFocusHere();
    auto edit=[](ImGuiInputTextCallbackData* data)->int {
        auto& app=*static_cast<App*>(data->UserData);
        auto& pos=app.pad.notes[app.pad.current].caret;
        // Keyboard focus may arrive a frame after SetKeyboardFocusHere.
        if(ui::GetCurrentContext()->ActiveIdIsJustActivated && !ui::IsMouseDown(0))
            data->SelectionStart=data->SelectionEnd=data->CursorPos=pos<0?data->BufTextLen:std::min(pos,data->BufTextLen);
        app.applyTextCommand(*data);
        pos=data->CursorPos;
        return 0;
    };
    bodyChanged|=ui::InputTextMultiline("##text",&item.body,pt(w,std::max(1.f,height-y-34)),
        ImGuiInputTextFlags_WordWrap|ImGuiInputTextFlags_AllowTabInput|ImGuiInputTextFlags_CallbackAlways,edit,this);
    padDirty|=bodyChanged;
    inputCaret();
    inputMenu(ui::GetID("##text"),item.body,true);
    ui::PopFont();
    if(item.body.empty())text(x+4,y,f.sans,22,c.muted,"Start writing…");
    focusNote=false;
    ui::PopID();
    ui::PopID();
}
