#pragma once
#include "wiki.h"

// Views into the original page. Rendering, list excerpts and backlinks must
// agree on what is markup without rewriting any saved or imported source.
namespace wiki::syntax {
inline string_view strip(string_view s) {
    auto first=s.find_first_not_of(" \t\r");
    if(first==s.npos) return {};
    return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}

inline size_t protocol(string_view url) {
    if(url.empty())return 0;
    auto begins=[&](string_view prefix) {
        if(url.size()<prefix.size())return false;
        for(size_t i=0;i<prefix.size();++i) {
            char c=url[i];
            if(c>='A' && c<='Z')c+='a'-'A';
            if(c!=prefix[i])return false;
        }
        return true;
    };
    if(url[0]=='h' || url[0]=='H')return begins("https://")?8:begins("http://")?7:0;
    return (url[0]=='f' || url[0]=='F') && begins("ftp://")?6:0;
}
inline bool web(string_view url) {return protocol(url)!=0;}

// A period after a sentence and the outer parentheses around a URL belong
// to the prose. Keep paired parentheses in paths and brackets in IPv6 hosts.
inline size_t addressLength(string_view s) {
    size_t prefix=protocol(s);
    if(!prefix)return 0;
    int round=0,square=0;
    size_t n=prefix;
    for(;n<s.size();++n) {
        char c=s[n];
        if((unsigned char)c<=' ' || c=='<' || c=='>' || c=='"' || c=='`' || c=='|')break;
        if(c=='(')++round;
        if(c==')' && --round<0)break;
        if(c=='[') {
            if(s.substr(n).starts_with("[["))break;
            ++square;
        }
        if(c==']' && --square<0)break;
    }
    while(n>prefix && string_view(".,;:!?'").find(s[n-1])!=s.npos)--n;
    return n>prefix?n:0;
}

// Only a whole, ordinary line embeds a page. Leave literal inline braces,
// fenced examples and TiddlyWiki expressions with parameters alone.
inline string_view embedding(string_view line) {
    if(!line.starts_with("{{") || !line.ends_with("}}"))return {};
    auto name=strip(line.substr(2,line.size()-4));
    if(web(name) || name.find_first_of("{}[]|\r\n")!=name.npos)return {};
    return name;
}

// Each alternative begins with a tag or a required field. Within a group all
// conditions must hold. Only tag arguments participate in title renames.
struct Toc {
    enum Mode {Tree,Flat,Expanded};
    enum Sort {Title,Created,Modified};
    struct Filter {
        string_view argument;
        string tag;
        bool exclude=false;
        string field,value;
        bool matches(const Page& page) const {
            if(field.empty())return has(page.tags,tag)!=exclude;
            for(const auto& [name,stored]:page.fields)
                if(key(name)==field)return has(fieldValues(stored),value)!=exclude;
            return exclude;
        }
    };
    struct Group {
        string_view argument;
        string tag;
        vector<Filter> filters;
    };
    string_view source;
    string heading;
    vector<Group> groups{Group{}};
    Mode mode=Tree;
    Sort sort=Title;
    bool count=false,reverse=false;
};
inline string tocArgument(string_view tag,bool quoted=false) {
    if(!quoted && tag.find_first_of(" \t\"<>")==tag.npos)return string(tag);
    string result="\"";
    for(char ch:tag) {
        if(ch=='"')result+='"';
        result+=ch;
    }
    return result+'"';
}
inline std::optional<Toc> contentsBlock(string_view line) {
    if(!line.starts_with("<<toc") || !line.ends_with(">>"))return {};
    auto args=line.substr(5,line.size()-7);
    if(!args.empty() && args.front()!=' ' && args.front()!='\t')return {};
    args=strip(args);
    Toc toc{line};
    if(args.empty())return toc;
    // Quoted tags and headings use doubled quotes as in the tags field.
    auto quoted=[&](string& value) {
        if(!args.starts_with('"'))return false;
        size_t i=1;
        for(;i<args.size();++i) {
            if(args[i]=='"') {
                if(i+1==args.size() || args[i+1]!='"')break;
                ++i;
            }
            value+=args[i];
        }
        if(i==args.size() || strip(value).empty())return false;
        args.remove_prefix(i+1);
        return true;
    };
    auto field=[&](bool exclude) {
        args.remove_prefix(exclude?14:6); // exclude-field= or field=
        string pair;
        if(!quoted(pair))return false;
        auto sep=pair.find('=');
        if(sep==string::npos)return false;
        auto name=key(pair.substr(0,sep)),value=trim(pair.substr(sep+1));
        if(name.empty() || value.empty())return false;
        toc.groups.back().filters.push_back({{},{},exclude,std::move(name),std::move(value)});
        return true;
    };
    auto beginGroup=[&]() {
        if(args.empty())return false;
        auto& group=toc.groups.back();
        if(args.starts_with("field="))return field(false);
        if(args.front()=='"') {
            auto start=args;
            if(!quoted(group.tag))return false;
            group.argument=start.substr(0,start.size()-args.size());
        } else {
            // After "or", quote tag names so an option cannot become a tag.
            if(toc.groups.size()!=1 || args.starts_with("exclude-field="))return false;
            group.argument=args.substr(0,args.find_first_of(" \t"));
            if(group.argument.find_first_of("\"<>")!=args.npos)return false;
            group.tag=group.argument;
            args.remove_prefix(group.argument.size());
        }
        return true;
    };
    if(!beginGroup())return {};
    while(!args.empty()) {
        if(args.front()!=' ' && args.front()!='\t')return {};
        args=strip(args);
        if(args.starts_with("or ") || args.starts_with("or\t")) {
            args=strip(args.substr(2));
            toc.groups.emplace_back();
            if(!beginGroup())return {};
            continue;
        }
        if(args.starts_with("field=") || args.starts_with("exclude-field=")) {
            if(!field(args.starts_with("exclude-field=")))return {};
            continue;
        }
        if(args.starts_with("heading=")) {
            args.remove_prefix(8);
            if(!toc.heading.empty() || !quoted(toc.heading))return {};
            continue;
        }
        if(args.starts_with("also=") || args.starts_with("exclude=")) {
            bool exclude=args.starts_with("exclude=");
            args.remove_prefix(exclude?8:5);
            auto start=args;
            string tag;
            if(!quoted(tag))return {};
            toc.groups.back().filters.push_back({start.substr(0,start.size()-args.size()),std::move(tag),exclude});
            continue;
        }
        auto option=args.substr(0,args.find_first_of(" \t"));
        args.remove_prefix(option.size());
        if(option=="flat" && toc.mode==Toc::Tree)toc.mode=Toc::Flat;
        else if(option=="expanded" && toc.mode==Toc::Tree)toc.mode=Toc::Expanded;
        else if(option=="count" && !toc.count)toc.count=true;
        else if(option=="reverse" && !toc.reverse)toc.reverse=true;
        else if(option=="sort=created" && toc.sort==Toc::Title)toc.sort=Toc::Created;
        else if(option=="sort=modified" && toc.sort==Toc::Title)toc.sort=Toc::Modified;
        else return {};
    }
    return toc;
}

struct Lines {
    string_view rest,text;
    bool code=false;
    int heading=0;
    string_view embed;
    bool hard=false;
    std::optional<Toc> toc;
    enum Quote {None,Opening,Passage,Closing} quote=None;
    bool quoted=false;

