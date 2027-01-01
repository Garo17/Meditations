#include "app.h"
#include "markup.h"
#include "imgui_internal.h"
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <charconv>
#include <cstdio>
#include <set>
#include <stdexcept>
namespace wiki {
namespace ui=ImGui;
static const string names[]={"Page","Edit","All pages","Favorites","Trash","Tag","History","Version","Settings","Maintenance","Discover","Find and replace","Wanted articles","Article statistics"};

App::App(HWND hwnd, Database& database,fs::path data,Fonts fonts,ImTextureID icons,ImTextureID banner,bool useDark)
    :window(hwnd),library(database),folder(std::move(data)),selected(database),windowsDark(useDark) {
    f=fonts; atlas=icons; cover=banner;
    loadLibrary();
}
void App::loadLibrary() {
    pad={};
    firstNote=0;
    try {pad=library.loadNotepad();}
    catch(const std::exception&) {error="Cannot read the notepad. The saved notes have been left untouched.";}
    focusNote=pad.open;
    cal={};
    if(!pad.open)loadCalendar();
    appearance=Appearance::System;
    caret={};
    const auto mode=library.setting("theme");
    if(mode=="light") appearance=Appearance::Light;
    if(mode=="dark") appearance=Appearance::Dark;
    applyAppearance();
    auto savedInt=[this](const char* name,int low,int high,int fallback){
        auto raw=library.setting(name);
        int value=0;
        auto end=raw.data()+raw.size();
        auto result=std::from_chars(raw.data(),end,value);
        return result.ec==std::errc{} && result.ptr==end && value>=low && value<=high?value:fallback;
    };
    caret.blink=library.setting("caret_blink")!="0";
    caret.periodMs=savedInt("caret_period_ms",CaretStyle::fastest,CaretStyle::slowest,caret.periodMs);
    caret.pixels=savedInt("caret_width",1,CaretStyle::maxWidth,caret.pixels);
    subwikis=library.subwikis();
    auto saved=library.setting("subwiki");
    for(size_t i=1;i<subwikis.size();++i) if(subwikis[i].id==saved) {
        try {switchSubwiki(i);}
        catch(const std::exception& e) {switchSubwiki(0);error=e.what();}
        return;
    }
    switchSubwiki(0);
}
void App::switchSubwiki(size_t index,string movedPage) {
    flush();
    // A move can close the last tab and switch wikis within the same frame.
    if(!tabs.empty() || tabsChanged) saveTabs();
    const auto& target=subwikis.at(index);
    auto previous=selected;
    auto previousWiki=currentWiki;
    selected=library.subwiki(target.id);
    currentWiki=index;
    std::optional<Page> recovered;
    string last;
    try {
        recovered=db().recover();
        reload(true);
        last=db().setting("last");
        library.setting("subwiki",target.id);
        contentsOpen=db().setting("contents_open")!="0";
    } catch(...) {
        selected=previous;currentWiki=previousWiki;
        reload(true);
        throw;
    }
    sortField.clear();descending=false;
    id.clear();tag.clear();historyPage.clear();editPage={};editTags.clear();
    focusSearch=focusEditor=preview=false;format={};drag={};
    pick=0;fullRevision=false;toastEnd=0;
    restoreTabs(last,recovered?recovered->id:string{},movedPage);
    if(recovered) message("Recovered your last edit");
}
string App::nameError(string_view name,bool rename) const {
    auto normalized=key(name);
    if(normalized.empty()) return "Enter a subwiki name.";
    if(wide(trim(name)).size()>80) return "Use up to 80 characters.";
    for(size_t i=0;i<subwikis.size();++i)
        if((!rename || i!=currentWiki) && key(subwikis[i].name)==normalized)
            return "That name is already in use.";
    return {};
}
void App::saveSubwiki(string name,bool rename) {
    name=trim(name);
    auto problem=nameError(name,rename);
    if(!problem.empty()) throw std::runtime_error(problem);
    if(rename) {
        auto& wiki=subwikis[currentWiki];
        library.renameSubwiki(wiki.id,name);
        wiki.name=std::move(name);
        indexLinks(true);
        updateCaption();
        return;
    }
    flush();
    Subwiki wiki{uuid(),name};
    library.addSubwiki(wiki);
    subwikis.push_back(wiki);
    switchSubwiki(subwikis.size()-1);
}
void App::deleteSubwiki() {
    const auto removed=subwikis.at(currentWiki);
    const bool last=subwikis.size()==1;
    // Open the survivor first. A failed migration or recovery must leave the original intact.
    if(!last) switchSubwiki(currentWiki==0?1:0);
    subwikis=library.deleteSubwiki(removed.id);
    currentWiki=0;
    contentsTrees.erase(removed.id);
    if(last) {
        // Never write the deleted editor or tabs back while opening the fresh subwiki.
        dirty=pending=tabsChanged=false;
        tabs.clear();
        switchSubwiki(0);
    } else {
        // Cross-wiki links store indices into the subwiki list.
        indexLinks(true);
    }
    message("Deleted subwiki · "+removed.name);
}
void App::movePage(size_t index) {
    flush();
    const auto& target=subwikis.at(index);
    auto moved=db().movePage(id,target.id);
    detachPageTabs(id);
    closeTab(currentTab);
    switchSubwiki(index,moved);
    message("Moved to "+target.name);
}
void App::applyAppearance() {
    theme(appearance==Appearance::System ? windowsDark : appearance==Appearance::Dark);
    // Keep the Windows title bar in step with the OpenGL client area.
    BOOL immersive=dark;
    DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&immersive,sizeof(immersive));
    COLORREF background=c.paper & 0xffffff, foreground=c.ink & 0xffffff;
    DwmSetWindowAttribute(window,DWMWA_CAPTION_COLOR,&background,sizeof(background));
    DwmSetWindowAttribute(window,DWMWA_TEXT_COLOR,&foreground,sizeof(foreground));
}
void App::systemChanged(bool useDark) {
    if(windowsDark==useDark) return;
    windowsDark=useDark;
    if(appearance==Appearance::System) applyAppearance();
}
void App::setAppearance(Appearance mode) {
    library.setting("theme",mode==Appearance::System?"system":mode==Appearance::Light?"light":"dark");
    appearance=mode;
    applyAppearance();
}
void App::setCaret(CaretStyle value) {
    if(value.blink!=caret.blink) library.setting("caret_blink",value.blink?"1":"0");
    if(value.periodMs!=caret.periodMs) library.setting("caret_period_ms",std::to_string(value.periodMs));
    if(value.pixels!=caret.pixels) library.setting("caret_width",std::to_string(value.pixels));
    caret=value;
    caretStart=ui::GetTime();
}
void App::message(string text) {toast=std::move(text);toastEnd=ui::GetTime()+3.2;}
void App::refreshAfterCommand() {
    // Commands can retarget backlinks in other subwikis. Keep the reader
    // and open revision at the same location while updating the indexes.
    auto revision=view==View::Revision?log.at(pick).seq:0;
    auto previous=std::move(pages);
    reload(true);
    for(auto& old:previous) {
        auto page=find(old.id);
        if(page && page->title!=old.title)followTagRename(old.title,page->title);
    }
    if(view==View::History || view==View::Revision)loadHistory(revision);
    selection={};
    updateCaption();
    message("Wiki updated by Codex");
}
void App::ContentsIndex::build(const vector<Page>& pages) {
    titles.assign(pages.size(),{});
    tags.clear();
    for(size_t i=0;i<pages.size();++i) {
        if(pages[i].deleted)continue;
        titles[i]=key(pages[i].title);
        for(auto& tag:pages[i].tags) {
            auto name=key(tag);
            if(name!=titles[i])tags[name].push_back(i);
        }
    }
    for(auto& [name,items]:tags)
        std::sort(items.begin(),items.end(),[&](size_t a,size_t b){return titles[a]<titles[b];});
}
const vector<size_t>& App::ContentsIndex::tagged(const string& name) const {
    static const vector<size_t> empty;
    auto it=tags.find(name);
    return it==tags.end()?empty:it->second;
}
const vector<size_t>& App::ContentsIndex::at(size_t page) const {
    static const auto reserved=key(contentsTag);
    const auto& name=titles.at(page);
    // The special sidebar tag is a root, never a parent-child relationship.
    if(name==reserved)return tagged({});
    return tagged(name);
}
void App::reload(bool refreshIncoming) {
    collectionLayout.reset();
    topicRows.clear();
    pages=db().all();
    searchInfo.assign(pages.size(),std::nullopt);
    byId.clear(); byTitle.clear(); topics.clear(); searchIndex.clear(); contents.clear(); columns.clear();
    const auto contentsKey=key(contentsTag);
    std::multimap<string,string> alphabetical;
    std::set<string> unplaced;
    for(size_t i=0;i<pages.size();++i) {
        auto& p=pages[i];
        byId[p.id]=i;
        searchIndex.push_back(pageSearchText(p));
        for(auto& [name,value]:p.fields) {
            auto& column=columns[key(name)];
            if(column.values.empty() || (!p.deleted && !column.active)) column.name=name;
            column.values.try_emplace(i,value);
            if(!p.deleted) ++column.active;
        }
        if(p.deleted) continue;
        auto title=key(p.title);
        byTitle[title]=i;
        bool listed=false;
        for(auto& t:p.tags) {
            auto tagKey=key(t);
            if(tagKey==contentsKey) listed=true;
            auto& entry=topics[tagKey];
            if(!entry.second)entry.first=t;
            else t=entry.first;
            ++entry.second;
        }
        if(listed) {
            alphabetical.emplace(std::move(title),p.id);
            unplaced.insert(p.id);
        }
    }
    if(!columns.contains(sortField)) sortField.clear();
    for(auto it=topics.cbegin();it!=topics.cend();++it) topicRows.push_back(it);
    // Retain the positions of trashed and untagged pages in the stored order.
    auto order=db().contentsOrder();
    for(const auto& page:order) if(unplaced.erase(page)) contents.push_back(page);
    for(const auto& [title,page]:alphabetical) if(unplaced.contains(page)) {
        contents.push_back(page);
        if(!order.empty()) order.push_back(page);
    }
    if(!order.empty() && !unplaced.empty()) db().setContentsOrder(order);
    contentsChildren.build(pages);
    for(size_t i=0;i<pages.size();++i) if(!pages[i].deleted)
        for(auto& a:pages[i].aliases) byTitle.emplace(key(a),i);
    indexLinks(refreshIncoming);
}
#include "mentions.inl"

