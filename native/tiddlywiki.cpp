#include "wiki.h"
#include "deps/json.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <regex>
#include <set>
#include <stdexcept>

namespace wiki {
namespace {
using Json=nlohmann::json;
using std::runtime_error;
constexpr string_view spaces=" \t\r\n\f";

bool starts(string_view s,string_view token) {
    return s.size()>=token.size() && _strnicmp(s.data(),token.data(),token.size())==0;
}
size_t findToken(string_view s,string_view token,size_t pos=0) {
    while((pos=s.find(token.front(),pos))!=s.npos) {
        if(starts(s.substr(pos),token)) return pos;
        ++pos;
    }
    return s.npos;
}

// TiddlyWiki stores UTC as YYYYMMDDhhmmssmmm. Older files omit trailing
// components. Accept ISO dates from JSON exporters as well.
string utcDate(const string& raw) {
    using namespace std::chrono;
    if(raw.size()<8 || raw.size()>40) return {};
    static const std::regex pattern(
        R"((\d{4})-?(\d\d)-?(\d\d)(?:[Tt ]?(\d\d)(?::?(\d\d)(?::?(\d\d)(?:\.?(\d{1,9}))?)?)?)?(?:[zZ]|([+-])(\d\d):?(\d\d))?)");
    std::smatch match;
    if(!std::regex_match(raw,match,pattern)) return {};
    auto number=[&](int i) {return match[i].matched?std::stoi(match[i].str()):0;};
    year_month_day date=year(number(1))/number(2)/number(3);
    if(!date.ok() || number(4)>23 || number(5)>59 || number(6)>59 || number(9)>23 || number(10)>59) return {};
    auto offset=(hours(number(9))+minutes(number(10)))*(match[8]=="-"?-1:1);
    auto instant=sys_days(date)+hours(number(4))+minutes(number(5))+seconds(number(6))-offset;
    auto dayPart=floor<days>(instant);
    date=year_month_day(dayPart);
    if(int(date.year())<1601 || int(date.year())>9999) return {};
    hh_mm_ss time(instant-dayPart);
    auto ms=(match[7].str()+"000").substr(0,3);
    char result[32];
    std::snprintf(result,sizeof(result),"%04d-%02u-%02uT%02d:%02d:%02d.%sZ",
        int(date.year()),unsigned(date.month()),unsigned(date.day()),int(time.hours().count()),
        int(time.minutes().count()),int(time.seconds().count()),ms.c_str());
    return result;
}

Strings tiddlyTags(string_view s) {
    Strings tags;
    for(size_t i=0;(i=s.find_first_not_of(spaces,i))!=s.npos;) {
        if(s.substr(i).starts_with("[[")) {
            auto end=s.find("]]",i+2);
            if(end!=s.npos) {
                tags.emplace_back(s.substr(i+2,end-i-2));
                i=end+2;
                continue;
            }
        }
        auto end=s.find_first_of(spaces,i);
        tags.emplace_back(s.substr(i,end-i));
        i=end;
    }
    return tags;
}

string decodeHtml(string_view s) {
    string result;
    for(size_t i=0;i<s.size();) {
        if(s[i]!='&') {result+=s[i++];continue;}
        auto end=s.substr(i,14).find(';');
        if(end==s.npos || end<2) {result+=s[i++];continue;}
        auto entity=s.substr(i+1,end-1);
        if(entity=="amp") result+='&';
        else if(entity=="lt") result+='<';
        else if(entity=="gt") result+='>';
        else if(entity=="quot") result+='"';
        else if(entity=="apos") result+='\'';
        else if(entity=="nbsp") result+="\xc2\xa0";
        else if(entity.front()=='#') {
            size_t digits=starts(entity,"#x")?2:1;
            unsigned cp=0;
            auto last=entity.data()+entity.size();
            auto parsed=std::from_chars(entity.data()+digits,last,cp,digits==2?16:10);
            if(parsed.ptr!=last || parsed.ec!=std::errc{} || !cp || cp>0x10ffff ||
                (cp>=0xd800 && cp<=0xdfff)) {result+=s[i++];continue;}
            if(cp<0x10000) result+=utf8(wstring(1,wchar_t(cp)));
            else {
                cp-=0x10000;
                result+=utf8(wstring{wchar_t(0xd800+(cp>>10)),wchar_t(0xdc00+(cp&1023))});
            }
        } else {result+=s[i++];continue;}
        i+=end+1;
    }
    return result;
}

size_t endTag(string_view s,size_t pos) {
    while((pos=s.find_first_of("\"'>",pos))!=s.npos) {
        if(s[pos]=='>') return pos;
        pos=s.find(s[pos],pos+1);
        if(pos==s.npos) break;
        ++pos;
    }
    return s.npos;
}
Json attributes(string_view s) {
    Json fields=Json::object();
    for(size_t i=0;(i=s.find_first_not_of(spaces,i))!=s.npos;) {
        auto end=s.find_first_of("= \t\r\n\f",i);
        if(end==s.npos) break;
        auto name=key(s.substr(i,end-i));
        i=s.find_first_not_of(spaces,end);
        if(i==s.npos || s[i]!='=') continue;
        i=s.find_first_not_of(spaces,i+1);
        if(i==s.npos) break;
        bool quoted=s[i]=='\'' || s[i]=='"';
        end=quoted?s.find(s[i],i+1):s.find_first_of(spaces,i);
        if(quoted) ++i;
        fields[name]=decodeHtml(s.substr(i,end-i));
        if(end==s.npos) break;
        i=end+quoted;
    }
    return fields;
}
bool imageName(string_view title) {
    auto dot=title.rfind('.');
    if(dot==title.npos || title.size()-dot>6) return false;
    static const std::set<string> extensions={".apng",".avif",".bmp",".gif",".heic",".heif",".ico",
        ".jfif",".jpeg",".jpg",".png",".svg",".svgz",".tif",".tiff",".webp"};
    return extensions.contains(key(title.substr(dot)));
}

// Drop image markup and embedded data without interpreting scripts or opening URLs.
string withoutImages(string_view s,const std::set<string>& images) {
    string out;
    size_t from=0;
    for(size_t i=0;(i=s.find_first_of("<[!{Dd",i))!=s.npos;) {
        auto rest=s.substr(i);
        size_t end=s.npos;
        if(starts(rest,"<img") || starts(rest,"<$image") || starts(rest,"<svg")) {
            size_t n=rest[1]=='$'?7:4;
            if(rest.size()>n && string_view(" \r\n\t/>").find(rest[n])!=s.npos) {
                end=endTag(s,i+n);
                if(end!=s.npos && s[end-1]!='/') {
                    if(starts(rest,"<svg")) {
                        auto close=findToken(s,"</svg>",end+1);
                        if(close!=s.npos) end=close+5;
                    } else if(rest[1]=='$' && starts(s.substr(end+1),"</$image>")) end+=9;
                }
            }
        } else if(starts(rest,"[img[") || starts(rest,"[img ") || starts(rest,"[<img[") || starts(rest,"[>img[")) {
            auto close=s.find("]]",i+5);
            if(close!=s.npos) end=close+1;
        } else if(rest.starts_with("![")) {
            auto label=s.find(']',i+2);
            if(label!=s.npos && s.substr(label+1).starts_with('(')) {
                int depth=1;
                for(size_t j=label+2;j<s.size();++j) {
                    if(s[j]=='(') ++depth;
                    if(s[j]==')' && !--depth) {end=j;break;}
                }
            }
        } else if(rest.starts_with("{{")) {
            auto close=s.find("}}",i+2);
            if(close!=s.npos) {
                auto title=s.substr(i+2,close-i-2);
                title=title.substr(0,title.find('|'));
                if(imageName(title) || images.contains(trim(title))) end=close+1;
            }
        } else if(starts(rest,"data:image/")) {
            auto stop=s.find_first_of(" \t\r\n\"'<>)]}",i);
            end=(stop==s.npos?s.size():stop)-1;
        }
        if(end==s.npos) {++i;continue;}
        out+=s.substr(from,i-from);
        from=i=end+1;
    }
    out+=s.substr(from);
    return out;
}

struct Reader {
    TiddlyImport result;
    std::set<string> images;
    string now=timestamp();

