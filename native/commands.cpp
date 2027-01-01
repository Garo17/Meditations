#include "commands.h"
#include "discovery.h"
#include "deps/json.hpp"
#include <algorithm>
#include <stdexcept>

namespace wiki {
using std::runtime_error;

namespace {
using Json=nlohmann::json;

void allow(const Json& request,std::initializer_list<string_view> names) {
    for(auto& [name,value]:request.items())
        if(name!="op" && std::find(names.begin(),names.end(),name)==names.end())
            throw runtime_error("Unexpected property: "+name);
}
string required(const Json& request,const char* name) {
    if(!request.contains(name) || !request.at(name).is_string() || trim(request.at(name).get_ref<const string&>()).empty())
        throw runtime_error(string("Expected a nonempty string for ")+name+".");
    return request.at(name).get<string>();
}
Json summary(const Page& p) {
    return {{"id",p.id},{"title",p.title},{"version",p.version},{"seq",p.seq},{"updated",p.updated}};
}
Json search(const Database& db,const Json& request) {
    allow(request,{"wiki","query","offset","limit"});
    auto number=[&](const char* name,size_t fallback) {
        if(!request.contains(name))return fallback;
        if(!request.at(name).is_number_unsigned())throw runtime_error(string("Expected a nonnegative integer for ")+name+".");
        return request.at(name).get<size_t>();
    };
    auto offset=number("offset",0),limit=number("limit",50);
    if(!limit || limit>500)throw runtime_error("Use a limit between 1 and 500.");
    auto pages=db.activePages(db.subwikiId());
    std::set<string> columns;
    for(auto& page:pages)for(auto& [name,value]:page.fields)columns.insert(key(name));
    SearchQuery plan(SearchSpec{request.value("query","")},columns);
    if(!plan.problem.empty())throw runtime_error(plan.problem);
    auto results=Json::array();
    size_t total=0;
    for(auto& page:pages) {
        if(!plan.matches(page))continue;
        if(!plan.terms.empty()) {
            auto text=pageSearchText(page);
            if(!std::all_of(plan.terms.begin(),plan.terms.end(),[&](auto& term){return text.find(term)!=text.npos;}))continue;
        }
        if(total++>=offset && results.size()<limit)results.push_back(summary(page));
    }
    return {{"pages",std::move(results)},{"total",total}};
}
Page findPage(const Database& db,const Json& request) {
    std::optional<Page> page;
    if(request.contains("id"))page=db.get(required(request,"id"));
    else page=db.previewPage(db.subwikiId(),required(request,"title"));
    if(!page || page->deleted)throw runtime_error("Active page not found in this subwiki.");
    return std::move(*page);
}
Json read(const Database& db,const Json& request,bool history) {
    allow(request,{"wiki","id","title"});
    if(request.contains("id") && request.contains("title"))throw runtime_error("Specify either id or title.");
    auto page=findPage(db,request);
    if(history) {
        auto entries=Json::array();
        auto versions=db.history(page.id);
        const Page* previous=nullptr;
        for(auto& p:versions) {
            auto item=summary(p);
            item["description"]=p.description(previous);
            if(p.byCodex)item["author"]="Codex";
            entries.push_back(std::move(item));
            previous=&p;
        }
        return {{"history",std::move(entries)}};
    }
    auto result=summary(page);
    result.update({{"wiki",page.subwikiId},{"body",page.body},{"tags",page.tags},{"fields",page.fields},
                   {"aliases",page.aliases},{"created",page.created},{"favorite",page.favorite},{"cover",page.cover}});
    return result;
}
Json write(Database& db,const Json& request,bool create,WikiAccess& access) {
    Page page;
    if(create) {
        allow(request,{"wiki","title","body","tags","fields"});
        page.id=uuid();
    } else {
        allow(request,{"wiki","id","seq","title","body","tags","fields"});
        if(!request.contains("id") || !request.contains("seq") || !request.at("seq").is_number_unsigned())
            throw runtime_error("Supply the id and numeric seq from get.");
        page=findPage(db,request);
        if(request.at("seq").get<uint64_t>()!=uint64_t(page.seq))
            throw runtime_error("This page changed. Read it again before editing.");
        if(!request.contains("title") && !request.contains("body") && !request.contains("tags") && !request.contains("fields"))
            throw runtime_error("Provide at least one of title, body, tags or fields.");
    }
    if(create || request.contains("title")) {
        page.title=trim(required(request,"title"));
        if(page.title.find_first_of("\r\n")!=string::npos)throw runtime_error("Use a single-line title.");
    }
    if(request.contains("body"))page.body=request.at("body").get<string>();
    if(request.contains("tags")) {
        page.tags=request.at("tags").get<Strings>();
        for(auto& tag:page.tags)if(trim(tag).empty() || tag.find_first_of("\r\n")!=string::npos)
            throw runtime_error("Use nonempty, single-line tags.");
    }
    if(request.contains("fields")) {
        if(!request.at("fields").is_object())throw runtime_error("Provide fields as an object.");
        page.fields=request.at("fields").get<Fields>();
    }
    auto before=page.seq;
    size_t references=0;
    auto saved=db.save(std::move(page),SaveMode::Codex,0,&references);
    if(before!=saved.seq)access.notify();
    auto result=summary(saved);
    result["changed"]=before!=saved.seq;
    result["referencesUpdated"]=references;
    return result;
}

Json dispatch(const fs::path& folder,const wstring& name,const Json& request) {
    auto op=required(request,"op");
    if(op=="help")return {{"operations",{"wikis","search","get","history","create","edit"}},
        {"usage","Use wiki from wikis[].id. Get by title or id. Edit with id, seq and any of title, body, tags, fields."}};
    bool writable=op=="create" || op=="edit";
    if(!writable && op!="wikis" && op!="search" && op!="get" && op!="history")
        throw runtime_error("Unknown operation. Use help to list the supported operations.");
    std::optional<WikiAccess> access;
    if(writable)access.emplace(name,1200);
    auto library=Database::openExisting(folder,writable);
    if(op=="wikis") {
        allow(request,{});
        auto list=Json::array();
        for(auto& wiki:library.subwikis())list.push_back({{"id",wiki.id},{"name",wiki.name}});
        return {{"wikis",std::move(list)}};
    }
    auto db=library.subwiki(required(request,"wiki"),false);
    if(op=="search")return search(db,request);
    if(writable)return write(db,request,op=="create",*access);
    return read(db,request,op=="history");
}

Json input() {
    HANDLE in=GetStdHandle(STD_INPUT_HANDLE);
    if(GetFileType(in)!=FILE_TYPE_PIPE && GetFileType(in)!=FILE_TYPE_DISK)
        throw runtime_error("Pipe a UTF-8 JSON request to MeditationsWiki.exe.");
    string data;
    char buffer[16384];
    DWORD count;
    for(;;) {
        if(!ReadFile(in,buffer,sizeof(buffer),&count,nullptr)) {
            if(GetLastError()==ERROR_BROKEN_PIPE)break;
            throw runtime_error("Could not read the request.");
        }
        if(!count)break;
        data.append(buffer,count);
    }
    if(data.find('\0')!=data.npos)throw runtime_error("Expected UTF-8 JSON.");
    vector<std::set<string>> keys;
    auto check=[&](int depth,Json::parse_event_t event,Json& value) {
        if(depth>8)throw runtime_error("Request nested too deeply.");
        if(value.is_string() && value.get_ref<const string&>().find('\0')!=string::npos)
            throw runtime_error("Unexpected NUL character.");
        if(event==Json::parse_event_t::object_start)keys.emplace_back();
        if(event==Json::parse_event_t::object_end)keys.pop_back();
        if(event==Json::parse_event_t::key && !keys.back().insert(value.get<string>()).second)
            throw runtime_error("Duplicate JSON property.");
        return true;
    };
    return Json::parse(data,check);
}
}

int execute(int argc,wchar_t** argv) {
    HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);
    if(GetFileType(out)==FILE_TYPE_UNKNOWN)return 1;
    Json response;
    try {
        bool help=argc==2 && std::wstring_view(argv[1])==L"--help";
        if(argc!=1 && !help)throw runtime_error("Send one UTF-8 JSON request on stdin.");
        if(help || GetFileType(GetStdHandle(STD_INPUT_HANDLE))==FILE_TYPE_CHAR)
            response=dispatch(home()/L"Data",instanceName(),{{"op","help"}});
        else response=dispatch(home()/L"Data",instanceName(),input());
        response["ok"]=true;
    } catch(const Json::exception&) {
        response={{"ok",false},{"error","Invalid JSON or property type. Check the request format."}};
    } catch(const std::exception& e) {
        response={{"ok",false},{"error",e.what()}};
    }
    auto bytes=response.dump(-1,' ',false,Json::error_handler_t::replace)+"\n";
    DWORD count,mode;
    if(GetConsoleMode(out,&mode)) {
        auto text=wide(bytes);
        if(!WriteConsoleW(out,text.data(),(DWORD)text.size(),&count,nullptr) || count!=text.size())return 1;
    } else if(!WriteFile(out,bytes.data(),(DWORD)bytes.size(),&count,nullptr) || count!=bytes.size())return 1;
    return response.at("ok")==true?0:1;
}
} // namespace wiki

int wmain(int argc,wchar_t** argv) {
    return wiki::execute(argc,argv);
}