    static bool closesQuote(string_view tail) {
        bool fence=false;
        while(!tail.empty()) {
            auto end=tail.find('\n');
            auto line=strip(tail.substr(0,end));
            if(line.starts_with("```"))fence=!fence;
            if(!fence && line.starts_with("<<<"))return true;
            tail.remove_prefix(end==tail.npos?tail.size():end+1);
        }
        return false;
    }

    // Do not hide an unfinished opening delimiter while it is being typed.
    static bool closesBreaks(string_view tail) {
        bool fence=false;
        while(!tail.empty()) {
            auto end=tail.find('\n');
            auto line=strip(tail.substr(0,end));
            if(line.starts_with("```"))fence=!fence;
            if(!fence && line.starts_with("\"\"\""))return line=="\"\"\"";
            tail.remove_prefix(end==tail.npos?tail.size():end+1);
        }
        return false;
    }

    bool next() {
        while(!rest.empty()) {
            auto end=rest.find('\n');
            text=rest.substr(0,end);
            rest.remove_prefix(end==rest.npos?rest.size():end+1);
            if(text.ends_with('\r')) text.remove_suffix(1);
            auto s=strip(text);
            if(s.starts_with("```")) {code=!code;continue;}
            heading=0;
            embed={};
            toc.reset();
            quote=quoted?Passage:None;
            if(code) return true;
            if(!hard && s.starts_with("<<<") && (quoted || closesQuote(rest))) {
                quote=quoted?Closing:Opening;
                quoted=!quoted;
                text=strip(s.substr(3));
                return true;
            }
            if(quoted) {text=s;return true;}
            if(hard && s=="\"\"\"") {hard=false;continue;}
            if(!hard && s.starts_with("\"\"\"") && closesBreaks(rest)) {
                hard=true;
                if(s.size()==3)continue;
                text=s.substr(3);
            }
            if(hard)return true;
            text=s;
            // A tag is not prose, a link or a note. Only block-aware readers
            // consume this line, including tags that contain wiki delimiters.
            if(s.starts_with("<<") && (toc=contentsBlock(s))) {text={};return true;}
            embed=embedding(s);
            if(!s.starts_with('!') && !s.starts_with('#')) return true;
            auto level=s.find_first_not_of(s.front());
            if(level>6 || (s.front()=='#' && s[level]!=' ' && s[level]!='\t')) return true;
            // An image at the start of a line is not a wiki heading.
            if(s.starts_with("![")) {
                auto close=s.find_first_of("[]",2);
                if(close!=s.npos && s.substr(close).starts_with("](")) return true;
            }
            heading=(int)level;
            text=strip(s.substr(level));
            return true;
        }
        return false;
    }
};

struct Span {
    enum Kind {Text,Code,PageLink,WebLink,Note,Break} kind;
    string_view text,target;
};

// Resolve literal titles and aliases before interpreting # as a section.
// Choose the longest known title so C##Syntax links to Syntax on C#.
template<class Exists>
std::pair<string_view,string_view> splitSection(string_view title,Exists exists) {
    auto hash=title.find('#');
    if(hash==title.npos || hash+1==title.size() || exists(title))return {title,{}};
    for(auto last=title.rfind('#');last>hash;last=title.rfind('#',last-1))
        if(exists(strip(title.substr(0,last)))) {hash=last;break;}
    return {strip(title.substr(0,hash)),strip(title.substr(hash+1))};
}

// Consume one part of a single line. On incomplete input keep the delimiters
// visible and leave any later link on the same line available to the parser.
inline Span nextSpan(string_view& rest,string_view embed={}) {
    if(!embed.empty()) {
        rest={};
        return {Span::PageLink,embed,embed};
    }
    auto s=rest;
    auto take=[&](size_t count,Span::Kind kind=Span::Text,string_view text={},string_view target={}) {
        rest.remove_prefix(count);
        return Span{kind,kind==Span::Text?s.substr(0,count):text,target};
    };
    if(s.front()=='`') {
        auto end=s.find('`',1);
        if(end!=s.npos) return take(end+1,Span::Code,s.substr(1,end-1));
    }
    if(s.front()!='[') {
        for(size_t i=0;i<s.size();++i) {
            char c=s[i];
            if(i && (c=='[' || c=='`'))return take(i);
            if(c=='<') {
                auto t=s.substr(i);
                size_t n=t.starts_with("<br>")?4:t.starts_with("<br/>")?5:t.starts_with("<br />")?6:0;
                if(n)return i?take(i):take(n,Span::Break," ");
            }
            if(c!='h' && c!='H' && c!='f' && c!='F')continue;
            if(i && ((s[i-1]>='a' && s[i-1]<='z') || (s[i-1]>='A' && s[i-1]<='Z') ||
                     (s[i-1]>='0' && s[i-1]<='9') || s[i-1]=='_'))continue;
            if(auto n=addressLength(s.substr(i))) {
                if(i)return take(i);
                return take(n,Span::WebLink,s.substr(0,n),s.substr(0,n));
            }
        }
        return take(s.size());
    }
    const bool doubled=s.starts_with("[[");
    const size_t open=doubled?2:1;
    auto end=s.find_first_of("[]",open);
    if(end==s.npos || s[end]=='[') return take(open);
    if(doubled && !s.substr(end).starts_with("]]")) return take(end+1);
    auto content=strip(s.substr(open,end-open));
    auto length=end+open;
    if(!doubled && s.substr(length).starts_with('(')) {
        auto close=length+1;
        int depth=0;
        for(;close<s.size();++close) {
            if(s[close]=='(')++depth;
            if(s[close]==')') {
                if(!depth)break;
                --depth;
            }
            if(s[close]=='[' && !web(strip(s.substr(length+1))))break;
        }
        if(close==s.size())return take(length);
        if(s[close]=='[') return take(length);
        auto url=strip(s.substr(length+1,close-length-1));
        if(content.empty() || !web(url)) return take(close+1);
        return take(close+1,Span::WebLink,content,url);
    }
    // Keep [[@title]] available for a literal page name. A citation may
    // include a page locator, e.g. [@smith, p. 8].
    if(!doubled && (content.starts_with('^') || content.starts_with('@'))) {
        auto name=strip(content.substr(0,content.find(',')));
        if(name.size()>1 && name.find_first_of(" \t|") == name.npos)
            return take(length,Span::Note,s.substr(0,length),name);
    }
    auto pipe=content.find('|');
    auto label=strip(content.substr(0,pipe));
    auto target=pipe==content.npos?label:strip(content.substr(pipe+1));
    if(label.empty() || target.empty()) return take(length);
    return take(length,web(target)?Span::WebLink:Span::PageLink,label,target);
}

inline std::optional<Span> definition(string_view line) {
    if(!line.starts_with("[^") && !line.starts_with("[@"))return {};
    auto marker=nextSpan(line);
    if(marker.kind!=Span::Note || !line.starts_with(':'))return {};
    marker.text=strip(line.substr(1));
    return marker;
}

#include "format.inl"

// Address headings by the words a reader sees, including link labels.
inline string headingName(string_view text) {
    string name;
    formatted(text,[&](Span span,unsigned) {
        if(span.kind==Span::Note)return;
        for(char ch:span.text) {
            if(ch=='\t') ch=' ';
            if(ch!=' ' || (!name.empty() && name.back()!=' ')) name+=ch;
        }
    });
    if(name.ends_with(' ')) name.pop_back();
    return name;
}

struct Section {
    string name;
    string_view content;
};
inline std::optional<Section> section(string_view body,string_view heading) {
    const auto wanted=key(heading);
    Lines lines{body};
    while(lines.next()) {
        if(!lines.heading) continue;
        auto name=headingName(lines.text);
        if(key(name)!=wanted) continue;
        const int level=lines.heading;
        auto content=lines.rest;
        while(lines.next()) {
            if(!lines.heading || lines.heading>level) continue;
            auto end=content.rfind('\n',size_t(lines.text.data()-content.data()));
            content=content.substr(0,end==content.npos?0:end);
            break;
        }
        return Section{std::move(name),content};
    }
    return {};
}

template<class Visit>
void pageLinks(string_view body,Visit visit) {
    if(body.find('[')==body.npos && body.find("{{")==body.npos) return;
    Lines lines{body};
    while(lines.next()) {
        if(lines.code) continue;
        while(!lines.text.empty()) {
            auto span=nextSpan(lines.text,lines.embed);
            if(span.kind==Span::PageLink) visit(span.target);
        }
    }
}

inline string excerpt(string_view body,size_t limit=string::npos,char separator=' ') {
    string out;
    out.reserve(body.size()<limit?body.size():limit);
    bool truncated=false;
    Lines lines{body};
    while(lines.next()) {
        auto rest=lines.text;
        if(!lines.embed.empty() || lines.toc)continue;
        auto add=[&](Span span,unsigned) {
            if(truncated || span.kind==Span::Note)return;
            for(char ch:span.text) {
                if(ch=='\t' || ch=='\r') ch=' ';
                if(out.size()>=limit && ((unsigned char)ch&192)!=128) {truncated=true;return;}
                if(ch!=' ' || (!out.empty() && out.back()!=' ' && out.back()!=separator)) out+=ch;
            }
        };
        if(lines.code)add({Span::Code,rest},0);
        else {
            TableRow row;
            if(!lines.heading && !lines.hard && !lines.quote) {
                if(auto note=definition(rest))rest=note->text;
                else if(rest.starts_with('>'))rest.remove_prefix(1);
                else if(auto level=bulletDepth(rest))rest.remove_prefix(level+1);
                else row=tableRow(rest);
            }
            if(row.cells.empty())formatted(rest,add);
            else if(!row.divider)for(auto& cell:row.cells) {
                if(truncated)break;
                if(!out.empty() && out.back()!=separator && out.back()!=' ')out+=' ';
                formatted(cell.text,add);
            }
        }
        if(truncated)return out+"…";
        if(!out.empty() && out.back()!=separator) out+=separator;
    }
    if(!out.empty()) out.pop_back();
    return out;
}
} // namespace wiki::syntax