void App::indexLinks(bool refreshIncoming) {
    reading={};
    stats={};
    invalidateAudit();
    invalidateDiscovery();
    linkPreview={};
    sectionStates.clear();
    mentions.clear();mentionsPage.clear();mentionsOpen=false;
    // Other subwikis don't change while editing this one. Keep only their
    // explicit references to this wiki, and re-resolve on local renames.
    if(refreshIncoming) {
        remoteIndexes.clear();remotePreview.reset();
        incoming.clear();
        if(subwikis.size()>1) for(const auto& page:db().crossLinkCandidates()) {
            auto from=std::find_if(subwikis.begin(),subwikis.end(),[&](auto& w){return w.id==page.subwikiId;});
            if(from==subwikis.end()) continue;
            size_t origin=from-subwikis.begin();
            eachLinkContext(page.body,[&](string_view address,const ContextLine& line,size_t pos,size_t len,size_t offset){
                if(address.find("::")==address.npos) return;
                auto target=linkTarget(address,origin);
                if(target && target->wiki==currentWiki) {
                    auto& from=incoming.emplace_back(address,Backlink{origin,page.id,page.title,{},offset}).second;
                    from.context=line.context(pos,len,&from.label);
                }
            });
        }
    }
    linkedFrom.assign(pages.size(),{});
    wanted={};
    auto add=[&](const LinkTarget& link,const Backlink& from) -> Backlink* {
        auto title=key(link.title);
        auto target=byTitle.find(title);
        if(target==byTitle.end()) {
            auto& article=wanted.articles[title];
            auto& rows=article.passages;
            if(rows.empty()) article.title=link.title;
            // Both loops visit each source's links together, in body order.
            if(rows.empty() || rows.back().source.wiki!=from.wiki || rows.back().source.page!=from.page)
                ++article.sources;
            ++wanted.links;
            return &rows.emplace_back(from,string(link.section)).source;
        }
        if(from.wiki==currentWiki && pages[target->second].id==from.page) return nullptr;
        auto& sources=linkedFrom[target->second];
        if(!sources.empty() && sources.back().wiki==from.wiki && sources.back().page==from.page) return nullptr;
        return &sources.emplace_back(from);
    };
    for(const auto& page:pages) {
        if(page.deleted || (page.body.find('[')==string::npos && page.body.find("{{")==string::npos)) continue;
        Backlink from{currentWiki,page.id,page.title};
        eachLinkContext(page.body,[&](string_view address,const ContextLine& line,size_t pos,size_t len,size_t offset){
            auto target=linkTarget(address,currentWiki);
            if(target && target->wiki==currentWiki && !target->title.empty()) {
                if(auto source=add(*target,from)) {
                    source->context=line.context(pos,len,&source->label);
                    source->offset=offset;
                }
            }
        });
    }
    // Resolve again in case a new literal title now takes precedence over a section.
    for(auto& [address,from]:incoming) {
        auto target=linkTarget(address,from.wiki);
        if(target && target->wiki==currentWiki && !target->title.empty()) add(*target,from);
    }
}
void App::moveContents(const string& page,size_t slot) {
    auto source=std::find(contents.begin(),contents.end(),page);
    if(source==contents.end() || slot>contents.size()) return;
    size_t from=source-contents.begin();
    if(slot==from || slot==from+1) return;
    auto order=db().contentsOrder();
    if(order.empty())order=contents;
    std::erase(order,page);
    auto before=slot==contents.size()?order.end():std::find(order.begin(),order.end(),contents[slot]);
    order.insert(before,page);
    db().setContentsOrder(order);
    contents.erase(source);
    contents.insert(contents.begin()+(slot>from?slot-1:slot),page);
}
const Page* App::find(string_view pageId) const {
    auto i=byId.find(string(pageId));
    return i==byId.end()?nullptr:&pages[i->second];
}
const Page* App::resolve(string_view title) const {
    auto i=byTitle.find(key(title));
    return i==byTitle.end()?nullptr:&pages[i->second];
}
const vector<Page>& App::linkTitles(size_t wiki) const {
    if(wiki==currentWiki) return pages;
    auto [it,created]=remoteIndexes.try_emplace(wiki);
    auto& index=it->second;
    if(created) {
        try {
            index.titles=library.linkTitles(subwikis.at(wiki).id);
            for(size_t i=0;i<index.titles.size();++i) index.names.emplace(key(index.titles[i].title),i);
            for(size_t i=0;i<index.titles.size();++i)
                for(auto& alias:index.titles[i].aliases) index.names.emplace(key(alias),i);
        } catch(const std::exception&) {
            // An unavailable or unmigrated wiki shouldn't prevent local reading.
            index.unavailable=true;
        }
    }
    return index.titles;
}
const Page* App::linkInfo(size_t wiki,string_view title) const {
    if(wiki==currentWiki) {
        if(title.empty()) return view==View::Edit?&editPage:find(id);
        const auto* page=resolve(title);
        if(view==View::Edit && preview && ((page && page->id==editPage.id) ||
           (!page && key(editPage.title)==key(title)))) return &editPage;
        return page;
    }
    const auto& titles=linkTitles(wiki);
    const auto& names=remoteIndexes.at(wiki).names;
    auto at=names.find(key(title));
    return at==names.end()?nullptr:&titles[at->second];
}
const Page* App::linkPage(size_t wiki,string_view title) {
    auto info=linkInfo(wiki,title);
    if(!info || wiki==currentWiki) return info;
    if(!remotePreview || remotePreview->subwikiId!=info->subwikiId || remotePreview->id!=info->id) {
        try {remotePreview=library.previewById(info->subwikiId,info->id);}
        catch(const std::exception&) {return nullptr;}
    }
    return remotePreview?&*remotePreview:nullptr;
}
std::optional<App::LinkTarget> App::linkTarget(string_view address,size_t origin) const {
    auto title=syntax::strip(address);
    size_t wiki=origin;
    auto pos=title.find("::");
    if(pos!=title.npos && !title.starts_with('#')) {
        const auto name=key(title.substr(0,pos));
        auto tail=syntax::strip(title.substr(pos+2));
        if(!name.empty() && !tail.empty()) {
            auto it=std::find_if(subwikis.begin(),subwikis.end(),[&](auto& w){return key(w.name)==name;});
            if(it!=subwikis.end()) {
                wiki=it-subwikis.begin();
                title=tail;
            } else {
                // A pre-existing title such as std::vector can still be local.
                auto hash=title.find('#');
                if(origin!=currentWiki || (!resolve(title) && !resolve(title.substr(0,hash)))) return {};
            }
        }
    }
    auto [base,section]=syntax::splitSection(title,[&](string_view name){return linkInfo(wiki,name);});
    if(base.empty() && wiki!=origin) return {};
    return LinkTarget{wiki,base,section};
}
App::LinkState App::linkState(string_view address,const Page* source) {
    auto target=linkTarget(address,currentWiki);
    if(!target) return LinkState::MissingWiki;
    if(source && target->title.empty())
        return syntax::section(source->body,target->section)?LinkState::Found:LinkState::MissingSection;
    const auto* info=linkInfo(target->wiki,target->title);
    if(!info) {
        if(target->wiki!=currentWiki && remoteIndexes.at(target->wiki).unavailable) return LinkState::Unavailable;
        return LinkState::MissingPage;
    }
    if(target->section.empty()) return LinkState::Found;
    auto [entry,added]=sectionStates.try_emplace(string(address),LinkState::Unavailable);
    if(added) {
        if(auto page=linkPage(target->wiki,target->title))
            entry->second=syntax::section(page->body,target->section)?LinkState::Found:LinkState::MissingSection;
    }
    return entry->second;
}
void App::checkpoint() {
    sectionStates.clear();
    if(!dirty) firstInput=ui::GetTime();
    dirty=true;pending=true;lastInput=ui::GetTime();
    editPage.updated=timestamp();
    editPage.tags=tagsFromText(editTags);
    for(auto& tag:editPage.tags) {
        auto it=topics.find(key(tag));
        if(it!=topics.end()) tag=it->second.first;
    }
    try {
        db().checkpoint(editPage);
        pending=false;status=editingTitle?"Draft saved":"Saving…";error.clear();
    } catch(const std::exception& ex) {
        status="Save failed";error=ex.what();
    }
}
void App::followTagRename(const string& previous,const string& title) {
    auto old=key(previous);
    if(old==key(contentsTag))return;
    if(view==View::Tag && key(tag)==old)tag=title;
    auto follow=[&](Location& place) {
        if(place.view==View::Tag && key(place.tag)==old) {
            place.tag=title;
            tabsChanged=true;
        }
    };
    for(auto& tab:tabs) {
        follow(tab);
        for(auto& place:tab.back)follow(place);
        for(auto& place:tab.forward)follow(place);
    }
}
void App::reloadAfterSave(const Page& saved) {
    auto old=find(saved.id);
    bool renamed=old && !old->deleted && !saved.deleted && old->title!=saved.title;
    if(renamed)followTagRename(old->title,saved.title);
    // Re-read foreign backlinks as well. Their excerpts and byte offsets
    // may have changed even when they still lead to the same page ID.
    reload(renamed);
}
void App::flush() {
    saveNotes();
    saveEvent();
    if(!dirty) return;
    try {
        if(!editPage.empty()) {
            string typed=editPage.title;
            size_t references=0;
            Page saved=db().save(editPage,SaveMode::FinishDraft,0,&references);
            id=saved.id;
            if(!typed.empty() && key(typed)!=key(saved.title))
                note="Title already used. Saved as “"+saved.title+"”.";
            else note.clear();
            // A self-link or tag can change in the editor too. Keep ImGui
            // from writing its old copy back over the new text next frame.
            if(saved.body!=editPage.body) {
                completion={};
                if(auto state=ui::GetInputTextState(bodyInput))state->ReloadUserBufAndKeepSelection();
            }
            if(saved.tags!=editPage.tags) {
                editTags=tagsToText(saved.tags);
                if(auto state=ui::GetInputTextState(tagsInput))state->ReloadUserBufAndKeepSelection();
            }
            reloadAfterSave(saved);
            editPage=std::move(saved);
            editPage.title=typed;
            if(references)message("Updated references on "+std::to_string(references)+
                                  (references==1?" other page":" other pages"));
            if(tabs[currentTab].page!=id) tabsChanged=true;
        } else db().checkpoint(editPage);
        dirty=false;pending=false;status=editPage.empty()?"Autosave on":"Saved";error.clear();
    } catch(const std::exception& ex) {
        error=ex.what();status="Save failed";lastInput=firstInput=ui::GetTime();
        throw;
    }
}
void App::updateCaption() {
    if(cal.open) {
        SetWindowTextW(window,L"Calendar  ·  Meditations");
        return;
    }
    if(pad.open) {
        SetWindowTextW(window,L"Notepad  ·  Meditations");
        return;
    }
    string caption=subwikis[currentWiki].name+"  ·  Meditations";
    if(!tabs.empty()) {
        const auto& title=view==View::Read?find(id)->title:view==View::Tag?tag:names[(int)view];
        caption=title+"  ·  "+caption;
    }
    SetWindowTextW(window,wide(caption).c_str());
}
void App::edit(string pageId,string title,bool separate) {
    bool blank=pageId.empty() && title.empty();
    go(View::Edit,pageId,separate || (blank && (view!=View::All || !query.empty())));
    if(view==View::Edit && !editPage.version && !title.empty()) {
        editPage.title=std::move(title);
        checkpoint();
    }
}
void App::finishEdit() {
    flush();
    go(id.empty()?View::All:View::Read,id);
}
void App::saveNewState(Page p,int restored) {
    p=db().save(p,SaveMode::Normal,restored);
    reloadAfterSave(p);
    if(p.deleted) detachPageTabs(p.id);
    go(p.deleted?View::Trash:View::Read,p.id);
}
void App::openLink(string title,bool separate) {
    // A preview can link to the page the user has just named.
    flush();
    auto target=linkTarget(title,currentWiki);
    if(!target) {message("Subwiki not found · "+trim(title.substr(0,title.find("::"))));return;}
    if(target->wiki!=currentWiki) switchSubwiki(target->wiki);
    auto p=target->title.empty()?find(id):resolve(target->title);
    if(!p) {
        if(!target->title.empty()) edit({},string(target->title),separate);
        else message("Save this page to follow its section links.");
        return;
    }
    string section;
    if(!target->section.empty()) {
        auto match=syntax::section(p->body,target->section);
        if(match) section=match->name;
        else message("Section not found · "+string(target->section));
    }
    go(View::Read,p->id,separate,{},std::move(section));
}
void App::loadHistory(int64_t revision) {
    log=db().history(historyPage);
    // Imported histories arrive in page groups. Display actual dates and
    // compare each change against its own version predecessor.
    std::stable_sort(log.begin(),log.end(),[](auto& a,auto& b){return a.updated<b.updated;});
    std::map<std::pair<string,int>,int> index;
    for(int i=0;i<(int)log.size();++i) index[{log[i].id,log[i].version}]=i;
    prior.clear();
    for(auto& p:log) {
        auto it=index.find({p.id,p.version-1});
        prior.push_back(it==index.end()?-1:it->second);
    }
    if(view==View::Revision) {
        auto it=std::find_if(log.begin(),log.end(),[&](auto& p){return p.seq==revision;});
        if(it==log.end())view=View::History;
        else pick=int(it-log.begin());
    }
}
bool App::confirm(const wchar_t* question) {
    return MessageBoxW(window,question,L"Meditations",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
enum class FileKind {Backup,Markdown,TiddlyWiki,Library};
static fs::path choose(HWND owner,bool save,FileKind kind=FileKind::Backup,string_view subwiki={},const fs::path& initial={}) {
    bool markdown=kind==FileKind::Markdown;
    wchar_t buffer[32768]{};
    if(save) {
        auto label=wide(subwiki);
        for(auto& ch:label) if(ch<32 || wcschr(L"<>:\"/\\|?*",ch)) ch=L'-';
        auto backup=(kind==FileKind::TiddlyWiki?L"TiddlyWiki-":L"Meditations-")+label+L"-"+wide(timestamp().substr(0,10))+L".json";
        wcscpy_s(buffer,markdown?L"Page.md":backup.c_str());
    }
    OPENFILENAMEW d{};d.lStructSize=sizeof(d);d.hwndOwner=owner;
    d.lpstrFilter=markdown?L"Markdown (*.md)\0*.md\0\0":L"Meditations backup (*.json)\0*.json\0\0";
    d.lpstrFile=buffer;d.nMaxFile=32768;d.lpstrDefExt=markdown?L"md":L"json";
    if(kind==FileKind::Library) {
        d.lpstrTitle=L"Restore all subwikis from a full backup";
        d.lpstrFilter=L"Meditations full backup (*.meditations)\0*.meditations\0\0";
        d.lpstrDefExt=L"meditations";
        if(fs::is_directory(initial))d.lpstrInitialDir=initial.c_str();
    } else if(save && !markdown) {
        d.lpstrTitle=L"Export subwiki";
        if(kind==FileKind::TiddlyWiki) d.lpstrFilter=L"TiddlyWiki JSON (*.json)\0*.json\0\0";
    } else if(kind==FileKind::TiddlyWiki) {
        d.lpstrTitle=L"Import TiddlyWiki into a new subwiki";
        d.lpstrFilter=L"TiddlyWiki (*.html, *.htm, *.json)\0*.html;*.htm;*.json\0\0";
        d.lpstrDefExt=L"html";
    }
    d.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_EXPLORER|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&d):GetOpenFileNameW(&d)) return buffer;
    if(CommDlgExtendedError())throw std::runtime_error("Could not open the file picker.");
    return {};
}
#include "backup_ui.inl"
void App::exportMarkdown() {
    flush();
    auto path=choose(window,true,FileKind::Markdown);
    if(path.empty())return;
    if(key(utf8(path.extension().wstring()))!=".md") throw std::runtime_error("Choose a .md file.");
    auto p=find(id);if(!p)return;
    writeFile(path,"# "+p->title+"\n\n"+(p->tags.empty()?"":"#"+join(p->tags," #")+"\n\n")+
        (p->fields.empty()?"":fieldText(p->fields)+"\n\n")+p->body+"\n");
    message("Markdown exported");
}
void App::exportSubwiki(size_t index,ExportFormat format,fs::path path) {
    const auto& wiki=subwikis.at(index);
    bool backup=format==ExportFormat::Backup;
    if(path.empty()) path=choose(window,true,backup?FileKind::Backup:FileKind::TiddlyWiki,wiki.name);
    if(path.empty()) return;
    if(key(utf8(path.extension().wstring()))!=".json") throw std::runtime_error("Choose a .json file.");
    if(index==currentWiki) flush();
    auto source=library.subwiki(wiki.id);
    writeFile(path,backup?source.backup():source.tiddlyWikiJson());
    error.clear();
    message((backup?"Backup created · ":"TiddlyWiki JSON exported · ")+wiki.name);
}
void App::importFile() {
    auto path=choose(window,false);if(path.empty())return;
    int count=db().importBackup(readFile(path));reload();go(View::All);
    message(count?std::to_string(count)+" pages imported":"All versions are already here");
}
void App::importTiddlyWiki(const fs::path& path) {
    if(path.empty()) return;
    flush();
    auto data=parseTiddlyWiki(readFile(path));
    auto wiki=library.importTiddlyWiki(utf8(path.stem().wstring()),data.pages);
    subwikis.push_back(wiki);
    switchSubwiki(subwikis.size()-1);
    go(View::All);
    error.clear();
    string summary=std::to_string(pages.size())+(pages.size()==1?" page":" pages")+" imported";
    if(data.skipped) summary+=" · "+std::to_string(data.skipped)+" skipped";
    message(summary+" · "+wiki.name);
}
#include "notepad.inl"
#include "calendar.inl"

