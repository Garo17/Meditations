#include "maintenance.h"
#include "markup.h"
#include <algorithm>
#include <stop_token>
#include <unordered_map>

namespace wiki::maintenance {
namespace {
bool oneOf(string_view s,std::initializer_list<string_view> choices) {
    return std::find(choices.begin(),choices.end(),s)!=choices.end();
}
bool digit(char c) {return c>='0' && c<='9';}

struct Tag {
    string name;
    wstring spelling;
    size_t page=0,count=0;
};
string tagProblem(string_view tag) {
    if(tag.find("[[")!=tag.npos || tag.find("]]")!=tag.npos)
        return "Wiki link brackets in a tag";
    if(tag.find_first_of("\n\r\t")!=tag.npos) return "Line break or tab in a tag";
    if(tag.starts_with(':') || tag.ends_with(':') || tag.find("::")!=tag.npos ||
       tag.find(": :")!=tag.npos) return "Empty part of a tag name";
    if(tag.starts_with("##") || tag.find("  ")!=tag.npos) return "Repeated prefix or spacing";
    int square=0,round=0;
    for(char c:tag) {
        if(c=='[') ++square;
        if(c==']') --square;
        if(c=='(') ++round;
        if(c==')') --round;
        if(square<0 || round<0) break;
    }
    if(square || round) return "Unmatched bracket in a tag";
    return {};
}

// A shared deletion key limits the candidates. Verify the actual edit and
// avoid suggesting, for example, that 1997 is a typo for 1998.
bool closeSpelling(std::wstring_view a,std::wstring_view b) {
    if(a.size()>b.size()) std::swap(a,b);
    if(b.size()>a.size()+1) return false;
    size_t i=0;
    while(i<a.size() && a[i]==b[i]) ++i;
    if(i==b.size()) return true;
    auto letter=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=128 && (c<0xd800 || c>0xdfff));};
    if(!letter(b[i])) return false;
    if(a.size()<b.size()) return a.substr(i)==b.substr(i+1);
    if(!letter(a[i])) return false;
    if(a.substr(i+1)==b.substr(i+1)) return true;
    return i+1<b.size() && a[i]==b[i+1] && a[i+1]==b[i] && a.substr(i+2)==b.substr(i+2);
}

void checkTags(std::map<string,Tag>& tags,vector<Finding>& out,std::stop_token stop) {
    vector<const Tag*> order;
    for(auto& [folded,t]:tags) {
        if(stop.stop_requested()) return;
        if(auto reason=tagProblem(t.name);!reason.empty()) {
            out.push_back({Check::Tags,t.page,string::npos,reason,"“"+t.name+"”"});
            continue;
        }
        // Keep the namespace separator. Compare minor style variations
        // independently of case and the choice of spaces, dashes or underscores.
        if(folded.size()>144) continue;
        t.spelling=wide(folded);
        std::erase_if(t.spelling,[](wchar_t c){return c==' ' || c=='-' || c=='_';});
        if(t.spelling.size()>=4 && t.spelling.size()<=48) order.push_back(&t);
    }
    std::stable_sort(order.begin(),order.end(),[](auto a,auto b){return a->count>b->count;});
    std::unordered_map<wstring,const Tag*> signatures;
    auto describe=[](const Tag& tag) {
        return "“"+tag.name+"”  ·  "+std::to_string(tag.count)+(tag.count==1?" page":" pages");
    };
    for(auto t:order) {
        if(stop.stop_requested()) return;
        auto& name=t->spelling;
        const Tag* match=nullptr;
        auto consider=[&](wstring signature) {
            auto [it,added]=signatures.try_emplace(std::move(signature),t);
            auto other=it->second;
            if(added || t==other || !closeSpelling(name,other->spelling)) return;
            if(!match || name==other->spelling || (name!=match->spelling && other->count>match->count)) match=other;
        };
        consider(name);
        auto leaf=name.substr(name.rfind(':')+1);
        if(leaf.size()>=4 && name.size()>=5 && std::none_of(leaf.begin(),leaf.end(),
                [](wchar_t c){return c>=L'0' && c<=L'9';})) {
            for(size_t i=0;i<name.size();++i)
                if(name[i]!=':') consider(name.substr(0,i)+name.substr(i+1));
        }
        if(!match) continue;
        auto label=name==match->spelling?"Different spellings of a tag":"Possible tag typo";
        auto a=key(t->name),b=key(match->name);
        out.push_back({Check::Tags,t->page,match->page,label,describe(*t),describe(*match),
            string::npos,string::npos,std::min(a,b)+"\n"+std::max(a,b)});
    }
}

