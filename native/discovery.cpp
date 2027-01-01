#include "app.h"
#include "markup.h"
#include "meaning.h"
#include "imgui_internal.h"
#include <chrono>
#include <random>

namespace wiki {
namespace ui=ImGui;
namespace {
constexpr int batch=12;
constexpr const char* orders[]={"Best match","Last modified","Newest created","Title A–Z","Longest first","Shortest first"};
}

void App::discover(bool all,string seed) {
    SearchSpec spec;
    spec.text=query;
    spec.all=all;
    spec.semantic=!seed.empty();
    spec.seed=std::move(seed);
    go(View::Discover);
    tabs[currentTab].discovery=std::move(spec);
    discovery.focus=tabs[currentTab].discovery.seed.empty();
}

void App::openReplace() {
    ReplaceState state;
    state.find=articleFind.open?articleFind.term:query;
    auto literal=[](const string& input,const Strings& terms) {
        if(terms.empty())return string{};
        if(key(input)==join(terms," "))return trim(input);
        // Do not paste field expressions or quote delimiters into Find.
        return terms.size()==1?terms.front():string{};
    };
    if(!query.empty() && collectionLayout && collectionLayout->query==query) {
        for(auto& row:collectionLayout->rows) state.results.emplace(db().subwikiId(),pages[row.page].id);
        state.find=literal(query,collectionLayout->terms);
    } else if(query.empty() && view==View::Discover && !tabs.empty()) {
        const auto& spec=tabs[currentTab].discovery;
        if(discovery.catalog && discovery.applied==spec && discovery.problem.empty()) {
            auto& catalog=*discovery.catalog;
            for(auto& row:discovery.rows) {
                auto& p=catalog.items[row.item].page;
                state.results.emplace(p.subwikiId,p.id);
            }
            SearchQuery plan(spec,catalog.fields);
            if(!spec.semantic)state.find=literal(spec.text,plan.terms);
        }
    }
    state.onlyResults=!state.results.empty();
    go(View::Replace);
    tabs[currentTab].replacement=std::move(state);
}

void App::randomPage(bool results) {
    flush();
    vector<std::pair<size_t,const Page*>> choices;
    if(results && discovery.catalog) {
        for(auto& row:discovery.rows) {
            auto& item=discovery.catalog->items[row.item];
            choices.emplace_back(item.wiki,&item.page);
        }
    } else for(auto& p:pages)if(!p.deleted)choices.emplace_back(currentWiki,&p);
    if(choices.size()>1 && view==View::Read)
        std::erase_if(choices,[&](auto& entry){return entry.first==currentWiki && entry.second->id==id;});
    if(choices.empty()) {message("No pages to choose from");return;}
    static std::mt19937 engine(std::random_device{}());
    auto [wiki,p]=choices[std::uniform_int_distribution<size_t>(0,choices.size()-1)(engine)];
    auto pageId=p->id;
    if(wiki!=currentWiki)switchSubwiki(wiki);
    go(View::Read,pageId);
}

void App::invalidateDiscovery() {
    auto& d=discovery;
    if(d.worker.joinable()) {d.worker.request_stop();d.worker.join();}
    d.prepared={};d.catalog.reset();
    d.applied.reset();d.rows.clear();d.problem.clear();d.error.clear();d.preparing=false;
}

bool App::searchResults(const SearchSpec& spec) {
    auto& d=discovery;
    if(d.catalog && d.catalog->all!=spec.all)invalidateDiscovery();
    if(!d.error.empty())return false;
    if(d.applied==spec)return true;
    try {
        bool fresh=!d.catalog;
        if(fresh) {
            auto& catalog=*(d.catalog=std::make_shared<SearchCatalog>());
            catalog.all=spec.all;
            for(size_t i=0;i<subwikis.size();++i) {
                if(i==currentWiki) {
                    for(auto& p:pages)if(!p.deleted)catalog.items.push_back({i,p});
                } else if(spec.all) {
                    try {
                        for(auto& p:db().activePages(subwikis[i].id))
                            catalog.items.push_back({i,std::move(p)});
                    } catch(const std::exception&) {catalog.unavailable.push_back(subwikis[i].name);}
                }
            }
        }
        auto& c=*d.catalog;
        if(d.prepared.valid()) {
            if(d.prepared.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {
                caretDelay=std::min(caretDelay,DWORD(24));
                return false;
            }
            d.prepared.get();
            d.worker.join();
        }
        if(fresh || (spec.semantic && !c.meaning)) {
            // SQLite and the visible wiki remain on the UI thread. The worker
            // prepares an independent snapshot, reused as the query changes.
            d.preparing=spec.semantic;
            std::packaged_task<void(std::stop_token)> work(
                [snapshot=d.catalog,fresh,semantic=spec.semantic](std::stop_token stop) {
                    vector<const Page*> sources;
                    for(auto& item:snapshot->items) {
                        if(stop.stop_requested())return;
                        auto& p=item.page;
                        if(fresh) {
                            item.title=key(p.title);
                            item.text=pageSearchText(p);
                            item.info.emplace(p);
                            for(auto& [name,value]:p.fields)snapshot->fields.insert(key(name));
                        }
                        if(semantic)sources.push_back(&p);
                    }
                    if(semantic) {
                        snapshot->meaning=std::make_shared<meaning::Index>();
                        snapshot->meaning->build(sources,stop);
                    }
                });
            d.prepared=work.get_future();
            d.worker=std::jthread(std::move(work));
            caretDelay=std::min(caretDelay,DWORD(15));
            return false;
        }
        SearchQuery plan(spec,c.fields);
        d.rows.clear();
        d.problem=plan.problem;
        auto terms=join(plan.terms," ");
        if(spec.semantic && d.problem.empty()) {
            size_t seed=string::npos;
            if(!spec.seed.empty()) {
                for(size_t i=0;i<c.items.size();++i)if(c.items[i].wiki==currentWiki && c.items[i].page.id==spec.seed){seed=i;break;}
                if(seed==string::npos)d.problem="The original article is no longer available.";
            }
            if(terms.empty() && spec.seed.empty())d.problem="Describe a topic to find related articles.";
            if(d.problem.empty())for(auto& match:c.meaning->search(terms,seed)) {
                auto& item=c.items[match.page];
                if(plan.matches(item.page,&*item.info))d.rows.push_back({match.page,match.reason});
            }
        } else if(d.problem.empty()) {
            for(size_t i=0;i<c.items.size();++i) {
                auto& item=c.items[i];
                if(plan.matches(item.page,&*item.info) && std::all_of(plan.terms.begin(),plan.terms.end(),
                    [&](auto& term){return item.text.find(term)!=string::npos;}))
                    d.rows.push_back({i,{}});
            }
        }
        if(spec.sort || !spec.semantic) {
            std::stable_sort(d.rows.begin(),d.rows.end(),[&](auto& lhs,auto& rhs){
                auto& a=c.items[lhs.item];auto& b=c.items[rhs.item];
                if(spec.sort==2)return a.page.created>b.page.created;
                if(spec.sort==3)return a.title<b.title;
                if(spec.sort==4 || spec.sort==5)return spec.sort==4?a.info->words>b.info->words:a.info->words<b.info->words;
                return a.page.updated!=b.page.updated?a.page.updated>b.page.updated:a.page.seq>b.page.seq;
            });
            if(!spec.sort && !terms.empty())
                std::stable_partition(d.rows.begin(),d.rows.end(),[&](auto& row){
                    return c.items[row.item].title.find(terms)!=string::npos;
                });
        }
        d.applied=spec;
        return true;
    } catch(const std::exception& e) {d.error=e.what();return false;}
}

// Saved searches contain criteria only. Reopening one always evaluates the
// latest articles, including newly created pages.
void App::savedSearchMenu(float x,float y,float w,SearchSpec& spec) {
    auto& d=discovery;
    bool small=w<575;
    float sw=small?38.f:106.f,lw=small?38.f:178.f;
    if(button({x+w-sw-lw-8,y,lw,37},G::Star,small?"":"Saved searches",false,"Open a saved search",true))
        ui::OpenPopup("##saved-list");
    if(button({x+w-sw,y,sw,37},G::Save,small?"":"Save",true,"Save this search")) {
        d.saveName=trim(spec.text);
        if(auto p=find(spec.seed);p && d.saveName.empty())d.saveName="Like "+p->title;
        d.focusName=true;
        ui::OpenPopup("##save-search");
    }
    float pw=std::min(370.f,width-16);
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::IsPopupOpen("##saved-list")) {
        float h=d.saved.empty()?87.f:54+42.f*std::min<size_t>(7,d.saved.size());
        ui::SetNextWindowSize(pt(pw,std::min(h,height-35)));
        ui::SetNextWindowPos(pt(x+w-pw,std::clamp(y+41,8.f,std::max(8.f,height-h-12))));
        if(ui::BeginPopup("##saved-list",ImGuiWindowFlags_NoMove)) {
            auto pos=ui::GetWindowPos();
            float a=pos.x/scale+12,b=pos.y/scale+13-ui::GetScrollY()/scale;
            text(a+6,b,f.bold,17,c.ink,"Saved in "+subwikis[currentWiki].name,pw-42);b+=31;
            if(d.saved.empty())text(a+6,b,f.sans,16,c.muted,"Use Save to keep your first search.",pw-40);
            for(size_t i=0;i<d.saved.size();++i) {
                auto& item=d.saved[i];
                bool over;
                Rect r{a,b,pw-78,36};
                if(hit(r,&over,item.name.c_str())) {
                    spec=item.spec;tabs[currentTab].resultPick=0;
                    top=tabsChanged=true;sheetScroll=0;
                    ui::CloseCurrentPopup();
                }
                if(over || spec==item.spec)box(r,over?c.hover:c.active,6);
                text(a+7,b+8,f.sans,17,c.text,item.name,pw-92);
                if(button({a+pw-75,b,34,35},G::Trash2,{},false,"Remove this saved search"))
                    next=[this,i]{
                        auto saved=discovery.saved;
                        saved.erase(saved.begin()+i);
                        storeSearches(std::move(saved));
                        message("Removed saved search");
                    };
                b+=42;
            }
            finish(a,b);ui::EndPopup();
        }
    }
    if(ui::IsPopupOpen("##save-search")) {
        ui::SetNextWindowPos(pt(x+w-pw,std::clamp(y+41,8.f,std::max(8.f,height-181))));
        ui::SetNextWindowSize(pt(pw,165));
        if(ui::BeginPopup("##save-search",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
            auto pos=ui::GetWindowPos();
            float a=pos.x/scale+16,b=pos.y/scale+14;
            text(a,b,f.bold,19,c.ink,"Save search");
            box({a,b+32,pw-32,39},c.surface,6,c.line);
            bool enter=field("##search-name",{a+11,b+33,pw-54,37},d.saveName,"Search name",f.sans,17,d.focusName,
                ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll);
            d.focusName=false;
            string name=trim(d.saveName);
            auto entry=std::find_if(d.saved.begin(),d.saved.end(),[&](auto& item){return key(item.name)==key(name);});
            bool exists=entry!=d.saved.end();
            if(exists)text(a,b+76,f.sans,14,c.muted,"This will update the saved search.");
            if(flat({a+pw-232,b+100,82,35},"Cancel"))ui::CloseCurrentPopup();
            if(!name.empty() && (button({a+pw-142,b+100,110,35},G::Check,exists?"Update":"Save",true) || enter)) {
                next=[this,name,spec]{
                    auto saved=discovery.saved;
                    std::erase_if(saved,[&](auto& item){return key(item.name)==key(name);});
                    saved.insert(saved.begin(),SavedSearch{name,spec});
                    storeSearches(std::move(saved));
                    message("Saved search · "+name);
                };
                ui::CloseCurrentPopup();
            }
            ui::EndPopup();
        }
    }
    ui::PopStyleVar(2);
}

void App::discoveryDashboard(float x,float y,float w) {
    auto& d=discovery;
    auto& tab=tabs[currentTab];
    auto& s=tab.discovery;
    auto& pick=tab.resultPick;
    s.sort=std::clamp(s.sort,0,int(std::size(orders))-1);
    auto before=s;
    text(x,y,f.serif,w<510?34:42,c.ink,"Discover",w-97);
    savedSearchMenu(x,y+3,w,s);
    y+=61;
    bool typing=false;
    if(s.seed.empty()) {
        box({x,y,w,48},c.surface,8,d.focus?c.accent:c.line);
        glyph(G::Search,x+14,y+14,20,c.muted);
        field("##discovery",{x+45,y+1,w-91,46},s.text,s.semantic?"Describe a topic…":"Search titles, tags, fields and text…",
              f.sans,19,d.focus);
        typing=ui::IsItemActive() || (ui::IsItemDeactivated() && ui::IsKeyPressed(ImGuiKey_Enter,false));
        if(!s.text.empty() && button({x+w-40,y+6,35,35},G::X,{},false,"Clear search"))s.text.clear();
    } else {
        auto p=find(s.seed);
        box({x,y,w,48},c.tint,8,c.line);
        glyph(G::Files,x+14,y+14,20,c.accent);
        text(x+45,y+13,f.bold,19,c.accent,p?"Similar to “"+p->title+"”":"Source page unavailable",w-91);
        if(button({x+w-40,y+6,35,35},G::X,{},false,"Choose a different topic"))s.seed.clear();
    }
    d.focus=false;
    y+=61;
    auto segments=[&](float left,float span,string_view a,string_view b,bool& value) {
        box({left,y,span,38},c.side,7,c.line);
        if(flat({left+3,y+3,span/2-3,32},a,!value))value=false;
        if(flat({left+span/2,y+3,span/2-3,32},b,value))value=true;
    };
    bool narrow=w<665;
    float scope=narrow?std::min(w,282.f):std::min(290.f,w*.41f);
    segments(x,scope,"This subwiki","All subwikis",s.all);
    if(narrow)y+=47;
    auto modeX=narrow?x:x+scope+12;
    segments(modeX,std::min(238.f,x+w-modeX-119),"Keywords","Meaning",s.semantic);
    if(!s.semantic)s.seed.clear();
    int n=(!s.createdFrom.empty() || !s.createdTo.empty())+(!s.modifiedFrom.empty() || !s.modifiedTo.empty())+
        (!s.minWords.empty() || !s.maxWords.empty())+!s.missing.empty();
    Rect filter{x+w-106,y,106,38};
    bool over;
    if(hit(filter,&over,"Filter dates, article length and missing fields"))s.filters=!s.filters;
    box(filter,s.filters?c.active:over?c.hover:c.surface,7,s.filters?c.accent:c.line);
    text(filter.x+13,y+10,f.bold,16,s.filters?c.accent:c.secondary,n?"Filters  "+std::to_string(n):"Filters");
    glyph(s.filters?G::ChevronDown:G::ChevronRight,x+w-30,y+10,18,c.secondary);
    y+=51;
    if(s.filters) {
        bool two=w>=785;
        float cw=two?(w-39)/2:w-28;
        box({x,y,w,two?148.f:238.f},c.side,8,c.line);
        auto bound=[&](int i,const char* label,string& a,string* b=nullptr) {
            float left=x+14+(two?i%2*(cw+11):0),top=y+11+45*(two?i/2:i);
            float cap=std::min(107.f,cw*.32f),bw=b?(cw-cap-12)/2:cw-cap;
            text(left,top+9,f.bold,15,c.secondary,label,cap-4);
            auto entry=[&](int k,string& value,const char* hint) {
                float at=left+cap+k*(bw+12);
                box({at,top,bw,35},c.surface,6,c.line);
                field(("##bound"+std::to_string(i*2+k)).c_str(),{at+8,top+1,bw-15,33},value,hint,f.sans,15);
            };
            entry(0,a,i<2?"From":i==2?"Minimum":"Field name");
            if(b)entry(1,*b,i<2?"Through":"Maximum");
        };
        bound(0,"Created",s.createdFrom,&s.createdTo);
        bound(1,"Modified",s.modifiedFrom,&s.modifiedTo);
        bound(2,"Words",s.minWords,&s.maxWords);
        bound(3,"Missing field",s.missing);
        float bottom=y+(two?104:194);
        text(x+14,bottom+8,f.sans,15,c.muted,"Dates use YYYY-MM-DD",w-142);
        if(flat({x+w-124,bottom,114,32},"Clear filters")) {
            s.createdFrom.clear();s.createdTo.clear();s.modifiedFrom.clear();s.modifiedTo.clear();
            s.minWords.clear();s.maxWords.clear();s.missing.clear();
        }
        y+=two?161:251;
    }
    if(s!=before) {pick=0;tabsChanged=true;}
    if(!searchResults(s)) {
        if(!d.error.empty()) {
            text(x,y+16,f.sans,17,c.danger,d.error,w);
            if(button({x,y+49,110,34},G::RotateCcw,"Retry",false,nullptr,true))next=[this]{invalidateDiscovery();};
        } else {
            text(x,y+16,f.sans,17,c.muted,d.preparing?"Finding connections between articles…":"Preparing the search index…",w);
            top=true;
        }
        finish(x,y+104);return;
    }
    auto& cata=*d.catalog;
    if(!cata.unavailable.empty()) {
        text(x,y+4,f.sans,16,c.danger,"Couldn’t search "+join(cata.unavailable,", ")+". Open the subwiki and try again.",w);
        y+=32;
    }
    if(!d.problem.empty()) {
        text(x,y+10,f.sans,17,c.secondary,d.problem,w);
        finish(x,y+70);return;
    }
    int count=int(d.rows.size());
    pick=std::clamp(pick,0,std::max(0,count-1));
    int previous=pick;
    if(typing && !menu && count) {
        auto keyDown=[](ImGuiKey k){return ui::IsKeyPressed(k,ImGuiInputFlags_None,ui::GetActiveID());};
        if(keyDown(ImGuiKey_DownArrow))pick=std::min(pick+1,count-1);
        if(keyDown(ImGuiKey_UpArrow))pick=std::max(0,pick-1);
        if(keyDown(ImGuiKey_Enter)) {
            auto& item=cata.items[d.rows[pick].item];
            next=[this,wiki=item.wiki,target=item.page.id,separate=ui::GetIO().KeyCtrl]{
                if(wiki!=currentWiki)switchSubwiki(wiki);
                go(View::Read,target,separate);
            };
        }
    }
    int first=pick/batch*batch,end=std::min(count,first+batch);
    auto pager=[&](float at) {
        if(count<=batch)return;
        auto jump=[&](int i){pick=i;top=tabsChanged=true;sheetScroll=0;};
        if(first>0 && button({x+w-76,at,34,32},G::ArrowLeft,{},false,"Previous results",true))jump(first-batch);
        if(end<count && button({x+w-34,at,34,32},G::ArrowRight,{},false,"Next results",true))jump(end);
    };
    auto total=count>batch?std::to_string(first+1)+"–"+std::to_string(end)+" of "+std::to_string(count):
        std::to_string(count)+(count==1?" page":" pages");
    text(x,y+12,f.bold,17,c.ink,total,w-211);
    bool showRandom=w>555;
    if(count && button({x+w-(showRandom?406.f:277.f),y+3,showRandom?160.f:35.f,34},G::BookOpen,
        showRandom?"Random page":"",false,"Choose a random result"))
        next=[this]{randomPage(true);};
    if(count && button({x+w-239,y+3,152,34},G::ArrowUpDown,orders[s.sort],false,"Sort results"))
        ui::OpenPopup("##result-order");
    if(ui::IsPopupOpen("##result-order")) {
        ui::SetNextWindowPos(pt(x+w-268,std::clamp(y+42,10.f,std::max(10.f,height-248))));
        ui::SetNextWindowSize(pt(190,235));
        if(ui::BeginPopup("##result-order",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
            auto pos=ui::GetWindowPos();
            for(int i=0;i<int(std::size(orders));++i) {
                if(flat({pos.x/scale+7,pos.y/scale+8+36*i,176,35},orders[i],i==s.sort)) {
                    s.sort=i;pick=0;tabsChanged=true;ui::CloseCurrentPopup();
                }
            }
            ui::EndPopup();
        }
    }
    pager(y+4);
    y+=49;
    if(!count) {
        box({x,y,w,97},c.tint,8);
        glyph(G::Search,x+18,y+22,20,c.muted);
        text(x+54,y+20,f.bold,19,c.ink,"No matching pages",w-69);
        text(x+54,y+52,f.sans,16,c.secondary,s.semantic?"Try a different topic or a wider search.":"Try fewer terms or clear the filters.",w-69);
        y+=97;
    }
    string match;
    if(!s.semantic) {
        auto plan=SearchQuery(s,cata.fields);
        if(!plan.terms.empty())match=plan.terms.front();
    }
    for(int i=first;i<end;++i) {
        auto& row=d.rows[i];
        auto& item=cata.items[row.item];
        auto& page=item.page;
        auto& info=*item.info;
        float h=row.reason.empty()?104.f:130.f;
        line(x,y,x+w,y,c.line);
        if(previous!=pick && i==pick && typing && (y<bar || y+h>height))
            ui::SetScrollFromPosY((y+h*.5f)*scale-ui::GetWindowPos().y,.5f);
        float sideWidth=w>=650?105.f:36.f;
        Rect r{x,y+3,w-sideWidth-7,h-6};
        bool hover;
        bool clicked=hit(r,&hover,page.title.c_str());
        if(clicked || ui::IsItemClicked(ImGuiMouseButton_Middle))pick=i;
        pageClick(clicked,page.id,item.wiki);
        if(hover || (typing && i==pick))box(r,c.tint,7);
        glyph(page.favorite?G::Star:G::FileText,x+9,y+15,19,page.favorite?c.gold:c.muted);
        text(x+40,y+11,f.bold,21,c.ink,page.title,w-sideWidth-55);
        string caption=subwikis[item.wiki].name+"   ·   "+dateLabel(page.updated)+"   ·   "+
            std::to_string(info.words)+(info.words==1?" word":" words");
        text(x+40,y+40,f.sans,15,c.accent,caption,w-sideWidth-55);
        if(button({x+w-sideWidth,y+10,sideWidth,32},G::Files,sideWidth>40?"Similar":"",false,"Find similar pages")) {
            if(item.wiki==currentWiki)next=[this,seed=page.id,all=s.all]{discover(all,seed);};
            else next=[this,wiki=item.wiki,seed=page.id]{switchSubwiki(wiki);discover(true,seed);};
        }
        if(!row.excerpt) {
            auto summary=syntax::excerpt(page.body,match.empty()?260:string::npos);
            if(!match.empty()) {
                auto at=key(summary).find(match);
                if(at!=string::npos && at>40 && at<summary.size()) {
                    size_t begin=at-30;
                    while(begin<summary.size() && ((unsigned char)summary[begin]&192)==128)++begin;
                    summary="…"+summary.substr(begin);
                }
            }
            if(summary.size()>340) {
                size_t cut=340;
                while(cut && ((unsigned char)summary[cut]&192)==128)--cut;
                summary.resize(cut);summary+="…";
            }
            row.excerpt=summary.empty()?"No page text":std::move(summary);
        }
        text(x+40,y+65,f.sans,17,c.secondary,*row.excerpt,w-sideWidth-55);
        if(!row.reason.empty())text(x+40,y+93,f.bold,15,c.accent,row.reason,w-sideWidth-55);
        y+=h;
    }
    pager(y+9);
    finish(x,y+(count>batch?83:39));
}
} // namespace wiki