void App::shortcut() {
    auto& io=ui::GetIO();
    bool typing=io.WantTextInput;
    auto press=[](ImGuiKey k){return ui::IsKeyPressed(k,false);};
    if(!drag.page.empty()) {
        // Keep a drag distinct from a click, even if it returns to the original row.
        if(press(ImGuiKey_Escape) || io.AppFocusLost)drag.cancelled=true;
        float dx=io.MousePos.x-io.MouseClickedPos[0].x,dy=io.MousePos.y-io.MouseClickedPos[0].y;
        if(dx*dx+dy*dy>=25*scale*scale)drag.moving=true;
        if(!io.MouseDown[0] && !io.MouseReleased[0])drag={};
        return;
    }
    if(io.KeyCtrl && io.KeyShift && press(ImGuiKey_N)) {next=[this]{toggleNotepad();};return;}
    if(io.KeyCtrl && io.KeyShift && press(ImGuiKey_D)) {next=[this]{toggleCalendar();};return;}
    if(io.KeyCtrl && io.KeyShift && press(ImGuiKey_F)) {next=[this]{discover(true);};return;}
    if(io.KeyCtrl && press(ImGuiKey_H)) {next=[this]{openReplace();};return;}
    if(press(ImGuiKey_Escape) && !typing && (selection.pressed || selection.anchor!=selection.head)) {
        selection={};
        ui::ClearActiveID();
        return;
    }
    if(view==View::Edit && query.empty() && io.KeyMods==ImGuiMod_Ctrl) {
        for(auto key:{ImGuiKey_Enter,ImGuiKey_KeypadEnter}) {
            if(!ui::IsKeyPressed(key,ImGuiInputFlags_None,ui::GetActiveID()))continue;
            // Handle Done before Find or the active text field consumes Enter.
            ui::SetKeyOwner(key,ImGuiKeyOwner_Any,ImGuiInputFlags_LockUntilRelease);
            next=[this]{finishEdit();};
            return;
        }
    }
    if(findShortcut())return;
    const bool alt=io.KeyAlt && !io.KeyCtrl && !io.KeyShift;
    if((alt && press(ImGuiKey_LeftArrow)) || press(ImGuiKey_AppBack) || ui::IsMouseClicked(3)) {
        next=[this]{navigate(false);};
        return;
    }
    if((alt && press(ImGuiKey_RightArrow)) || press(ImGuiKey_AppForward) || ui::IsMouseClicked(4)) {
        next=[this]{navigate(true);};
        return;
    }
    if((io.KeyCtrl && press(ImGuiKey_K))||(!typing && press(ImGuiKey_Slash))) {
        side=true;focusSearch=true;
    }
    if(io.KeyCtrl && press(ImGuiKey_T)) next=[this]{newTab();};
    if(io.KeyCtrl && press(ImGuiKey_W)) next=[this]{closeTab(currentTab);};
    if(io.KeyCtrl && press(ImGuiKey_Tab) && tabs.size()>1)
        next=[this,back=io.KeyShift]{selectTab((currentTab+(back?tabs.size()-1:1))%tabs.size());};
    if(io.KeyCtrl && press(ImGuiKey_N)) next=[this]{edit();};
    if(io.KeyCtrl && press(ImGuiKey_Comma)) next=[this]{go(View::Settings);};
    if(io.KeyCtrl && io.KeyShift && press(ImGuiKey_M)) next=[this]{go(View::Maintenance);};
    if(view==View::Edit && query.empty()) {
        if(io.KeyCtrl && press(ImGuiKey_S)) next=[this]{flush();};
        if(io.KeyCtrl && press(ImGuiKey_B)) formatSelection({"**","**","bold"});
        if(io.KeyCtrl && press(ImGuiKey_I)) formatSelection({"*","*","italic"});
    }
    if(press(ImGuiKey_Escape)) {
        if(!query.empty()) {query.clear();searchChanged(true);}
        else if(view==View::Revision) next=[this]{go(View::History,historyPage);};
    }
}
void App::frame() {
    auto& io=ui::GetIO();
    drag.scrolling=false;
    caretDelay=INFINITE;
    width=io.DisplaySize.x/scale;height=io.DisplaySize.y/scale;
    if(width<1 || height<1) return;
    serial=0;next={};
    editingTitle=finishedTitle=false;
    bar=tabBarHeight+(height<820?48.f:54.f);
    left=side?std::clamp(width*.19f,220.f,284.f):0;
    ui::SetNextWindowPos({0,0});ui::SetNextWindowSize(io.DisplaySize);
    ui::Begin("Meditations",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus);
    if(pendingRestore && !ui::IsPopupOpen("##restore-library"))ui::OpenPopup("##restore-library");
    menu=ui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
    if(pad.open) notepad();
    else if(cal.open) calendar();
    else {
        if(!menu) shortcut();
        if(side) sidebar();
        tabBar();
        if(!tabs.empty()) sheet();
    }
    if(pendingRestore)restorePrompt();
    if(linkPreview.item && linkPreview.frame!=ui::GetFrameCount()) linkPreview={};
    if(completion.input && completion.frame!=ui::GetFrameCount()) completion={};
    if(!error.empty() || ui::GetTime()<toastEnd) {
        auto s=fit(f.bold,17,error.empty()?toast:"Couldn’t save or complete the action. "+error,width-80);
        float tw=measure(f.bold,17,s)+36;
        auto dl=ui::GetForegroundDrawList();
        dl->AddRectFilled(pt((width-tw)/2,height-70),pt((width+tw)/2,height-27),error.empty()?c.ink:rgb(0x96392c),9*scale);
        dl->AddText(f.bold,17*scale,pt((width-tw)/2+18,height-58),error.empty()?c.paper:rgb(0xffffff),s.c_str());
    }
    ui::End();
    try {
        if(folds.changed)saveFolds();
        saveNotes();
        saveEvent();
        if(next) next();
        // Checkpoint each keystroke, but don't rename all references to a
        // half-written title just because the user paused to think.
        if(dirty && !editingTitle && (finishedTitle || ui::GetTime()-lastInput>.85 || ui::GetTime()-firstInput>=8)) flush();
        if(tabsChanged) saveTabs();
    } catch(const std::exception& e) {error=e.what();}
}
void App::sheet() {
    header();
    findBar();
    float room=width-left;
    float w=std::min(std::clamp(width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
    cursor(left,bar);
    string route="##sheet"+std::to_string((int)view)+(query.empty()?"":"/search");
    ui::BeginChild(route.c_str(),pt(room,height-bar),0,ImGuiWindowFlags_NoBackground);
    if(top) {ui::SetScrollY(sheetScroll*scale);top=false;}
    else sheetScroll=ui::GetScrollY()/scale;
    float x=left+std::round((room-w)/2);
    float y=bar+std::clamp(height*.041f,24.f,46.f)-ui::GetScrollY()/scale;
    bool selectable=query.empty() && (view==View::Read || view==View::Revision ||
        (view==View::Edit && (preview || articleFind.open)));
    if(selectable)selection.begin(*this);
    else selection={};
    if(!query.empty()) collection(x,y,w);
    else switch(view) {
        case View::Read: if(auto p=find(id))finish(x,article(x,y,w,*p)+70);break;
        case View::Edit: editor(x,y,w,height-ui::GetScrollY()/scale);break;
        case View::History: timeline(x,y,w);break;
        case View::Revision: version(x,y,w);break;
        case View::Settings: settings(x,y,w);break;
        case View::Maintenance: maintenanceDashboard(x,y,w);break;
        case View::Wanted: wantedArticles(x,y,w);break;
        case View::Statistics: statistics(x,y,w);break;
        case View::Discover: discoveryDashboard(x,y,w);break;
        case View::Replace: replaceDashboard(x,y,w);break;
        default: collection(x,y,w);
    }
    if(selectable)selection.finish(*this,x,w);
    ui::EndChild();
}
void App::finish(float x,float y) {
    cursor(x,y);ui::Dummy({1,1});
}
void App::dragContents(const vector<float>& gaps,float rowHeight,float clipTop,float clipBottom) {
    if(drag.page.empty())return;
    auto& io=ui::GetIO();
    auto source=std::find(contents.begin(),contents.end(),drag.page);
    if(source==contents.end())drag.cancelled=true;
    if(drag.moving && !drag.cancelled && ui::IsMousePosValid()) {
        const float mx=io.MousePos.x/scale,my=io.MousePos.y/scale;
        const float top=gaps.front(),bottom=gaps.back();
        bool inside=mx>=5 && mx<left-10 && my>=clipTop && my<clipBottom &&
            my>=top-10 && my<=bottom+10;
        ui::SetMouseCursor(inside?ImGuiMouseCursor_ResizeNS:ImGuiMouseCursor_NotAllowed);
        if(inside) {
            // The upper/lower half of a row chooses the gap. At its center,
            // favor the direction of travel so dropping on a neighbor swaps it.
            // Children move with their root, so there are no gaps inside a branch.
            size_t from=source-contents.begin(),slot=0;
            while(slot<contents.size() && my>=gaps[slot]+rowHeight*(slot<from?.56f:.44f)) ++slot;
            float marker=std::clamp(gaps[slot],clipTop+2,clipBottom-2);
            line(21,marker,left-19,marker,c.accent,2);
            dot(21,marker,3.5f,c.accent);
            if(io.MouseReleased[0]) {
                if(slot!=from && slot!=from+1)next=[this,page=drag.page,slot]{moveContents(page,slot);};
            } else {
                // Scroll only far enough to expose the first or last insertion gap.
                const float edge=std::min(42.f,(clipBottom-clipTop)/4);
                const float step=600.f*std::min(io.DeltaTime,.05f);
                float scroll=0;
                if(my<clipTop+edge && top<clipTop+6)
                    scroll=-std::min(clipTop+6-top,step*(clipTop+edge-my)/edge);
                if(my>clipBottom-edge && bottom>clipBottom-6)
                    scroll=std::min(bottom-clipBottom+6,step*(my+edge-clipBottom)/edge);
                if(std::abs(scroll)>.01f) {
                    ui::SetScrollY(ui::GetScrollY()+std::copysign(std::max(1.f,std::abs(scroll*scale)),scroll));
                    drag.scrolling=true;
                }
            }
        }
        if(io.MouseDown[0]) {
            auto label=fit(f.bold,17,find(drag.page)->title,left-50);
            float w=measure(f.bold,17,label)+26;
            // Leave the destination titles and insertion line unobstructed.
            float x=std::clamp(std::max(left+8,mx+15),6.f,width-w-6);
            float y=std::clamp(my-17,6.f,height-42);
            auto list=ui::GetForegroundDrawList();
            list->AddRectFilled(pt(x,y),pt(x+w,y+35),c.surface,7*scale);
            list->AddRect(pt(x,y),pt(x+w,y+35),inside?c.accent:c.line,7*scale,0,scale);
            list->AddText(f.bold,faceSize(f.bold,17),pt(x+13,y+8),inside?c.ink:c.muted,label.c_str());
        }
    }
    if(!io.MouseDown[0])drag={};
}
void App::subwikiList(float x,float y,float h,bool moving) {
    cursor(x,y);
    ui::BeginChild("##wiki-list",pt(294,h),0,ImGuiWindowFlags_NoBackground);
    float row=y-ui::GetScrollY()/scale;
    for(size_t i=0;i<subwikis.size();++i,row+=38) {
        const auto& label=subwikis[i].name;
        bool active=i==currentWiki,over;
        float width=subwikis.size()>6?283.f:294.f;
        Rect r{x,row,moving?width:width-38,38};
        if(hit(r,&over,label.c_str())) {
            ui::CloseCurrentPopup();
            if(!active) next=[this,i,moving]{if(moving)movePage(i);else switchSubwiki(i);};
        }
        if(active || over)box(r,active?c.active:c.hover,6);
        glyph(active?G::Check:G::BookOpen,x+10,row+10,18,active?c.accent:c.muted);
        text(x+39,row+9,active?f.bold:f.sans,17,active?c.accent:c.text,label,r.w-48);
        if(!moving && button({x+r.w+2,row+2,34,34},G::Download,{},false,("Export subwiki · "+label).c_str())) {
            exportIndex=i;
            wikiMenu=WikiMenu::Export;
        }
    }
    ui::EndChild();
}
void App::subwikiMenu(float h) {
    const auto& name=subwikis[currentWiki].name;
    bool over;
    Rect selector{10,h/2-29,left-21,58};
    if(hit(selector,&over,("Switch subwiki · "+name).c_str())) {
        wikiMenu=WikiMenu::List;
        ui::OpenPopup("##subwikis");
        menu=true;
    }
    if(over || ui::IsPopupOpen("##subwikis")) box(selector,c.hover,9);
    glyph(G::Brand,20,h/2-18,36,c.accent);
    text(65,h/2-21,f.bold,12,c.muted,"SUBWIKI");
    text(64,h/2-6,f.serif,22,c.ink,name,left-112);
    glyph(G::ChevronDown,left-40,h/2-9,18,c.secondary);
    if(!ui::IsPopupOpen("##subwikis")) return;

    const float listHeight=38.f*std::min<size_t>(6,subwikis.size());
    ui::SetNextWindowPos(pt(12,h-4));
    float menuHeight=wikiMenu==WikiMenu::List?listHeight+140:wikiMenu==WikiMenu::Export?216.f:165.f;
    float nameHeight=0;
    if(wikiMenu==WikiMenu::Delete) {
        // Show even a long name in full before asking for permanent deletion.
        nameHeight=f.bold->CalcTextSizeA(faceSize(f.bold,18),FLT_MAX,316*scale,name.c_str()).y/scale;
        menuHeight=192+nameHeight+(subwikis.size()==1?44:0);
    }
    ui::SetNextWindowSize(pt(wikiMenu==WikiMenu::Delete?352:310,menuHeight));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10.f*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::BeginPopup("##subwikis",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
        auto pos=ui::GetWindowPos();
        float x=pos.x/scale+8,y=pos.y/scale+8;
        if(wikiMenu==WikiMenu::List) {
            subwikiList(x,y,listHeight,false);
            y+=listHeight+5;
            line(x+4,y,x+290,y,c.line);y+=5;
            auto action=[&](Glyph icon,const char* label,WikiMenu mode) {
                Rect r{x,y,294,38};
                if(hit(r,&over)) {
                    wikiMenu=mode;
                    wikiName=mode==WikiMenu::Rename?name:"";
                    focusWiki=true;
                }
                bool deleting=mode==WikiMenu::Delete;
                if(over)box(r,deleting?c.removed:c.hover,6);
                glyph(icon,x+10,y+10,18,deleting?c.danger:c.accent);
                text(x+39,y+9,f.bold,17,deleting?c.danger:c.accent,label);
                y+=38;
            };
            action(G::Plus,"New subwiki",WikiMenu::Create);
            action(G::Pencil,"Rename current subwiki",WikiMenu::Rename);
            action(G::Trash2,"Delete current subwiki",WikiMenu::Delete);
        } else if(wikiMenu==WikiMenu::Delete) {
            glyph(G::Trash2,x+10,y+8,20,c.danger);
            text(x+39,y+7,f.bold,19,c.ink,"Delete subwiki?");
            ui::GetWindowDrawList()->AddText(f.bold,faceSize(f.bold,18),pt(x+10,y+42),c.ink,
                                             name.c_str(),nullptr,316*scale);
            y+=nameHeight+54;
            text(x+10,y,f.sans,16,c.text,"This removes all pages, drafts and");
            text(x+10,y+22,f.sans,16,c.text,"history, including pages in Trash.");
            text(x+10,y+44,f.bold,16,c.danger,"This can’t be undone.");
            y+=84;
            if(subwikis.size()==1) {
                text(x+10,y-8,f.sans,16,c.text,"Meditations will open a new, empty");
                text(x+10,y+14,f.sans,16,c.text,"subwiki named “Untitled”.");
                y+=44;
            }
            if(flat({x+22,y,96,36},"Cancel") || ui::IsKeyPressed(ImGuiKey_Escape,false))
                ui::CloseCurrentPopup();
            Rect remove{x+127,y,199,36};
            // A double-click on the menu entry must never also confirm deletion.
            if(hit(remove,&over) && ui::GetIO().MouseClickedLastCount[0]==1) {
                ui::CloseCurrentPopup();
                next=[this]{deleteSubwiki();};
            }
            box(remove,over?rgb(0x8b3025):rgb(0xa63c2e),7);
            const char* label="Delete permanently";
            text(remove.x+(remove.w-measure(f.bold,16,label))/2,y+9,f.bold,16,rgb(0xffffff),label);
        } else if(wikiMenu==WikiMenu::Export) {
            if(button({x,y,34,34},G::ArrowLeft,{},false,"Back to subwikis")) wikiMenu=WikiMenu::List;
            text(x+41,y+6,f.bold,18,c.ink,"Export subwiki");
            text(x+10,y+39,f.sans,17,c.secondary,subwikis.at(exportIndex).name,274);
            y+=68;
            line(x+4,y,x+290,y,c.line);
            y+=5;
            auto option=[&](ExportFormat format,const char* title,const char* description) {
                Rect r{x,y,294,60};
                if(hit(r,&over)) {
                    ui::CloseCurrentPopup();
                    next=[this,index=exportIndex,format]{exportSubwiki(index,format);};
                }
                if(over) box(r,c.hover,6);
                glyph(G::Download,x+10,y+10,18,c.accent);
                text(x+39,y+8,f.bold,17,c.accent,title);
                text(x+39,y+32,f.sans,15,c.secondary,description,250);
                y+=61;
            };
            option(ExportFormat::Backup,"Meditations backup","Includes history and trash");
            option(ExportFormat::TiddlyWiki,"TiddlyWiki JSON","Current pages, tags and dates");
        } else {
            bool rename=wikiMenu==WikiMenu::Rename;
            text(x+8,y+6,f.bold,18,c.ink,rename?"Rename subwiki":"New subwiki");
            box({x+7,y+36,280,39},c.paper,6,c.accent);
            bool enter=field("##wiki-name",{x+17,y+37,260,37},wikiName,"Subwiki name",f.sans,17,
                             focusWiki,ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll);
            focusWiki=false;
            auto problem=nameError(wikiName,rename);
            if(!wikiName.empty() && !problem.empty()) text(x+9,y+81,f.sans,15,c.danger,problem);
            if(flat({x+91,y+109,80,36},"Cancel") || ui::IsKeyPressed(ImGuiKey_Escape,false))
                ui::CloseCurrentPopup();
            if(problem.empty()) {
                if(button({x+179,y+109,108,36},G::Check,rename?"Save":"Create",true) || enter) {
                    ui::CloseCurrentPopup();
                    next=[this,rename]{saveSubwiki(wikiName,rename);};
                }
            } else {
                box({x+179,y+109,108,36},c.hover,7);
                text(x+(rename?214:207),y+117,f.bold,17,c.muted,rename?"Save":"Create");
            }
        }
        ui::EndPopup();
    }
    ui::PopStyleVar(2);
}
void App::sidebar() {
    bool compact=height<850;
    box({0,0,left,height},c.side);line(left-1,0,left-1,height,c.line);
    float y=compact?74.f:86.f;
    subwikiMenu(y);
    float sx=left<240?15.f:19.f;
    box({sx,y,left-2*sx,41},c.surface,8,focusSearch||!query.empty()?c.accent:c.line);
    glyph(G::Search,sx+11,y+12,17,c.muted);
    bool hadQuery=!query.empty();
    bool changed=field("##search",{sx+36,y+1,left-2*sx-81,39},query,left>=248?"Search pages…":"Search…",f.sans,17,focusSearch);
    focusSearch=false;
    if(changed) searchChanged(hadQuery);
    if(!query.empty()) {
        if(ui::IsItemActive()) {
            if(ui::IsKeyPressed(ImGuiKey_DownArrow)) ++searchPick;
            if(ui::IsKeyPressed(ImGuiKey_UpArrow)) --searchPick;
        }
        if(button({left-sx-32,y+5,30,30},G::X,{},false,"Clear search")){query.clear();searchChanged(true);}
    } else {
        box({left-sx-43,y+10,36,21},c.side,4,c.line);
        text(left-sx-39,y+13,f.sans,13,c.muted,"Ctrl K");
    }
    y+=53;
    if(button({sx,y,left-2*sx,41},G::Plus,"New page",true,"New page (Ctrl+N)")) next=[this]{edit();};
    y+=compact?54:61;
    float foot=browseFoot();
    const float browseTop=y;
    cursor(0,y);
    ui::PushID(subwikis[currentWiki].id.c_str());
    ui::BeginChild("##browse",pt(left-1,std::max(30.f,foot-y)),0,ImGuiWindowFlags_NoBackground);
    y-=ui::GetScrollY()/scale;
    auto row=[&](G icon,const string& name,bool selected,float h,Color color=0,int count=0,
                 const string* movable=nullptr,float indent=0,bool* expanded=nullptr) {
        bool over,arrowOver=false;
        Rect r{13+indent,y,left-27-indent,h};
        float split=expanded?37.f:0.f;
        if(expanded) {
            if(hit({r.x,y,split,h},&arrowOver,*expanded?"Collapse":"Expand")) *expanded=!*expanded;
            icon=*expanded?G::ChevronDown:G::ChevronRight;
        }
        bool clicked=hit({r.x+split,y,r.w-split,h},&over,!movable && (indent>0 || name.size()>22)?name.c_str():nullptr);
        if(!ui::IsItemVisible()) {y+=h;return false;}
        if(movable) {
            if(ui::IsItemClicked())drag={*movable};
            if(drag.moving || drag.cancelled || (!drag.page.empty() && drag.page!=*movable))clicked=false;
            if(drag.page.empty() && ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                ui::PushStyleVar(ImGuiStyleVar_WindowPadding,pt(9,6));
                ui::SetTooltip("%s\nDrag to reorder",name.c_str());
                ui::PopStyleVar();
            }
        }
        bool moving=movable && drag.moving && !drag.cancelled && *movable==drag.page;
        if(over||selected||moving||arrowOver)box(r,selected?c.active:c.hover,7);
        if(movable && !expanded && (over||moving)) {
            for(int i=0;i<6;i++)dot(31.f+6*(i%2),y+h/2-6+6*(i/2),1.65f,c.accent);
        } else if(color) dot(34,y+h/2,5,color);
        else glyph(icon,25+indent,y+(h-18)/2,18,selected||arrowOver?c.accent:c.secondary);
        text(54+indent,y+(h-17)/2-1,selected?f.bold:f.sans,17,selected?c.accent:c.secondary,name,left-indent-(count?112:80));
        if(count)text(left-39,y+(h-15)/2-1,f.sans,15,c.muted,std::to_string(count));
        y+=h;return clicked;
    };
    auto main=[&](View kind,G ico) {
        bool active=!tabs.empty() && query.empty() && view==kind && (kind!=View::History || historyPage.empty());
        if(row(ico,names[(int)kind],active,compact?36.f:39.f))next=[this,kind]{go(kind);};
    };
    main(View::All,G::Files);main(View::Stars,G::Star);main(View::History,G::History);
    main(View::Wanted,G::FilePlus2);
    y+=compact?12:16;line(18,y,left-19,y,c.line);y+=compact?11:15;
    auto group=[&](const char* title,bool& open) {
        if(hit({16,y,left-32,31}))open=!open;
        text(24,y+7,f.bold,14,c.muted,title);
        glyph(open?G::ChevronDown:G::ChevronRight,left-40,y+8,15,c.muted);
        y+=compact?31:36;
    };
    // A recent page can also be in the contents. Highlight it only once in view.
    bool highlighted=false;
    auto pageRow=[&](const Page& p,bool inContents,float indent=0,bool* expanded=nullptr) {
        bool selected=!highlighted && query.empty() && (view==View::Read || view==View::Edit) && p.id==id;
        auto movable=inContents && indent==0 && contents.size()>1?&p.id:nullptr;
        bool clicked=row(inContents?G::BookOpen:G::FileText,p.title,selected,compact?33.f:37.f,0,0,movable,indent,expanded);
        pageClick(clicked,p.id);
        if(selected && ui::IsItemVisible()) highlighted=true;
    };
    bool wasOpen=contentsOpen;
    group("TABLE OF CONTENTS",contentsOpen);
    if(wasOpen!=contentsOpen)next=[this]{db().setting("contents_open",contentsOpen?"1":"0");};
    if(contentsOpen) {
        if(contents.empty()) {
            text(24,y+2,f.sans,16,c.muted,"To add a page, tag it");
            text(24,y+23,f.bold,16,c.accent,contentsTag);
            y+=47;
        }
        // Track just this path so a shared page can appear under multiple parents.
        std::set<size_t> path;
        auto branch=[&](auto& self,size_t index,ContentsBranch& parent,float indent)->void {
            const auto& page=pages[index];
            const auto& children=contentsChildren.at(index);
            auto visible=[&](size_t child){return !path.contains(child);};
            if(std::none_of(children.begin(),children.end(),visible)) {
                pageRow(page,true,indent);
                return;
            }
            auto& node=parent.children[page.id];
            pageRow(page,true,indent,&node.open);
            if(!node.open) return;
            path.insert(index);
            for(auto child:children) if(visible(child))
                self(self,child,node,std::min(indent+16,left-166));
            path.erase(index);
        };
        auto& contentsTree=contentsTrees[db().subwikiId()];
        vector<float> gaps;
        for(const auto& page:contents) {
            gaps.push_back(y);
            branch(branch,byId.at(page),contentsTree,0);
        }
        gaps.push_back(y);
        dragContents(gaps,compact?33.f:37.f,browseTop,foot);
    }
    y+=compact?11:18;
    group("RECENT PAGES",recentOpen);
    if(recentOpen) {
        int n=0;
        for(auto& p:pages) if(!p.deleted) {
            pageRow(p,false);
            if(++n==5)break;
        }
    }
    if(std::any_of(columns.begin(),columns.end(),[](auto& entry){return entry.second.active>0;})) {
        y+=compact?11:18;
        group("FIELDS",fieldsOpen);
        if(fieldsOpen) for(auto& [k,column]:columns) if(column.active) {
            if(row(G::List,column.name,false,compact?33.f:37.f,0,column.active))
                next=[this,name=column.name]{filterField(name);};
        }
    }
    y+=compact?11:18;
    group("TAGS",tagsOpen);
    if(tagsOpen) {
        const float h=compact?33.f:37.f;
        const int count=(int)topicRows.size();
        const int first=std::clamp((int)((browseTop-y)/h),0,count);
        const float end=y+h*count;
        const int endSerial=serial+count;
        y+=first*h;
        serial+=first;
        const auto selectedTag=view==View::Tag && query.empty()?key(tag):string{};
        for(int i=first;i<count && y<foot;++i) {
            const auto& [k,t]=*topicRows[i];
            if(row(G::Tag,t.first,selectedTag==k,h,tagColor(k),t.second))
                next=[this,name=t.first]{go(View::Tag,name);};
        }
        y=end;
        serial=endSerial;
    }
    finish(4,y+9);ui::EndChild();ui::PopID();
    line(18,foot,left-18,foot,c.line);
    float fy=height-(compact?23:27);
    bool over;
    float spacing=compact?34.f:37.f;
    float check=fy-spacing,explore=check-spacing,backup=explore-spacing;
    // Keep both library tools accessible without shrinking the page list.
    float toolsY=backup-spacing,mid=std::floor(left/2);
    auto tool=[&](float x,G icon,const char* label,const char* tip) {
        Rect r{x,toolsY-17,mid-14,34};
        bool clicked=hit(r,&over,tip);
        if(over)box(r,c.hover,7);
        float size=left<244?15.f:17.f;
        float start=x+(r.w-24-measure(f.sans,size,label))/2;
        glyph(icon,start,toolsY-9,17,c.secondary);
        text(start+24,toolsY-size/2-1,f.sans,size,c.secondary,label);
        return clicked;
    };
    if(tool(12,G::Pencil,"Notepad","Notepad for all subwikis (Ctrl+Shift+N)"))next=[this]{toggleNotepad();};
    line(mid,toolsY-9,mid,toolsY+9,c.line);
    if(tool(mid+2,G::CalendarDays,"Calendar","Calendar for all subwikis (Ctrl+Shift+D)"))next=[this]{toggleCalendar();};
    Rect backupRow{15,backup-17,left-70,34};
    if(hit(backupRow,&over,"Save all subwikis, notes, calendar events, history, trash and settings in one file"))
        next=[this]{quickBackup();};
    if(over)box(backupRow,c.hover,7);
    glyph(G::Save,25,backup-9,18,c.secondary);
    text(54,backup-10,f.sans,17,c.secondary,"Quick backup");
    if(button({left-54,backup-17,34,34},G::ArrowUpRight,{},false,"Open the Backups folder"))
        next=[this]{openBackups();};
    Rect discoverRow{15,explore-17,left-70,34};
    if(hit(discoverRow,&over,"Advanced search and saved searches"))next=[this]{discover();};
    bool exploring=!tabs.empty() && (view==View::Discover || view==View::Replace) && query.empty();
    if(over || exploring)box(discoverRow,exploring?c.active:c.hover,7);
    glyph(G::Search,25,explore-9,18,exploring?c.accent:c.secondary);
    text(54,explore-10,exploring?f.bold:f.sans,17,exploring?c.accent:c.secondary,"Discover");
    Rect dice{left-54,explore-17,34,34};
    if(hit(dice,&over,"Random page in this subwiki"))next=[this]{randomPage();};
    if(over)box(dice,c.hover,7);
    box({left-45,explore-8,16,16},c.side,4,c.secondary);
    for(int i=-1;i<=1;++i)dot(left-37+4*i,explore-4*i,1.4f,c.secondary);
    Rect review{15,check-17,left-30,34};
    if(hit(review,&over,"Wiki maintenance (Ctrl+Shift+M)")) next=[this]{go(View::Maintenance);};
    bool reviewing=!tabs.empty() && view==View::Maintenance && query.empty();
    if(over || reviewing)box(review,reviewing?c.active:c.hover,7);
    glyph(G::CheckCheck,25,check-9,18,reviewing?c.accent:c.secondary);
    text(54,check-10,reviewing?f.bold:f.sans,17,reviewing?c.accent:c.secondary,"Maintenance");
    if(hit({15,fy-17,left-78,34},&over,"Settings (Ctrl+,)"))next=[this]{go(View::Settings);};
    if(over||view==View::Settings)box({15,fy-17,left-78,34},c.hover,7);
    glyph(G::Settings,25,fy-9,18,c.muted);text(54,fy-10,f.sans,17,c.secondary,"Settings");
    if(button({left-54,fy-17,34,34},G::Trash2,{},false,"Trash"))next=[this]{go(View::Trash);};
}

void App::sidebarToggle(float mid) {
    if(button({left+17,mid-17,34,34},G::PanelLeft,{},false,"Toggle sidebar"))next=[this]{side=!side;};
}
void App::header() {
    line(left,bar-1,width,bar-1,c.line);
    float mid=toolbarY();
    sidebarToggle(mid);
    line(left+61,mid-9,left+61,mid+9,c.line);
    navigationButtons(mid);
    float x=left+147,right=width-23,room=width-left;
    auto current=find(id);
    string title=names[(int)view];
    if(!query.empty()) {
        title="Search results";
        float span=room>=660?136.f:36.f;
        if(button({right-span,mid-18,span,36},G::Search,span>40?"Discover":"",false,"Search all subwikis, filter and save",true))
            next=[this]{discover();};
        right-=span+10;
    }
    else if(view==View::Discover) {
        title="Discover";
        float span=room>=565?177.f:38.f;
        if(button({right-span,mid-18,span,36},G::Pencil,span>40?"Find and replace":"",false,"Find and replace (Ctrl+H)",true))
            next=[this]{openReplace();};
        right-=span+10;
    }
    else if(view==View::Read && current) {
        auto& p=*current;
        if(!p.deleted) {
            bool chooseWiki=false;
            if(button({right-34,mid-17,34,34},G::Ellipsis,{},false,"More actions"))ui::OpenPopup("##more");
            ui::SetNextWindowPos(pt(right-218,mid+22));
            bool sections=false;
            if(ui::IsPopupOpen("##more")) {
                prepareFolds(p);
                sections=std::any_of(folds.sections.begin(),folds.sections.end(),[](auto& s){return s.collapsible;});
            }
            ui::SetNextWindowSize(pt(218,(subwikis.size()>1?276.f:243.f)+(sections?66.f:0.f)));
            ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10.f*scale);
            ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,1.f*scale);
            if(ui::BeginPopup("##more",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
                auto a=ui::GetWindowPos();float px=a.x/scale+6,py=a.y/scale+6;
                auto option=[&](G symbol,string name) {
                    bool over;
                    bool result=hit({px,py,206,33},&over);
                    if(over)box({px,py,206,33},c.hover,6);
                    Color color=symbol==G::Trash2?c.danger:c.secondary;
                    glyph(symbol,px+10,py+8,17,color);text(px+37,py+7,f.sans,17,color,name);
                    if(result)ui::CloseCurrentPopup();
                    py+=33;return result;
                };
                if(option(G::Info,"Page details"))next=[this,p]{
                    string info=p.title+"\n\nSubwiki     "+subwikis[currentWiki].name+
                        "\nCreated     "+dateLabel(p.created,true)+"\nUpdated    "+dateLabel(p.updated,true)+
                        "\nVersions   "+std::to_string(p.version);
                    if(!p.fields.empty()) info+="\n\nFields\n"+fieldText(p.fields);
                    if(!p.tiddlyFields.empty()) {
                        info+="\n\nOriginal TiddlyWiki fields";
                        for(auto& [name,value]:p.tiddlyFields) {
                            if(value.size()>120 || value.find_first_of("\r\n")!=string::npos) continue;
                            info+="\n"+name+"     "+value;
                        }
                    }
                    MessageBoxW(window,wide(info).c_str(),L"Page details",MB_OK|MB_ICONINFORMATION);
                };
                if(option(G::Download,"Export Markdown"))next=[this]{exportMarkdown();};
                if(option(G::BookOpen,"Copy page text"))next=[this]{message("Copied page text");ui::SetClipboardText(find(id)->body.c_str());};
                if(subwikis.size()>1)chooseWiki=option(G::ArrowRight,"Move to subwiki");
                if(option(G::Trash2,"Move to trash"))next=[this]{
                    if(!confirm(L"Move this page to the trash? You can restore it with its history."))return;
                    Page p=*find(id); p.deleted=true;saveNewState(p);message("Moved to trash");
                };
                if(option(G::Search,"Find on page"))next=[this]{articleFind={};articleFind.open=articleFind.focus=true;};
                if(option(G::Files,"Similar pages"))next=[this]{discover(false,id);};
                if(sections) {
                    if(option(G::ChevronRight,"Collapse all headings"))foldAll(true);
                    if(option(G::ChevronDown,"Expand all headings"))foldAll(false);
                }
                if(option(G::ListOrdered,"Article statistics"))next=[this]{go(View::Statistics,id);};
                ui::EndPopup();
            }
            if(chooseWiki)ui::OpenPopup("##move-page");
            float listHeight=38.f*std::min<size_t>(6,subwikis.size());
            ui::SetNextWindowPos(pt(right-310,mid+22));
            ui::SetNextWindowSize(pt(310,listHeight+55));
            if(ui::BeginPopup("##move-page",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
                auto at=ui::GetWindowPos();
                float px=at.x/scale+8,py=at.y/scale+8;
                text(px+10,py+6,f.bold,17,c.ink,"Move page to subwiki");
                subwikiList(px,py+39,listHeight,true);
                ui::EndPopup();
            }
            ui::PopStyleVar(2);
            right-=42;
            if(button({right-79,mid-18,79,36},G::Pencil,"Edit",false,"Edit page",true))
                next=[this]{edit(id);};
            right-=89;
        } else {
            if(button({right-106,mid-18,106,36},G::ArchiveRestore,"Restore",true))
                next=[this]{auto p=*find(id);p.deleted=false;saveNewState(p);message("Page restored");};
            right-=115;
        }
        float hw=room<610?35.f:98.f;
        if(button({right-hw,mid-17,hw,34},G::History,room<610?"":"History",false,"Page history"))
            next=[this]{go(View::History,id);};
        right-=hw+6;
        if(!p.deleted) {
            bool over;
            if(hit({right-35,mid-17,34,34},&over,p.favorite?"Remove from favorites":"Add to favorites"))
                next=[this]{auto p=*find(id);p.favorite=!p.favorite;saveNewState(p);};
            if(over)box({right-35,mid-17,34,34},c.hover,6);
            if(p.favorite)dot(right-18,mid,5.7f,rgb(0xf0bc51));
            glyph(G::Star,right-28,mid-10,20,p.favorite?c.gold:c.secondary);
            right-=44;
        }
        if(right-x>202) {
            const auto& wiki=subwikis[currentWiki].name;
            string crumb=fit(f.sans,16,p.deleted?wiki+" / Trash":wiki,std::min(180.f,(right-x)*.42f));
            float span=measure(f.sans,16,crumb)+8;
            if(hit({x,mid-15,span,30},nullptr,wiki.c_str()))next=[this,deleted=p.deleted]{go(deleted?View::Trash:View::All);};
            text(x,mid-9,f.sans,16,c.muted,crumb);x+=span;
            glyph(G::ChevronRight,x,mid-7,14,c.muted);x+=25;
        }
        title=p.title;
    } else if(view==View::Maintenance) {
        title=subwikis[currentWiki].name+"  /  Maintenance";
        if(audit.ready || !audit.error.empty()) {
            audit.rescanButton={right-120,mid-17,120,34};
            if(button(audit.rescanButton,G::RotateCcw,"Rescan",false,"Scan this subwiki again",true))
                next=[this]{rescan();};
            right-=134;
        }
        float span=room>=590?184.f:36.f;
        if(button({right-span,mid-17,span,34},G::FilePlus2,span>40?"Wanted articles":"",false,
                  "Show missing articles by number of referring pages",true))
            next=[this]{go(View::Wanted);};
        right-=span+10;
    } else if(view==View::Wanted) {
        title=subwikis[currentWiki].name+"  /  Wanted articles";
    } else if(view==View::Statistics) {
        title=subwikis[currentWiki].name+"  /  Statistics";
        float span=room<535?36.f:150.f;
        if(button({right-span,mid-17,span,34},current?G::FileText:G::Files,
                  span<40?"":current?"Open article":"All pages",false,current?"Open article":"All pages",true))
            next=[this]{if(find(id))go(View::Read,id);else go(View::All);};
        right-=span+10;
    } else if(view==View::Tag) title=tag;
    else if(view==View::Edit) {
        if(button({right-91,mid-18,91,36},G::Check,"Done",true,"Return to reading (Ctrl+Enter)"))
            next=[this]{finishEdit();};
        right-=108;
        float lw=measure(f.sans,16,status);
        text(right-lw,mid-9,f.sans,16,error.empty()?c.muted:c.danger,status);
        if(status=="Saved")glyph(G::CheckCheck,right-lw-22,mid-8,16,c.accent);
        right-=lw+33;
        title=subwikis[currentWiki].name+(editPage.version?"  /  Editing":"  /  New page");
    } else if(view==View::History && !historyPage.empty()) {
        if(button({right-127,mid-17,127,34},G::ArrowLeft,"Back to page"))next=[this]{go(View::Read,historyPage);};
        right-=138;title="Page history";
    } else if(view==View::Revision) {
        if(button({right-135,mid-17,135,34},G::ArrowLeft,"All versions"))next=[this]{go(View::History,historyPage);};
        right-=143;
    }
    if(!query.empty() || view==View::All || view==View::Tag || view==View::Stars || view==View::Trash)
        sortMenu(right,mid);
    if(right>x+20)text(x,mid-9,f.bold,16,c.text,title,right-x-8);
}
void App::collection(float x,float y,float w) {
    bool result=!query.empty();
    string heading=result?"Search results":view==View::Tag?tag:names[(int)view];
    text(x,y,f.serif,43,c.ink,heading,w);
    if(!result && view==View::All) {
        float span=w>=460?191.f:130.f;
        if(button({x+w-span,y+7,span,36},G::ListOrdered,w>=460?"Article statistics":"Statistics",false,
                  "Word counts, growth, activity and most linked articles",true))
            next=[this]{go(View::Statistics);};
    }
    y+=72;
    // Filtering depends on the page snapshot, not on scrolling or resizing.
    if(!collectionLayout || collectionLayout->query!=query ||
       collectionLayout->view!=view || collectionLayout->tag!=tag) {
        auto& layout=collectionLayout.emplace();
        layout.view=view;layout.query=query;layout.tag=tag;
        filterCollection(layout);
    }
    auto& layout=*collectionLayout;
    auto& shown=layout.rows;
    const auto& terms=layout.terms;
    // Use identical wrapping for measuring and drawing variable-height rows.
    auto tagsHeight=[&](const Page& page,float start,int* measureHits=nullptr) {
        if(page.tags.empty() && page.fields.empty())return 0.f;
        float row=start;
        chips(page,x+39,row,w-39,ChipMode::Browse,measureHits);
        return row-start+32;
    };
    constexpr float tagStart=78, gap=12;
    if(layout.width!=w || layout.scale!=scale) {
        layout.width=w;layout.scale=scale;layout.height=0;
        int hits=0;
        for(auto& row:shown) {
            const auto& page=pages[row.page];
            row.top=layout.height;
            row.firstHit=hits;
            ++hits; // The page itself. Count chip targets as they wrap.
            layout.height+=tagStart+tagsHeight(page,0,&hits)+gap;
        }
    }
    if(shown.empty()) {
        text(x,y,f.sans,19,c.muted,!layout.problem.empty()?layout.problem:result?"No matching pages.":view==View::Stars?"Star a page to keep it here.":
            view==View::Trash?"The trash is empty.":"Start with a new page.",w);
        if(!result && view==View::All && button({x,y+45,134,39},G::Plus,"New page",true))next=[this]{edit();};
    }
    searchPick=std::clamp(searchPick,0,std::max(0,(int)shown.size()-1));
    const float origin=y;
    // Keyboard selection can be outside the rendered range after a mouse scroll.
    if(result && !shown.empty()) {
        const auto& pick=shown[searchPick];
        if(!menu && ui::IsKeyPressed(ImGuiKey_Enter,false))
            next=[this,target=pages[pick.page].id,separate=ui::GetIO().KeyCtrl]{go(View::Read,target,separate);};
        if(ui::IsKeyPressed(ImGuiKey_UpArrow)||ui::IsKeyPressed(ImGuiKey_DownArrow))
            ui::SetScrollFromPosY((origin+pick.top+38)*scale-ui::GetWindowPos().y,.5f);
    }
    const auto draw=ui::GetWindowDrawList();
    auto first=std::upper_bound(shown.begin(),shown.end(),draw->GetClipRectMin().y/scale-origin,
        [](float pos,const auto& row){return pos<row.top;});
    if(first!=shown.begin()) --first;
    // Keep hit IDs stable when rows above the viewport are skipped.
    if(first!=shown.end()) serial+=first->firstHit;
    for(auto it=first;it!=shown.end();++it) {
        y=origin+it->top;
        if(y>draw->GetClipRectMax().y/scale)break;
        const Page& p=pages[it->page];
        bool selected=result && searchPick==it-shown.begin();
        line(x,y,x+w,y,c.line);
        bool over;
        bool clicked=hit({x,y+3,w,70},&over);
        if(result && (clicked || ui::IsItemClicked(ImGuiMouseButton_Middle))) searchPick=int(it-shown.begin());
        pageClick(clicked,p.id);
        if(over||selected)box({x,y+3,w,70},c.tint,7);
        glyph(p.favorite?G::Star:G::FileText,x+7,y+17,20,p.favorite?c.gold:c.muted);
        text(x+39,y+14,f.bold,21,c.ink,p.title,w-168);
        auto label=dateLabel(p.updated);text(x+w-measure(f.sans,15,label)-8,y+19,f.sans,15,c.muted,label);
        auto summary=syntax::excerpt(p.body);
        if(result && !terms.empty()) {
            auto at=key(summary).find(terms.front());
            if(at!=string::npos && at>35 && at<summary.size()){
                size_t begin=at-32;
                while(begin<summary.size() && ((unsigned char)summary[begin]&192)==128)++begin;
                summary="…"+summary.substr(begin);
            }
        }
        text(x+39,y+45,f.sans,17,c.muted,summary,w-48);
        tagsHeight(p,y+tagStart);
    }
    finish(x,origin+layout.height+42);
}

void App::formatSelection(Request request) {
    request.active=true;format=std::move(request);
}
#include "completion.inl"

void App::insertMenu(float x,float y,float w) {
    if(button({x,y,w,34},G::Plus,w>36?"Insert":"",false,"Insert a reference, formatting or table"))
        ui::OpenPopup("##insert");
    if(!ui::IsPopupOpen("##insert"))return;
    vector<std::pair<string,string>> existing;
    syntax::Lines lines{editPage.body};
    while(lines.next())if(!lines.code && !lines.heading && !lines.quote)if(auto def=syntax::definition(lines.text))
        existing.emplace_back(def->target,syntax::excerpt(def->text,110));
    float h=123.f+34+8*35+(existing.empty()?0:34+35*std::min<size_t>(5,existing.size()));
    ui::SetNextWindowSize(pt(303,std::min(h,height-40)));
    ui::SetNextWindowPos(pt(std::min(width-315,x),std::clamp(y+36,12.f,std::max(12.f,height-h-12))));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,9*scale);
    if(ui::BeginPopup("##insert",ImGuiWindowFlags_NoMove)) {
        auto p=ui::GetWindowPos();
        x=p.x/scale+7;y=(p.y-ui::GetScrollY())/scale+7;
        auto item=[&](G icon,string label,string hint,Request request,string_view mark={}) {
            bool over;
            if(hit({x,y,278,35},&over,hint.c_str())) {
                formatSelection(std::move(request));ui::CloseCurrentPopup();
            }
            if(over)box({x,y,278,35},c.hover,6);
            if(mark.empty())glyph(icon,x+9,y+9,17,c.accent);
            else text(x+6,y+11,f.mono,14,c.accent,mark);
            text(x+37,y+8,f.sans,17,c.text,label,236);
            y+=35;
        };
        item(G::Files,"Embed article or section","{{Page}}  ·  {{Subwiki::Page#Heading}}",{"{{","}}","Page title",true});
        item(G::FileText,"Footnote","Add a numbered note after the selection",{"","","Add a note",false,false,'^'});
        item(G::BookOpen,"Citation","Add a reusable source with optional links",{"","","Author, title, year",false,false,'@'});
        if(!existing.empty()) {
            line(x+8,y+4,x+267,y+4,c.line);
            text(x+10,y+12,f.bold,14,c.muted,"USE AGAIN");y+=34;
            for(auto& [name,excerpt]:existing)
                item(G::Link2,"["+name+"]  "+excerpt,excerpt,{"","","",false,false,name.front(),name});
        }
        line(x+8,y+4,x+267,y+4,c.line);
        text(x+10,y+12,f.bold,14,c.muted,"FORMATTING");y+=34;
        item(G::List,"Nested bullet","** Item  ·  *** Deeper item",{"** ","","Item",true});
        item(G::FileText,"Hard line breaks","Keep each line and blank line",{"\"\"\"\n","\n\"\"\"","First line\nSecond line",true},"\"\"\"");
        item(G::FileText,"Table","Insert two columns with a header row",{"|!"," |!Value |\n| Item | Value |","Name",true},"|!|");
        item(G::BookOpen,"Table of contents","<<toc>> uses this page's title, or select a tag first\n<<toc \"My Writings\" heading=\"Master list\" count>>\n<<toc Essays also=\"Science\" exclude=\"Draft\" count>>\n<<toc field=\"Status=Played\" exclude-field=\"Year=2004\" count>>\n<<toc Games field=\"Year=2004\" or field=\"Game year=2004\">>\nflat or expanded  ·  sort=created or sort=modified  ·  reverse",{"<<toc",">>","",true});
        item(G::FileText,"Strikethrough","~~text~~",{"~~","~~","text"},"~~");
        item(G::FileText,"Superscript","km^^2^^",{"^^","^^","2"},"^^");
        item(G::FileText,"Underline","__text__",{"__","__","text"},"__");
        item(G::Quote,"Quotation block","Add an optional source after the closing <<<",{"<<<\n","\n<<<","Quotation",true});
        finish(x,y+5);
        ui::EndPopup();
    }
    ui::PopStyleVar();
}

void App::editor(float x,float y,float w,float bottom) {
    const bool showing=preview || articleFind.open;
    ui::PushID(editorId.c_str());
    tagsInput=ui::GetID("##tags");
    bodyInput=ui::GetID("##body");
    bool changed=field("##title",{x,y,w,58},editPage.title,"Untitled page",f.serif,std::clamp(w*.06f,35.f,49.f),
        focusEditor && editPage.title.empty() && !articleFind.selection);
    editingTitle=ui::IsItemActive();
    finishedTitle=editPage.version && ui::IsItemDeactivatedAfterEdit();
    if(ui::IsItemActive() && ui::IsKeyPressed(ImGuiKey_Enter))focusEditor=true;
    y+=70;
    glyph(G::Tag,x,y+9,18,c.muted);
    float cw=w<640?36.f:141.f;
    changed|=field("##tags",{x+30,y,w-cw-156,36},editTags,w<640?"Add tags":"Add tags, separated by commas",f.sans,18);
    if(button({x+w-cw-116,y,112,36},G::Plus,"Add field",false,"Add a field and value")) {
        fieldEditor={};
        ui::OpenPopup("##field-editor");
    }
    if(button({x+w-cw,y,cw,36},editPage.cover?G::ImageOff:G::Image,
              w<640?"":editPage.cover?"Remove cover":"Add cover",false,"Toggle landscape cover")) {
        editPage.cover=!editPage.cover;changed=true;
    }
    y+=52;
    if(!editPage.fields.empty()) {
        chips(editPage,x,y,w,ChipMode::EditFields);
        y+=42;
    }
    changed|=fieldPopup();
    if(!note.empty()) {text(x,y,f.sans,16,c.accent,note,w);y+=28;}
    line(x,y,x+w,y,c.line);y+=8;
    float pen=x;
    auto tool=[&](G symbol,const char* help,Request r) {
        if(!showing && button({pen,y,32,34},symbol,{},false,help))formatSelection(r);
        pen+=w>550?38:32;
    };
    tool(G::Bold,"Bold (Ctrl+B)  ·  **text** or ''text''",{"**","**","bold"});
    tool(G::Italic,"Italic (Ctrl+I)  ·  *text* or //text//",{"*","*","italic"});
    tool(G::Heading2,"Heading (!!)",{"!! ","","Heading",true});
    tool(G::List,"Bullet list",{"- ","","Item",true});
    tool(G::ListOrdered,"Numbered list",{"1. ","","Item",true});
    tool(G::Quote,"Quotation",{"> ","","Quote",true});
    tool(G::Code,"Inline code",{"`","`","code"});
    tool(G::Link2,"Type [[ to search pages\n[[Page#Heading]]  ·  [[label|Page]]  ·  [[Subwiki::Page]]",{"[[","]]","Page title"});
    const float pw=w<410?36.f:103.f;
    if(!showing)insertMenu(pen,y,x+w-pw-pen>=102?92.f:34.f);
    if(button({x+w-pw,y,pw,34},showing?G::Pencil:G::Eye,pw==36?"":showing?"Write":"Preview",false,"Toggle preview")){
        preview=!showing;articleFind={};focusEditor=true;
    }
    y+=42;line(x,y,x+w,y,c.line);y+=19;
    if(showing) {
        if(editPage.cover) {
            auto h=w/4.6f;
            ui::GetWindowDrawList()->AddImageRounded(cover,pt(x,y),pt(x+w,y+h),{0,.16f},{1,.81f},0xffffffff,10*scale);
            y+=h+18;
        }
        y=markup(x,y,w,editPage);
        finish(x,y+45);
    } else {
        cursor(x,y);
        float h=std::max(145.f,bottom-y-74);
        ui::PushFont(f.sans,24*scale);
        if((focusEditor && (!editPage.title.empty() || articleFind.selection)) || format.active)ui::SetKeyboardFocusHere();
        completionKeys(*this);
        auto toolbar=[](ImGuiInputTextCallbackData* data)->int{
            auto& app=*static_cast<App*>(data->UserData);
            if(app.restoreCaret>=0) {
                int pos=std::min(app.restoreCaret,data->BufTextLen);
                while(pos>0 && ((unsigned char)data->Buf[pos]&192)==128) --pos;
                data->SelectionStart=data->SelectionEnd=data->CursorPos=pos;
                app.restoreCaret=-1;
            }
            app.findSelection(*data);
            if(app.applyTextCommand(*data)) {
                app.completion={};
                app.bodyCaret=data->CursorPos;
                return 0;
            }
            auto& r=app.format;
            if(!r.active) {
                completeLink(app,*data);
                app.bodyCaret=data->CursorPos;
                return 0;
            }
            app.completion={};
            int begin=std::min(data->SelectionStart,data->SelectionEnd);
            int end=std::max(data->SelectionStart,data->SelectionEnd);
            // ImGui may leave both selection endpoints at an earlier
            // completion after more typing. The caret is authoritative.
            if(begin==end)begin=end=data->CursorPos;
            if(r.note) {
                string name=r.reuse;
                if(name.empty()) {
                    std::set<string> reserved;
                    syntax::Lines lines{string_view(data->Buf,data->BufTextLen)};
                    while(lines.next())if(!lines.code)while(!lines.text.empty()) {
                        auto part=syntax::nextSpan(lines.text);
                        if(part.kind==syntax::Span::Note)reserved.insert(key(part.target));
                    }
                    for(int n=1;;++n) {
                        name=string(1,r.note)+std::to_string(n);
                        if(!reserved.contains(name))break;
                    }
                }
                auto marker="["+name+"]";
                data->InsertChars(end,marker.c_str());
                int start=end+(int)marker.size();
                if(r.reuse.empty()) {
                    string entry="\n\n"+marker+": "+r.placeholder;
                    data->InsertChars(data->BufTextLen,entry.c_str());
                    start=data->BufTextLen-int(r.placeholder.size());
                }
                data->SelectionStart=start;
                data->CursorPos=data->SelectionEnd=start+int(r.placeholder.size());
                app.bodyCaret=data->CursorPos;
                r.active=false;return 0;
            }
            string selected=begin==end?r.placeholder:string(data->Buf+begin,end-begin);
            if(r.before=="<<toc" && !selected.empty()) {
                selected=trim(selected);
                if(selected.empty() || selected.find_first_of("\r\n")!=string::npos) {
                    begin=end;selected.clear();
                } else {
                    r.before+=' ';
                    selected=syntax::tocArgument(selected);
                }
            }
            if(r.block && !r.after.empty() && end<data->BufTextLen && data->Buf[end]!='\n')r.after+='\n';
            if(r.block && begin>0 && data->Buf[begin-1]!='\n')r.before.insert(0,"\n");
            string value=r.before+selected+r.after;
            data->DeleteChars(begin,end-begin);
            data->InsertChars(begin,value.c_str());
            data->SelectionStart=begin+(int)r.before.size();
            data->CursorPos=data->SelectionEnd=data->SelectionStart+(int)selected.size();
            app.bodyCaret=data->CursorPos;
            r.active=false;return 0;
        };
        changed|=ui::InputTextMultiline("##body",&editPage.body,pt(w,h),
            ImGuiInputTextFlags_WordWrap|ImGuiInputTextFlags_CallbackAlways|ImGuiInputTextFlags_CallbackEdit|
            ImGuiInputTextFlags_AllowTabInput,toolbar,this);
        inputCaret();
        inputMenu(bodyInput,editPage.body,true);
        ui::PopFont();
        if(editPage.body.empty() && !ui::IsItemActive())text(x,y,f.sans,22,c.muted,"Start writing…");
        drawCompletion(*this,{x,y,w,h});
        y+=h+13;
        line(x,y,x+w,y,c.line);
        text(x,y+13,f.sans,15,c.muted,"[[Link]]  ·  {{Embed}}  ·  <<toc>>  ·  [^Note]  ·  [@Source]  ·  ! Heading  ·  !! Subheading",w);
        finish(x,y+36);
    }
    focusEditor=false;
    ui::PopID();
    if(changed)checkpoint();
}

void App::timeline(float x,float y,float w) {
    text(x,y,f.serif,42,c.ink,historyPage.empty()?"History":"Page history");
    y+=57;
    if(auto p=find(historyPage)) {text(x,y,f.bold,19,c.accent,p->title,w);y+=33;}
    string day;
    for(int i=(int)log.size()-1;i>=0;--i) {
        auto& p=log[i];
        string date=dateLabel(p.updated);
        if(day!=date) {day=date;y+=19;text(x,y,f.bold,17,c.muted,day);y+=31;}
        line(x,y,x+w,y,c.line);
        bool over;
        if(hit({x,y+2,w,78},&over))next=[this,i]{pick=i;fullRevision=prior[i]<0;go(View::Revision);};
        if(over)box({x,y+2,w,78},c.tint,7);
        glyph(p.deleted?G::Trash2:p.version==1?G::FilePlus2:G::History,x+8,y+29,21,c.muted);
        text(x+41,y+16,f.bold,19,c.ink,p.title,w-158);
        string details=p.byCodex?"Codex  ·  ":"";
        details+=p.description(prior[i]<0?nullptr:&log[prior[i]])+"  ·  Version "+std::to_string(p.version);
        if(auto cur=find(p.id);cur && p.version==cur->version)details+="  ·  Current";
        text(x+41,y+43,f.sans,16,c.muted,details,w-150);
        text(x+w-104,y+29,f.sans,16,c.muted,dateLabel(p.updated,true).substr(day.size()+3));
        glyph(G::ChevronRight,x+w-22,y+30,17,c.muted);y+=82;
    }
    finish(x,y+64);
}

// Skip shared lines using a bounded longest common subsequence. Very large
// rewrites show the changed ranges directly to keep memory bounded.
static vector<std::pair<bool,string>> differences(const string& before,const string& after) {
    auto a=split(before,'\n'),b=split(after,'\n');
    size_t start=0;
    while(start<std::min(a.size(),b.size()) && a[start]==b[start]) ++start;
    while(a.size()>start && b.size()>start && a.back()==b.back()){a.pop_back();b.pop_back();}
    size_t m=a.size()-start,n=b.size()-start;
    vector<std::pair<bool,string>> result;
    if((m+1)*(n+1)>500000) {
        for(size_t i=start;i<a.size();++i)result.emplace_back(false,a[i]);
        for(size_t j=start;j<b.size();++j)result.emplace_back(true,b[j]);
        return result;
    }
    vector<unsigned> lengths((m+1)*(n+1));
    auto at=[&](size_t i,size_t j)->unsigned&{return lengths[i*(n+1)+j];};
    for(size_t i=m;i-->0;) for(size_t j=n;j-->0;)
        at(i,j)=a[start+i]==b[start+j]?at(i+1,j+1)+1:std::max(at(i+1,j),at(i,j+1));
    for(size_t i=0,j=0;i<m||j<n;) {
        if(i<m && j<n && a[start+i]==b[start+j]) {++i;++j;}
        else if(j==n || (i<m && at(i+1,j)>=at(i,j+1)))result.emplace_back(false,a[start+i++]);
        else result.emplace_back(true,b[start+j++]);
    }
    return result;
}
void App::version(float x,float y,float w) {
    const Page& p=log.at(pick);
    auto old=prior[pick]<0?nullptr:&log[prior[pick]];
    auto current=find(p.id);
    text(x,y,f.serif,37,c.ink,"Version "+std::to_string(p.version)+(current->version==p.version?"  ·  Current":""));
    y+=54;
    text(x,y,f.sans,17,c.muted,dateLabel(p.updated,true)+(p.byCodex?"   ·   Codex":"")+"   ·   "+p.description(old),w);y+=36;
    pageClick(button({x,y,135,35},G::FileText,"Open page",false,nullptr,true),p.id);
    if(!p.deleted && !p.sameContent(*current) && button({x+146,y,165,35},G::RotateCcw,"Restore version",true))
        next=[this]{
            if(!confirm(L"Restore this version as a new revision? Existing history will be kept."))return;
            auto p=log[pick];int from=p.version;p.version=find(p.id)->version;
            saveNewState(p,from);message("Version restored");
        };
    y+=53;
    if(old) {
        if(flat({x,y,98,34},"Changes",!fullRevision)) fullRevision=false;
        if(flat({x+103,y,98,34},"Full page",fullRevision))fullRevision=true;
        y+=53;
    }
    if(fullRevision||!old) y=article(x,y,w,p,false);
    else {
        text(x,y,f.serif,29,c.ink,p.title,w);y+=47;
        auto heading=[&](string label){text(x,y,f.bold,17,c.secondary,label);y+=29;};
        auto part=[&](bool added,string_view value){
            auto* dl=ui::GetWindowDrawList();dl->ChannelsSplit(2);dl->ChannelsSetCurrent(1);
            auto ink=added?c.accent:c.danger;
            text(x+12,y+9,f.bold,20,ink,added?"+":"−");
            auto bottom=paragraphs(x+35,y+6,w-50,value,f.sans,18,26,ink)+6;
            dl->ChannelsSetCurrent(0);box({x,y,w,bottom-y},added?c.active:c.removed,4);
            dl->ChannelsMerge();y=bottom+2;
        };
        auto pair=[&](string field,string a,string b){if(a!=b){heading(field);part(false,a);part(true,b);y+=18;}};
        auto yes=[](bool value){return value?"Yes":"No";};
        pair("Title",old->title,p.title);
        if(old->showTagChange(p)) pair("Tags",join(old->tags,", "),join(p.tags,", "));
        pair("Fields",fieldText(old->fields),fieldText(p.fields));
        pair("Cover",yes(old->cover),yes(p.cover));pair("Favorite",yes(old->favorite),yes(p.favorite));
        pair("In trash",yes(old->deleted),yes(p.deleted));
        if(p.body!=old->body) {
            heading("Text");
            for(auto& [added,value]:differences(old->body,p.body))part(added,value);
        }
    }
    finish(x,y+58);
}
float App::caretSettings(float x,float y,float w) {
    auto value=caret;
    const bool stacked=w<680;
    const float controls=stacked?w:std::round(w*.59f);
    const float start=x+128,end=x+controls;
    if(button({x+w-87,y-46,87,34},G::RotateCcw,"Reset",false,"Reset caret settings")) value={};

    text(x,y+8,f.sans,18,c.text,"Blink caret");
    bool over=false;
    if(hit({start,y,94,36},&over)) value.blink=!value.blink;
    box({start,y+6,44,24},caret.blink?c.primary:c.muted,12);
    dot(start+(caret.blink?32:12),y+18,over?10:9,rgb(0xffffff));
    text(start+55,y+9,f.bold,17,c.secondary,caret.blink?"On":"Off");

    const float mid=y+67,first=start+50,last=end-48;
    text(x,mid-10,f.sans,18,caret.blink?c.text:c.muted,"Blink speed");
    text(start,mid-9,f.sans,16,c.muted,"Slow");
    text(end-measure(f.sans,16,"Fast"),mid-9,f.sans,16,c.muted,"Fast");
    const int span=CaretStyle::slowest-CaretStyle::fastest;
    if(caret.blink) {
        hit({first-12,mid-18,last-first+24,36},&over);
        if(ui::IsItemActive()) {
            ui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float t=std::clamp((ui::GetIO().MousePos.x/scale-first)/(last-first),0.f,1.f);
            value.periodMs=CaretStyle::slowest-(int)std::round(t*span/CaretStyle::step)*CaretStyle::step;
        }
    } else over=false;
    float thumb=first+(last-first)*(CaretStyle::slowest-value.periodMs)/span;
    box({first,mid-2,last-first,4},c.line,2);
    if(caret.blink)box({first,mid-2,thumb-first,4},c.accent,2);
    dot(thumb,mid,over?10:9,caret.blink?c.accent:c.line);
    dot(thumb,mid,4,c.paper);

    text(x,y+106,f.sans,18,c.text,"Thickness");
    float cell=(end-start-8)/CaretStyle::maxWidth;
    box({start,y+94,end-start,44},c.surface,9,c.line);
    for(int i=1;i<=CaretStyle::maxWidth;i++) {
        Rect r{start+4+(i-1)*cell,y+98,cell,36};
        if(hit(r,&over)) value.pixels=i;
        bool selected=caret.pixels==i;
        if(selected || over)box(r,selected?c.active:c.hover,6);
        auto ink=selected?c.accent:c.secondary;
        auto p=pt(r.x+cell/2-10,r.y+9);
        ui::GetWindowDrawList()->AddRectFilled(p,{p.x+i,p.y+18*scale},ink);
        text(r.x+cell/2+2,r.y+9,f.bold,16,ink,std::to_string(i));
    }
    if(value!=caret) next=[this,value]{setCaret(value);};

    const float px=stacked?x:end+36,py=stacked?y+158:y;
    const float pw=x+w-px;
    box({px,py,pw,138},c.tint,10,c.line);
    text(px+22,py+18,f.bold,14,c.muted,"LIVE PREVIEW");
    const char* sample="A quiet moment";
    text(px+22,py+53,f.sans,22,c.ink,sample);
    float size=faceSize(f.sans,22);
    auto pos=pt(px+24+measure(f.sans,22,sample),py+53+(22-size/scale)/2);
    drawCaret(ui::GetWindowDrawList(),pos,size);
    string info=std::to_string(caret.pixels)+" px  ·  ";
    if(caret.blink) info+=std::to_string(caret.periodMs/1000)+"."+std::to_string(caret.periodMs%1000/100)+" s per blink";
    else info+="Steady";
    text(px+22,py+100,f.sans,16,c.secondary,info);
    return py+166;
}
void App::settings(float x,float y,float w) {
    text(x,y,f.serif,44,c.ink,"Settings");y+=74;
    auto heading=[&](string title){
        line(x,y,x+w,y,c.line);y+=21;text(x,y,f.bold,21,c.ink,title);y+=37;
    };
    auto para=[&](string_view s){y=paragraphs(x,y,w,s,f.sans,18,26,c.secondary)+15;};
    heading("Appearance");
    const float segment=std::min(112.f,(w-8)/3);
    box({x,y,segment*3+8,44},c.surface,9,c.line);
    auto option=[&](Appearance mode,float offset,const char* label,G icon){
        Rect r{x+4+offset*segment,y+4,segment,36};
        bool over;
        if(hit(r,&over))next=[this,mode]{setAppearance(mode);};
        bool selected=appearance==mode;
        if(selected || over)box(r,selected?c.active:c.hover,6);
        Color ink=selected?c.accent:c.secondary;
        float start=r.x+(segment-25-measure(f.bold,17,label))/2;
        glyph(selected?G::Check:icon,start,r.y+9,18,ink);
        text(start+25,r.y+9,f.bold,17,ink,label);
    };
    option(Appearance::System,0,"System",G::Settings);
    option(Appearance::Light,1,"Light",G::Sun);
    option(Appearance::Dark,2,"Dark",G::Moon);
    y+=54;
    para(appearance==Appearance::System
        ? (dark?"Following Windows · Dark":"Following Windows · Light")
        : "Choose System to follow the Windows app theme.");
    y+=7;heading("Text caret");
    y=caretSettings(x,y,w);
    heading("Full backups");
    para("Each file includes all subwikis, notes, calendar events, history, trash and settings. Meditations keeps the last 3 daily backups in Backups\\Automatic. Manual backups stay until you remove them.");
    if(button({x,y,168,37},G::Save,"Quick backup",true))next=[this]{quickBackup();};
    if(button({x+178,y,154,37},G::ArchiveRestore,"Restore all…",false,"Choose a full backup",true))
        next=[this]{chooseRestore();};
    bool narrow=w<515;
    if(button({x+342,y,narrow?40.f:173.f,37},G::Files,narrow?"":"Open backups",false,"Open the Backups folder",true))
        next=[this]{openBackups();};
    y+=50;
    text(x,y,f.sans,16,c.muted,utf8(backupFolder().wstring()),w);
    y+=26;
    if(!daily.problem.empty()) {
        y=paragraphs(x,y,w,"Automatic backup will retry in 15 minutes. "+daily.problem,f.sans,16,22,c.danger)+18;
    } else {
        bool busy=daily.work.valid();
        glyph(busy?G::Clock3:G::CheckCircle2,x,y,16,c.accent);
        text(x+23,y-1,f.sans,16,c.accent,busy || daily.day.empty()?"Checking daily backup…":
            "Daily backup saved  ·  "+daily.day,w-23);
        y+=38;
    }
    heading("Single subwiki backups");
    para("Save the current subwiki as JSON, including all versions and trashed pages. Importing merges matching histories and keeps conflicting pages as copies.");
    if(button({x,y,166,37},G::Download,"Create backup",true))next=[this]{exportSubwiki(currentWiki,ExportFormat::Backup);};
    if(button({x+176,y,162,37},G::Upload,"Import backup",false,nullptr,true))next=[this]{importFile();};
    y+=63;heading("Local storage");
    para("All subwikis and their history are saved in "+utf8((folder/L"Meditations.sqlite3").wstring())+".");
    if(button({x,y,183,37},G::Files,"Open data folder",false,nullptr,true))
        next=[this]{ShellExecuteW(window,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);};
    y+=63;heading("TiddlyWiki");
    para("Open an HTML wiki or JSON export in a new subwiki named after the file. Pages keep their tags and dates. Images and system tiddlers are skipped.");
    if(button({x,y,202,37},G::Upload,"Import TiddlyWiki",false,nullptr,true))
        next=[this]{importTiddlyWiki(choose(window,false,FileKind::TiddlyWiki));};
    y+=63;
    if(std::any_of(pages.begin(),pages.end(),[](auto& p){return p.example && p.version==1 && !p.deleted;})) {
        heading("Example pages");para("Only untouched examples will move to the trash.");
        if(button({x,y,242,37},G::Trash2,"Move examples to trash",false,nullptr,true))next=[this]{
            if(confirm(L"Move untouched examples to the trash?")) {db().removeExamples();reload();go(View::All);}
        };
        y+=63;
    }
    heading("Keyboard shortcuts");
    para("Ctrl+A   Select all     ·     Ctrl+C   Copy     ·     Ctrl+X   Cut     ·     Ctrl+V   Paste");
    para("Ctrl+N   New page     ·     Ctrl+K   Search     ·     Ctrl+Enter   Return to reading     ·     Ctrl+,   Settings");
    para("Ctrl+T   New tab     ·     Ctrl+W   Close tab     ·     Ctrl+Tab   Next tab     ·     Ctrl+Shift+Tab   Previous tab");
    para("Ctrl+Shift+M   Check the current subwiki for maintenance issues");
    para("Ctrl+F   Find on page     ·     Ctrl+Shift+F   Search all subwikis     ·     Ctrl+H   Find and replace");
    para("Alt+Left   Back     ·     Alt+Right   Forward     ·     Each tab has its own navigation history.");
    para("Ctrl-click or middle-click a page to open it in a new tab. Right-click a tab to pin or unpin it.");
    finish(x,y+60);
}
} // namespace wiki
