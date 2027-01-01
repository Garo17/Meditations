#include "maintenance.h"
#include "markup.h"
#include <algorithm>
#include <set>
#include <unordered_map>

namespace wiki::maintenance {
namespace {
using Word=uint32_t;
using Vocabulary=std::unordered_map<string,Word>;

// Keep source coordinates separate from the text shown in the dashboard.
// Neither markup nor the byte length of a case-folded word affects navigation.
struct Article {
    vector<Word> words,terms;
    vector<uint32_t> offsets,positions;
    string display;

    string sample(size_t start,size_t end) const {
        if(start>=words.size()) return {};
        size_t a=positions[start],b=end<words.size()?positions[end]:display.size();
        bool cut=b-a>210;
        if(cut) {
            b=a+210;
            while(b>a && ((unsigned char)display[b]&192)==128) --b;
        }
        return trim(string_view(display).substr(a,b-a))+(cut?"…":"");
    }
    void boundary() {
        if(!words.empty() && words.back()) {
            words.push_back(0);
            offsets.push_back(0);
            positions.push_back((uint32_t)display.size());
        }
    }
};

bool letter(unsigned char c) {
    return (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c>=128;
}

void readArticle(Article& article,string_view body,Vocabulary& vocab,std::stop_token stop) {
    syntax::Lines lines{body};
    while(lines.next()) {
        if(stop.stop_requested()) return;
        if(lines.code) {article.boundary();continue;}
        if(!article.display.empty()) article.display+=' ';
        while(!lines.text.empty()) {
            auto part=syntax::nextSpan(lines.text);
            if(part.kind==syntax::Span::Code) {article.boundary();continue;}
            auto s=part.text;
            for(size_t i=0;i<s.size();) {
                if(!letter(s[i])) {
                    if(s[i]!='*') article.display+=s[i]=='\t'?' ':s[i];
                    ++i;
                    continue;
                }
                // A URL can contain dozens of repeated words with no prose.
                if(syntax::web(s.substr(i))) {
                    article.boundary();
                    i=s.find_first_of(" \t",i);
                    continue;
                }
                auto begin=i;
                bool ascii=true;
                while(i<s.size() && letter(s[i])) {
                    if((unsigned char)s[i]>=128) ascii=false;
                    ++i;
                }
                auto raw=s.substr(begin,i-begin);
                string folded=ascii?string(raw):key(raw);
                if(ascii) for(auto& ch:folded) if(ch>='A' && ch<='Z') ch+='a'-'A';
                auto id=vocab.try_emplace(std::move(folded),Word(vocab.size()+1)).first->second;
                article.words.push_back(id);
                article.offsets.push_back((uint32_t)(raw.data()-body.data()));
                article.positions.push_back((uint32_t)article.display.size());
                article.display+=raw;
                if(article.words.size()%4096==0 && stop.stop_requested()) return;
            }
        }
    }
    article.terms=article.words;
    auto& terms=article.terms;
    std::sort(terms.begin(),terms.end());
    terms.erase(std::unique(terms.begin(),terms.end()),terms.end());
    if(!terms.empty() && !terms.front()) terms.erase(terms.begin());
}

// Numbered import copies and reversed two-part names are useful leads even
// when their articles are short. Preserve years and symbols like C# and C++.
string titleForm(string title) {
    if(title.ends_with(" (copy)") || title.ends_with(" - copy")) title.resize(title.size()-7);
    if(auto suffix=title.rfind(" (");suffix!=string::npos && title.ends_with(')')) {
        auto number=string_view(title).substr(suffix+2,title.size()-suffix-3);
        if(!number.empty() && number.size()<=3 && number.find_first_not_of("0123456789")==number.npos)
            title.resize(suffix);
    }
    auto space=title.find(' ');
    if(space>=2 && space!=title.npos && title.size()>=space+3 && title.rfind(' ')==space &&
       title.find_first_of(":()/")==title.npos && title.substr(space+1)<title.substr(0,space))
        return title.substr(space+1)+" "+title.substr(0,space);
    return title;
}

size_t fingerprint(const Word* start,size_t count) {
    return std::hash<string_view>{}({reinterpret_cast<const char*>(start),count*sizeof(Word)});
}
struct Anchor {size_t page,pos;};
using Anchors=std::unordered_map<size_t,Anchor>;

// Store every fifth 8-word window, then probe *all* windows in later text.
// Every 12-word copy includes at least one such window, even if rewrapped
// or pasted into a longer paragraph. Verify actual words before reporting.
void passages(size_t index,const vector<Article>& articles,Anchors& anchors,
              vector<Finding>& out,std::stop_token stop) {
    const auto& b=articles[index];
    constexpr size_t window=8,stride=5,minimum=window+stride-1;
    std::unordered_map<size_t,size_t> local;
    std::set<std::pair<size_t,size_t>> reported;
    size_t covered=0;
    for(size_t i=0;i+window<=b.words.size();++i) {
        if(i%4096==0 && stop.stop_requested()) return;
        auto block=b.words.data()+i;
        if(std::find(block,block+window,0)!=block+window) continue;
        auto hash=fingerprint(block,window);
        auto found=anchors.find(hash);
        if(found==anchors.end()) {
            if(i%stride==0) anchors.emplace(hash,Anchor{index,i});
            continue;
        }
        auto [source,j]=found->second;
        // If the same paragraph also repeats within this article, its two
        // local positions are more useful than another cross-page pair.
        if(source!=index) {
            auto [it,first]=local.emplace(hash,i);
            if(!first) {source=index;j=it->second;}
        }
        if(i<covered) continue;
        const auto& a=articles[source];
        const size_t limit=source==index?i-j:b.words.size();
        if(limit<minimum || !std::equal(block,block+window,a.words.data()+j)) continue;
        size_t k=i,n=window;
        while(j && k>covered && n<limit && a.words[j-1] && a.words[j-1]==b.words[k-1]) {
            --j;--k;++n;
        }
        while(n<limit && j+n<a.words.size() && k+n<b.words.size() && a.words[j+n] &&
              a.words[j+n]==b.words[k+n]) {
            if(n%4096==0 && stop.stop_requested()) return;
            ++n;
        }
        if(n<minimum) continue;
        covered=k+n;
        // Suppress long runs of a handful of repeated words or placeholders.
        Word distinct[6];
        size_t count=0;
        for(size_t at=k;at<covered && count<6;++at)
            if(std::find(distinct,distinct+count,b.words[at])==distinct+count) distinct[count++]=b.words[at];
        if(count<6 || !reported.emplace(source,fingerprint(b.words.data()+k,n)).second) continue;
        auto reason=std::to_string(n)+(source==index?" words repeated on this page":" matching words");
        out.push_back({Check::Passages,source,index,reason,a.sample(j,j+n),b.sample(k,k+n),
                       a.offsets[j],b.offsets[k]});
    }
}

// Only compare pages that share a relatively uncommon term. A bounded list
// per word keeps navigation templates from producing all-pairs comparisons.
using Postings=vector<vector<size_t>>;
std::pair<size_t,size_t> nearest(size_t index,const vector<Article>& articles,Postings& posts) {
    constexpr size_t maxPages=24;
    const auto& terms=articles[index].terms;
    vector<Word> rare;
    for(auto id:terms) {
        auto& hits=posts[id];
        if(hits.size()>maxPages) continue;
        if(!hits.empty()) rare.push_back(id);
        hits.push_back(index);
    }
    auto selected=std::min<size_t>(rare.size(),6);
    std::partial_sort(rare.begin(),rare.begin()+selected,rare.end(),[&](Word a,Word b) {
        if(posts[a].size()!=posts[b].size()) return posts[a].size()<posts[b].size();
        return a<b;
    });
    std::set<size_t> candidates;
    for(size_t i=0;i<selected;++i)
        for(auto p:posts[rare[i]]) if(p!=index) candidates.insert(p);
    size_t best=string::npos,score=0;
    for(auto p:candidates) {
        const auto& other=articles[p].terms;
        size_t longer=std::max(terms.size(),other.size());
        if(5*std::min(terms.size(),other.size())<4*longer) continue;
        size_t overlap=0;
        for(size_t a=0,b=0;a<terms.size() && b<other.size();) {
            if(terms[a]<other[b]) ++a;
            else if(terms[a]>other[b]) ++b;
            else {++overlap;++a;++b;}
        }
        auto percent=100*overlap/longer;
        if(overlap>=8 && percent>=80 && percent>score) {best=p;score=percent;}
    }
    return {best,score};
}
} // namespace

void duplicates(const vector<Page>& pages,vector<Finding>& out,std::stop_token stop) {
    vector<size_t> order;
    std::unordered_map<string,size_t> titles,forms;
    for(size_t i=0;i<pages.size();++i) if(!pages[i].deleted) {
        if(stop.stop_requested()) return;
        order.push_back(i);
        titles.emplace(key(pages[i].title),i);
    }
    // Stable representatives even when edits change modification order.
    std::sort(order.begin(),order.end(),[&](auto a,auto b){return pages[a].id<pages[b].id;});
    vector<Article> docs(pages.size());
    Vocabulary vocab;
    Postings posts;
    Anchors anchors;
    std::unordered_map<size_t,size_t> same;
    std::set<std::pair<size_t,size_t>> reported;
    auto report=[&](size_t a,size_t b,string reason) {
        if(a==b || !reported.emplace(std::min(a,b),std::max(a,b)).second) return;
        out.push_back({Check::Pages,a,b,std::move(reason),syntax::excerpt(pages[a].body,210),
            syntax::excerpt(pages[b].body,210)});
    };
    for(auto i:order) {
        if(stop.stop_requested()) return;
        auto& doc=docs[i];
        readArticle(doc,pages[i].body,vocab,stop);
        if(stop.stop_requested()) return;
        if(doc.terms.size()>=3 && doc.display.size()>=14) {
            auto hash=fingerprint(doc.words.data(),doc.words.size());
            auto [it,added]=same.emplace(hash,i);
            if(!added && docs[it->second].words==doc.words) {
                report(it->second,i,"Matching page text");
                doc={};
                continue;
            }
            if(doc.terms.size()>=8) {
                posts.resize(vocab.size()+1);
                auto [other,percent]=nearest(i,docs,posts);
                if(other!=string::npos)
                    report(other,i,std::to_string(percent)+"% of distinct words in common");
            }
            passages(i,docs,anchors,out,stop);
        }
    }
    for(auto i:order) {
        if(stop.stop_requested()) return;
        auto form=titleForm(key(pages[i].title));
        auto [it,added]=forms.emplace(form,i);
        if(!added && !form.empty()) report(it->second,i,"Similar page titles");
        for(const auto& alias:pages[i].aliases) {
            auto match=titles.find(key(alias));
            if(match!=titles.end()) report(match->second,i,"Title matches a former name");
        }
        syntax::Lines lines{pages[i].body};
        if(!lines.next() || lines.code || lines.text.starts_with(char(96))) continue;
        auto intro=key(syntax::excerpt(lines.text,160));
        for(string_view prefix:{"aka ","also known as "}) if(intro.starts_with(prefix)) {
            auto alias=intro.substr(prefix.size());
            auto match=titles.find(trim(alias.substr(0,alias.find_first_of(".,;/"))));
            if(match!=titles.end()) report(match->second,i,"Named as an alternate title");
        }
    }
}
} // namespace wiki::maintenance