struct Claim {
    size_t page;
    size_t offset;
    string value,text;
};

// Keep a single example per statement and flag a disagreement once. This
// avoids both pairwise comparison and floods of repeated historical variants.
struct Claims {
    vector<Finding>& out;
    std::unordered_map<string,Claim> first;
    std::unordered_map<string,size_t> dated;
    void compare(const string& subject,const string& value,size_t page,size_t offset,
                 string_view text,string_view reason) {
        auto [it,added]=first.try_emplace(subject,Claim{page,offset,value,string(text)});
        auto& old=it->second;
        if(added || old.value.empty() || value==old.value) return;
        out.push_back({Check::Conflicts,old.page,page,string(reason),old.text,string(text),
            old.offset,offset,subject+"\n"+std::min(old.value,value)+"\n"+std::max(old.value,value)});
        old.value.clear();
    }
};

bool fourDigits(string_view s) {
    return s.size()==4 && std::all_of(s.begin(),s.end(),digit) && s.front()!='0';
}
string yearOf(string_view s) {
    if(fourDigits(s)) return string(s);
    if(s.size()>=9 && fourDigits(s.substr(0,4)) && fourDigits(s.substr(s.size()-4))) return {};
    if(s.size()>=7 && (s[4]=='-' || s[4]=='/') && fourDigits(s.substr(0,4))) return string(s.substr(0,4));
    if(s.size()>=7 && (s[s.size()-5]==' ' || s[s.size()-5]=='/' || s[s.size()-5]=='-') &&
       fourDigits(s.substr(s.size()-4))) return string(s.substr(s.size()-4));
    return {};
}
// Catalogue links often have the form “[[Game|Game series]] (1993)”.
// Only compare them to a single dated title. Remakes are ambiguous.
string_view titleYear(string_view title) {
    if(title.size()<=6 || !title.ends_with(')') || title[title.size()-6]!='(') return {};
    auto yr=title.substr(title.size()-5,4);
    return fourDigits(yr)?yr:string_view{};
}
void catalogueYear(string_view line,const vector<Page>& pages,size_t i,Claims& claims) {
    auto part=syntax::nextSpan(line);
    if(part.kind!=syntax::Span::PageLink) return;
    line=syntax::strip(line);
    if(line.size()<6 || line.front()!='(' || line[5]!=')' || !fourDigits(line.substr(1,4))) return;
    auto name=key(part.text),target=key(part.target);
    auto it=claims.dated.find(name);
    if(it==claims.dated.end() || it->second==string::npos || it->second==i) return;
    auto& entry=pages[it->second];
    if(target!=name && target!=name+" series" && target!=key(entry.title)) return;
    if(auto year=string(line.substr(1,4));year!=titleYear(entry.title)) {
        claims.out.push_back({Check::Conflicts,it->second,i,"Different years for this title",
            entry.title,string(part.text)+" ("+year+")",string::npos,
            size_t(part.text.data()-pages[i].body.data())});
        it->second=string::npos;
    }
}
bool releaseField(string_view label) {
    return oneOf(label,{"year","released","published","release year","release date",
                        "first released","year released","year of release","publication year"});
}
void metadata(const Page& p,size_t i,const string& scope,Claims& claims) {
    auto record=[&](string_view date,const string& text) {
        auto yr=yearOf(date);
        if(!yr.empty()) claims.compare(scope+"year",yr,i,string::npos,text,"Different years for this page");
    };
    if(auto yr=titleYear(p.title);!yr.empty()) record(yr,"Title  ·  "+p.title);
    for(const auto& tag:p.tags) {
        auto colon=tag.rfind(':');
        if(colon!=string::npos && fourDigits(syntax::strip(string_view(tag).substr(colon+1))) && oneOf(key(tag.substr(0,colon)),
           {"year","gaming","games","film","movie","movies","anime","music","television","books","literature"}))
            record(syntax::strip(string_view(tag).substr(colon+1)),"Tag  ·  "+tag);
    }
    for(const auto& [name,value]:p.fields) {
        string label=key(name);
        string desc="Field  ·  "+name+" = "+value;
        if(releaseField(label)) record(value,desc);
        else if(!value.empty() && value.size()<=100)
            claims.compare(scope+label,key(value),i,string::npos,desc,"Different values for "+name);
    }
}

