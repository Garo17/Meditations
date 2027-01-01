// Included in wiki::syntax. All slices still point into the source so a
// search hit or a link can be mapped back to an editable byte range.
inline size_t bulletDepth(string_view s) {
    if(s.starts_with("- ") || s.starts_with("+ "))return 1;
    auto n=s.find_first_not_of('*');
    return n<s.size() && s[n]==' '?n:0;
}

enum Style : unsigned {Bold=1,Italic=2,Strike=4,Underline=8,Superscript=16};

// Match delimiters only in ordinary text. A pair can enclose a link or a
// code span, but punctuation inside its label, target or code is opaque.
template<class Visit>
void formatted(string_view line,Visit visit) {
    struct Mark {const char* at;size_t length;unsigned toggle;};
    constexpr unsigned styles[]={Italic,Bold,Bold,Italic,Strike,Underline,Superscript};
    vector<Mark> marks;
    if(line.find_first_of("*'/~^_")!=line.npos) {
        // Markdown and wiki delimiters have independent pairs.
        size_t pending[std::size(styles)]={};
        auto mark=[&](const char* at,size_t length,unsigned slot) {
            auto& open=pending[slot];
            if(open) {
                marks[open-1].toggle=1u<<slot;
                marks.push_back({at,length,1u<<slot});
                open=0;
            } else {
                marks.push_back({at,length,0});
                open=marks.size();
            }
        };
        auto scan=line;
        while(!scan.empty()) {
            auto part=nextSpan(scan);
            if(part.kind!=Span::Text)continue;
            auto s=part.text;
            for(size_t i=0;i<s.size();) {
                i=s.find_first_of("*'/~^_",i);
                if(i==s.npos)break;
                char ch=s[i];
                if(ch=='/' && i && s[i-1]==':' && s.substr(i).starts_with("//")) {
                    auto end=s.find_first_of(" \t",i);
                    i=end==s.npos?s.size():end;
                    continue;
                }
                auto j=s.find_first_not_of(ch,i);
                if(j==s.npos)j=s.size();
                auto n=j-i;
                // Longer runs are common as decorative separators.
                if(ch=='*' && n<=3) {
                    // A triple star can close both parts of **bold *italic***.
                    if(n>=2)mark(s.data()+i,2,1);
                    if(n%2)mark(s.data()+j-1,1,0);
                } else if(n==2)mark(s.data()+i,2,2+unsigned(string_view("'/~_^").find(ch)));
                i=j;
            }
        }
    }
    unsigned active=0,style=0;
    size_t next=0;
    while(!line.empty()) {
        auto part=nextSpan(line);
        if(part.kind==Span::Text) {
            auto& s=part.text;
            while(next<marks.size() && marks[next].at<s.data()+s.size()) {
                auto& m=marks[next++];
                if(!m.toggle)continue;
                auto length=size_t(m.at-s.data());
                if(length)visit(Span{Span::Text,s.substr(0,length)},style);
                active^=m.toggle;
                style=0;
                for(unsigned k=0;k<std::size(styles);++k)if(active&(1u<<k))style|=styles[k];
                s.remove_prefix(length+m.length);
            }
        }
        if(!part.text.empty())visit(part,style);
    }
}

struct TableRow {
    struct Cell {string_view text;bool header;};
    vector<Cell> cells;
    bool divider=false;
};

inline bool isTableRow(string_view s) {
    return s.size()>=2 && s.front()=='|' &&
        (s.back()=='|' || (s.size()>=3 && (s.ends_with("|h") || s.ends_with("|f"))));
}

// Split only at top-level pipes. In particular [[label|title]] and a
// literal pipe in inline code must stay in their original cell.
inline TableRow tableRow(string_view line) {
    if(!isTableRow(line))return {};
    bool header=line.ends_with("|h");
    if(header || line.ends_with("|f"))line.remove_suffix(1);
    TableRow row;
    row.divider=true;
    line.remove_prefix(1);
    auto start=line.data();
    while(!line.empty()) {
        auto span=nextSpan(line);
        if(span.kind!=Span::Text)continue;
        auto s=span.text;
        for(auto i=s.find('|');i!=s.npos;i=s.find('|',i+1)) {
            auto stop=s.data()+i;
            auto cell=strip(string_view(start,stop-start));
            bool label=cell.starts_with('!');
            if(label)cell=strip(cell.substr(1));
            row.cells.push_back({cell,header || label});
            auto rule=cell;
            if(rule.starts_with(':'))rule.remove_prefix(1);
            if(rule.ends_with(':'))rule.remove_suffix(1);
            if(rule.size()<3 || rule.find_first_not_of('-')!=rule.npos || label || header)row.divider=false;
            start=stop+1;
        }
    }
    return row;
}
