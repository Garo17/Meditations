// Included by reader.cpp. Both the article and the fields use the same menu.
ImGuiKey Ui::textMenu(ImGuiID id,bool editable,bool hasSelection,bool hasText) {
    if(!ui::IsPopupOpen(id,0))return ImGuiKey_None;
    ui::PushFont(f.sans,17*scale);
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding,pt(14,12));
    ui::PushStyleVar(ImGuiStyleVar_ItemSpacing,pt(14,12));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,8*scale);
    ui::PushStyleColor(ImGuiCol_HeaderHovered,c.hover);
    ui::PushStyleColor(ImGuiCol_HeaderActive,c.active);
    ImGuiKey action=ImGuiKey_None;
    if(ui::BeginPopupEx(id,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoSavedSettings)) {
        if(editable && ui::MenuItem("Cut","Ctrl+X",false,hasSelection))action=ImGuiKey_X;
        if(ui::MenuItem("Copy","Ctrl+C",false,hasSelection))action=ImGuiKey_C;
        if(editable && ui::MenuItem("Paste","Ctrl+V"))action=ImGuiKey_V;
        if(ui::MenuItem("Select all","Ctrl+A",false,hasText))action=ImGuiKey_A;
        ui::EndPopup();
    }
    ui::PopStyleColor(2);
    ui::PopStyleVar(3);
    ui::PopFont();
    return action;
}

// Measure in device pixels and snap to a whole UTF-8 character.
static size_t textOffset(ImFont* face,float size,string_view value,float x) {
    const char* at=value.data();
    const char* end=at+value.size();
    while(at<end) {
        unsigned ch;
        int bytes=ImTextCharFromUtf8(&ch,at,end);
        float advance=face->CalcTextSizeA(size,FLT_MAX,0,at,at+bytes).x;
        if(x<advance*.5f)break;
        x-=advance;
        at+=bytes;
    }
    return at-value.data();
}

void Ui::inputMenu(ImGuiID id,string_view value,bool multiline) {
    if(ui::IsMouseReleased(ImGuiMouseButton_Right) && ui::IsItemHovered()) {
        auto state=ui::GetInputTextState(id);
        textCommand={id};
        if(ui::IsItemActive() && state && state->HasSelection()) {
            textCommand.first=std::min(state->GetSelectionStart(),state->GetSelectionEnd());
            textCommand.last=std::max(state->GetSelectionStart(),state->GetSelectionEnd());
        } else {
            // With no selection, paste where the user right-clicked.
            auto origin=ui::GetItemRectMin(),mouse=ui::GetMousePos();
            float xpos=mouse.x-origin.x+(state?state->Scroll.x:0);
            auto face=ui::GetFont();
            float size=ui::GetFontSize();
            const char* line=value.data();
            const char* end=line+value.size();
            if(multiline && !value.empty()) {
                auto& children=ui::GetCurrentWindow()->DC.ChildWindows;
                float scroll=children.empty()?0:children.back()->Scroll.y;
                float wrap=ui::GetItemRectSize().x-ui::GetStyle().ScrollbarSize;
                int row=int((mouse.y-origin.y+scroll)/size);
                while(line<end) {
                    auto stop=ImFontCalcWordWrapPositionEx(face,size,line,end,wrap,ImDrawTextFlags_WrapKeepBlanks);
                    if(row--<=0) {end=stop;break;}
                    line=stop+(stop<end && *stop=='\n');
                }
            }
            int pos=int(line-value.data()+textOffset(face,size,{line,end},xpos));
            textCommand.first=textCommand.last=pos;
        }
        ui::OpenPopupEx(id);
    }
    if(textCommand.target!=id)return;
    auto action=textMenu(id,true,textCommand.first!=textCommand.last,!value.empty());
    if(action==ImGuiKey_None)return;
    textCommand.action=action;
    textCommand.frame=ui::GetFrameCount()+1;
    ui::ActivateItemByID(id);
    ui::GetCurrentContext()->NavNextActivateFlags=ImGuiActivateFlags_PreferInput|ImGuiActivateFlags_TryToPreserveState;
}

// Apply through the input callback so undo, autosave and selection all see
// one edit. Only the field that opened the menu can consume the command.
bool Ui::applyTextCommand(ImGuiInputTextCallbackData& d) {
    if(textCommand.frame!=ui::GetFrameCount() || textCommand.target!=ui::GetActiveID())return false;
    auto [id,first,last,frame,action]=textCommand;
    textCommand={};
    auto boundary=[&](int pos){return pos<=d.BufTextLen && (d.Buf[pos]&0xc0)!=0x80;};
    if(!boundary(first) || !boundary(last))return false;
    d.SelectionStart=first;
    d.SelectionEnd=d.CursorPos=last;
    if(action==ImGuiKey_A) {
        d.SelectAll();
        d.CursorPos=d.BufTextLen;
    } else if(action==ImGuiKey_C || action==ImGuiKey_X) {
        copyFailed=false;
        ui::SetClipboardText(string(d.Buf+first,last-first).c_str());
        if(action==ImGuiKey_X && !copyFailed)d.DeleteChars(first,last-first);
    } else if(action==ImGuiKey_V) {
        auto text=ui::GetClipboardText();
        if(!text)return true;
        string insert;
        for(unsigned char ch:string_view(text)) {
            if(ch=='\n')insert+=(d.Flags&ImGuiInputTextFlags_Multiline)?'\n':' ';
            else if(ch>=32 || (ch=='\t' && (d.Flags&ImGuiInputTextFlags_AllowTabInput)))insert+=ch;
        }
        if(!insert.empty()) {
            d.DeleteChars(first,last-first);
            d.InsertChars(first,insert.c_str());
        }
    }
    return true;
}