// Compare narrow fact patterns, never the general similarity of two opinions.
// Skip generic pronouns. Labels such as "Population" only describe the
// current page, while a named subject can span pages.
void statement(string_view text,size_t i,size_t offset,const string& scope,bool lead,Claims& claims) {
    if(text.empty() || text.size()>300 || text.find('[')!=text.npos || text.find("://")!=text.npos) return;
    auto s=key(text);
    if(s.ends_with('.')) s.pop_back();
    if(s.size()<4 || s.ends_with('?') || s.ends_with('!')) return;
    if(auto colon=s.find(':');colon!=string::npos && colon<28) {
        if(!lead) return;
        string label=trim(string_view(s).substr(0,colon));
        auto value=trim(string_view(s).substr(colon+1));
        if(value.empty() || value.size()>100) return;
        if(releaseField(label)) {
            auto yr=yearOf(value);
            if(!yr.empty()) claims.compare(scope+"year",yr,i,offset,text,"Different years for this page");
        } else if(oneOf(label,{"born","died","founded","capital","population","date of birth",
                              "date of death","age","height","weight","status","birthplace","species"})) {
            claims.compare(scope+label,value,i,offset,text,"Different values for "+label);
        }
        return;
    }
    size_t verb=s.npos;
    string_view predicate;
    for(string_view p:{" is "," was "," are "," were "," has "," had "," have "," can "," does ",
                       " contains "," became "," opened "," died "," lives "," borders "," released "}) {
        auto at=s.find(p);
        if(at<verb) {verb=at;predicate=p;}
    }
    if(verb==s.npos || verb<2 || verb>95 || verb+predicate.size()==s.size()) return;
    auto subject=string_view(s).substr(0,verb);
    auto first=subject.substr(0,subject.find(' '));
    if(oneOf(first,{"it","he","she","they","there","this","that","these","those","you","we","my",
                    "its","his","her","their","some","one","what","which","when","why","if"})) return;
    if(oneOf(first,{"a","an","the"}) && subject.find_first_of(" ",first.size()+1)==subject.npos) return;
    auto value=s.substr(verb+predicate.size());
    if(value.starts_with("never ") || value.starts_with("probably ")) return;
    const bool negative=value.starts_with("not ");
    if(negative) value.erase(0,4);
    if(value.empty() || value.starts_with("only ")) return;
    auto stem=s.substr(0,verb+predicate.size());
    auto title=string_view(scope).substr(1,scope.size()-2);
    if(!titleYear(title).empty()) title=syntax::strip(title.substr(0,title.size()-6));
    if(lead && !negative && subject==title &&
       (predicate==" released " || value.starts_with("released in "))) {
        auto year=yearOf(value);
        if(!year.empty()) claims.compare(scope+"year",year,i,offset,text,"Different years for this page");
    }
    if(!negative && (predicate==" is " || predicate==" was ") &&
       (subject.starts_with("the capital of ") || subject.ends_with("'s capital") ||
       subject.starts_with("the birthplace of ") || subject.starts_with("the founder of ") ||
       subject.starts_with("the ruler of ") || subject.starts_with("the population of ") ||
       subject.ends_with("'s population") || value=="alive" || value=="dead")) {
        // Opposite life states should not conflict with other predicates about the same subject.
        bool life=value=="alive" || value=="dead";
        claims.compare((life?"life ":"fact ")+stem,value,i,offset,text,
                       life?"Different life states":"Different values for the same subject");
        return;
    }
    // Preserve the entire sentence structure around one numeric value.
    // A title or edition number in the subject is part of that structure.
    auto number=value.find_first_of("0123456789");
    if(!negative && number!=value.npos && (!number || value[number-1]==' ')) {
        size_t end=number+1;
        while(end<value.size() && (digit(value[end]) ||
             ((value[end]==',' || value[end]=='.') && end+1<value.size() && digit(value[end+1])))) ++end;
        if((end==value.size() || value[end]==' ') && value.find_first_of("0123456789",end)==value.npos) {
            auto amount=value.substr(number,end-number);
            std::erase(amount,',');
            claims.compare("number "+stem+value.substr(0,number)+"#"+value.substr(end),amount,
                           i,offset,text,"Different numbers in the same statement");
            return;
        }
    }
    if(oneOf(predicate,{" is "," was "," are "," were "," has "," had "," have "," can "," does "}))
        claims.compare("polarity "+stem+value,negative?"negative":"positive",i,offset,text,
                       "The same statement is affirmed and denied");
}

