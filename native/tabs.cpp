#include "app.h"
#include "imgui_internal.h"
#include "deps/json.hpp"

namespace wiki {
namespace ui=ImGui;
using Json=nlohmann::json;
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(SearchSpec,text,seed,createdFrom,createdTo,
    modifiedFrom,modifiedTo,minWords,maxWords,missing,all,semantic,filters,sort)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SavedSearch,name,spec)

void App::loadSearches() {
    discovery.saved.clear();
    auto data=Json::parse(db().setting("saved_searches_v1"),nullptr,false);
    if(data.is_array())for(const auto& entry:data) {
        try {discovery.saved.push_back(entry.get<SavedSearch>());}
        catch(const Json::exception&) {continue;}
    }
}
void App::storeSearches(vector<SavedSearch> saved) {
    db().setting("saved_searches_v1",Json(saved).dump());
    discovery.saved=std::move(saved);
}

// A visit points at live content, never a copy of an editor or a page version.
// Editing and reading the same page occupy a single place in the trail.
App::Location App::Location::forHistory() const {
    Location result=*this;
    if(view==View::Edit && !page.empty()) {
        result.view=View::Read;
        if(query.empty()) result.scroll=readerScroll;
        result.caret=-1;result.preview=false;
    }
    return result;
}
bool App::Location::samePlace(const Location& other) const {
    return view==other.view && page==other.page && tag==other.tag &&
           query==other.query && revision==other.revision && section==other.section &&
           (view!=View::Discover || discovery==other.discovery);
}
static constexpr size_t historyLimit=100;
static void pushVisit(vector<App::Location>& trail,App::Location place) {
    if(!trail.empty() && trail.back().samePlace(place)) {
        trail.back()=std::move(place);
        return;
    }
    if(trail.size()>=historyLimit) trail.erase(trail.begin());
    trail.push_back(std::move(place));
}

void App::rememberTab() {
    if(tabs.empty()) return;
    auto& t=tabs[currentTab];
    t.view=view;
    if(view==View::Read || view==View::Edit || view==View::Statistics) t.page=id;
    else if(view==View::History || view==View::Revision) t.page=historyPage;
    else t.page.clear();
    t.tag=view==View::Tag?tag:string{};
    t.query=query;
    t.sort=sortField;
    t.descending=descending;
    t.searchPick=searchPick;
    t.preview=preview;
    t.caret=bodyCaret;
    t.scroll=sheetScroll;
    t.full=fullRevision;
    t.revision=view==View::Revision?log.at(pick).seq:0;
}

void App::showTab(bool resume) {
    // Reset the shared view without creating a tab or a history entry.
    linkPreview={};
    completion={};
    selection={};
    articleFind={};
    reading={};
    sectionStates.clear();
    pendingSection.clear();
    referenceOffset=string::npos;
    pendingReference=false;
    Location blank;
    if(tabs.empty()) {
        currentTab=firstTab=menuTab=0;
        id.clear();historyPage.clear();editPage={};editTags.clear();
        toastEnd=0;
    }
    Location& t=tabs.empty()?blank:tabs[currentTab];
    const auto* page=find(t.page);
    if(!t.page.empty() && !page) t=Location{};
    if(t.view==View::Edit && page && page->deleted) t.view=View::Read;
    ui::ClearActiveID();
    menu=focusEditor=focusSearch=false;
    error.clear();note.clear();format={};
    view=t.view;tag=t.tag;query=t.query;searchPick=t.searchPick;
    sortField=columns.contains(t.sort)?t.sort:string{};
    descending=t.descending;
    collectionLayout.reset();
    top=true;sheetScroll=t.scroll;
    preview=t.preview;bodyCaret=restoreCaret=t.caret;
    if(view==View::Read || view==View::Edit || view==View::Statistics) id=t.page;
    if(view==View::Read) db().setting("last",id);
    if(view==View::Edit) {
        if(page) editPage=*page;
        else {editPage=Page{};editPage.id=uuid();editPage.subwikiId=db().subwikiId();}
        editPage.writer=uuid();editorId=editPage.writer;
        editTags=tagsToText(editPage.tags);
        focusEditor=query.empty() && !preview;
        status=editPage.version?"Saved":"Autosave on";
    }
    if(view==View::Settings) caretStart=ui::GetTime();
    if(view==View::History || view==View::Revision) {
        historyPage=t.page;
        if(view==View::History)loadHistory();
        else if(resume) {loadHistory(t.revision);fullRevision=t.full;}
    } else {log.clear();prior.clear();}
    updateCaption();
    tabsChanged=true;
}

