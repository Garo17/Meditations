#include "wiki.h"
#include "retarget.h"
#include <windows.h>
#include <bcrypt.h>
#include <objbase.h>
#include <winsqlite/winsqlite3.h>
#include "deps/json.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>

namespace wiki {
using Json = nlohmann::json;
using std::runtime_error;

wstring wide(string_view s) {
    if (s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
    wstring result(n,L'\0');
    MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),result.data(),n);
    return result;
}
string utf8(std::wstring_view s) {
    if (s.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
    string result(n,'\0');
    WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),result.data(),n,nullptr,nullptr);
    return result;
}
string trim(string_view s) {
    const auto start=s.find_first_not_of(" \r\n\t");
    return start==s.npos ? "" : string(s.substr(start,s.find_last_not_of(" \r\n\t")-start+1));
}
vector<std::pair<size_t,size_t>> matches(string_view text,string_view term,bool matchCase) {
    vector<std::pair<size_t,size_t>> found;
    if(text.empty() || term.empty())return found;
    if(matchCase) {
        for(size_t at=0;(at=text.find(term,at))!=text.npos;at+=term.size())
            found.emplace_back(at,at+term.size());
        return found;
    }
    // Ordinal search compares case without ignoring punctuation, trimming
    // spaces or normalizing the source. Convert monotonically increasing
    // UTF-16 positions to byte offsets in one pass, including astral characters.
    auto source=wide(text),needle=wide(term);
    if(needle.empty())return found;
    size_t units=0,bytes=0;
    auto offset=[&](size_t end) {
        while(units<end && bytes<text.size()) {
            auto first=(unsigned char)text[bytes++];
            units+=first>=0xf0?2:1;
            while(bytes<text.size() && ((unsigned char)text[bytes]&192)==128)++bytes;
        }
        return bytes;
    };
    for(size_t at=0;at+needle.size()<=source.size();) {
        int delta=FindStringOrdinal(FIND_FROMSTART,source.data()+at,(int)(source.size()-at),
                                    needle.data(),(int)needle.size(),TRUE);
        if(delta<0)break;
        size_t start=offset(at+delta);
        at+=delta+needle.size();
        found.emplace_back(start,offset(at));
    }
    return found;
}
string key(string_view s) {
    wstring t=wide(trim(s));
    if (t.empty()) return {};
    int n=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,t.data(),(int)t.size(),nullptr,0,nullptr,nullptr,0);
    wstring result(n,L'\0');
    LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,t.data(),(int)t.size(),result.data(),n,nullptr,nullptr,0);
    return utf8(result);
}
Strings split(string_view s,char delim) {
    Strings items;
    size_t i=0;
    while (i<=s.size()) {
        auto end=s.find(delim,i);
        items.emplace_back(s.substr(i,end-i));
        if (end==s.npos) break;
        i=end+1;
    }
    return items;
}
string join(const Strings& items,string_view separator) {
    string s;
    for (auto& item:items) { if (!s.empty()) s+=separator; s+=item; }
    return s;
}
bool has(const Strings& items,string_view name) {
    auto k=key(name);
    return std::any_of(items.begin(),items.end(),[&](const string& s){ return key(s)==k; });
}
static Strings normalizeList(Strings items) {
    Strings result;
    std::set<string> seen;
    for(auto& item:items) {
        item=trim(item);
        if(!item.empty() && seen.insert(key(item)).second) result.push_back(std::move(item));
    }
    return result;
}
static Strings commaList(string_view s,bool stripHash) {
    Strings items;
    while(!s.empty()) {
        auto start=s.find_first_not_of(" \t,");
        if(start==s.npos) break;
        s.remove_prefix(start);
        // Quoted values can include a comma or doubled quotes.
        if(s.front()=='"') {
            string item;
            size_t i=1;
            for(;i<s.size();++i) {
                if(s[i]=='"') {
                    if(i+1==s.size() || s[i+1]!='"') break;
                    ++i;
                }
                item+=s[i];
            }
            if(i<s.size()) {
                auto next=s.find_first_not_of(" \t",i+1);
                if(next==s.npos || s[next]==',') {
                    items.push_back(std::move(item));
                    if(next==s.npos)break;
                    s.remove_prefix(next+1);
                    continue;
                }
            }
        }
        auto comma=s.find(',');
        auto item=trim(s.substr(0,comma));
        if(stripHash)while(!item.empty() && item.front()=='#') item=trim(item.substr(1));
        items.push_back(std::move(item));
        if(comma==s.npos) break;
        s.remove_prefix(comma+1);
    }
    return normalizeList(std::move(items));
}
Strings tagsFromText(string_view s) {return commaList(s,true);}
Strings fieldValues(string_view s) {return commaList(s,false);}
string tagsToText(const Strings& tags) {
    Strings fields;
    for(auto& tag:tags) {
        if(!tag.starts_with('#') && tag.find_first_of(",\"")==string::npos) fields.push_back(tag);
        else {
            string quoted="\"";
            for(char ch:tag) {if(ch=='"') quoted+=ch; quoted+=ch;}
            fields.push_back(quoted+"\"");
        }
    }
    return join(fields,", ");
}
bool sameTags(const Strings& a,const Strings& b) {
    return std::equal(a.begin(),a.end(),b.begin(),b.end(),
        [](const string& x,const string& y){return x==y || key(x)==key(y);});
}
string timestamp() {
    SYSTEMTIME t; GetSystemTime(&t);
    char out[48];
    std::snprintf(out,sizeof(out),"%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    return out;
}
string dateLabel(string_view iso,bool time) {
    SYSTEMTIME utc{},t{};
    if (sscanf_s(string(iso).c_str(),"%hu-%hu-%huT%hu:%hu:%hu",&utc.wYear,&utc.wMonth,&utc.wDay,
        &utc.wHour,&utc.wMinute,&utc.wSecond)!=6 || !SystemTimeToTzSpecificLocalTime(nullptr,&utc,&t) ||
        t.wMonth<1 || t.wMonth>12) return string(iso);
    static const char* months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    char out[80];
    std::snprintf(out,sizeof(out),"%s %d, %d",months[t.wMonth-1],t.wDay,t.wYear);
    if(!time) return out;
    char hour[32];
    std::snprintf(hour,sizeof(hour),"   %02d:%02d:%02d",t.wHour,t.wMinute,t.wSecond);
    return string(out)+hour;
}
string uuid() {
    GUID guid{};
    if (FAILED(CoCreateGuid(&guid))) throw runtime_error("Could not create a page ID.");
    wchar_t buffer[40];
    StringFromGUID2(guid,buffer,40);
    return key(utf8(buffer).substr(1,36));
}
string readFile(const fs::path& file) {
    std::ifstream stream(file,std::ios::binary);
    if(!stream) throw runtime_error("Cannot read the selected file.");
    return string(std::istreambuf_iterator<char>(stream),{});
}
void writeFile(const fs::path& path,string_view data) {
    auto tmp=path.parent_path()/(uuid()+".tmp");
    std::ofstream stream(tmp,std::ios::binary);
    stream.write(data.data(),data.size());
    stream.close();
    if(!stream || !MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        throw runtime_error("Could not write the export. Check the destination and free space.");
    }
}

bool validFields(const Fields& fields) {
    std::set<string> names;
    auto valid=[](const string& s) {
        return !s.empty() && s==trim(s) && s.find_first_of("\r\n\0",0,3)==s.npos;
    };
    for(auto& [name,value]:fields)
        if(!valid(name) || !valid(value) || !names.insert(key(name)).second) return false;
    return true;
}
string fieldText(const Fields& fields) {
    Strings lines;
    for(auto& [name,value]:fields) lines.push_back(name+": "+value);
    return join(lines,"\n");
}
bool Page::empty() const {
    return !version && trim(title).empty() && trim(body).empty() && tags.empty() && fields.empty() && !cover;
}
bool Page::sameContent(const Page& p) const {
    return title==p.title && body==p.body && sameTags(tags,p.tags) && cover==p.cover &&
        fields==p.fields && favorite==p.favorite && deleted==p.deleted;
}
bool Page::showTagChange(const Page& other) const {
    // Ordinary edits ignore tag casing. A page rename can also produce a
    // revision whose only change is the spelling of a matching parent tag.
    return !sameTags(tags,other.tags) || (tags!=other.tags && sameContent(other));
}
static Strings changes(const Page& a, const Page& b) {
    Strings fields;
    if (a.title!=b.title) fields.push_back("title");
    if (a.body!=b.body) fields.push_back("body");
    if (a.showTagChange(b)) fields.push_back("tags");
    if (a.fields!=b.fields) fields.push_back("fields");
    if (a.cover!=b.cover) fields.push_back("cover");
    if (a.favorite!=b.favorite) fields.push_back("favorite");
    if (a.deleted!=b.deleted) fields.push_back("deleted");
    return fields;
}
string Page::description(const Page* old) const {
    if(from) return "Restored version "+std::to_string(from);
    if(!old) return "Created page";
    if(old->deleted!=deleted) return deleted ? "Moved to trash" : "Restored from trash";
    if(old->favorite!=favorite) return favorite ? "Added to favorites" : "Removed from favorites";
    auto fields=changes(*old,*this);
    if(fields.empty()) return "No content changes";
    std::replace(fields.begin(), fields.end(), string("body"), string("text"));
    return "Edited "+join(fields,", ");
}
static Json encode(const Page& p) {
    Json result={{"id",p.id},{"title",p.title},{"tags",p.tags},{"body",p.body},{"aliases",p.aliases},
        {"cover",p.cover},{"deleted",p.deleted},{"example",p.example},{"favorite",p.favorite},
        {"created",p.created},{"updated",p.updated},{"version",p.version},{"seq",p.seq},
        {"from",p.from ? Json(p.from) : Json(nullptr)}};
    if(!p.fields.empty()) result["fields"]=p.fields;
    if(!p.tiddlyFields.empty()) result["tiddlyFields"]=p.tiddlyFields;
    return result;
}
static Page decode(const Json& j,const string& owner) {
    Page p;
    p.subwikiId=owner;
    p.id=j.at("id").get<string>(); p.title=j.at("title").get<string>(); p.body=j.at("body").get<string>();
    p.tags=normalizeList(j.at("tags").get<Strings>()); p.aliases=j.value("aliases",Strings{});
    p.cover=j.value("cover",false); p.favorite=j.value("favorite",false);
    p.deleted=j.value("deleted",false); p.example=j.value("example",false);
    p.version=j.value("version",0); p.seq=j.value("seq",0LL); p.writer=j.value("writer","");
    p.byCodex=j.value("byCodex",false);
    p.created=j.value("created",""); p.updated=j.value("updated","");
    if(j.contains("fields")) {
        j.at("fields").get_to(p.fields);
        if(!validFields(p.fields)) throw runtime_error("Invalid field name, value or duplicate field.");
    }
    if(j.contains("tiddlyFields")) j.at("tiddlyFields").get_to(p.tiddlyFields);
    if(j.contains("from") && j["from"].is_number_integer()) p.from=j.at("from").get<int>();
    if(p.id.empty() || p.id.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_")!=string::npos)
        throw runtime_error("Invalid page ID.");
    return p;
}

// All statements are parameterized. A version, current page and draft removal
// are committed as a unit, including during recovery after an interruption.
struct Statement {
    sqlite3* db;
    sqlite3_stmt* st=nullptr;
    Statement(sqlite3* db,const char* sql,std::initializer_list<string_view> params={}):db(db) {
        if(sqlite3_prepare_v2(db,sql,-1,&st,nullptr)!=SQLITE_OK) throw runtime_error(sqlite3_errmsg(db));
        int i=0;
        for(auto arg:params) if(sqlite3_bind_text(st,++i,arg.empty()?"":arg.data(),(int)arg.size(),SQLITE_TRANSIENT)!=SQLITE_OK) {
            sqlite3_finalize(st); throw runtime_error(sqlite3_errmsg(db));
        }
    }
    ~Statement(){ sqlite3_finalize(st); }
    bool step() {
        int rc=sqlite3_step(st);
        if(rc!=SQLITE_DONE && rc!=SQLITE_ROW) throw runtime_error(sqlite3_errmsg(db));
        return rc==SQLITE_ROW;
    }
    string text(int i=0) const {
        auto value=sqlite3_column_text(st,i);
        return value ? string((const char*)value,sqlite3_column_bytes(st,i)) : "";
    }
};
struct Database::Impl {
    sqlite3* db=nullptr;
    fs::path folder;
    ~Impl(){ if(db) sqlite3_close_v2(db); }
    string run(const char* sql,std::initializer_list<string_view> params={}) {
        Statement query(db,sql,params);
        return query.step()?query.text():"";
    }
    struct Tx {
        Impl& impl;
        bool committed=false;
        explicit Tx(Impl& db,bool readOnly=false):impl(db){ impl.run(readOnly?"BEGIN":"BEGIN IMMEDIATE"); }
        void commit(){ impl.run("COMMIT"); committed=true; }
        ~Tx(){ if(!committed) sqlite3_exec(impl.db,"ROLLBACK",nullptr,nullptr,nullptr); }
    };
    void checkLibrary();
    void put(const Page& p) {
        Json value=encode(p);
        if(!p.writer.empty()) value["writer"]=p.writer;
        run("INSERT OR REPLACE INTO pages(subwiki_id,id,data) VALUES(?,?,?)",{p.subwikiId,p.id,value.dump()});
    }
    void append(Page& p,const Page* prior,bool byCodex=false) {
        p.version=prior?prior->version+1:1;
        if(prior) p.created=prior->created;
        else if(p.created.empty()) p.created=p.updated;
        p.aliases=prior?prior->aliases:Strings{};
        if(prior && key(prior->title)!=key(p.title) && !has(p.aliases,prior->title)) p.aliases.push_back(prior->title);
        auto data=encode(p); data.erase("seq");
        // Never copy the last revision's author to the page or its recovery draft.
        if(byCodex)data["byCodex"]=true;
        p.byCodex=false;
        data["changes"]=prior?changes(*prior,p):Strings{};
        run("INSERT INTO history(subwiki_id,page_id,data) VALUES(?,?,?)",{p.subwikiId,p.id,data.dump()});
        p.seq=sqlite3_last_insert_rowid(db);
        put(p);
    }
    void initialize(string_view starter) {
        Tx tx(*this);
        run("CREATE TABLE IF NOT EXISTS settings(name TEXT PRIMARY KEY,value TEXT NOT NULL)");
        if(run("SELECT value FROM settings WHERE name='subwiki_schema'")=="1") {tx.commit();return;}
        run("CREATE TABLE IF NOT EXISTS subwikis(id TEXT PRIMARY KEY,name TEXT NOT NULL)");
        run("INSERT OR IGNORE INTO subwikis(id,name) VALUES('main','Main')");
        bool legacy=!run("SELECT name FROM sqlite_master WHERE type='table' AND name='pages'").empty();
        if(legacy) {
            run("ALTER TABLE pages RENAME TO old_pages");
            run("ALTER TABLE history RENAME TO old_history");
            run("ALTER TABLE draft RENAME TO old_draft");
        }
        run("CREATE TABLE pages(subwiki_id TEXT NOT NULL REFERENCES subwikis(id),id TEXT NOT NULL,"
            "data TEXT NOT NULL,PRIMARY KEY(subwiki_id,id))");
        // Defer the check because append records the revision before updating the page.
        run("CREATE TABLE history(seq INTEGER PRIMARY KEY,subwiki_id TEXT NOT NULL,page_id TEXT NOT NULL,"
            "data TEXT NOT NULL,FOREIGN KEY(subwiki_id,page_id) REFERENCES pages(subwiki_id,id) "
            "ON UPDATE CASCADE DEFERRABLE INITIALLY DEFERRED)");
        run("CREATE INDEX by_wiki_page ON history(subwiki_id,page_id,seq)");
        run("CREATE TABLE draft(subwiki_id TEXT PRIMARY KEY NOT NULL REFERENCES subwikis(id),data TEXT NOT NULL)");
        if(legacy) {
            run("INSERT INTO pages SELECT 'main',id,data FROM old_pages");
            run("INSERT INTO history SELECT seq,'main',page_id,data FROM old_history");
            run("INSERT INTO draft SELECT 'main',data FROM old_draft WHERE slot=1");
            run("DROP TABLE old_history");
            run("DROP TABLE old_pages");
            run("DROP TABLE old_draft");
            // Existing secondary files are imported once, on first access. A missing
            // file stays pending and cannot silently become an empty subwiki.
            run("INSERT INTO settings SELECT 'legacy:'||id,'1' FROM subwikis WHERE id!='main'");
        } else if(!starter.empty()) {
            const auto examples=Json::parse(starter);
            for(auto& entry:examples) {
                Page p=decode(entry,"main"); p.example=true; p.updated=timestamp();
                append(p,nullptr);
            }
        }
        run("INSERT INTO settings VALUES('subwiki_schema','1')");
        tx.commit();
    }
};
Database::Database(const fs::path& folder,string_view starter):impl(std::make_shared<Impl>()) {
    impl->folder=folder;
    fs::create_directories(folder);
    if(sqlite3_open16((folder/L"Meditations.sqlite3").c_str(),&impl->db)!=SQLITE_OK)
        throw runtime_error("Cannot open Data\\Meditations.sqlite3. Use a writable folder.");
    sqlite3_busy_timeout(impl->db,3000);
    impl->run("PRAGMA journal_mode=WAL");
    impl->run("PRAGMA synchronous=FULL");
    impl->run("PRAGMA foreign_keys=ON");
    impl->initialize(starter);
}
// A headless request must never initialize an empty library, import legacy
// files, or replay a recovery draft as a side effect of looking up a page.
Database Database::openExisting(const fs::path& folder,bool writable) {
    Database result;
    result.impl=std::make_shared<Impl>();
    auto& connection=*result.impl;
    connection.folder=folder;
    auto file=utf8((folder/L"Meditations.sqlite3").wstring());
    if(sqlite3_open_v2(file.c_str(),&connection.db,writable?SQLITE_OPEN_READWRITE:SQLITE_OPEN_READONLY,nullptr)!=SQLITE_OK)
        throw runtime_error("Cannot open this library. Open Meditations first.");
    sqlite3_busy_timeout(connection.db,3000);
    if(connection.run("SELECT value FROM settings WHERE name='subwiki_schema'")!="1")
        throw runtime_error("Open Meditations to upgrade this library first.");
    if(writable) {
        connection.run("PRAGMA synchronous=FULL");
        connection.run("PRAGMA foreign_keys=ON");
    }
    return result;
}
std::optional<Page> Database::get(string_view id) const {
    auto data=impl->run("SELECT data FROM pages WHERE subwiki_id=? AND id=?",{scope,id});
    if(data.empty()) return {};
    return decode(Json::parse(data),scope);
}
vector<Page> Database::linkTitles(string_view wikiId) const {
    // A title lookup must never migrate a subwiki or recover its draft.
    if(!impl->run("SELECT 1 FROM settings WHERE name='legacy:'||?",{wikiId}).empty())
        throw runtime_error("Open the subwiki before previewing its pages.");
    vector<Page> result;
    sqlite3_stmt* probe=nullptr;
    bool json=sqlite3_prepare_v2(impl->db,"SELECT json_valid('[]')",-1,&probe,nullptr)==SQLITE_OK;
    sqlite3_finalize(probe);
    Statement rows(impl->db,json?
        "SELECT id,json_remove(data,'$.body','$.tiddlyFields') "
        "FROM pages WHERE subwiki_id=? AND json_valid(data)":
        "SELECT id,data FROM pages WHERE subwiki_id=?",{wikiId});
    while(rows.step()) {
        const auto data=Json::parse(rows.text(1),nullptr,false);
        if(!data.is_object() || !data.contains("deleted") || data["deleted"]!=false ||
           !data.contains("title") || !data["title"].is_string()) continue;
        auto& page=result.emplace_back();
        page.id=rows.text();
        page.subwikiId=wikiId;
        page.title=data["title"].get<string>();
        if(data.contains("tags") && data["tags"].is_array())
            for(auto& tag:data["tags"]) if(tag.is_string()) page.tags.push_back(tag.get<string>());
        // Embedded contents queries use the source wiki's fields as well as tags.
        if(data.contains("fields") && data["fields"].is_object())
            for(const auto& [name,value]:data["fields"].items())
                if(value.is_string())page.fields.emplace(name,value.get<string>());
        if(data.contains("aliases") && data["aliases"].is_array())
            for(auto& a:data["aliases"]) if(a.is_string()) page.aliases.push_back(a.get<string>());
        if(data.contains("created") && data["created"].is_string()) page.created=data["created"].get<string>();
        if(data.contains("updated") && data["updated"].is_string()) page.updated=data["updated"].get<string>();
        if(data.contains("seq") && data["seq"].is_number_integer()) page.seq=data["seq"].get<int64_t>();
    }
    // Same alias precedence as the active subwiki's title index.
    std::sort(result.begin(),result.end(),[](const Page& a,const Page& b) {
        return a.updated!=b.updated ? a.updated>b.updated : a.seq>b.seq;
    });
    return result;
}
std::optional<Page> Database::previewById(string_view wikiId,string_view id) const {
    Database source=*this;
    source.scope=wikiId;
    return source.get(id);
}
std::optional<Page> Database::previewPage(string_view wikiId,string_view title) const {
    const auto wanted=key(title);
    if(wanted.empty()) return {};
    string alias;
    for(const auto& p:linkTitles(wikiId)) {
        if(key(p.title)==wanted) return previewById(wikiId,p.id);
        if(alias.empty() && has(p.aliases,title)) alias=p.id;
    }
    if(alias.empty()) return {};
    return previewById(wikiId,alias);
}
static vector<Page> readPages(sqlite3* db,const string& scope,bool activeOnly) {
    vector<Page> result;
    Statement query(db,"SELECT data FROM pages WHERE subwiki_id=?",{scope});
    while(query.step()) {
        auto data=Json::parse(query.text());
        if(!activeOnly || !data.value("deleted",false))result.push_back(decode(data,scope));
    }
    std::sort(result.begin(),result.end(),[](const Page& a,const Page& b){
        return a.updated!=b.updated ? a.updated>b.updated : a.seq>b.seq;
    });
    return result;
}
vector<Page> Database::all() const {return readPages(impl->db,scope,false);}
vector<Page> Database::activePages(string_view wikiId) const {
    // A search must never migrate a legacy wiki or recover a pending draft.
    if(impl->run("SELECT 1 FROM subwikis WHERE id=? AND NOT EXISTS("
                 "SELECT 1 FROM settings WHERE name='legacy:'||?1)",{wikiId}).empty())
        throw runtime_error("Open that subwiki before searching its pages.");
    return readPages(impl->db,string(wikiId),true);
}
void Database::replaceBodies(const vector<const BodyReplacement*>& edits) {
    if(edits.empty())return;
    Impl::Tx tx(*impl);
    const auto now=timestamp();
    std::map<string,string> drafts;
    for(auto edit:edits) {
        if(!edit)throw runtime_error("Missing replacement preview.");
        if(edit->before==edit->after)continue;
        auto [draft,first]=drafts.try_emplace(edit->wiki);
        if(first) {
            auto raw=impl->run("SELECT data FROM draft WHERE subwiki_id=?",{edit->wiki});
            if(!raw.empty())draft->second=Json::parse(raw).at("id").get<string>();
        }
        auto current=previewById(edit->wiki,edit->id);
        if(!current || current->deleted || current->seq!=edit->seq || current->body!=edit->before)
            throw runtime_error("A page changed since the preview. No pages were updated. Preview again.");
        if(draft->second==edit->id)
            throw runtime_error("“"+current->title+"” has a pending draft. Finish it or deselect that page. No pages were updated.");
        auto revised=*current;
        revised.body=edit->after;
        revised.updated=now;
        revised.from=0;
        revised.writer.clear();
        impl->append(revised,&*current);
    }
    tx.commit();
}
vector<Page> Database::crossLinkCandidates() const {
    // Only current pages can contribute cross-wiki links. Don't open or
    // migrate another subwiki's old file just to look for a backlink.
    vector<Page> result;
    Statement rows(impl->db,"SELECT subwiki_id,id,data FROM pages WHERE subwiki_id<>? AND instr(data,'::')>0",{scope});
    while(rows.step()) {
        // A damaged page in another wiki must not prevent this one opening.
        auto data=Json::parse(rows.text(2),nullptr,false);
        if(!data.is_object() || data["deleted"]!=false || !data["title"].is_string() || !data["body"].is_string()) continue;
        auto& body=data["body"].get_ref<string&>();
        if(body.find("::")==string::npos || (body.find('[')==string::npos && body.find("{{")==string::npos)) continue;
        auto& page=result.emplace_back();
        page.subwikiId=rows.text();page.id=rows.text(1);
        page.title=data["title"].get<string>();page.body=std::move(body);
    }
    return result;
}
// Stream each page's versions in sequence so statistics never need to hold
// the full text of the library's revision history in memory.
void Database::visitHistory(const std::function<bool(const Page&)>& visit) const {
    Statement rows(impl->db,"SELECT data FROM history WHERE subwiki_id=? ORDER BY page_id,seq",{scope});
    while(rows.step())if(!visit(decode(Json::parse(rows.text()),scope)))break;
}
vector<Page> Database::history(string_view id) const {
    vector<Page> result;
    Statement query(impl->db,"SELECT seq,data FROM history WHERE subwiki_id=? AND (?2='' OR page_id=?2) ORDER BY seq",{scope,id});
    while(query.step()) {
        auto p=decode(Json::parse(query.text(1)),scope);
        p.seq=sqlite3_column_int64(query.st,0); result.push_back(std::move(p));
    }
    return result;
}
string Database::settingKey(string_view name) const {
    return scope=="main"?string(name):"wiki:"+scope+":"+string(name);
}
string Database::setting(string_view name) const {
    return impl->run("SELECT value FROM settings WHERE name=?",{settingKey(name)});
}
void Database::setting(string_view name,string_view value) {
    impl->run("INSERT OR REPLACE INTO settings(name,value) VALUES(?,?)",{settingKey(name),value});
}
// Global settings travel with full library backups and survive removal of Main.
// Keep bodies separate so typing never rewrites the other notes.
Notepad Database::loadNotepad() const {
    Notepad pad;
    auto saved=setting("notepad_v1");
    if(saved.empty()) {
        pad.notes.emplace_back();
        return pad;
    }
    auto index=Json::parse(saved);
    pad.open=index.at("open").get<bool>();
    pad.current=index.at("current").get<size_t>();
    std::set<string> ids;
    for(const auto& entry:index.at("tabs")) {
        auto id=entry.at("id").get<string>();
        if(id.empty() || !ids.insert(id).second)throw runtime_error("Invalid notepad tab.");
        pad.notes.push_back({id,entry.at("title").get<string>(),setting("notepad_body:"+id)});
    }
    if(pad.current>=pad.notes.size())throw runtime_error("Invalid notepad selection.");
    return pad;
}
void Database::saveNotepad(const Notepad& pad,bool bodyChanged,string_view removed) {
    Json tabs=Json::array();
    for(const auto& note:pad.notes)tabs.push_back({{"id",note.id},{"title",note.title}});
    Json index={{"open",pad.open},{"current",pad.current},{"tabs",std::move(tabs)}};
    Impl::Tx tx(*impl);
    setting("notepad_v1",index.dump());
    if(bodyChanged) {
        auto& note=pad.notes.at(pad.current);
        setting("notepad_body:"+note.id,note.body);
    }
    if(!removed.empty())impl->run("DELETE FROM settings WHERE name=?",{"notepad_body:"+string(removed)});
    tx.commit();
}
// Store civil dates without time zone conversion. One library-wide row per
// event makes autosave and rescheduling atomic, including across months.
int dateNumber(CalendarDate date) {
    return int(date.year())*10000+int(unsigned(date.month()))*100+int(unsigned(date.day()));
}
CalendarDate calendarDate(int number) {
    if(number<10101 || number>99991231)return {};
    return std::chrono::year(number/10000)/(number/100%100)/(number%100);
}
CalendarDays Database::calendarEvents() const {
    CalendarDays result;
    Statement rows(impl->db,"SELECT name,value FROM settings WHERE name GLOB 'calendar_event_v1:*' ORDER BY name");
    while(rows.step()) {
        auto entry=Json::parse(rows.text(1));
        auto date=calendarDate(entry.at("date").get<int>());
        auto id=rows.text().substr(string_view("calendar_event_v1:").size());
        auto minutes=entry.at("minutes").get<int>();
        if(!date.ok() || minutes < -1 || minutes>=1440 || id.empty())
            throw runtime_error("Cannot read a calendar event.");
        result[date].push_back({id,entry.at("title").get<string>(),entry.at("details").get<string>(),minutes});
    }
    for(auto& [date,events]:result)
        std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.minutes<b.minutes;});
    return result;
}
void Database::saveCalendarEvent(CalendarDate date,const CalendarEvent& event) {
    if(!date.ok() || event.id.empty() || event.minutes < -1 || event.minutes>=1440)
        throw runtime_error("Invalid calendar event.");
    Json entry={{"date",dateNumber(date)},{"minutes",event.minutes},{"title",event.title},{"details",event.details}};
    impl->run("INSERT OR REPLACE INTO settings(name,value) VALUES(?,?)",{"calendar_event_v1:"+event.id,entry.dump()});
}
void Database::deleteCalendarEvent(const string& id) {
    impl->run("DELETE FROM settings WHERE name=?",{"calendar_event_v1:"+id});
}
vector<Subwiki> Database::subwikis() const {
    vector<Subwiki> result;
    Statement rows(impl->db,"SELECT id,name FROM subwikis ORDER BY id!='main',rowid");
    while(rows.step()) result.push_back({rows.text(),rows.text(1)});
    return result;
}
void Database::addSubwiki(const Subwiki& wiki) {
    impl->run("INSERT INTO subwikis(id,name) VALUES(?,?)",{wiki.id,wiki.name});
}
Subwiki Database::importTiddlyWiki(string_view name,vector<Page>& pages) {
    if(pages.empty()) throw runtime_error("No text pages found in this TiddlyWiki.");
    Impl::Tx tx(*impl);
    std::set<string> names,titles;
    for(auto& item:subwikis()) names.insert(key(item.name));
    auto base=wide(trim(name));
    if(base.empty()) base=L"TiddlyWiki";
    Subwiki wiki{uuid(),{}};
    for(int i=1;;++i) {
        wstring suffix=i==1?L"":L" ("+std::to_wstring(i)+L")";
        auto prefix=base.substr(0,80-suffix.size());
        if(IS_HIGH_SURROGATE(prefix.back())) prefix.pop_back();
        wiki.name=trim(utf8(prefix+suffix));
        if(!names.contains(key(wiki.name))) break;
    }
    addSubwiki(wiki);
    for(auto& page:pages) {
        page.id=uuid();
        page.subwikiId=wiki.id;
        page.tags=normalizeList(std::move(page.tags));
        string original=page.title;
        for(int i=2;!titles.insert(key(page.title)).second;++i)
            page.title=original+" ("+std::to_string(i)+")";
        impl->append(page,nullptr);
    }
    tx.commit();
    return wiki;
}
void Database::renameSubwiki(string_view id,string_view name) {
    impl->run("UPDATE subwikis SET name=? WHERE id=?",{name,id});
}
vector<Subwiki> Database::deleteSubwiki(string_view id) {
    Impl::Tx tx(*impl);
    if(impl->run("SELECT 1 FROM subwikis WHERE id=?",{id}).empty())
        throw runtime_error("Unknown subwiki.");
    impl->run("DELETE FROM history WHERE subwiki_id=?",{id});
    impl->run("DELETE FROM draft WHERE subwiki_id=?",{id});
    impl->run("DELETE FROM pages WHERE subwiki_id=?",{id});
    impl->run("DELETE FROM subwikis WHERE id=?",{id});
    impl->run("DELETE FROM settings WHERE name='legacy:'||? OR instr(name,'wiki:'||?||':')=1",{id,id});
    if(id=="main") {
        // Main predates scoped keys and shares its namespace with global preferences.
        impl->run("DELETE FROM settings WHERE name IN ('last','tabs','contents_open','contents_order','maintenance_ignored_v1','saved_searches_v1') "
                  "OR name GLOB 'import:*' OR name GLOB 'folds_v1:*'");
    }
    auto remaining=subwikis();
    if(remaining.empty()) {
        remaining.push_back({uuid(),"Untitled"});
        addSubwiki(remaining.front());
    }
    impl->run("INSERT OR REPLACE INTO settings(name,value) VALUES('subwiki',?)",{remaining.front().id});
    tx.commit();
    return remaining;
}
Database Database::subwiki(string_view id,bool migrate) const {
    if(impl->run("SELECT id FROM subwikis WHERE id=?",{id}).empty())
        throw runtime_error("Unknown subwiki.");
    Database target=*this;
    target.scope=id;
    auto marker="legacy:"+string(id);
    if(impl->run("SELECT value FROM settings WHERE name=?",{marker}).empty())return target;
    if(!migrate)throw runtime_error("Open the subwiki in Meditations to upgrade it first.");

    if(id.size()!=36 || id.find_first_not_of("0123456789abcdef-")!=string::npos)
        throw runtime_error("Invalid subwiki ID.");
    auto file=impl->folder/L"Subwikis"/string(id)/L"Meditations.sqlite3";
    Impl old;
    if(sqlite3_open_v2(utf8(file.wstring()).c_str(),&old.db,SQLITE_OPEN_READONLY,nullptr)!=SQLITE_OK)
        throw runtime_error("Cannot open the previous subwiki. Check the Data folder.");
    old.run("BEGIN");
    Impl::Tx tx(*impl);
    Statement versions(old.db,"SELECT page_id,data FROM history ORDER BY seq");
    while(versions.step())
        impl->run("INSERT INTO history(subwiki_id,page_id,data) VALUES(?,?,?)",{id,versions.text(),versions.text(1)});
    Statement pages(old.db,"SELECT data FROM pages");
    while(pages.step()) {
        auto p=decode(Json::parse(pages.text()),target.scope);
        auto seq=impl->run("SELECT MAX(seq) FROM history WHERE subwiki_id=? AND page_id=?",{id,p.id});
        if(!seq.empty())p.seq=std::stoll(seq);
        impl->put(p);
    }
    Statement settings(old.db,"SELECT name,value FROM settings");
    while(settings.step())target.setting(settings.text(),settings.text(1));
    auto draft=old.run("SELECT data FROM draft WHERE slot=1");
    if(!draft.empty())impl->run("INSERT INTO draft VALUES(?,?)",{id,draft});
    impl->run("DELETE FROM settings WHERE name=?",{marker});
    tx.commit();
    return target;
}
string Database::movePage(string_view id,string_view destination) {
    auto target=subwiki(destination);
    Impl::Tx tx(*impl);
    auto page=get(id);
    if(!page || page->deleted || destination==scope) throw runtime_error("Choose a different subwiki for an active page.");
    if(!impl->run("SELECT data FROM draft WHERE subwiki_id IN (?,?)",{scope,destination}).empty())
        throw runtime_error("Finish pending edits in both subwikis before moving a page.");
    auto title=key(page->title);
    for(auto& other:target.all()) if(!other.deleted && key(other.title)==title)
        throw runtime_error("That subwiki already has a page with this title. Rename one of the pages first.");

    // Two subwikis can contain the same imported ID. Keep both histories intact.
    string moved=page->id;
    if(target.get(id)) {
        moved=uuid();
        page->id=moved;
        impl->put(*page);
        for(auto& version:history(id)) {
            auto seq=std::to_string(version.seq);
            auto record=Json::parse(impl->run("SELECT data FROM history WHERE seq=?",{seq}));
            record["id"]=moved;
            impl->run("UPDATE history SET page_id=?,data=? WHERE seq=?",{moved,record.dump(),seq});
        }
        impl->run("DELETE FROM pages WHERE subwiki_id=? AND id=?",{scope,id});
    }
    // The foreign key moves every revision without changing its date or version.
    impl->run("UPDATE pages SET subwiki_id=? WHERE subwiki_id=? AND id=?",{destination,scope,moved});
    auto collapsed=setting(foldSetting(id));
    impl->run("DELETE FROM settings WHERE name IN (?,?)",
        {settingKey(foldSetting(id)),target.settingKey(foldSetting(moved))});
    if(!collapsed.empty())target.setting(foldSetting(moved),collapsed);
    auto order=contentsOrder();
    if(std::erase(order,string(id)))setContentsOrder(order);
    if(setting("last")==id)setting("last","");
    target.setting("last",moved);
    tx.commit();
    return moved;
}
Strings Database::contentsOrder() const {
    auto ids=setting("contents_order");
    return ids.empty()?Strings{}:split(ids,',');
}
void Database::setContentsOrder(const Strings& ids) {
    // Page IDs are validated on decode and never contain commas.
    setting("contents_order",join(ids,","));
}
void Database::checkpoint(const Page& p) {
    if(!validFields(p.fields)) throw runtime_error("Invalid field name, value or duplicate field.");
    if(!p.subwikiId.empty() && p.subwikiId!=scope) throw runtime_error("This draft belongs to another subwiki.");
    if(p.empty()) { impl->run("DELETE FROM draft WHERE subwiki_id=?",{scope}); return; }
    auto data=encode(p); data["writer"]=p.writer;
    impl->run("INSERT OR REPLACE INTO draft(subwiki_id,data) VALUES(?,?)",{scope,data.dump()});
}
std::optional<Page> Database::recover() {
    string raw=impl->run("SELECT data FROM draft WHERE subwiki_id=?",{scope});
    if(raw.empty()) return {};
    auto record=Json::parse(raw);
    Page p=decode(record,scope);
    if(auto old=get(p.id);old) {
        p.favorite=old->favorite;
        p.example=old->example;
        if(old->writer==p.writer && !p.writer.empty()) p.version=old->version;
    }
    if(p.empty()) {checkpoint(p); return {};}
    return save(p,SaveMode::FinishDraft);
}
// Called inside the title save transaction. Each source gets one normal
// revision, even if the name occurs in both its tags and several links.
size_t Database::updateReferences(const Page& prior,Page& next,const vector<Page>& local,SaveMode mode) {
    syntax::Rename rename(prior,next,local,subwikis());
    const bool retag=rename.oldName!=key(contentsTag);
    const auto newName=key(next.title);
    auto update=[&](Page& page) {
        bool here=page.subwikiId==scope;
        bool changed=rename.links(page.body,here);
        if(here && retag && has(page.tags,prior.title)) {
            auto tags=page.tags;
            for(auto& tag:tags) {
                auto k=key(tag);
                if(k==rename.oldName || k==newName)tag=next.title;
            }
            tags=normalizeList(std::move(tags));
            if(tags!=page.tags) {page.tags=std::move(tags);changed=true;}
        }
        return changed;
    };
    // Include self-references in the user's revision, not a second edit.
    update(next);
    std::map<std::pair<string,string>,int> changed;
    auto revise=[&](const Page& original,Page& page) {
        page.updated=next.updated;
        page.writer.clear();
        page.from=0;
        impl->append(page,&original,mode==SaveMode::Codex);
        changed.emplace(std::make_pair(page.subwikiId,page.id),original.version);
    };
    for(const auto& original:local) {
        if(original.deleted || original.id==next.id)continue;
        if(original.body.find('[')==string::npos && original.body.find("{{")==string::npos &&
           original.body.find("<<toc")==string::npos && !has(original.tags,prior.title))continue;
        auto page=original;
        if(update(page))revise(original,page);
    }
    for(auto& source:crossLinkCandidates()) {
        if(!update(source))continue;
        // The lightweight backlink query omits metadata. Fetch it before
        // writing so the change only replaces the source text.
        auto original=previewById(source.subwikiId,source.id).value();
        auto page=original;
        page.body=std::move(source.body);
        revise(original,page);
    }
    // Another subwiki can have an interrupted edit. Keep the user's draft
    // intact and advance its base only if it matched the revision we changed.
    vector<Page> drafts;
    {
        Statement rows(impl->db,"SELECT subwiki_id,data FROM draft");
        while(rows.step()) {
            auto owner=rows.text();
            if(mode==SaveMode::FinishDraft && owner==scope)continue;
            drafts.push_back(decode(Json::parse(rows.text(1)),owner));
        }
    }
    for(auto& draft:drafts) {
        bool affected=update(draft);
        auto it=changed.find({draft.subwikiId,draft.id});
        if(mode==SaveMode::Codex && (affected || it!=changed.end()))
            throw runtime_error("This rename would affect a pending draft. Finish the draft first.");
        if(it!=changed.end() && draft.version==it->second) {++draft.version;affected=true;}
        if(!affected)continue;
        Database owner=*this;
        owner.scope=draft.subwikiId;
        owner.checkpoint(draft);
    }
    return changed.size();
}
Page Database::save(Page p,SaveMode mode,int restore,size_t* references) {
    if(!validFields(p.fields)) throw runtime_error("Invalid field name, value or duplicate field.");
    if(!p.subwikiId.empty() && p.subwikiId!=scope) throw runtime_error("This page belongs to another subwiki.");
    p.subwikiId=scope;
    Impl::Tx tx(*impl);
    auto current=get(p.id);
    const bool finishDraft=mode==SaveMode::FinishDraft;
    const bool byCodex=mode==SaveMode::Codex;
    if(byCodex) {
        if(p.deleted || (current && (current->deleted || current->seq!=p.seq)))
            throw runtime_error("This page changed. Read it again before editing.");
        auto draft=impl->run("SELECT data FROM draft WHERE subwiki_id=?",{scope});
        if(!draft.empty()) {
            auto pending=Json::parse(draft);
            if(pending.at("id")==p.id || ((!current || current->title!=p.title) &&
               key(pending.at("title").get<string>())==key(p.title)))
                throw runtime_error("This page or title has a pending draft. Finish it first.");
        }
    }
    if((current?current->version:0)!=p.version) {
        if(!finishDraft) throw runtime_error("This page has changed. Open the latest version first.");
        p.id=uuid(); p.title+=" (conflict copy)"; p.example=false; current.reset();
    }
    p.title=trim(p.title);
    p.tags=normalizeList(std::move(p.tags));
    if(p.title.empty()) p.title="Untitled page";
    vector<Page> local;
    if(!p.deleted && (!current || current->deleted || current->title!=p.title)) {
        local=all();
        std::set<string> used;
        for(auto& other:local) if(!other.deleted && other.id!=p.id) used.insert(key(other.title));
        string base=p.title;
        if(byCodex && used.contains(key(base)))throw runtime_error("That title is already in use.");
        for(int i=2;used.count(key(p.title));++i) p.title=base+" ("+std::to_string(i)+")";
    }
    size_t updated=0;
    if(!current || !current->sameContent(p)) {
        if(!finishDraft || p.updated.empty()) p.updated=timestamp();
        p.from=restore;
        if(!finishDraft) p.writer.clear();
        if(current && !current->deleted && !p.deleted && current->title!=p.title)
            updated=updateReferences(*current,p,local,mode);
        impl->append(p,current?&*current:nullptr,byCodex);
    } else p=*current;
    if(finishDraft) {
        impl->run("DELETE FROM draft WHERE subwiki_id=?",{scope});
        setting("last",p.id);
    }
    tx.commit();
    if(references)*references=updated;
    return p;
}
void Database::removeExamples() {
    Impl::Tx tx(*impl);
    for(auto p:all()) if(p.example && p.version==1 && !p.deleted) {
        Page old=p;
        p.deleted=true; p.updated=timestamp();
        impl->append(p,&old);
    }
    tx.commit();
}
string Database::backup() const {
    Json list=Json::array();
    Statement rows(impl->db,"SELECT seq,data FROM history WHERE subwiki_id=? ORDER BY seq",{scope});
    while(rows.step()) {
        auto record=Json::parse(rows.text(1));
        record["seq"]=sqlite3_column_int64(rows.st,0);
        list.push_back(std::move(record));
    }
    Json backup{{"format","meditations-1"},{"exported",timestamp()},{"revisions",std::move(list)}};
    backup["subwiki"]=impl->run("SELECT name FROM subwikis WHERE id=?",{scope});
    auto order=contentsOrder();
    if(!order.empty())backup["contentsOrder"]=order;
    return backup.dump(2);
}
int Database::importBackup(string_view contents) {
    const Json data=Json::parse(contents);
    if(data.value("format","")!="meditations-1" || !data.at("revisions").is_array())
        throw runtime_error("Select a Meditations JSON backup.");
    std::map<string,vector<Page>> groups;
    for(auto& item:data.at("revisions")) {
        auto p=decode(item,scope);
        auto& group=groups[p.id];
        if(p.version!=(int)group.size()+1 || trim(p.title).empty() || p.updated.size()<20 ||
            dateLabel(p.updated)==p.updated || p.from<0 || p.from>=p.version)
            throw runtime_error("Invalid revision or date in backup. No pages were imported.");
        group.push_back(std::move(p));
    }
    Impl::Tx tx(*impl);
    int count=0;
    std::set<string> titles;
    for(auto& page:all()) if(!page.deleted) titles.insert(key(page.title));
    std::map<string,string> importedIds;
    for(auto& [id,group]:groups) {
        importedIds[id]=id;
        auto local=history(id);
        auto cur=get(id);
        size_t shared=0;
        while(shared<std::min(local.size(),group.size()) && local[shared].sameContent(group[shared]) &&
               (local[shared].updated==group[shared].updated || (shared==0 && local[0].example && group[0].example))) ++shared;
        // An untouched starter may take the creation date from the other install.
        if(cur && cur->version==1 && cur->example && shared==1 && cur->updated!=group[0].updated) {
            cur->created=cur->updated=group[0].updated;
            impl->put(*cur);
            impl->run("UPDATE history SET data=? WHERE seq=? AND page_id=?",
                {encode(*cur).dump(),std::to_string(cur->seq),id});
            if(group.size()==1) ++count;
        }
        if(shared==group.size()) continue;
        string target=id;
        if(shared<local.size()) {
            string marker="import:"+id+":"+group.back().updated;
            if(auto copy=get(setting(marker));copy) {
                auto imported=history(copy->id);
                if(imported.size()>=group.size() && std::equal(group.begin(),group.end(),imported.begin(),
                    [](auto& a,auto& b){return a.sameContent(b) && a.updated==b.updated;})) {
                    importedIds[id]=copy->id;
                    continue;
                }
            }
            target=uuid(); setting(marker,target); cur.reset(); shared=0;
            importedIds[id]=target;
        }
        if(cur && !cur->deleted) titles.erase(key(cur->title));
        for(size_t n=shared;n<group.size();++n) {
            auto& p=group[n]; p.id=target; p.writer.clear();
            impl->append(p,cur?&*cur:nullptr,p.byCodex);
            cur=p;
        }
        if(!cur->deleted && titles.count(key(cur->title))) {
            Page old=*cur;
            cur->title=old.title+" (imported)";
            for(int i=2;titles.count(key(cur->title));++i) cur->title=old.title+" (imported "+std::to_string(i)+")";
            cur->updated=timestamp(); cur->from=0;
            impl->append(*cur,&old);
        }
        if(!cur->deleted) titles.insert(key(cur->title));
        ++count;
    }
    // Preserve any local arrangement. Append imported pages in their saved order.
    if(data.contains("contentsOrder") && data["contentsOrder"].is_array()) {
        auto order=contentsOrder();
        std::set<string> seen(order.begin(),order.end());
        for(const auto& item:data["contentsOrder"]) if(item.is_string()) {
            auto it=importedIds.find(item.get<string>());
            if(it!=importedIds.end() && seen.insert(it->second).second) order.push_back(it->second);
        }
        if(!order.empty())setContentsOrder(order);
    }
    tx.commit();
    return count;
}
#include "backup.inl"
} // namespace wiki