    void add(const Json& fields) {
        if(!fields.is_object() || !fields.contains("title")) throw runtime_error("Expected a TiddlyWiki tiddler with a title.");
        Page page;
        page.title=trim(fields.at("title").get<string>());
        if(page.title.empty()) throw runtime_error("A tiddler has an empty title.");
        auto type=key(fields.value("type",""));
        if(type.starts_with("image/") || (imageName(page.title) && !type.starts_with("text/"))) {
            images.insert(page.title);
            ++result.skipped;
            return;
        }
        if(page.title.starts_with("$:/") || fields.contains("plugin-type") ||
            type.starts_with("audio/") || type.starts_with("video/") ||
            type=="application/octet-stream" || type=="application/pdf") {
            ++result.skipped;
            return;
        }
        page.body=fields.value("text","");
        if(auto tags=fields.find("tags");tags!=fields.end() && !tags->is_null()) {
            if(tags->is_array()) page.tags=tags->get<Strings>();
            else page.tags=tiddlyTags(tags->get_ref<const string&>());
        }
        // Keep the source values, including custom dates in any format, even
        // after the page is edited and acquires a new Meditations update time.
        for(auto& [name,value]:fields.items()) {
            if(name=="title" || name=="text" || name=="tags" || name=="_canonical_uri") continue;
            if(name=="meditations-fields" && value.is_string()) {
                auto data=Json::parse(value.get_ref<const string&>(),nullptr,false);
                if(data.is_object() && data.contains("format") && data["format"]=="meditations-fields-1") {
                    data.at("fields").get_to(page.fields);
                    if(!validFields(page.fields)) throw runtime_error("Invalid Meditations fields.");
                    if(data.contains("original")) page.tiddlyFields[name]=data["original"].get<string>();
                    continue;
                }
            }
            if(value.is_string()) page.tiddlyFields[name]=value.get<string>();
            else if(value.is_number()) page.tiddlyFields[name]=value.dump();
        }
        auto date=[&](const char* name) {
            auto it=page.tiddlyFields.find(name);
            return it==page.tiddlyFields.end()?string{}:utcDate(trim(it->second));
        };
        page.created=date("created");
        page.updated=date("modified");
        if(page.updated.empty()) page.updated=date("updated");
        if(page.created.empty()) page.created=page.updated.empty()?now:page.updated;
        if(page.updated.empty()) page.updated=page.created;
        result.pages.push_back(std::move(page));
    }
    void json(string_view data) {
        auto entries=Json::parse(data);
        if(entries.is_array()) for(auto& fields:entries) add(fields);
        else add(entries);
    }

