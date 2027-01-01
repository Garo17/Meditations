// Included by reader.cpp. A rendering never rewrites its host or sources.
Reading::Row& Reading::append(string_view body,size_t raw,size_t scope,Kind kind) {
    size_t at=text.size();
    text+=body;
    text+='\n';
    rows.push_back({at,body.size(),raw,scope,kind});
    return rows.back();
}
const Reading::Row* Reading::rowAt(size_t offset) const {
    auto pos=std::upper_bound(rows.begin(),rows.end(),offset,
        [](size_t at,const Row& row){return at<row.start;});
    return pos==rows.begin()?nullptr:&*--pos;
}
size_t Reading::sourceAt(size_t offset,bool* embedded) const {
    auto row=rowAt(offset);
    if(!row)return 0;
    bool generated=row->generated();
    if(embedded)*embedded=generated;
    return row->source+(generated?0:offset-row->start);
}
void Reading::revealEntry(size_t offset) {
    auto row=rowAt(offset);
    if(!row || row->kind!=Contents)return;
    for(size_t i=entries[row->index].parent;i!=string::npos;i=entries[i].parent)
        entries[i].open=true;
}

// Interpret relative links inside an embed in the source's namespace, not
// the host's. The normal reader still owns previews, missing links and tabs.
string App::readingAddress(string_view address) const {
    if(!readingRow || !readingRow->scope)return string(address);
    auto& scope=reading.scopes[readingRow->scope];
    auto target=linkTarget(address,scope.wiki);
    if(!target || target->wiki!=scope.wiki)return string(address);
    string result=scope.wiki==currentWiki?"":subwikis[scope.wiki].name+"::";
    result+=target->title.empty()?string_view(scope.title):target->title;
    if(!target->section.empty()) {result+='#';result+=target->section;}
    return result;
}

void App::appendContents(Reading& doc,size_t scope,size_t raw,const syntax::Toc& toc,size_t& work,size_t& bytes) {
    const auto& source=doc.scopes[scope];
    const auto& first=toc.groups.front();
    const bool simple=toc.groups.size()==1 && first.filters.empty();
    const auto& tag=first.tag.empty()?source.title:first.tag;
    auto root=key(tag);
    if(root.empty() && simple) {
        doc.append("Give this page a title or specify a tag.",raw,scope,Reading::Notice);
        return;
    }
    const auto& list=linkTitles(source.wiki);
    const auto* index=&contentsChildren;
    if(source.wiki!=currentWiki) {
        auto& remote=remoteIndexes.at(source.wiki);
        if(!remote.contents)remote.contents.emplace().build(list);
        index=&*remote.contents;
    }
    // Apply the query only to direct matches. Children still follow titles.
    // Keep the index fast path for ordinary tag lists.
    vector<size_t> filtered;
    if(!simple) {
        for(const auto& group:toc.groups) {
            auto consider=[&](size_t i) {
                if(list[i].deleted || index->titles[i]==root)return;
                for(const auto& filter:group.filters)if(!filter.matches(list[i]))return;
                filtered.push_back(i);
            };
            if(group.tag.empty()) {
                for(size_t i=0;i<list.size();++i)consider(i);
            } else {
                for(auto i:index->tagged(key(group.tag)))consider(i);
            }
        }
        if(toc.groups.size()>1 || first.tag.empty()) {
            std::sort(filtered.begin(),filtered.end(),[&](size_t a,size_t b) {
                return index->titles[a]<index->titles[b];
            });
            filtered.erase(std::unique(filtered.begin(),filtered.end()),filtered.end());
        }
    }
    const auto& roots=simple?index->tagged(root):filtered;
    if(toc.count || !toc.heading.empty()) {
        string label=toc.heading.empty()?tag:toc.heading;
        if(toc.count)label+=" ("+std::to_string(roots.size())+(roots.size()==1?" item)":" items)");
        doc.append(label,raw,scope,Reading::ContentsHeading);
    }
    if(roots.empty()) {
        const bool onlyTags=std::all_of(toc.groups.begin(),toc.groups.end(),[](const auto& group) {
            return std::all_of(group.filters.begin(),group.filters.end(),[](const auto& f){return f.field.empty();});
        });
        doc.append(simple?"No pages tagged “"+tag+"”.":onlyTags?"No pages match these tags.":"No pages match these filters.",
                   raw,scope,Reading::Notice);
        return;
    }
    // The sidebar's index stays alphabetical. Sort a shared branch just once
    // for this block, keeping titles in order when timestamps are equal.
    std::unordered_map<const vector<size_t>*,vector<size_t>> sorted;
    auto ordered=[&](const vector<size_t>& items) -> const vector<size_t>* {
        if(toc.sort==syntax::Toc::Title || items.size()<2 || !work)return &items;
        auto [it,first]=sorted.try_emplace(&items,items);
        if(first) {
            auto date=toc.sort==syntax::Toc::Created?&Page::created:&Page::updated;
            std::stable_sort(it->second.begin(),it->second.end(),[&](size_t a,size_t b) {
                return list[a].*date < list[b].*date;
            });
        }
        return &it->second;
    };
    // Walk in reading order without using the call stack. An ancestor can't
    // recur on this path, but siblings may legitimately share descendants.
    struct Level {const vector<size_t>* items;size_t next,parent;};
    vector<Level> stack{{ordered(roots),0,string::npos}};
    std::set<size_t> path;
    while(!stack.empty()) {
        auto& level=stack.back();
        const size_t parent=level.parent;
        if(level.next==level.items->size()) {
            if(parent!=string::npos)path.erase(doc.entries[parent].page);
            stack.pop_back();
            continue;
        }
        size_t pos=level.next++;
        size_t i=(*level.items)[toc.reverse?level.items->size()-1-pos:pos];
        const auto& title=list[i].title;
        if(!work || title.size()>bytes) {
            doc.append("Table of contents truncated.",raw,scope,Reading::Notice);
            return;
        }
        --work;
        if(index->titles[i]==root || path.contains(i))continue;
        bytes-=title.size();
        size_t entry=doc.entries.size();
        if(parent!=string::npos)doc.entries[parent].branch=true;
        doc.entries.push_back({i,parent,stack.size()-1,toc.mode==syntax::Toc::Expanded});
        doc.append(title,raw,scope,Reading::Contents).index=entry;
        if(toc.mode==syntax::Toc::Flat)continue;
        const auto& children=index->at(i);
        if(children.empty())continue;
        path.insert(i);
        stack.push_back({ordered(children),0,entry});
    }
}