void App::go(View dest,string param,bool separate,string search,string section) {
    flush();
    rememberTab();
    Tab t;
    t.view=dest;
    if(dest==View::Read || dest==View::Edit || dest==View::History || dest==View::Statistics) t.page=param;
    if(dest==View::Read && !find(param)) t=Tab{};
    if(dest==View::Revision) {
        t.page=historyPage;t.revision=log.at(pick).seq;t.full=fullRevision;
    }
    if(dest==View::Tag) t.tag=param;
    t.query=std::move(search);
    bool samePage=!t.page.empty() && id==t.page &&
        (view==View::Read || view==View::Edit) && (dest==View::Read || dest==View::Edit);
    if(!section.empty()) t.section=section;
    else if(samePage && !separate && !tabs.empty()) t.section=tabs[currentTab].section;
    if(tabs.empty() || separate || (tabs[currentTab].pinned && !samePage)) {
        tabs.push_back(std::move(t));
        currentTab=tabs.size()-1;
    } else {
        auto& here=tabs[currentTab];
        t.sort=sortField;t.descending=descending;
        auto from=here.forHistory();
        if(from.samePlace(t.forHistory())) {
            // Save, Done, favorite and entering edit mode leave Forward intact.
            if(dest==View::Edit) t.readerScroll=from.scroll;
            else t.scroll=from.scroll;
        } else {
            bool trashed=dest==View::Trash && !param.empty() && from.page==param;
            if(!trashed) pushVisit(here.back,std::move(from));
            here.forward.clear();
            if(!here.back.empty() && here.back.back().samePlace(t)) here.back.pop_back();
        }
        static_cast<Location&>(here)=std::move(t);
    }
    showTab(false);
    pendingSection=std::move(section);
}

void App::navigate(bool forward,size_t steps) {
    if(tabs.empty()) return;
    auto& tab=tabs[currentTab];
    auto& from=forward?tab.forward:tab.back;
    auto& to=forward?tab.back:tab.forward;
    if(!steps || from.empty()) return;
    // Flush before moving either stack. A failed save must leave the editor
    // and both navigation directions available for another attempt.
    flush();
    rememberTab();
    auto here=tab.forHistory();
    bool moved=false;
    while(steps && !from.empty()) {
        auto dest=std::move(from.back());
        from.pop_back();
        --steps;
        tabsChanged=true;
        if((!dest.page.empty() && !find(dest.page)) || dest.samePlace(here)) continue;
        pushVisit(to,std::move(here));
        here=std::move(dest);
        moved=true;
    }
    if(moved) {
        static_cast<Location&>(tab)=std::move(here);
        showTab();
    }
}

void App::searchChanged(bool hadQuery) {
    // Search is an overlay. Record its starting point once, regardless of
    // how many characters are typed before opening a result.
    float previousScroll=sheetScroll;
    searchPick=0;top=true;sheetScroll=0;
    if(tabs.empty()) {
        if(query.empty()) return;
        // Keep the search input focused and make the query the first visit.
        tabs.emplace_back();
        tabsChanged=true;
        updateCaption();
        return;
    }
    auto& tab=tabs[currentTab];
    if(!hadQuery && !query.empty()) {
        next=[this,previousScroll]{
            flush();
            rememberTab();
            auto& tab=tabs[currentTab];
            Location origin=tab;
            origin.query.clear();origin.scroll=previousScroll;
            pushVisit(tab.back,origin.forHistory());
            tab.forward.clear();
            tabsChanged=true;
        };
    } else {
        if(!tab.forward.empty()) {tab.forward.clear();tabsChanged=true;}
        if(query.empty()) {
            rememberTab();
            if(!tab.back.empty() && tab.back.back().samePlace(tab.forHistory())) {
                sheetScroll=tab.back.back().scroll;
                tab.back.pop_back();
            }
            tabsChanged=true;
        }
    }
}

