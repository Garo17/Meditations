// Included by app.cpp in namespace wiki. Build the readable line once, even
// when a single imported paragraph contains hundreds of links.
namespace {
struct ContextLine {
    string text;
    vector<syntax::Span> parts;

    void read(string_view line,string_view embed={}) {
        text.clear();parts.clear();
        if(auto level=syntax::bulletDepth(line))line.remove_prefix(level+1);
        if(line.starts_with('>')) line.remove_prefix(1);
        auto add=[&](syntax::Span part,unsigned) {
            parts.push_back(part);
            text+=part.text;
        };
        if(!embed.empty())add(syntax::nextSpan(line,embed),0);
        else syntax::formatted(line,add);
    }

    // Keep the sentence containing the match. Bound the work on very long
    // lines and never split a UTF-8 character at an ellipsis.
    string context(size_t pos,size_t len,std::pair<size_t,size_t>* label=nullptr) const {
        auto stop=[&](size_t i) {
            return i && (text[i-1]=='.' || text[i-1]=='?' || text[i-1]=='!') &&
                (i==text.size() || text[i]==' ' || text[i]=='\t');
        };
        size_t first=pos,last=pos+len;
        while(first && pos-first<54 && !stop(first)) --first;
        bool before=first && !stop(first);
        if(before) while(first<pos && ((unsigned char)text[first]&192)==128) ++first;
        size_t limit=first+210;
        last=std::min(last,limit);
        while(last<text.size() && last<limit && !stop(last)) ++last;
        bool after=last<text.size() && !stop(last);
        if(after) while(last>pos && ((unsigned char)text[last]&192)==128) --last;
        auto excerpt=syntax::strip(string_view(text).substr(first,last-first));
        if(label && !excerpt.empty()) {
            // Two references can share a sentence, even the same display
            // text. Map this occurrence before stripping the markup.
            auto at=[&](size_t offset) {
                auto start=size_t(excerpt.data()-text.data());
                auto part=excerpt.substr(0,std::clamp(offset,start,start+excerpt.size())-start);
                return (before?string_view("…").size():0)+part.size();
            };
            *label={at(pos),at(pos+len)};
        }
        string result(excerpt);
        std::replace(result.begin(),result.end(),'\t',' ');
        if(before) result.insert(0,"…");
        if(after) result+="…";
        return result;
    }
};

template<class Visit>
void eachLinkContext(string_view body,Visit visit) {
    syntax::Lines lines{body};
    ContextLine line;
    while(lines.next()) {
        if(lines.code || (lines.embed.empty() && lines.text.find('[')==string_view::npos)) continue;
        line.read(lines.text,lines.embed);
        size_t pos=0;
        for(auto& part:line.parts) {
            if(part.kind==syntax::Span::PageLink)
                visit(part.target,line,pos,part.text.size(),size_t(part.text.data()-body.data()));
            pos+=part.text.size();
        }
    }
}

bool wordCharacter(wchar_t ch) {
    WORD type=0;
    if(ch==L'_' || (GetStringTypeW(CT_CTYPE1,&ch,1,&type) && (type&(C1_ALPHA|C1_DIGIT)))) return true;
    return GetStringTypeW(CT_CTYPE3,&ch,1,&type) && (type&C3_NONSPACING);
}

// The search index is folded UTF-8. Do the final comparison on the original
// text so a case change that alters byte length cannot move the excerpt.
struct MentionName {string folded;wstring original;};
bool mentionIn(const ContextLine& line,const vector<MentionName>& names,string_view body,App::Backlink& result) {
    size_t offset=0;
    for(auto& part:line.parts) {
        size_t base=offset;
        offset+=part.text.size();
        if(part.kind!=syntax::Span::Text || part.text.starts_with('[')) continue;
        auto source=wide(part.text);
        std::wstring_view s=source;
        for(auto& name:names) {
            auto n=name.original.size();
            for(size_t start=0;start+n<=s.size();) {
                int match=FindStringOrdinal(FIND_FROMSTART,s.data()+start,(int)(s.size()-start),
                    name.original.data(),(int)n,TRUE);
                if(match<0) break;
                size_t pos=start+match;
                start=pos+1;
                if((pos && wordCharacter(s[pos-1])) || (pos+n<s.size() && wordCharacter(s[pos+n]))) continue;
                auto word=s.find_last_of(L" \t",pos);
                auto prefix=s.substr(word==s.npos?0:word+1,pos+n-(word==s.npos?0:word+1));
                if(prefix.find(L"://")!=s.npos || prefix.find(L"www.")!=s.npos) continue;
                auto delta=utf8(s.substr(0,pos)).size();
                result.offset=size_t(part.text.data()-body.data())+delta;
                result.context=line.context(base+delta,utf8(s.substr(pos,n)).size());
                return true;
            }
        }
    }
    return false;
}
}

void App::findMentions(const Page& target) {
    mentions.clear();mentionsPage=target.id;
    vector<MentionName> names;
    auto include=[&](const string& title) {
        auto page=resolve(title);
        if(page && page->id==target.id && !key(title).empty()) names.push_back({key(title),wide(trim(title))});
    };
    include(target.title);
    for(auto& alias:target.aliases) include(alias);
    ContextLine line;
    for(size_t i=0;i<pages.size();++i) {
        const auto& page=pages[i];
        if(page.deleted || page.id==target.id) continue;
        // Only parse possible matches once the mention count comes into view.
        if(std::none_of(names.begin(),names.end(),[&](const auto& name){
            return searchIndex[i].find(name.folded)!=string::npos;
        })) continue;
        syntax::Lines lines{page.body};
        while(lines.next()) {
            if(lines.code || lines.text.empty()) continue;
            line.read(lines.text,lines.embed);
            Backlink match{currentWiki};
            if(mentionIn(line,names,page.body,match)) {
                match.page=page.id;match.title=page.title;
                mentions.push_back(std::move(match));
                break;
            }
        }
    }
}
