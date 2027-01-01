#include "app.h"
#include <stdexcept>

namespace wiki {
namespace ui=ImGui;
namespace {
string count(size_t n,const char* unit) {
    return std::to_string(n)+" "+unit+(n==1?"":"s");
}
string describe(size_t changes,size_t pages) {
    return count(changes,"change")+" on "+count(pages,"page");
}
}

void ReplaceState::clearPreview() {
    rows.clear();
    skipped.clear();
    summary.clear();
    page=0;
    previewed.reset();
}
void ReplaceState::preview(Database& db,const vector<Subwiki>& wikis) {
    clearPreview();
    if(find.empty())return;
    for(auto& wiki:wikis) {
        if(onlyResults) {
            auto first=results.lower_bound({wiki.id,{}});
            if(first==results.end() || first->first!=wiki.id)continue;
        } else if(!allWikis && wiki.id!=db.subwikiId())continue;
        vector<Page> sources;
        try {sources=db.activePages(wiki.id);}
        catch(const std::exception&) {
            if(wiki.id==db.subwikiId())throw;
            skipped.push_back(wiki.name);
            continue;
        }
        for(auto& source:sources) {
            if(onlyResults && !results.contains({wiki.id,source.id}))continue;
            auto hits=matches(source.body,find,matchCase);
            if(hits.empty())continue;
            ReplaceRow row;
            auto& after=row.edit.after;
            size_t last=0;
            for(auto [start,end]:hits) {
                if(source.body.compare(start,end-start,with)==0)continue;
                after.append(source.body,last,start-last);
                row.hits.push_back({start,end-start,after.size()});
                after+=with;
                last=end;
            }
            if(row.hits.empty())continue;
            after.append(source.body,last);
            row.edit.id=source.id;
            row.edit.wiki=wiki.id;
            row.edit.seq=source.seq;
            row.edit.before=std::move(source.body);
            row.wikiName=wiki.name;
            row.title=std::move(source.title);
            rows.push_back(std::move(row));
        }
    }
    previewed=static_cast<const ReplaceQuery&>(*this);
}
void ReplaceState::apply(Database& db) {
    if(!previewed || *previewed!=static_cast<const ReplaceQuery&>(*this))
        throw std::runtime_error("Preview the current changes first.");
    vector<const BodyReplacement*> chosen;
    size_t changes=0;
    for(const auto& row:rows)if(row.selected) {
        chosen.push_back(&row.edit);
        changes+=row.hits.size();
    }
    if(chosen.empty())return;
    db.replaceBodies(chosen);
    clearPreview();
    summary="Applied "+describe(changes,chosen.size())+".";
}

namespace {
constexpr size_t perPage=8;
bool checkbox(App& a,float x,float y,float width,string_view label,bool checked) {
    bool over;
    bool click=a.hit({x,y,width,34},&over,checked?"Deselect":"Select");
    a.box({x+4,y+8,18,18},checked?a.c.primary:over?a.c.hover:a.c.surface,4,
          checked?a.c.primary:over?a.c.accent:a.c.muted);
    if(checked)a.glyph(G::Check,x+5,y+9,16,rgb(0xffffff));
    a.text(x+31,y+8,a.f.bold,16,over?a.c.accent:a.c.secondary,label,width-32);
    return click;
}

// Center the changed span between bounded pieces of source. Without this,
// clipping a long line to the card can hide the actual text being replaced.
void excerpt(App& a,float x,float y,float width,bool after,string_view body,size_t offset,size_t length) {
    auto accent=after?(a.dark?a.c.accent:a.c.primary):a.c.danger;
    a.text(x,y,a.f.bold,15,accent,after?"After":"Before");
    x+=62;width-=62;
    auto snippet=body.substr(offset,length);
    auto change=a.fit(a.f.bold,16,length?snippet:"(deleted)",width-10);
    float mark=a.measure(a.f.bold,16,change)+8;
    float space=std::max(0.f,width-mark);
    size_t left=offset>110?offset-110:0;
    auto line=body.substr(left,offset-left);
    auto start=line.find_last_of("\r\n");
    if(start!=line.npos)left+=start+1;
    while(left<offset && ((unsigned char)body[left]&192)==128)++left;
    line=body.substr(left,offset-left);
    bool cut=false;
    float budget=space*.45f;
    // Drop complete UTF-8 characters until the left context fits.
    while(!line.empty() && a.measure(a.f.sans,16,line)+(cut?16.f:0.f)>budget) {
        cut=true;
        line.remove_prefix(1);
        while(!line.empty() && ((unsigned char)line.front()&192)==128)line.remove_prefix(1);
    }
    string before=cut && budget>=16?"…":"";
    before+=line;
    a.text(x,y,a.f.sans,16,a.c.text,before);
    float used=a.measure(a.f.sans,16,before);
    x+=used;
    a.box({x,y-3,mark,22},after?a.c.active:a.c.removed,4);
    a.text(x+4,y,a.f.bold,16,accent,change);
    auto right=body.substr(offset+length);
    if(right.size()>320) {
        size_t end=320;
        while(end && ((unsigned char)right[end]&192)==128)--end;
        right=right.substr(0,end);
    }
    right=right.substr(0,right.find_first_of("\r\n"));
    if(space-used>16)a.text(x+mark,y,a.f.sans,16,a.c.text,right,space-used);
}
} // namespace

void App::replaceDashboard(float x,float y,float w) {
    auto& r=tabs[currentTab].replacement;
    if(r.previewed && *r.previewed!=static_cast<const ReplaceQuery&>(r))r.clearPreview();
    text(x,y,f.serif,w<490?34:42,c.ink,"Find and replace",w);
    y+=w<490?49:55;
    text(x,y,f.sans,16,c.secondary,w<550?"Page text and markup only.":
         "Search page text and markup. Titles, tags and fields stay unchanged.",w);
    y+=40;
    bool stacked=w<550;
    float fieldWidth=stacked?w:(w-18)*.5f;
    bool enter=false;
    auto input=[&](float sx,const char* label,const char* hint,string& value,bool focus) {
        text(sx,y,f.bold,16,c.ink,label);
        box({sx,y+26,fieldWidth,41},c.surface,7,c.line);
        auto id="##replace-"+string(label);
        if(field(id.c_str(),{sx+12,y+27,fieldWidth-24,39},value,hint,f.sans,17,focus))r.clearPreview();
        if((ui::IsItemActive() || ui::IsItemDeactivated()) &&
           (ui::IsKeyPressed(ImGuiKey_Enter,false) || ui::IsKeyPressed(ImGuiKey_KeypadEnter,false)))enter=true;
    };
    input(x,"Find","Text to find",r.find,r.focus);
    r.focus=false;
    if(stacked)y+=81;
    input(stacked?x:x+fieldWidth+18,"Replace with","Leave blank to delete matches",r.with,false);
    y+=83;
    int scope=r.onlyResults?2:r.allWikis?1:0;
    const int scopes=r.results.empty()?2:3;
    float span=std::min(w,scopes*124.f);
    box({x,y,span,40},c.side,7,c.line);
    auto tab=[&](int i,string_view label) {
        if(flat({x+3+i*span/scopes,y+3,span/scopes-6,34},label,scope==i) && scope!=i) {
            r.allWikis=i==1;
            r.onlyResults=i==2;
            r.clearPreview();
        }
    };
    tab(0,span/scopes<111?"Current":"This subwiki");
    tab(1,span/scopes<111?"All":"All subwikis");
    if(scopes==3)tab(2,span/scopes<111?"Results":"Search results");
    bool stackActions=w<span+300;
    if(stackActions)y+=51;
    if(checkbox(*this,stackActions?x:x+span+15,y+3,124,"Match case",r.matchCase)) {
        r.matchCase=!r.matchCase;
        r.clearPreview();
    }
    bool previewClick=button({x+w-129,y,129,40},G::Eye,"Preview",!r.previewed,
                             "Preview changes without writing to any page",true);
    if(previewClick || enter) {
        if(r.find.empty()) {
            r.focus=true;
            message("Enter text to find");
        } else next=[this] {
            tabs[currentTab].replacement.preview(db(),subwikis);
            error.clear();sheetScroll=0;top=true;
        };
    }
    y+=63;
    line(x,y,x+w,y,c.line);y+=20;
    if(!r.skipped.empty()) {
        text(x,y,f.sans,16,c.danger,"Skipped unavailable subwikis · "+join(r.skipped,", "),w);
        y+=30;
    }
    if(!r.previewed || r.rows.empty()) {
        bool applied=!r.summary.empty();
        box({x,y,w,92},c.tint,9);
        glyph(applied?G::CheckCircle2:G::Eye,x+16,y+20,22,c.accent);
        text(x+50,y+18,f.bold,17,c.ink,applied?r.summary:r.previewed?"No changes to make":
             "Preview before replacing",w-62);
        text(x+50,y+49,f.sans,16,c.secondary,applied?"Previous versions are in History.":
            r.previewed?"Try different text, scope or casing.":w<490?"Choose which pages to update.":
            "Review each match and choose which pages to update.",w-62);
        finish(x,y+145);
        return;
    }

    size_t selected=0,changes=0;
    for(const auto& row:r.rows)if(row.selected) {++selected;changes+=row.hits.size();}
    bool all=selected==r.rows.size();
    bool stackCommit=w<542;
    text(x,y+8,f.bold,17,c.ink,describe(changes,selected),stackCommit?w:w-277);
    if(stackCommit)y+=38;
    auto toggleX=stackCommit?x:x+w-268;
    if(flat({toggleX,y,116,36},all?"Deselect all":"Select all"))
        for(auto& row:r.rows)row.selected=!all;
    if(selected && button({x+w-145,y-1,145,38},G::Check,"Apply changes",true)) {
        auto prompt=wide("Apply "+describe(changes,selected)+"?\n\n"+
            (r.with.empty()?"This will delete the matching text. ":"")+
            "Each changed page will get a new revision in History.");
        next=[this,prompt=std::move(prompt)] {
            if(!confirm(prompt.c_str()))return;
            tabs[currentTab].replacement.apply(db());
            reload(true);
            error.clear();sheetScroll=0;top=true;
        };
    }
    y+=52;
    const auto begin=r.page*perPage,end=std::min(r.rows.size(),begin+perPage);
    auto pager=[&] {
        if(r.rows.size()<=perPage)return;
        text(x,y+6,f.sans,16,c.secondary,"Pages "+std::to_string(begin+1)+"–"+std::to_string(end)+
             " of "+std::to_string(r.rows.size()),w-90);
        auto jump=[&](size_t at) {
            next=[this,at] {
                tabs[currentTab].replacement.page=at;
                sheetScroll=0;top=true;
            };
        };
        if(begin && button({x+w-76,y,34,30},G::ArrowLeft,{},false,"Previous pages",true))jump(r.page-1);
        if(end<r.rows.size() && button({x+w-34,y,34,30},G::ArrowRight,{},false,"Next pages",true))jump(r.page+1);
        y+=44;
    };
    pager();
    for(size_t i=begin;i<end;++i) {
        auto& row=r.rows[i];
        box({x,y,w,143},row.selected?c.surface:c.side,8,c.line);
        if(checkbox(*this,x+12,y+6,w-165,row.title,row.selected))row.selected=!row.selected;
        text(x+43,y+39,f.sans,15,c.muted,row.wikiName,w-57);
        if(row.hits.size()>1) {
            auto total=row.hits.size();
            if(button({x+w-150,y+8,31,30},G::ArrowLeft,{},false,"Previous change"))
                row.current=(row.current+total-1)%total;
            auto counter=std::to_string(row.current+1)+" / "+std::to_string(total);
            text(x+w-114,y+15,f.bold,15,c.secondary,counter,70);
            if(button({x+w-40,y+8,31,30},G::ArrowRight,{},false,"Next change"))
                row.current=(row.current+1)%total;
        }
        line(x+16,y+66,x+w-16,y+66,c.line);
        auto& hit=row.hits[row.current];
        excerpt(*this,x+18,y+78,w-36,false,row.edit.before,hit.before,hit.length);
        excerpt(*this,x+18,y+110,w-36,true,row.edit.after,hit.after,r.with.size());
        y+=156;
    }
    pager();
    finish(x,y+48);
}
} // namespace wiki