void App::newTab() {
    go(View::All,{},true);
    side=focusSearch=true;
}
void App::selectTab(size_t index) {
    if(index==currentTab || index>=tabs.size()) return;
    flush();
    rememberTab();
    currentTab=index;
    showTab();
}
void App::closeTab(size_t index) {
    if(index>=tabs.size()) return;
    if(tabs[index].pinned) {message("Unpin the tab before closing it");return;}
    bool current=index==currentTab;
    if(current) flush();
    tabs.erase(tabs.begin()+index);
    if(currentTab && (index<currentTab || currentTab==tabs.size())) --currentTab;
    if(current) showTab();
    tabsChanged=true;
}
void App::closeAllTabs() {
    // Pins are grouped on the left. Flush once before removing any tabs.
    auto first=std::find_if(tabs.begin(),tabs.end(),[](const Tab& t){return !t.pinned;});
    if(first==tabs.end()) return;
    bool closingCurrent=!tabs[currentTab].pinned;
    if(closingCurrent) flush();
    tabs.erase(first,tabs.end());
    if(closingCurrent) {
        currentTab=tabs.empty()?0:tabs.size()-1;
        showTab();
    }
    tabsChanged=true;
}
void App::pinTab(size_t index) {
    // Pinned tabs form a group on the left. Keep the same tab selected when
    // pinning or unpinning a different tab from its context menu.
    size_t to=std::count_if(tabs.begin(),tabs.end(),[](auto& t){return t.pinned;});
    auto t=std::move(tabs.at(index));
    if(t.pinned) --to;
    t.pinned=!t.pinned;
    tabs.erase(tabs.begin()+index);
    tabs.insert(tabs.begin()+to,std::move(t));
    if(currentTab==index) currentTab=to;
    else if(currentTab>=to && currentTab<index) ++currentTab;
    else if(currentTab>index && currentTab<=to) --currentTab;
    tabsChanged=true;
}
void App::detachPageTabs(const string& pageId) {
    // A move or deletion applies to every copy of the page, including any
    // inactive editors. Leave the current slot for the destination view.
    if(tabs[currentTab].page==pageId && tabs[currentTab].pinned) pinTab(currentTab);
    for(size_t i=tabs.size();i-->0;) {
        auto matches=[&](const Location& place){return place.page==pageId;};
        std::erase_if(tabs[i].back,matches);
        std::erase_if(tabs[i].forward,matches);
        if(i==currentTab || tabs[i].page!=pageId) continue;
        tabs.erase(tabs.begin()+i);
        if(i<currentTab) --currentTab;
    }
}
void App::pageClick(bool clicked,const string& pageId,std::optional<size_t> wiki,size_t offset) {
    bool middle=ui::IsItemClicked(ImGuiMouseButton_Middle);
    if(clicked || middle)
        next=[this,pageId,wiki,offset,separate=middle || ui::GetIO().KeyCtrl]{
            if(wiki && *wiki!=currentWiki) switchSubwiki(*wiki);
            go(View::Read,pageId,separate);
            referenceOffset=offset;
            pendingReference=offset!=string::npos;
        };
}

