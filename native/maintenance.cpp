#include "app.h"
#include "markup.h"
#include <chrono>
#include <unordered_set>

namespace wiki::maintenance {
namespace {
bool wordChar(unsigned char c) {
    return c>=128 || (c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';
}
size_t termAt(string_view text,string_view term) {
    for(size_t pos=0;(pos=text.find(term,pos))!=text.npos;pos+=term.size()) {
        auto end=pos+term.size();
        if((pos==0 || !wordChar(text[pos-1])) && (end==text.size() || !wordChar(text[end]))) return pos;
    }
    return text.npos;
}
string_view task(string_view text,bool heading,size_t* marker=nullptr) {
    if(text.starts_with("[ ]") || text.starts_with("- [ ]") || text.starts_with("* [ ]") ||
       text.starts_with("+ [ ]") || text.starts_with("☐")) return "Unchecked task";
    if(text=="..." || text=="…" || text=="???" || text=="placeholder" || text=="stub") return "Placeholder text";
    if(text.starts_with("temporary notes") || text.starts_with("temporary page") ||
       text.starts_with("temp notes") || text.starts_with("draft of ") ||
       (heading && (text=="draft" || text=="temporary" || text.starts_with("draft: "))))
        return "Possible draft or temporary notes";
    for(auto term:{"todo","to-do","fixme","tbd","to be determined","to be written","work in progress",
                   "under construction","wip","finish later","to be completed","needs expansion"})
        if(auto at=termAt(text,term);at!=text.npos) {
            if(marker)*marker=at;
            return "Unfinished work marker";
        }
    return {};
}
bool trailsOff(string_view text) {
    if(text.size()<24 || std::count(text.begin(),text.end(),' ')<5) return false;
    for(auto end:{" and"," because"," with"," or"," of"," the"," to"," which"," such as"," is a"," for the",
                  " but"," was a"," when"," including"," in the"," from the"," due to"})
        if(text.ends_with(end))return true;
    return false;
}
string snippet(string_view s,size_t at) {
    if(at<160) return syntax::excerpt(s,260);
    auto start=at-105;
    while(start && ((unsigned char)s[start]&192)==128) --start;
    return "…"+syntax::excerpt(s.substr(start),260);
}

void structure(const Page& p,size_t index,bool connected,Results& result) {
    auto& rows=result.rows;
    if(!connected)
        rows.push_back({Check::Orphans,index,string::npos,"No incoming links or parent page",
            "Outside the table of contents. Consider linking here or adding a parent page as a tag."});
    // Keep the first actionable example per article. A later scan can surface
    // the next marker once this one has been dealt with.
    string reason,example;
    size_t position=string::npos;
    if(auto r=task(key(p.title),true);!r.empty()) {reason=r;example=p.title;}
    bool visible=false,hasBody=false;
    string last;
    size_t lastAt=string::npos;
    syntax::Lines lines{p.body};
    std::unordered_set<string> links;
    while(lines.next()) {
        if(lines.toc) {visible=hasBody=true;last.clear();continue;}
        auto s=syntax::strip(lines.text);
        if(s.empty() || (!lines.code && (s=="---" || s=="***"))) continue;
        visible=true;
        if(!lines.heading) hasBody=true;
        if(lines.code) {last.clear();continue;}
        auto line=s;
        const size_t offset=size_t(line.data()-p.body.data());
        // Keep the byte positions of the source while masking links and code.
        // ASCII case folding is sufficient for the English work markers.
        string plain(line);
        while(!s.empty()) {
            size_t start=line.size()-s.size();
            auto span=syntax::nextSpan(s,lines.embed);
            if(span.kind==syntax::Span::PageLink && links.emplace(key(span.target)).second)
                result.links.push_back({index,size_t(span.text.data()-p.body.data()),string(span.target)});
            if(span.kind!=syntax::Span::Text) {
                if(lines.heading && span.kind==syntax::Span::PageLink) hasBody=true;
                std::fill(plain.begin()+start,plain.end()-s.size(),'|');
            }
        }
        last.clear();
        if(!reason.empty()) continue;
        for(auto& ch:plain)if(ch>='A' && ch<='Z')ch+='a'-'A';
        size_t at=line.find_first_not_of("*+-> \t");
        if(at==line.npos)at=0;
        if(auto flag=task(plain,lines.heading!=0,&at);!flag.empty()) {
            reason=flag;example=snippet(line,at);position=offset+at;
        } else if(!lines.heading && !line.starts_with('>') && trailsOff(plain)) {
            at=line.rfind(' ')+1;
            last=snippet(line,at);lastAt=offset+at;
        }
    }
    if(!visible) {
        rows.push_back({Check::Empty,index,string::npos,"No page text",
            "This page may be a placeholder or a category used to organise other pages."});
        return;
    }
    if(reason.empty() && !hasBody) {reason="Headings without body text";example=syntax::excerpt(p.body,260);}
    if(reason.empty() && !last.empty()) {
        reason="Last sentence may be incomplete";example=last;position=lastAt;
    }
    if(!reason.empty())rows.push_back({Check::Unfinished,index,string::npos,reason,example,{},position});
}
} // namespace

Results scan(const vector<Page>& pages,const vector<bool>& connected,std::atomic<int>& phase,std::stop_token stop) {
    Results result;
    for(size_t i=0;i<pages.size();++i) {
        if(stop.stop_requested()) return {};
        if(!pages[i].deleted) structure(pages[i],i,connected[i],result);
    }
    phase=1;
    warnings(pages,result.rows,stop);
    if(stop.stop_requested()) return {};
    phase=2;
    duplicates(pages,result.rows,stop);
    return result;
}
} // namespace wiki::maintenance

namespace wiki {
namespace {
using maintenance::Check;
using maintenance::Finding;

// Ignore a particular observation, independent of page order, scroll position
// and the rest of the text. Store only a compact identifier in wiki settings.
string identity(const Finding& f,const vector<Page>& pages) {
    uint64_t h=14695981039346656037ull;
    auto add=[&](string_view s) {
        for(unsigned char c:s)h=(h^c)*1099511628211ull;
        h=(h^255)*1099511628211ull;
    };
    add(std::to_string(int(f.kind)));
    // A tag finding belongs to the tag. The example page may change.
    if(f.kind!=Check::Tags) {
        string_view a=pages[f.first].id,b;
        if(f.second!=string::npos)b=pages[f.second].id;
        if(b<a)std::swap(a,b);
        add(a);add(b);
    }
    if(!f.evidence.empty())add(f.evidence);
    else if(f.kind!=Check::Orphans && f.kind!=Check::Empty && f.kind!=Check::Pages) {
        add(f.reason);
        add(std::min(f.detail,f.other));
        add(std::max(f.detail,f.other));
    }
    return std::to_string(h);
}
}

void App::invalidateAudit() {
    auto& a=audit;
    if(a.worker.joinable()) {
        a.worker.request_stop();
        a.worker.join();
    }
    a.phase=0;a.result={};
    a.ready=false;a.error.clear();a.scanned.clear();
    a.active=a.ignoredCount=a.unavailable=a.unchecked=0;
    a.rows.clear();a.links.clear();a.search.clear();a.ignored.clear();
    a.visible.clear();a.counts.fill(0);a.applied.reset();
}
void App::rescan() {
    invalidateAudit();
    auto& a=audit;
    try {
        for(auto& item:split(db().setting("maintenance_ignored_v1"),'\n'))
            if(!item.empty())a.ignored.insert(item);
        vector<bool> connected(pages.size());
        for(size_t i=0;i<pages.size();++i) {
            if(pages[i].deleted)continue;
            ++a.active;
            if(!linkedFrom[i].empty())connected[i]=true;
            for(auto child:contentsChildren.at(i))connected[child]=true;
        }
        for(const auto& root:contents)connected[byId.at(root)]=true;
        // Only this immutable snapshot crosses the thread boundary. SQLite,
        // ImGui, and the live link/alias indexes stay on the main thread.
        std::packaged_task<maintenance::Results(std::stop_token)> work(
            [copy=pages,connected=std::move(connected),&phase=a.phase](std::stop_token stop) {
                return maintenance::scan(copy,connected,phase,stop);
            });
        a.result=work.get_future();
        a.worker=std::jthread(std::move(work));
    } catch(const std::exception& ex) {a.error=ex.what();}
}

void App::advanceAudit() {
    auto& a=audit;
    if(a.ready || !a.error.empty())return;
    using namespace std::chrono;
    try {
        if(!a.result.valid() && !a.worker.joinable())rescan();
        if(!a.error.empty())return;
        if(a.result.valid()) {
            if(a.result.wait_for(milliseconds(0))!=std::future_status::ready) {
                caretDelay=std::min(caretDelay,DWORD(35));
                return;
            }
            auto completed=a.result.get();
            a.rows=std::move(completed.rows);a.links=std::move(completed.links);
            a.phase=3;
        }
        // Resolve references in small batches with the reader's own rules,
        // including cross-wiki aliases, literal # titles and local headings.
        auto until=steady_clock::now()+milliseconds(6);
        while(a.unchecked<a.links.size()) {
            const auto& link=a.links[a.unchecked++];
            auto state=linkState(link.address,&pages[link.source]);
            if(state==LinkState::Unavailable) ++a.unavailable;
            else if(state!=LinkState::Found) {
                string reason=state==LinkState::MissingWiki?"Subwiki not found":
                    state==LinkState::MissingSection?"Heading not found":"Page not found";
                a.rows.push_back({Check::Links,link.source,string::npos,reason,link.address,{},
                    link.offset,string::npos,key(link.address)});
            }
            if(steady_clock::now()>until) {
                caretDelay=std::min(caretDelay,DWORD(1));
                return;
            }
        }
        a.worker.join();
        a.links.clear();
        Strings titles;
        titles.reserve(pages.size());
        for(const auto& page:pages)titles.push_back(key(page.title));
        std::sort(a.rows.begin(),a.rows.end(),[&](const Finding& lhs,const Finding& rhs) {
            return std::tie(lhs.kind,titles[lhs.first],lhs.offset,lhs.reason,lhs.detail) <
                   std::tie(rhs.kind,titles[rhs.first],rhs.offset,rhs.reason,rhs.detail);
        });
        std::unordered_set<string> seen;
        for(auto& f:a.rows)f.key=identity(f,pages);
        std::erase_if(a.rows,[&](const Finding& f){
            return !seen.insert(f.key).second;
        });
        for(const auto& r:a.rows) {
            string s=titles[r.first]+"\n"+key(r.reason+"\n"+r.detail+"\n"+r.other);
            if(r.second!=string::npos)s+="\n"+titles[r.second];
            a.search.push_back(std::move(s));
        }
        a.scanned=dateLabel(timestamp(),true);
        a.ready=true;
    } catch(const std::exception& ex) {a.error=ex.what();}
}
void App::ignoreFinding(string id,bool ignore) {
    auto updated=audit.ignored;
    if(ignore)updated.insert(id);
    else updated.erase(id);
    db().setting("maintenance_ignored_v1",join(Strings(updated.begin(),updated.end()),"\n"));
    audit.ignored=std::move(updated);
    audit.applied.reset();
    if(!tabs.empty())tabs[currentTab].review.expanded.clear();
    tabsChanged=true;
    message(ignore?"Finding moved to Ignored":"Finding returned to Open");
}
} // namespace wiki