void App::prepareReading(const Page& page,bool live) {
    using R=Reading;
    if(reading.id==page.id && reading.live==live && reading.source==page.body &&
       !reading.scopes.empty() && reading.scopes[0].title==page.title)return;
    copiedUntil=0;
    R doc;
    doc.id=page.id;doc.source=page.body;doc.live=live;
    doc.scopes.push_back({currentWiki,page.title,0});
    doc.text.reserve(page.body.size());
    // Keep remote bodies stable across nested lookups. linkPage's hover
    // cache alone holds just one page and may be replaced by the next link.
    std::map<std::pair<size_t,string>,Page> remote;
    std::set<std::tuple<size_t,string,string>> path;
    constexpr size_t maxBytes=4*1024*1024;
    size_t bytes=0,number=0;
    // Shared descendants can produce exponentially many paths. Bound the
    // generated document even for a densely connected or cyclic tag graph.
    size_t tocWork=50000,tocBytes=maxBytes;
    auto expand=[&](auto& self,const Page& p,string_view body,size_t scope,size_t parent)->void {
        auto [wiki,title,depth]=doc.scopes[scope];
        auto offset=[&](string_view s) {
            return scope?parent:s.empty()?size_t(0):size_t(s.data()-p.body.data());
        };
        struct Entry {string name;string_view text;size_t raw;};
        vector<Entry> entries;
        std::map<string,size_t> definitions,uses;
        struct Pending {size_t note,entry;};
        vector<Pending> order;
        if(p.body.find("[^")!=string::npos || p.body.find("[@")!=string::npos) {
            syntax::Lines scan{p.body};
            while(scan.next())if(!scan.code && !scan.heading && !scan.quote)if(auto def=syntax::definition(scan.text)) {
                string name=key(def->target);
                definitions.emplace(name,entries.size());
                entries.push_back({name,def->text,offset(def->text)});
            }
        }
        syntax::Lines lines{body};
        while(lines.next()) {
            auto s=lines.text;
            if(lines.toc) {
                auto& toc=*lines.toc;
                auto raw=offset(toc.source);
                if(live)appendContents(doc,scope,raw,toc,tocWork,tocBytes);
                else doc.append(toc.source,raw,scope,R::Notice);
                continue;
            }
            if(!lines.embed.empty()) {
                auto address=lines.embed;
                size_t raw=offset(address);
                auto& header=doc.append(address,raw,scope,R::Embed);
                if(!live) {header.problem="Saved embed";continue;}
                auto target=linkTarget(address,wiki);
                if(!target) {header.problem="Subwiki not found";continue;}
                auto dest=target->wiki;
                const Page* found=target->title.empty()?&p:linkInfo(dest,target->title);
                if(!found || found->deleted) {
                    header.problem=dest!=currentWiki && remoteIndexes.at(dest).unavailable?
                        "Unavailable":"Page not found";
                    continue;
                }
                auto token=std::make_tuple(dest,found->id,key(target->section));
                if(path.contains(token)) {header.problem="Circular embed";continue;}
                if(depth>=5 || doc.scopes.size()>100) {header.problem="Embed limit";continue;}
                if(dest!=currentWiki) {
                    auto id=std::make_pair(dest,found->id);
                    auto cached=remote.find(id);
                    if(cached==remote.end()) {
                        auto full=linkPage(dest,found->title);
                        if(!full) {header.problem="Unavailable";continue;}
                        if(full->body.size()>maxBytes-bytes) {header.problem="Embed limit";continue;}
                        cached=remote.emplace(id,*full).first;
                    }
                    found=&cached->second;
                }
                string_view part=found->body;
                if(!target->section.empty()) {
                    auto match=syntax::section(part,target->section);
                    if(!match) {header.problem="Heading not found";continue;}
                    part=match->content;
                }
                if(syntax::strip(part).empty()) {header.problem="Empty";continue;}
                if(found->body.size()>maxBytes-bytes) {header.problem="Embed limit";continue;}
                bytes+=found->body.size();
                doc.scopes.push_back({dest,found->title,depth+1});
                path.insert(token);
                self(self,*found,part,doc.scopes.size()-1,raw);
                path.erase(token);
                doc.append({},raw,scope,R::End);
                continue;
            }
            if(!lines.code && !lines.heading && !lines.quote && syntax::definition(s))continue;
            auto kind=lines.quote==syntax::Lines::Opening?R::QuoteStart:
                      lines.quote==syntax::Lines::Closing?R::QuoteEnd:
                      lines.quote==syntax::Lines::Passage?R::QuoteText:R::Body;
            auto& row=doc.append(s,offset(s),scope,kind);
            row.heading=lines.heading;row.code=lines.code;row.hard=lines.hard;
            if(lines.code)continue;
            while(!s.empty()) {
                auto item=syntax::nextSpan(s);
                if(item.kind!=syntax::Span::Note)continue;
                size_t pos=row.start+size_t(item.text.data()-lines.text.data());
                auto name=key(item.target);
                auto [it,first]=uses.emplace(name,doc.notes.size());
                if(first) {
                    auto def=definitions.find(name);
                    bool missing=def==definitions.end() || entries[def->second].text.empty();
                    auto preview=missing?"Missing definition for "+string(item.text):syntax::excerpt(entries[def->second].text,300);
                    doc.notes.push_back({string(item.target),preview,++number,0,pos,missing});
                    order.push_back({it->second,def==definitions.end()?string::npos:def->second});
                }
                auto& note=doc.notes[it->second];
                auto comma=item.text.find(',');
                auto locator=comma==string::npos?string{}:string(item.text.substr(comma,item.text.size()-comma-1));
                doc.markers.emplace(pos,R::Marker{it->second,"["+std::to_string(note.number)+locator+"]"});
            }
        }
        // A section can cite a source defined outside its bounds. Only pull
        // the definitions it actually uses, keeping note IDs local to a page.
        if(body.size()==p.body.size())for(size_t i=0;i<entries.size();++i) {
            auto& e=entries[i];
            bool duplicate=definitions.at(e.name)!=i;
            if(!duplicate && uses.contains(e.name))continue;
            // Preserve even conflicting definitions so no text disappears.
            order.push_back({doc.notes.size(),i});
            doc.notes.push_back({e.name,duplicate?"Duplicate":"Unused"});
        }
        if(order.empty())return;
        doc.append({},parent,scope,R::Notes);
        for(auto [i,entryIndex]:order) {
            auto& note=doc.notes[i];
            auto entry=entryIndex==string::npos?nullptr:&entries[entryIndex];
            auto& row=doc.append(entry?entry->text:string_view{},entry?entry->raw:parent,scope,R::Definition);
            row.index=i;
            note.destination=row.start;
            if(!note.number)row.problem=note.preview+"  ["+note.key+"]";
            else if(note.missing)row.problem=note.preview;
        }
    };
    path.emplace(currentWiki,page.id,"");
    expand(expand,page,page.body,0,0);
    reading=std::move(doc);
}