    // Classic and early TW5 store one encoded DIV per tiddler, normally
    // with a PRE wrapper. Return the position after the outer closing DIV.
    size_t legacy(string_view s,size_t pos) {
        while((pos=s.find_first_not_of(spaces,pos))!=s.npos) {
            if(starts(s.substr(pos),"</div>")) return pos+6;
            if(!starts(s.substr(pos),"<div")) break;
            auto end=endTag(s,pos+4);
            if(end==s.npos) break;
            Json fields=attributes(s.substr(pos+4,end-pos-4));
            auto close=findToken(s,"</div>",end+1);
            if(close==s.npos) break;
            auto body=s.substr(end+1,close-end-1);
            auto pre=body.find_first_not_of(spaces);
            if(pre!=body.npos && starts(body.substr(pre),"<pre>")) {
                auto last=findToken(body,"</pre>",pre+5);
                if(last==body.npos) break;
                body=body.substr(pre+5,last-pre-5);
            }
            if(fields.contains("tiddler") && !fields.contains("title")) fields["title"]=fields["tiddler"];
            fields["text"]=decodeHtml(body);
            add(fields);
            pos=close+6;
        }
        throw runtime_error("Incomplete TiddlyWiki HTML store.");
    }
    void html(string_view s) {
        bool found=false;
        for(size_t i=0;(i=s.find('<',i))!=s.npos;) {
            auto rest=s.substr(i);
            if(rest.starts_with("<!--")) {
                auto end=s.find("-->",i+4);
                if(end==s.npos) break;
                i=end+3;
                continue;
            }
            bool script=starts(rest,"<script");
            size_t n=script?7:4;
            if((!script && !starts(rest,"<div") && !starts(rest,"<pre")) ||
                rest.size()<=n || string_view(" \t\r\n>").find(rest[n])==s.npos) {++i;continue;}
            auto end=endTag(s,i+n);
            if(end==s.npos) break;
            auto attrs=attributes(s.substr(i+n,end-i-n));
            i=end+1;
            if(script) {
                auto close=findToken(s,"</script>",i);
                bool store=has(tiddlyTags(attrs.value("class","")),"tiddlywiki-tiddler-store");
                if(store) {
                    if(close==s.npos) throw runtime_error("Incomplete TiddlyWiki JSON store.");
                    json(s.substr(i,close-i));
                    found=true;
                }
                if(close==s.npos) break;
                i=close+9;
            } else {
                auto id=key(attrs.value("id",""));
                if(id=="encryptedstorearea") throw runtime_error("Export an unencrypted TiddlyWiki or JSON file first.");
                if(id=="storearea") {i=legacy(s,i);found=true;}
            }
        }
        if(!found) throw runtime_error("Select a TiddlyWiki HTML file or JSON export.");
    }
};
} // namespace

TiddlyImport parseTiddlyWiki(string_view contents) {
    if(contents.starts_with("\xef\xbb\xbf")) contents.remove_prefix(3);
    auto start=contents.find_first_not_of(spaces);
    if(start==contents.npos) throw runtime_error("The selected file is empty.");
    Reader reader;
    try {
        if(contents[start]=='<') reader.html(contents);
        else reader.json(contents);
    } catch(const Json::exception&) {
        throw runtime_error("Invalid TiddlyWiki data. Check the HTML or JSON export.");
    }
    for(auto& page:reader.result.pages) {
        page.body=withoutImages(page.body,reader.images);
        for(auto& [name,value]:page.tiddlyFields) value=withoutImages(value,reader.images);
    }
    return std::move(reader.result);
}

string Database::tiddlyWikiJson() const {
    // Use the current page dates, even when the original imported fields
    // still describe the version before the user edited it in Meditations.
    auto compact=[](const string& iso) {
        auto value=utcDate(iso);
        std::erase_if(value,[](char ch){return ch<'0' || ch>'9';});
        return value;
    };
    Json entries=Json::array();
    for(const auto& page:all()) {
        if(page.deleted) continue;
        Json fields=page.tiddlyFields;
        // A single custom string preserves spaces, case and names like "title"
        // without overwriting the tiddler's own properties.
        if(!page.fields.empty()) {
            Json data={{"format","meditations-fields-1"},{"fields",page.fields}};
            if(fields.contains("meditations-fields")) data["original"]=fields["meditations-fields"];
            fields["meditations-fields"]=data.dump();
        }
        fields["title"]=page.title;
        fields["text"]=page.body;
        fields["created"]=compact(page.created);
        fields["modified"]=compact(page.updated);
        Strings tags;
        for(auto& tag:page.tags)
            tags.push_back(tag.find_first_of(spaces)!=tag.npos || tag.starts_with("[[")?"[["+tag+"]]":tag);
        fields["tags"]=join(tags," ");
        entries.push_back(std::move(fields));
    }
    return entries.dump(2);
}
} // namespace wiki
