#include "discovery.h"
#include "markup.h"
#include <windows.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace wiki {
std::optional<double> fieldNumber(string_view s) {
    if(s.starts_with("+-")) return {};
    if(s.starts_with('+')) s.remove_prefix(1);
    if(s.empty()) return {};
    double n;
    auto end=s.data()+s.size();
    auto result=std::from_chars(s.data(),end,n);
    if(result.ec==std::errc{} && result.ptr==end && std::isfinite(n)) return n;
    return {};
}

namespace {
string localDay(const string& iso) {
    SYSTEMTIME t{},utc{};
    if(sscanf_s(iso.c_str(),"%hu-%hu-%huT%hu:%hu:%hu",&utc.wYear,&utc.wMonth,&utc.wDay,
        &utc.wHour,&utc.wMinute,&utc.wSecond)!=6 || !SystemTimeToTzSpecificLocalTime(nullptr,&utc,&t))return {};
    char date[24];
    std::snprintf(date,sizeof(date),"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);
    return date;
}
string readTerm(string_view& s,string_view delimiters) {
    if(s.starts_with('"')) {
        string result;
        for(size_t i=1;i<s.size();++i) {
            if(s[i]=='"') {
                if(i+1==s.size() || s[i+1]!='"') {
                    s.remove_prefix(i+1);
                    return result;
                }
                ++i;
            }
            result+=s[i];
        }
    }
    auto end=std::min(s.find_first_of(delimiters),s.size());
    string result(s.substr(0,end));
    s.remove_prefix(end);
    return result;
}

template<class T>
bool compare(const T& a,const T& b,const string& op) {
    if(op=="<")return a<b;
    if(op==">")return a>b;
    if(op=="<=")return a<=b;
    if(op==">=")return a>=b;
    return a==b;
}
bool validDate(const string& s) {
    if(s.size()!=10 || s[4]!='-' || s[7]!='-')return false;
    for(int i=0;i<10;++i)if(i!=4 && i!=7 && (s[i]<'0'||s[i]>'9'))return false;
    using namespace std::chrono;
    return year_month_day{year(std::stoi(s.substr(0,4))),month(std::stoi(s.substr(5,2))),
                          day(std::stoi(s.substr(8,2)))}.ok();
}
}

SearchQuery::SearchQuery(const SearchSpec& spec,const std::set<string>& columns) {
    auto range=[&](string name,string op,string value) {
        if(value.empty())return;
        if(name=="words") {
            if(value.find_first_not_of("0123456789")!=string::npos || !fieldNumber(value))
                problem="Enter a whole number of words.";
        } else if(!validDate(value))problem="Use a valid date in YYYY-MM-DD format.";
        ranges.push_back({std::move(name),std::move(op),std::move(value)});
    };
    auto bounds=[&](const string& name,const string& from,const string& to) {
        auto a=trim(from),b=trim(to);
        range(name,">=",a);range(name,"<=",b);
        if(!a.empty() && !b.empty() && problem.empty() && (name=="words"?fieldNumber(a)>fieldNumber(b):a>b))
            problem="The lower bound must come before or equal the upper bound.";
    };
    bounds("created",spec.createdFrom,spec.createdTo);
    bounds("modified",spec.modifiedFrom,spec.modifiedTo);
    bounds("words",spec.minWords,spec.maxWords);
    if(!trim(spec.missing).empty())missing.push_back(key(spec.missing));
    const string target=key(spec.text);
    string_view rest=target;
    while(!rest.empty()) {
        auto start=rest.find_first_not_of(" \t");
        if(start==rest.npos) break;
        rest.remove_prefix(start);
        auto token=rest;
        auto name=readTerm(token,": \t");
        bool column=columns.contains(name);
        if(token.starts_with(':') && (column || name=="created" || name=="modified" ||
            name=="words" || name=="length" || name=="missing")) {
            token.remove_prefix(1);
            string op;
            if(token.starts_with('>') || token.starts_with('<')) {
                op=token.substr(0,token.size()>1 && token[1]=='='?2:1);
                token.remove_prefix(op.size());
            }
            auto value=readTerm(token," \t");
            if(column) {
                auto& filter=fields[name];
                if(!op.empty())filter.bounds.push_back({op,fieldNumber(value)});
                else if(!value.empty())filter.values.push_back(std::move(value));
            } else if(name=="missing") {
                if(!value.empty())missing.push_back(value);
                else problem="Enter a field name after missing:.";
            } else range(name=="length"?"words":name,op,value);
            rest=token;
        } else {
            // Unknown prefixes, including URLs, are plain search terms.
            auto term=readTerm(rest," \t");
            if(term.starts_with('#')) term.erase(0,1);
            if(!term.empty())terms.push_back(std::move(term));
        }
    }
}
bool SearchQuery::FieldFilter::matches(string_view stored) const {
    if(values.empty() && bounds.empty())return true; // Field presence only.
    auto whole=key(stored);
    Strings parts;
    if(whole.find(',')!=string::npos)parts=fieldValues(whole);
    // Preserve whole-field searches. Repeated terms may match different items.
    for(auto& value:values)
        if(value!=whole && std::find(parts.begin(),parts.end(),value)==parts.end())return false;
    if(bounds.empty())return true;
    // A single number must satisfy the complete range, even in a list of years.
    auto inRange=[&](const string& item) {
        auto n=fieldNumber(item);
        return n && std::all_of(bounds.begin(),bounds.end(),[&](const Bound& b) {
            return b.limit && compare(*n,*b.limit,b.op);
        });
    };
    return inRange(whole) || std::any_of(parts.begin(),parts.end(),inRange);
}

bool SearchQuery::matches(const Page& p,const SearchInfo* info) const {
    if(p.deleted || !problem.empty())return false;
    auto field=[&](const string& name) {
        return std::find_if(p.fields.begin(),p.fields.end(),[&](auto& pair){return key(pair.first)==name;});
    };
    for(auto& name:missing) {
        auto it=field(name);
        if(it!=p.fields.end() && !trim(it->second).empty())return false;
    }
    for(auto& [name,filter]:fields) {
        auto it=field(name);
        if(it==p.fields.end() || !filter.matches(it->second))return false;
    }
    if(ranges.empty())return true;
    std::optional<SearchInfo> computed;
    if(!info)info=&computed.emplace(p);
    for(auto& f:ranges) {
        if(f.name=="words") {
            if(!compare(double(info->words),*fieldNumber(f.value),f.op))return false;
        } else {
            auto& day=f.name=="created"?info->created:info->modified;
            if(day.empty() || !compare(day,f.value,f.op))return false;
        }
    }
    return true;
}

string pageSearchText(const Page& p) {
    return key(p.title+" "+join(p.aliases," ")+" "+join(p.tags," ")+" "+fieldText(p.fields)+" "+p.body);
}

SearchInfo::SearchInfo(const Page& p):created(localDay(p.created)),modified(localDay(p.updated)) {
    // Count visible words in the body, without counting a hidden link target.
    auto visible=wide(syntax::excerpt(p.body));
    bool word=false;
    for(auto ch:visible) {
        if((ch>=L'0' && ch<=L'9') || (ch>=L'A' && ch<=L'Z') || (ch>=L'a' && ch<=L'z') ||
           (ch>=128 && IsCharAlphaNumericW(ch))) {
            if(!word)++words;
            word=true;
        } else if(ch!=L'\'' && ch!=L'’')word=false;
    }
}

} // namespace wiki