// Session data lives alongside the other subwiki preferences, outside the
// page histories and exports. Only page IDs are saved, never editor buffers.
static constexpr const char* routes[]={"read","edit","all","stars","trash","tag","history","revision","settings","maintenance","discover","replace","wanted","statistics"};
static Json encodeLocation(const App::Location& t) {
    Json item={{"view",routes[(int)t.view]}};
    if(!t.page.empty()) item["page"]=t.page;
    if(!t.section.empty()) item["section"]=t.section;
    if(t.view==View::Discover) {
        item["discovery"]=t.discovery;
        item["resultPick"]=t.resultPick;
    }
    if(t.view==View::Maintenance)
        item["review"]={{"category",t.review.category},{"ignored",t.review.ignored},{"filter",t.review.filter},
                        {"page",t.review.page},{"expanded",t.review.expanded}};
    if(t.view==View::Wanted) {
        item["filter"]=t.wantedFilter;
        item["expanded"]=t.wantedExpanded;
    }
    if(t.view==View::Statistics) {
        item["metric"]=t.metric;item["period"]=t.period;item["ranking"]=t.ranking;
    }
    if(!t.tag.empty()) item["tag"]=t.tag;
    if(!t.query.empty()) {
        item["query"]=t.query;
        if(t.searchPick>0) item["pick"]=t.searchPick;
    }
    if(!t.sort.empty()) {item["sort"]=t.sort;item["desc"]=t.descending;}
    if(t.scroll>0) item["scroll"]=t.scroll;
    if(t.revision) {item["revision"]=t.revision;item["full"]=t.full;}
    return item;
}
void App::saveTabs() {
    rememberTab();
    Json items=Json::array();
    for(const auto& t:tabs) {
        // Reopen saved pages for reading. Keep a blank editor as a slot for
        // a new page whose only copy may still be in the recovery draft.
        auto item=encodeLocation(t.forHistory());
        item["pin"]=t.pinned;
        for(const auto& place:t.back) item["back"].push_back(encodeLocation(place));
        for(const auto& place:t.forward) item["forward"].push_back(encodeLocation(place));
        items.push_back(std::move(item));
    }
    db().setting("tabs",Json{{"active",currentTab},{"items",std::move(items)}}.dump());
    tabsChanged=false;
}
void App::restoreTabs(const string& last,const string& recovered,const string& moved) {
    loadSearches();
    tabs.clear();currentTab=firstTab=menuTab=0;
    bool savedEmpty=false;
    auto raw=db().setting("tabs");
    if(!raw.empty()) try {
        auto saved=Json::parse(raw);
        auto& items=saved.at("items").get_ref<const Json::array_t&>();
        auto active=saved.at("active").get<size_t>();
        savedEmpty=items.empty() && active==0;
        auto decodeLocation=[this](const Json& item,Location& t){
            auto route=item.at("view").get<string>();
            auto it=std::find(std::begin(routes),std::end(routes),route);
            if(it==std::end(routes)) return false;
            t.view=View(it-std::begin(routes));
            if(t.view==View::Wanted) {
                t.wantedFilter=item.value("filter","");
                t.wantedExpanded=item.value("expanded","");
            }
            t.page=item.value("page","");
            if(t.view==View::Statistics) {
                t.metric=std::clamp(item.value("metric",0),0,t.page.empty()?2:1);
                t.period=std::clamp(item.value("period",0),0,10000);
                t.ranking=std::clamp(item.value("ranking",0),0,2);
            }
            t.section=item.value("section","");
            if(t.view==View::Discover && item.contains("discovery")) {
                t.discovery=item.at("discovery").get<SearchSpec>();
                t.resultPick=std::max(0,item.value("resultPick",0));
            }
            if(t.view==View::Maintenance && item.contains("review")) {
                auto& r=item.at("review");
                t.review.category=std::clamp(r.value("category",-1),-1,int(maintenance::Check::Count)-1);
                t.review.ignored=r.value("ignored",false);
                t.review.filter=r.value("filter","");
                t.review.page=std::max(0,r.value("page",0));
                t.review.expanded=r.value("expanded","");
            }
            if((t.view==View::Edit && !t.page.empty()) || (t.view==View::Read && t.page.empty()) ||
               (!t.page.empty() && !find(t.page))) return false;
            t.tag=item.value("tag","");t.query=item.value("query","");
            t.searchPick=std::max(0,item.value("pick",0));
            t.sort=item.value("sort","");t.descending=item.value("desc",false);
            t.scroll=std::max(0.f,item.value("scroll",0.f));
            t.revision=item.value("revision",int64_t{});t.full=item.value("full",false);
            return true;
        };
        for(size_t i=0;i<items.size();++i) {
            const auto& item=items[i];
            Tab t;
            if(!decodeLocation(item,t)) continue;
            t.pinned=item.value("pin",false);
            auto loadTrail=[&](const char* name,vector<Location>& trail){
                auto entries=item.find(name);
                if(entries==item.end() || !entries->is_array()) return;
                for(auto& entry:*entries) {
                    Location place;
                    try {
                        if(decodeLocation(entry,place)) pushVisit(trail,std::move(place));
                    } catch(const Json::exception&) {continue;}
                }
                while(!trail.empty() && trail.back().samePlace(t)) trail.pop_back();
            };
            loadTrail("back",t.back);
            loadTrail("forward",t.forward);
            if(i==active) currentTab=tabs.size();
            tabs.push_back(std::move(t));
        }
    } catch(const Json::exception&) {
        // A damaged preference must never block access to the wiki.
        tabs.clear();currentTab=0;
    }
    if(!recovered.empty() || !moved.empty()) {
        Tab t;
        t.view=recovered.empty()?View::Read:View::Edit;
        t.page=recovered.empty()?moved:recovered;
        if(!recovered.empty() && !tabs.empty() && (tabs[currentTab].view==View::Edit ||
           (tabs[currentTab].view==View::Read && tabs[currentTab].page==recovered))) {
            static_cast<Location&>(tabs[currentTab])=std::move(t);
        } else {
            currentTab=tabs.size();
            tabs.push_back(std::move(t));
        }
    }
    // Only an explicitly empty session suppresses the normal startup page.
    if(tabs.empty() && !savedEmpty) {
        auto& t=tabs.emplace_back();
        if(auto p=find(last);p && !p->deleted) t.page=last;
        else for(auto& p:pages) if(!p.deleted) {t.page=p.id;break;}
        if(!t.page.empty()) t.view=View::Read;
    }
    showTab();
}

