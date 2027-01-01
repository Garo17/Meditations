// Included by reader.cpp in namespace wiki.
void ArticleFind::collect(string_view word,bool spaced) {
    size_t at=word.data()-origin;
    if(spaced && !visible.empty() && visible.back()!='\n') {
        visible+=' ';
        offsets.push_back((uint32_t)(at-1));
    }
    visible+=word;
    for(size_t i=0;i<word.size();++i)offsets.push_back((uint32_t)(at+i));
}

void ArticleFind::search() {
    matches.clear();
    auto needle=syntax::strip(term);
    if(!needle.empty()) {
        matches=wiki::matches(visible,needle,false);
        for(auto& [a,b]:matches) {
            a=offsets[a];
            b=size_t(offsets[b-1])+1;
        }
    }
    index=0;
    jump=!matches.empty();
}

void ArticleFind::move(bool back) {
    if(matches.empty())return;
    index=(index+(back?matches.size()-1:1))%matches.size();
    jump=true;
}

void ArticleFind::close(App& app) {
    std::optional<Range> chosen;
    if(app.view==View::Edit && !app.preview) {
        // A visible phrase can straddle hidden markup. Position the caret at
        // the start in that case so typing can't replace a hidden link target.
        if(!matches.empty() && body==app.reading.text && app.reading.source==app.editPage.body) {
            bool embedded=false;
            auto start=app.reading.sourceAt(matches[index].first,&embedded);
            auto length=matches[index].second-matches[index].first;
            chosen=Range{start,start+(embedded?0:length)};
            if(chosen->second-chosen->first!=syntax::strip(term).size())chosen->second=chosen->first;
        } else app.restoreCaret=app.bodyCaret;
        app.sheetScroll=0;app.top=true;app.focusEditor=true;
    }
    *this={};
    selection=chosen;
}

void App::findSelection(ImGuiInputTextCallbackData& data) {
    if(!articleFind.selection)return;
    auto [a,b]=*articleFind.selection;
    articleFind.selection.reset();
    if(b>size_t(data.BufTextLen))return;
    data.SelectionStart=int(a);
    data.SelectionEnd=data.CursorPos=int(b);
}

bool App::findShortcut() {
    if(tabs.empty() || !query.empty() || (view!=View::Read && view!=View::Edit))return false;
    auto& search=articleFind;
    const auto& io=ui::GetIO();
    auto press=[](ImGuiKey k){return ui::IsKeyPressed(k,ImGuiInputFlags_None,ui::GetActiveID());};
    if(io.KeyCtrl && !io.KeyShift && press(ImGuiKey_F)) {
        if(!search.open) {
            search={};
            auto reading=selection.selected();
            if(!reading.empty() && reading.size()<256 && reading.find_first_of("\r\n")==reading.npos)
                search.term=reading;
            else if(view==View::Edit && !preview && ui::GetActiveID()==bodyInput) {
                if(auto state=ui::GetInputTextState(bodyInput);state && state->HasSelection()) {
                    int a=state->GetSelectionStart(),b=state->GetSelectionEnd();
                    if(a>b)std::swap(a,b);
                    if(a>=0 && b-a<256 && b<=int(editPage.body.size()) &&
                       editPage.body.find_first_of("\n\r",a)>=size_t(b))search.term=editPage.body.substr(a,b-a);
                }
            }
        } else if(auto state=ui::GetInputTextState(ui::GetID("##article-find"))) {
            state->SelectAll();
        }
        search.open=search.focus=true;
        focusEditor=focusSearch=false;
        completion={};
        return true;
    }
    if(!search.open)return false;
    if(press(ImGuiKey_Escape)) {
        search.close(*this);
        return true;
    }
    bool focused=ui::GetActiveID()==ui::GetID("##article-find");
    if(press(ImGuiKey_F3) || (focused && (press(ImGuiKey_Enter) || press(ImGuiKey_KeypadEnter)))) {
        search.move(io.KeyShift);
        return true;
    }
    // Formatting shortcuts must never apply to a hidden editor selection.
    return io.KeyCtrl && (press(ImGuiKey_B) || press(ImGuiKey_I));
}

void App::findBar() {
    auto& search=articleFind;
    if(!search.open)return;
    if(!query.empty() || (view!=View::Read && view!=View::Edit)) {search={};return;}
    float y=bar+8,room=width-left;
    float w=std::min(room-36,725.f),x=left+(room-w)*.5f;
    Rect input{x,y,w-121,36};
    search.box={input.x,input.y,input.w,input.h};
    box(input,c.surface,7,c.line);
    glyph(G::Search,x+11,y+9,18,c.muted);
    auto& io=ui::GetIO();
    bool keep=io.ConfigInputTextEnterKeepActive;
    io.ConfigInputTextEnterKeepActive=true;
    float countWidth=search.term.empty()?0:std::min(105.f,input.w*.37f);
    bool changed=field("##article-find",{x+38,y,input.w-48-countWidth,36},search.term,
                       "Find in article…",f.sans,17,search.focus,ImGuiInputTextFlags_AutoSelectAll);
    io.ConfigInputTextEnterKeepActive=keep;
    search.focus=false;
    if(changed)search.search();
    if(!search.term.empty()) {
        string count=search.matches.empty()?"No matches":
            std::to_string(search.index+1)+" of "+std::to_string(search.matches.size());
        float cw=std::min(countWidth,measure(f.sans,15,count));
        text(x+input.w-cw-12,y+10,f.sans,15,search.matches.empty()?c.danger:c.muted,count,cw);
    }
    if(button({x+w-114,y,35,36},G::ArrowLeft,{},false,"Previous match (Shift+Enter)")) {
        search.move(true);search.focus=true;
    }
    if(button({x+w-77,y,35,36},G::ArrowRight,{},false,"Next match (Enter)")) {
        search.move(false);search.focus=true;
    }
    if(button({x+w-35,y,35,36},G::X,{},false,"Close find (Esc)"))search.close(*this);
    bar+=52;
    line(left,bar-1,width,bar-1,c.line);
}
