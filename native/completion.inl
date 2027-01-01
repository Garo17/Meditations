// Included inside namespace wiki in app.cpp. The editor remains the sole
// text input. Inserting a completion through its callback gives it normal
// undo, UTF-8 cursor positioning, draft recovery and autosave.
namespace {
constexpr float completionHeader=32,completionRow=32,completionPadding=6;

Strings matchingLinks(App& app,string_view address,string_view draft) {
    size_t wiki=app.currentWiki;
    string prefix;
    address=syntax::strip(address);
    if(auto sep=address.find("::");sep!=address.npos && !address.starts_with('#')) {
        auto name=key(address.substr(0,sep));
        for(size_t i=0;i<app.subwikis.size();++i)if(key(app.subwikis[i].name)==name) {
            wiki=i;
            prefix=app.subwikis[wiki].name+"::";
            address=syntax::strip(address.substr(sep+2));
            break;
        }
    }

    // Preserve recency for equally strong matches, and document order for
    // headings. Prefer the actual title even if an alias matched the query.
    Strings matches[4];
    auto collect=[&](string_view target,string_view value,const Strings& aliases={}) {
        if(target.empty() || target.find_first_of("[]|\n\r")!=target.npos || syntax::web(target))return;
        auto rank=[&](string_view candidate) {
            if(value.empty())return 0;
            auto lower=key(candidate);
            auto pos=lower.find(value);
            if(pos==lower.npos)return 4;
            if(!pos)return lower.size()==value.size()?0:1;
            return string_view(" :-_/").find(lower[pos-1])!=string_view::npos?2:3;
        };
        int score=rank(target);
        for(auto& alias:aliases)if(score>1)score=std::min(score,std::max(1,rank(alias)));
        if(score<4)matches[score].push_back(prefix+string(target));
    };
    // As in linkTarget, literal titles win and a title can itself contain
    // hashes. The final hash may still have an empty search while typing.
    bool sections=false;
    auto hash=address.rfind('#');
    if(hash!=address.npos && !app.linkInfo(wiki,address))for(;;) {
        auto title=syntax::strip(address.substr(0,hash));
        bool here=wiki==app.currentWiki && (title.empty() || key(title)==key(app.editPage.title));
        auto page=(here || title.empty())?nullptr:app.linkPage(wiki,title);
        if(here || page) {
            sections=true;
            if(page)prefix+=page->title;
            else if(!title.empty())prefix+=trim(app.editPage.title);
            prefix+='#';
            auto query=key(address.substr(hash+1));
            std::set<string> seen;
            syntax::Lines lines{here?draft:string_view(page->body)};
            while(lines.next())if(lines.heading) {
                auto heading=syntax::headingName(lines.text);
                if(seen.insert(key(heading)).second)collect(heading,query);
            }
            break;
        }
        if(!hash || (hash=address.rfind('#',hash-1))==address.npos)break;
    }
    if(!sections) {
        auto query=key(address);
        for(auto& p:app.linkTitles(wiki))if(!p.deleted)collect(p.title,query,p.aliases);
    }
    auto& result=matches[0];
    for(int i=1;i<4;++i)for(auto& target:matches[i])result.push_back(std::move(target));
    return std::move(result);
}

int completionHit(const App& app) {
    auto& c=app.completion;
    auto r=c.bounds;
    auto mouse=ui::GetIO().MousePos;
    float x=mouse.x/app.scale-r.x,y=mouse.y/app.scale-r.y;
    if(x<0 || x>=r.w || y<completionHeader || y>=r.h-completionPadding)return -1;
    int i=c.first+int((y-completionHeader)/completionRow);
    return i<(int)c.options.size()?i:-1;
}

void completionKeys(App& app) {
    auto& c=app.completion;
    if(!c.input)return;
    if(c.input!=ui::GetActiveID() || c.input!=ui::GetID("##body") || app.menu ||
       app.format.active || c.frame+1!=ui::GetFrameCount()) {c={};return;}
    if(c.dismiss)return;
    if(ui::IsMouseClicked(0)) {
        int row=completionHit(app);
        if(row<0)c={};
        else {c.pick=row;c.accept=true;}
        return;
    }
    if(ui::GetIO().KeyMods)return;
    // Claim these before the multiline editor can insert a newline, indent
    // or revert the whole edit on Escape. Leave modified shortcuts alone.
    auto take=[](ImGuiKey k) {
        if(!ui::IsKeyPressed(k,false))return false;
        ui::SetKeyOwner(k,ImGuiKeyOwner_Any,ImGuiInputFlags_LockUntilRelease);
        return true;
    };
    if(take(ImGuiKey_Escape)) {c.dismiss=true;c.bounds={};c.options.clear();}
    else if(!c.options.empty() && (take(ImGuiKey_Enter)||take(ImGuiKey_KeypadEnter)||take(ImGuiKey_Tab)))
        c.accept=true;
}

void completeLink(App& app,ImGuiInputTextCallbackData& d) {
    auto& c=app.completion;
    bool edited=d.EventFlag==ImGuiInputTextFlags_CallbackEdit;
    string_view body(d.Buf,d.BufTextLen);
    if(c.input && !edited && !c.dismiss && !c.options.empty()) {
        if(c.accept) {
            auto right=body.substr(c.end);
            auto close=right.find_first_of(c.embed?"{}\n":"[]|\n");
            string_view closing=c.embed?"}}":"]]";
            int end=c.end;
            if(close!=right.npos && right.substr(close).starts_with(closing))end+=int(close)+2;
            else if(right.starts_with(closing.front()))++end;
            auto text=c.options[c.pick]+string(closing);
            d.DeleteChars(c.begin,end-c.begin);
            d.InsertChars(c.begin,text.c_str());
            d.SelectionStart=d.SelectionEnd=d.CursorPos=c.begin+(int)text.size();
            c={};
            return;
        }
        if(!ui::GetIO().KeyMods) {
            // Multiline inputs own arrow keys. Restore the pre-navigation
            // insertion point inside the callback so only the menu moves.
            int step=int(ui::IsKeyPressed(ImGuiKey_DownArrow))-int(ui::IsKeyPressed(ImGuiKey_UpArrow));
            if(step) {
                int count=(int)c.options.size();
                c.pick=(c.pick+step+count)%count;
                d.SelectionStart=d.SelectionEnd=d.CursorPos=c.end;
            }
        }
    }
    if(!edited) {
        if(c.input && !d.HasSelection() && d.CursorPos==c.end)c.frame=ui::GetFrameCount();
        else c={};
        return;
    }
    auto left=body.substr(0,d.CursorPos);
    auto open=left.find_last_of("[]{}\n");
    bool embed=open!=left.npos && open && left.substr(open-1,2)=="{{";
    if(open==left.npos || !open || (!embed && left.substr(open-1,2)!="[[")) {c={};return;}
    if(embed) {
        auto start=left.rfind('\n',open-1);
        start=start==left.npos?0:start+1;
        if(!syntax::strip(left.substr(start,open-1-start)).empty()) {c={};return;}
    }
    auto right=body.substr(d.CursorPos);
    if(auto sep=right.find_first_of("[]|\n");sep!=right.npos && right[sep]=='|') {c={};return;}
    // Only inspect fence and inline-code context while a link is in progress.
    syntax::Lines lines{left};
    while(lines.next()){}
    if(lines.code || std::count(lines.text.begin(),lines.text.end(),char(96))%2) {c={};return;}
    int begin=int(open)+1;
    auto typed=left.substr(begin);
    if(auto bar=typed.find('|');bar!=typed.npos) {
        if(syntax::strip(typed.substr(0,bar)).empty()) {c={};return;}
        begin+=int(bar)+1;
        typed=left.substr(begin);
    }
    if(typed.find('|')!=typed.npos || syntax::web(typed)) {c={};return;}
    bool dismissed=c.dismiss && c.begin==begin;
    c={};
    c.input=ui::GetActiveID();
    c.frame=ui::GetFrameCount();
    c.begin=begin;c.end=d.CursorPos;c.dismiss=dismissed;
    c.embed=embed;
    if(!c.dismiss) {
        c.query=typed;
        c.options=matchingLinks(app,typed,body);
        if(embed)std::erase_if(c.options,[](const string& s){return s.find_first_of("{}")!=string::npos;});
    }
}

void drawCompletion(App& app,Rect area) {
    auto& c=app.completion;
    if(!c.input || c.dismiss || c.frame!=ui::GetFrameCount())return;
    if(!ui::IsItemActive() || app.menu) {c={};return;}
    const float x=app.lastCaretPos.x/app.scale,y=app.lastCaretPos.y/app.scale;
    // The input is positioned on whole device pixels, as is the IME caret.
    float top=app.pt(0,std::max(app.bar,area.y)).y/app.scale;
    float bottom=std::min(app.height,area.y+area.h);
    if(y<top || y>=bottom) {c={};return;}
    float above=y-top-5,below=bottom-y-29;
    int count=(int)c.options.size();
    int rows=std::clamp(int((std::max(above,below)-completionHeader-completionPadding)/completionRow),
                        1,std::clamp(count,1,6));
    c.first=std::clamp(c.first,std::max(0,c.pick-rows+1),c.pick);
    float w=std::min(410.f,area.w-12),h=completionHeader+completionRow*rows+completionPadding;
    float left=area.x+std::clamp(x-14-area.x,0.f,std::max(0.f,area.w-w-12));
    float at=below>=h?y+29:std::max(top,y-h-5);
    c.bounds={left,at,w,h};
    int hover=completionHit(app);
    // A non-interactive overlay keeps text focus and IME anchored to the
    // editor. Only a deliberate click on a visible suggestion is accepted.
    ui::SetNextWindowPos(app.pt(left,at));
    ui::SetNextWindowSize(app.pt(w,h));
    ui::Begin("##link-completion",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
              ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBackground);
    auto& p=app.c;
    app.box(c.bounds,p.surface,8,p.line);
    app.text(left+13,at+8,app.f.bold,14,p.muted,count?(c.embed?"Embed":"Link to"):"No matches");
    if(count) {
        auto pos=std::to_string(c.pick+1)+" / "+std::to_string(count);
        app.text(left+w-14-app.measure(app.f.sans,14,pos),at+8,app.f.sans,14,p.muted,pos);
        if(w>=345)app.text(left+90,at+8,app.f.sans,14,p.muted,"Enter to insert  ·  Esc to close");
    } else app.text(left+13,at+39,app.f.sans,15,p.secondary,c.embed?"Type }} to keep your own embed.":"Type ]] to keep your own link.",w-25);
    for(int row=0;row<rows && c.first+row<count;++row) {
        int i=c.first+row;
        float line=at+completionHeader+row*completionRow;
        bool selected=i==c.pick;
        if(selected || hover==i)app.box({left+5,line,w-10,completionRow},selected?p.active:p.hover,5);
        if(hover==i)ui::SetMouseCursor(ImGuiMouseCursor_Hand);
        app.glyph(c.embed?G::Files:G::Link2,left+13,line+8,16,selected?p.accent:p.muted);
        app.text(left+38,line+7,selected?app.f.bold:app.f.sans,17,selected?p.accent:p.text,c.options[i],w-50);
    }
    ui::End();
}
} // namespace