static string locationTitle(const App& app,const App::Location& t,bool current=false) {
    const auto& search=current?app.query:t.query;
    if(!search.empty()) return search;
    const Page* p=app.find(t.page);
    switch(t.view) {
        case View::Read: return p?p->title+(t.section.empty()?string{}:"  /  "+t.section):"Page";
        case View::Edit:
            if(current && !app.editPage.title.empty()) return app.editPage.title;
            return p?p->title:"New page";
        case View::Tag: return t.tag;
        case View::Stars: return "Favorites";
        case View::History: return p?"History · "+p->title:"History";
        case View::Revision: return p?"Version · "+p->title:"Version history";
        case View::Settings: return "Settings";
        case View::Maintenance: return "Maintenance";
        case View::Wanted: return "Wanted articles";
        case View::Statistics: return p?"Statistics · "+p->title:"Article statistics";
        case View::Discover: return t.discovery.text.empty()?"Discover":t.discovery.text;
        case View::Replace: return "Find and replace";
        case View::Trash: return "Trash";
        default: return "All pages";
    }
}
string App::tabTitle(size_t index) const {
    return locationTitle(*this,tabs[index],index==currentTab);
}

static G locationIcon(View view,bool searching) {
    if(searching) return G::Search;
    switch(view) {
        case View::Read: return G::FileText;
        case View::Edit: return G::Pencil;
        case View::Stars: return G::Star;
        case View::History: case View::Revision: return G::History;
        case View::Trash: return G::Trash2;
        case View::Tag: return G::Tag;
        case View::Settings: return G::Settings;
        case View::Maintenance: return G::CheckCheck;
        case View::Wanted: return G::FilePlus2;
        case View::Statistics: return G::ListOrdered;
        case View::Discover: return G::Search;
        case View::Replace: return G::Pencil;
        default: return G::Files;
    }
}

void App::navigationButtons(float mid) {
    auto arrow=[&](bool forward,float x) {
        const auto& tab=tabs[currentTab];
        const auto& trail=forward?tab.forward:tab.back;
        G icon=forward?G::ArrowRight:G::ArrowLeft;
        if(trail.empty()) {
            glyph(icon,x+7.5f,mid-9.5f,19,(c.muted&0xffffff)|0x66000000);
            return;
        }
        string tip=forward?"Forward to ":"Back to ";
        tip+=fit(f.sans,17,locationTitle(*this,trail.back()),330);
        tip+=forward?" (Alt+Right)":" (Alt+Left)";
        tip+="\nRight-click to choose a destination";
        if(button({x,mid-17,34,34},icon,{},false,tip.c_str()))
            next=[this,forward]{navigate(forward);};
        const char* popup=forward?"##forward-list":"##back-list";
        bool open=ui::IsItemClicked(ImGuiMouseButton_Right);
        if(open) ui::OpenPopup(popup);
        if(!ui::IsPopupOpen(popup)) return;
        ui::SetNextWindowPos(pt(x,mid+21));
        ui::SetNextWindowSize(pt(328,14+35.f*std::min<size_t>(9,trail.size())));
        if(open) ui::SetNextWindowScroll({0,0});
        ui::PushStyleVar(ImGuiStyleVar_PopupRounding,9*scale);
        ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
        if(ui::BeginPopup(popup,ImGuiWindowFlags_NoMove)) {
            auto pos=ui::GetWindowPos();
            float px=pos.x/scale+7,py=pos.y/scale+7-ui::GetScrollY()/scale;
            for(size_t steps=1;steps<=trail.size();++steps,py+=35) {
                const auto& visit=trail[trail.size()-steps];
                bool over;
                if(hit({px,py,304,35},&over)) {
                    next=[this,forward,steps]{navigate(forward,steps);};
                    ui::CloseCurrentPopup();
                }
                if(!ui::IsItemVisible()) continue;
                if(over) box({px,py,304,35},c.hover,6);
                glyph(locationIcon(visit.view,!visit.query.empty()),px+9,py+9,16,c.accent);
                text(px+36,py+8,f.sans,17,c.text,locationTitle(*this,visit),260);
            }
            finish(px,py+6);
            ui::EndPopup();
        }
        ui::PopStyleVar(2);
    };
    arrow(false,left+68);
    arrow(true,left+103);
}