void prose(const vector<Page>& pages,size_t i,const string& scope,Claims& claims,std::stop_token stop) {
    auto& page=pages[i];
    syntax::Lines lines{page.body};
    bool lead=true;
    while(lines.next()) {
        if(stop.stop_requested()) return;
        if(lines.code || lines.quote || lines.text.empty()) continue;
        if(lines.heading) {
            lead=oneOf(key(lines.text),{"overview","summary","profile","details","facts","information"});
            continue;
        }
        auto line=lines.text;
        if(line.starts_with('>') || line.find('`')!=line.npos) continue;
        if(line.starts_with("* ") || line.starts_with("- ") || line.starts_with("+ ")) line.remove_prefix(2);
        if(line.starts_with('[') && !claims.dated.empty()) catalogueYear(line,pages,i,claims);
        while(!line.empty()) {
            // Only punctuation followed by whitespace ends a sentence.
            size_t end=0;
            while((end=line.find_first_of(".?!",end))!=line.npos) {
                ++end;
                if(end==line.size() || line[end]==' ' || line[end]=='\t') break;
            }
            auto raw=syntax::strip(line.substr(0,end));
            if(raw.size()>=4 && raw.size()<=400) {
                auto start=raw.find_first_not_of("*[ \t");
                if(start!=raw.npos)
                    statement(syntax::headingName(raw),i,size_t(raw.data()-page.body.data())+start,scope,lead,claims);
            }
            if(end==line.npos) break;
            line.remove_prefix(end);
            if(stop.stop_requested()) return;
        }
    }
}
} // namespace

void warnings(const vector<Page>& pages,vector<Finding>& out,std::stop_token stop) {
    std::map<string,Tag> tags;
    Claims claims{out};
    for(size_t i=0;i<pages.size();++i) {
        if(stop.stop_requested()) return;
        const auto& p=pages[i];
        if(p.deleted || titleYear(p.title).empty()) continue;
        auto [it,added]=claims.dated.emplace(key(string_view(p.title).substr(0,p.title.size()-6)),i);
        if(!added) it->second=string::npos;
    }
    for(size_t i=0;i<pages.size();++i) {
        if(stop.stop_requested()) return;
        const auto& page=pages[i];
        if(page.deleted) continue;
        for(const auto& name:page.tags) {
            auto& t=tags[key(name)];
            if(!t.count || page.id<pages[t.page].id) {t.name=name;t.page=i;}
            ++t.count;
        }
        string scope=":"+key(page.title)+":";
        metadata(page,i,scope,claims);
        prose(pages,i,scope,claims,stop);
    }
    checkTags(tags,out,stop);
}
} // namespace wiki::maintenance