void App::tabBar() {
    constexpr float h=tabBarHeight;
    const float start=left+10,available=std::max(1.f,width-start-54);
    box({left,0,width-left,h},c.side);
    line(left,h-1,width,h-1,c.line);
    auto plus=[&](float x) {
        if(button({x+5,8,32,32},G::Plus,{},false,"New tab (Ctrl+T)")) next=[this]{newTab();};
    };
    if(tabs.empty()) {
        sidebarToggle(24);
        plus(start+44);
        return;
    }
    bool overflow=available<tabs.size()*148;
    float area=std::max(1.f,available-(overflow?38:0));
    size_t count=overflow?std::max<size_t>(1,size_t(area/148)):tabs.size();
    // Keep the pin group in sight, leaving at least one slot for navigation.
    size_t fixed=0;
    while(fixed+1<count && tabs[fixed].pinned) ++fixed;
    firstTab=std::min(firstTab,tabs.size()-count);
    if(currentTab>=fixed) {
        firstTab=std::min(firstTab,currentTab-fixed);
        if(currentTab>=firstTab+count) firstTab=currentTab-count+1;
    }
    auto visibleIndex=[&](size_t slot){return slot<fixed?slot:firstTab+slot;};
    const float span=std::min(222.f,std::floor(area/count));
    auto pin=[&](float x,float y,Color color){
        line(x+8,y+1,x+15,y+8,color,1.6f);
        line(x+9,y+2,x+5,y+5,color,1.6f);
        line(x+14,y+7,x+11,y+11,color,1.6f);
        line(x+5,y+5,x+2,y+5,color,1.6f);
        line(x+2,y+5,x+11,y+14,color,1.6f);
        line(x+11,y+14,x+11,y+11,color,1.6f);
        line(x+6,y+10,x+1,y+15,color,1.6f);
    };
    auto icon=[&](size_t i) {
        const auto& t=tabs[i];
        return locationIcon(t.view,!(i==currentTab?query:t.query).empty());
    };
    float x=start;
    ui::PushID("page-tabs");
    for(size_t slot=0;slot<count;++slot,x+=span) {
        size_t i=visibleIndex(slot);
        bool selected=i==currentTab,pinned=tabs[i].pinned;
        string title=tabTitle(i);
        bool over=false,overClose=false,overPin=false;
        float end=x+span-2;
        auto otherClicks=[&] {
            if(ui::IsItemClicked(ImGuiMouseButton_Middle)) next=[this,i]{closeTab(i);};
            if(ui::IsItemClicked(ImGuiMouseButton_Right)) {
                menuTab=i;
                ui::OpenPopup("##tab-actions");
            }
        };
        if(hit({x+3,8,27,34},&overPin,pinned?"Unpin tab":"Pin tab")) next=[this,i]{pinTab(i);};
        otherClicks();
        if(hit({x+30,6,span-(pinned?32.f:62.f),37},&over,title.c_str())) next=[this,i]{selectTab(i);};
        otherClicks();
        if(!pinned) {
            if(hit({end-30,8,30,34},&overClose,"Close tab (Ctrl+W)")) next=[this,i]{closeTab(i);};
            otherClicks();
        }
        if(selected) {
            auto list=ui::GetWindowDrawList();
            list->AddRectFilled(pt(x,6),pt(end,h),c.paper,8*scale,ImDrawFlags_RoundCornersTop);
            list->AddRect(pt(x,6),pt(end,h+2),c.line,8*scale,ImDrawFlags_RoundCornersTop,scale);
            box({x+1,h-2,span-4,6},c.paper);
        } else if(over || overClose || overPin) box({x,7,span-2,34},c.hover,7);
        else if(slot+1<count && visibleIndex(slot+1)!=currentTab) line(end+1,15,end+1,34,c.line);
        if(overPin) box({x+5,13,23,23},c.active,5);
        if(pinned || overPin) pin(x+9,17,c.accent);
        else glyph(icon(i),x+9,17,16,selected?c.accent:c.muted);
        text(x+33,16,selected?f.bold:f.sans,16,selected?c.accent:c.secondary,title,
             std::max(1.f,span-(pinned?45.f:66.f)));
        if(!pinned) {
            if(overClose) box({end-26,13,22,23},c.active,5);
            glyph(G::X,end-22,18,14,overClose?c.accent:c.muted);
        }
    }
    plus(x);
    if(overflow && button({width-42,8,32,32},G::ChevronDown,{},false,"All open tabs"))
        ui::OpenPopup("##all-tabs");

    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,9*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::IsPopupOpen("##tab-actions") && menuTab<tabs.size()) {
        bool pinned=tabs[menuTab].pinned;
        size_t unpinned=std::count_if(tabs.begin(),tabs.end(),[](const Tab& t){return !t.pinned;});
        string_view closeLabel=unpinned==tabs.size()?"Close all tabs":"Close unpinned tabs";
        float w=unpinned>1?std::max(160.f,measure(f.sans,17,closeLabel)+48):160.f;
        ui::SetNextWindowSize(pt(w+14,(pinned?48:82)+(unpinned>1?34:0)));
        if(ui::BeginPopup("##tab-actions",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
            auto pos=ui::GetWindowPos();
            float px=pos.x/scale+7,py=pos.y/scale+7;
            bool over;
            if(hit({px,py,w,34},&over)) {
                next=[this]{pinTab(menuTab);};
                ui::CloseCurrentPopup();
            }
            if(over) box({px,py,w,34},c.hover,6);
            pin(px+9,py+9,c.accent);
            text(px+36,py+8,f.sans,17,c.text,pinned?"Unpin tab":"Pin tab");
            auto closeItem=[&](string_view label) {
                py+=34;
                bool clicked=hit({px,py,w,34},&over);
                if(over) box({px,py,w,34},c.hover,6);
                glyph(G::X,px+9,py+9,16,c.secondary);
                text(px+36,py+8,f.sans,17,c.text,label);
                if(clicked) ui::CloseCurrentPopup();
                return clicked;
            };
            if(!pinned && closeItem("Close tab")) next=[this]{closeTab(menuTab);};
            if(unpinned>1 && closeItem(closeLabel)) next=[this]{closeAllTabs();};
            ui::EndPopup();
        }
    }
    if(ui::IsPopupOpen("##all-tabs")) {
        ui::SetNextWindowPos(pt(width-338,h+1));
        ui::SetNextWindowSize(pt(328,std::min(366.f,14+35.f*tabs.size())));
        if(ui::BeginPopup("##all-tabs",ImGuiWindowFlags_NoMove)) {
            auto pos=ui::GetWindowPos();
            float px=pos.x/scale+7,py=pos.y/scale+7-ui::GetScrollY()/scale;
            for(size_t i=0;i<tabs.size();++i,py+=35) {
                bool over;
                if(hit({px,py,304,35},&over)) {
                    next=[this,i]{selectTab(i);};
                    ui::CloseCurrentPopup();
                }
                if(!ui::IsItemVisible()) continue;
                if(over || i==currentTab) box({px,py,304,35},i==currentTab?c.active:c.hover,6);
                if(tabs[i].pinned) pin(px+9,py+9,c.accent);
                else glyph(icon(i),px+9,py+9,16,c.secondary);
                text(px+36,py+8,i==currentTab?f.bold:f.sans,17,c.text,tabTitle(i),259);
            }
            finish(px,py+6);
            ui::EndPopup();
        }
    }
    ui::PopStyleVar(2);
    ui::PopID();
}
} // namespace wiki
