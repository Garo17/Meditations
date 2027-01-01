#include "app.h"
#include "markup.h"
#include <chrono>

namespace wiki {
namespace ui=ImGui;
namespace {
using maintenance::Check;
using maintenance::Review;
constexpr int perPage=12;
struct Guide { const char* name; G icon; const char* explanation; };
constexpr Guide guides[]={
    {"Duplicate pages",G::Files,"Similar names or overlapping text can indicate two pages on the same subject. Check both pages for unique information."},
    {"Duplicate passages",G::Quote,"A run of at least 12 words appears more than once. Repeated lists, quotations and dated notes can be intentional."},
    {"Orphaned pages",G::FileText,"No other page links here, and this page has no parent page or table of contents entry. Ordinary tags may still lead here."},
    {"Broken links",G::Link2,"The target page, heading or subwiki could not be found. Open the source to check the spelling and destination."},
    {"Suspicious tags",G::Tag,"A tag looks malformed or resembles another tag. Review the spelling on these example pages before making changes."},
    {"Empty pages",G::BookOpen,"The page has no body text. Check its fields and child pages before deciding whether you still need it."},
    {"Possible conflicts",G::CircleHelp,"These statements or values appear to disagree. Check the context and dates. The scan cannot establish which is correct."},
    {"Unfinished articles",G::Pencil,"This page has a draft marker, pending task, bare heading or a sentence that may end too soon. One example is shown per page."}
};
static_assert(std::size(guides)==size_t(Check::Count));

void filter(App::Dashboard& a,const Review& r) {
    if(a.applied && a.applied->category==r.category && a.applied->ignored==r.ignored &&
       a.applied->filter==r.filter)return;
    const auto terms=split(key(r.filter),' ');
    static const auto names=[] {
        Strings result;
        for(const auto& info:guides)result.push_back(key(info.name));
        return result;
    }();
    a.visible.clear();
    a.counts.fill(0);
    a.ignoredCount=0;
    for(size_t i=0;i<a.rows.size();++i) {
        auto& f=a.rows[i];
        const bool ignored=a.ignored.contains(f.key);
        a.ignoredCount+=ignored;
        if(ignored!=r.ignored)continue;
        int k=int(f.kind);
        ++a.counts[k];
        if(r.category>=0 && k!=r.category)continue;
        if(!r.filter.empty() && std::any_of(terms.begin(),terms.end(),[&](const auto& term){
            return !term.empty() && a.search[i].find(term)==string::npos &&
                   names[k].find(term)==string::npos;
        }))continue;
        a.visible.push_back(i);
    }
    a.applied=r;
}

template<class Emit>
void wrapLines(const App& app,string_view source,float width,Emit emit) {
    auto size=app.faceSize(app.f.sans,16);
    while(!source.empty()) {
        auto part=source.substr(0,source.find_first_of("\r\n"));
        auto end=app.f.sans->CalcWordWrapPosition(size,part.data(),part.data()+part.size(),width*app.scale);
        size_t n=end-part.data();
        if(!n)n=1;
        while(n<source.size() && ((unsigned char)source[n]&192)==128)++n;
        auto text=syntax::strip(source.substr(0,n));
        source.remove_prefix(n);
        auto pos=source.find_first_not_of(" \t\r\n");
        source=pos==source.npos?string_view{}:source.substr(pos);
        if(!text.empty() && !emit(text,!source.empty()))break;
    }
}

Strings wrap(const App& app,string_view source,float width,size_t limit) {
    Strings lines;
    wrapLines(app,source,width,[&](string_view text,bool more) {
        lines.emplace_back(text);
        if(lines.size()==limit && more)lines.back()=app.fit(app.f.sans,16,lines.back()+"…",width);
        return lines.size()<limit;
    });
    return lines;
}

string countLabel(size_t n) {
    auto s=std::to_string(n);
    for(int i=int(s.size())-3;i>0;i-=3)s.insert(i,",");
    return s;
}
} // namespace

#include "statistics.inl"

void App::wantedArticles(float x,float y,float w) {
    auto& tab=tabs[currentTab];
    auto& index=wanted;
    auto& filter=tab.wantedFilter;
    auto& expanded=tab.wantedExpanded;
    const auto accent=dark?c.accent:c.primary;
    const bool compact=w<605;
    const float right=x+w;
    text(x,y,f.serif,compact?34:42,c.ink,"Wanted articles",w);
    float summaryY=y+(compact?46:56);
    auto total=index.articles.size();
    text(x,summaryY,f.sans,17,c.secondary,countLabel(total)+(total==1?" missing title":" missing titles")+
        "   ·   "+countLabel(index.links)+(index.links==1?" link":" links"),w);
    float fw=compact?w:std::min(315.f,w*.44f);
    Rect search{right-fw,compact?summaryY+36:y+8,fw,40};
    box(search,c.surface,7,c.line);
    glyph(G::Search,search.x+12,search.y+11,18,c.muted);
    bool changed=field("##wanted-filter",{search.x+39,search.y+1,fw-74,38},filter,"Filter missing titles…",f.sans,16);
    if(!filter.empty() && button({right-34,search.y+4,31,32},G::X,{},false,"Clear filter")) {
        filter.clear();changed=true;
    }
    if(changed) {expanded.clear();tabsChanged=true;}
    // Sort only on demand. Opening a different tab can change the filter
    // without changing any pages or rebuilding the backlink index.
    if(index.filter!=filter) {
        auto term=key(filter);
        index.visible.clear();
        for(auto it=index.articles.cbegin();it!=index.articles.cend();++it)
            if(it->first.find(term)!=string::npos)index.visible.push_back(it);
        std::sort(index.visible.begin(),index.visible.end(),[](auto a,auto b) {
            if(a->second.sources!=b->second.sources)return a->second.sources>b->second.sources;
            return a->first<b->first;
        });
        index.filter=filter;
    }
    if(!expanded.empty() && !index.articles.contains(expanded)) {
        expanded.clear();tabsChanged=true;
    }
    y=compact?search.y+60:summaryY+49;
    if(index.visible.empty()) {
        auto hint=wrap(*this,total?"Try another title or clear the filter.":
            "Link to a page that doesn’t exist yet with [[Page title]]. Its references will appear here.",w-80,5);
        box({x,y,w,68.f+22*hint.size()},c.tint,9);
        glyph(total?G::Search:G::CheckCircle2,x+18,y+21,22,accent);
        text(x+55,y+21,f.bold,18,c.ink,total?"No matching titles":"No wanted articles",w-70);
        for(auto& row:hint) {text(x+55,y+49,f.sans,16,c.secondary,row);y+=22;}
        finish(x,y+110);
        return;
    }
    const float articlesX=right-(compact?86:125),linksX=right-18;
    auto aligned=[&](float edge,float top,ImFont* font,float size,Color color,const string& s) {
        text(edge-measure(font,size,s),top,font,size,color,s);
    };
    box({x,y,w,38},c.side,6);
    string caption="Missing title";
    if(!filter.empty())caption+="  ·  "+countLabel(index.visible.size());
    text(x+16,y+10,f.bold,15,c.secondary,caption,w-210);
    aligned(articlesX,y+10,f.bold,15,c.secondary,compact?"Articles":"Referenced by");
    aligned(linksX,y+10,f.bold,15,c.secondary,"Links");
    y+=42;
    float collapsedY=y;
    for(auto it:index.visible) {
        auto& [name,article]=*it;
        bool open=expanded==name;
        constexpr float header=53;
        if(y+header>=bar && y<=height) {
            bool over;
            float reserved=compact?172.f:263.f;
            auto tip=article.title+"\n"+(open?"Hide passages":"Show all passages");
            if(hit({x,y,w,header},&over,tip.c_str())) {
                expanded=open?string{}:name;
                // Keep the chosen title in view if a long group above it
                // closes, or if the first passage would be below the fold.
                if(!open && (y>collapsedY || y+header+150>height))scrollToText(collapsedY);
                open=!open;
                tabsChanged=true;
            }
            if(open || over)box({x,y,w,header},open?c.active:c.hover,6);
            glyph(open?G::ChevronDown:G::ChevronRight,x+13,y+18,17,open?accent:c.muted);
            text(x+41,y+16,f.bold,18,open || over?accent:c.ink,article.title,w-reserved);
            string count=countLabel(article.sources);
            if(!compact)count+=article.sources==1?" article":" articles";
            aligned(articlesX,y+17,f.sans,17,c.text,count);
            aligned(linksX,y+17,f.sans,17,c.secondary,countLabel(article.passages.size()));
        } else ++serial;
        y+=header;collapsedY+=header;
        if(open) {
            float inner=w-68;
            if(index.laidOut!=name || index.wrapWidth!=inner || index.wrapScale!=scale) {
                index.lines.clear();
                for(auto& passage:article.passages) {
                    auto& lines=index.lines.emplace_back();
                    wrapLines(*this,passage.source.context,inner,[&](string_view line,bool) {
                        lines.push_back(line);
                        return true;
                    });
                }
                index.laidOut=name;index.wrapWidth=inner;index.wrapScale=scale;
            }
            text(x+17,y+21,f.bold,16,c.secondary,"Passages",w-195);
            if(button({right-174,y+11,163,36},G::FilePlus2,"Create article",true,"Start this article in a new tab"))
                next=[this,title=article.title]{edit({},title,true);};
            y+=57;
            for(size_t i=0;i<article.passages.size();++i) {
                auto& [source,section]=article.passages[i];
                auto& lines=index.lines[i];
                float h=46.f+22*lines.size();
                if(y+h<bar || y>height) {y+=h;++serial;continue;}
                auto title=source.wiki==currentWiki?source.title:subwikis[source.wiki].name+"  /  "+source.title;
                if(!section.empty())title+="    →    #"+section;
                Rect row{x+8,y,w-16,h-3};
                bool over;
                pageClick(hit(row,&over,title.c_str()),source.page,source.wiki,source.offset);
                if(over)box(row,c.hover,6);
                glyph(G::FileText,x+17,y+10,16,c.muted);
                text(x+42,y+8,f.bold,16,accent,title,inner-20);
                glyph(G::ArrowUpRight,right-34,y+10,16,accent);
                float top=y+33;
                for(auto part:lines) {
                    // Highlight the actual label, including repeated labels and
                    // links that wrap onto a second line.
                    size_t start=part.data()-source.context.data();
                    auto a=std::max(start,source.label.first);
                    auto b=std::min(start+part.size(),source.label.second);
                    if(b>a) {
                        float left=x+42+measure(f.sans,16,part.substr(0,a-start));
                        box({left-1,top-1,measure(f.sans,16,part.substr(a-start,b-a))+2,21},c.active,3);
                    }
                    text(x+42,top,f.sans,16,c.text,part);
                    top+=22;
                }
                y+=h;
            }
            y+=13;
        }
        if(y>=bar && y<=height)line(x+10,y,right-10,y,c.line);
    }
    finish(x,y+50);
}

void App::maintenanceDashboard(float x,float y,float w) {
    auto& a=audit;
    auto& r=tabs[currentTab].review;
    advanceAudit();
    auto activeLabel=countLabel(a.active)+(a.active==1?" active page":" active pages");
    text(x,y,f.serif,w>=480?42:32,c.ink,"Wiki maintenance",w);
    y+=w>=480?55:45;
    if(!a.ready) {
        if(!a.error.empty()) {
            text(x,y,f.bold,18,c.danger,"The scan couldn't finish.",w);y+=32;
            for(auto& row:wrap(*this,a.error,w,6)) {text(x,y,f.sans,16,c.text,row);y+=22;}
            if(button({x,y+20,115,36},G::RotateCcw,"Retry",true))next=[this]{rescan();};
        } else {
            static constexpr const char* stages[]={"Checking links, page structure and drafts","Comparing tags and statements",
                                                   "Comparing pages and passages","Checking link destinations"};
            auto phase=a.phase.load();
            text(x,y,f.sans,17,c.muted,activeLabel+"  ·  "+stages[phase]+"…",w);
            box({x,y+41,w,5},c.line,3);
            float part=phase==3 && !a.links.empty()?float(a.unchecked)/a.links.size():.35f;
            box({x,y+41,w*(phase+part)/4,5},c.accent,3);
            top=true; // Restore a saved results position after the scan finishes.
        }
        finish(x,y+130);
        return;
    }
    auto reset=[&] {
        r.page=0;r.expanded.clear();
        tabsChanged=true;
    };
    auto accent=dark?c.accent:c.primary;
    auto stamp="Scanned "+a.scanned;
    float stampW=measure(f.sans,15,stamp);
    text(x,y+1,f.sans,17,c.secondary,activeLabel+"   ·   "+countLabel(a.rows.size())+
         (a.rows.size()==1?" finding":" findings"),w);
    if(w>560)text(x+w-stampW,y+2,f.sans,15,c.muted,stamp);
    y+=41;
    if(a.unavailable) {
        text(x,y,f.sans,16,c.danger,"Skipped "+countLabel(a.unavailable)+
             (a.unavailable==1?" link to an unavailable subwiki.":" links to unavailable subwikis."),w);
        y+=30;
    }
    filter(a,r);
    const int columns=w>=720?4:2;
    const float gap=10,bw=(w-(columns-1)*gap)/columns,bh=columns==4?82.f:64.f;
    for(int i=0;i<int(Check::Count);++i) {
        auto& info=guides[i];
        Rect b{x+(i%columns)*(bw+gap),y+(i/columns)*(bh+gap),bw,bh};
        a.cards[i]=b;
        bool over;
        bool selected=r.category==i;
        if(hit(b,&over,selected?"Show all checks":info.explanation)) {
            r.category=selected?-1:i;reset();
        }
        box(b,selected?c.active:over?c.hover:c.surface,8,selected?c.accent:c.line);
        text(b.x+13,b.y+(columns==4?11:7),f.bold,bw<175?14:15,selected?accent:c.secondary,info.name,b.w-22);
        text(b.x+13,b.y+(columns==4?36:28),f.serif,columns==4?29:24,
             selected?accent:a.counts[i]?c.ink:c.muted,countLabel(a.counts[i]),bw-55);
        glyph(selected?G::CheckCircle2:info.icon,b.x+bw-34,b.y+bh-33,19,selected?accent:c.muted);
    }
    y+=(int(Check::Count)/columns)*(bh+gap)+13;
    float toggles=std::min(w,300.f);
    bool stack=w<535;
    box({x,y,toggles,40},c.side,7,c.line);
    auto scope=[&](Rect& rect,bool ignored,size_t count) {
        rect={x+(ignored?toggles/2:0)+3,y+3,toggles/2-6,34};
        if(flat(rect,string(ignored?"Ignored":"Open")+"  "+countLabel(count),r.ignored==ignored)) {
            if(r.ignored!=ignored) {r.ignored=ignored;reset();filter(a,r);}
        }
    };
    scope(a.openButton,false,a.rows.size()-a.ignoredCount);
    scope(a.ignoredButton,true,a.ignoredCount);
    if(stack)y+=50;
    float fw=stack?w:std::min(337.f,w-toggles-18);
    auto& boxRect=a.filterBox;
    boxRect={x+w-fw,y,fw,40};
    box(boxRect,c.surface,7,c.line);
    glyph(G::Search,boxRect.x+12,y+11,18,c.muted);
    if(field("##audit-filter",{boxRect.x+39,y+1,fw-74,38},r.filter,"Filter findings…",f.sans,16))reset();
    if(!r.filter.empty() && button({x+w-34,y+4,31,32},G::X,{},false,"Clear filter")) {
        r.filter.clear();reset();
    }
    y+=57;
    filter(a,r);
    int last=a.visible.empty()?0:int((a.visible.size()-1)/perPage);
    r.page=std::clamp(r.page,0,last);
    size_t begin=size_t(r.page)*perPage,end=std::min(begin+perPage,a.visible.size());
    auto pager=[&](float at) {
        if(!last)return;
        auto jump=[&](int page){
            next=[this,page]{
                auto& review=tabs[currentTab].review;
                review.page=page;review.expanded.clear();
                sheetScroll=0;top=true;tabsChanged=true;
            };
        };
        if(r.page>0 && button({x+w-74,at,34,31},G::ArrowLeft,{},false,"Previous results",true))jump(r.page-1);
        if(r.page<last && button({x+w-34,at,34,31},G::ArrowRight,{},false,"Next results",true))jump(r.page+1);
    };
    string heading=r.category<0?"All checks":guides[r.category].name;
    float label=std::min(w-95,measure(f.bold,18,heading)+10);
    text(x,y+5,f.bold,18,c.ink,heading,label);
    if(r.category>=0) {
        if(button({x+label-4,y-1,30,30},G::X,{},false,"Show all checks")) {
            r.category=-1;reset();
        }
        label+=31;
    }
    string range=last?countLabel(begin+1)+"–"+countLabel(end)+" of "+countLabel(a.visible.size()):countLabel(a.visible.size());
    if(w>label+110)text(x+label+2,y+7,f.sans,15,c.muted,range,w-label-86);
    pager(y);
    y+=44;
    a.firstIgnore=a.firstSource={};
    if(a.visible.empty()) {
        auto hint=wrap(*this,!r.filter.empty()?"Try a different keyword or clear the filter.":
            r.category>=0?guides[r.category].explanation:r.ignored?"Ignored items can be restored here.":
            a.unavailable?"Some link destinations could not be checked.":
            a.ignoredCount?"Switch to Ignored to review hidden findings.":"All eight checks are clear.",w-75,6);
        box({x,y,w,68.f+22*hint.size()},c.tint,9);
        glyph(G::CheckCircle2,x+18,y+21,23,c.accent);
        text(x+55,y+21,f.bold,18,c.ink,!r.filter.empty()?"No matching findings":
            r.ignored?"No ignored findings":"No open findings",w-70);
        for(auto& row:hint) {text(x+55,y+49,f.sans,16,c.secondary,row);y+=22;}
        y+=68;
    }

    for(size_t i=begin;i<end;++i) {
        const auto& item=a.rows[a.visible[i]];
        const auto& guide=guides[int(item.kind)];
        bool expanded=item.key==r.expanded,paired=item.second!=string::npos;
        const bool beside=paired && w>=565;
        const float col=beside?(w-30)/2:w-20;
        const float inner=col-25;
        const size_t limit=expanded?32:2;
        auto first=wrap(*this,item.detail,inner,limit);
        auto other=wrap(*this,item.other,inner,limit);
        auto explanation=expanded?wrap(*this,guide.explanation,w-42,5):Strings{};
        auto size=[](const auto& lines){return 41.f+22*lines.size();};
        float sourceHeight=beside?std::max(size(first),size(other)):size(first);
        float titleWidth=w-143;
        string title=string(guide.name)+"   ·   "+item.reason;
        auto reason=expanded?wrap(*this,title,titleWidth,5):Strings{title};
        float header=24.f+22*reason.size();
        float cardHeight=header+sourceHeight+12;
        if(paired && !beside)cardHeight+=size(other)+6;
        if(expanded)cardHeight+=20+22*explanation.size();
        box({x,y,w,cardHeight},c.surface,8,c.line);
        bool over;
        if(hit({x+5,y+3,w-113,header-6},&over,expanded?"Hide details":"Review details")) {
            r.expanded=expanded?string{}:item.key;tabsChanged=true;
        }
        glyph(expanded?G::ChevronDown:G::ChevronRight,x+13,y+14,17,over?accent:c.muted);
        for(size_t j=0;j<reason.size();++j)
            text(x+37,y+13+22*j,f.bold,16,over?accent:c.secondary,reason[j],titleWidth);
        Rect toggle{x+w-99,y+6,89,33};
        if(i==begin)a.firstIgnore=toggle;
        if(button(toggle,r.ignored?G::RotateCcw:G::X,r.ignored?"Restore":"Ignore",false,
                  r.ignored?"Move back to Open":"Hide this finding without editing any pages"))
            next=[this,id=item.key,ignore=!r.ignored]{ignoreFinding(id,ignore);};
        y+=header;
        line(x+16,y,x+w-16,y,c.line);
        y+=3;
        auto source=[&](float sx,float sy,float h,size_t page,size_t offset,const Strings& lines) {
            const auto& p=pages[page];
            Rect area{sx,sy,col,h};
            bool hovering;
            pageClick(hit(area,&hovering),p.id,{},offset);
            if(hovering) {
                box(area,c.hover,6);
                showLinkPreview(p.title,area,currentWiki);
            }
            text(sx+11,sy+8,f.bold,17,accent,p.title,inner-23);
            glyph(G::ArrowUpRight,sx+col-28,sy+10,16,accent);
            for(size_t j=0;j<lines.size();++j)
                text(sx+11,sy+34+j*22,f.sans,16,c.text,lines[j],inner);
            return area;
        };
        auto original=source(x+10,y,sourceHeight,item.first,item.offset,first);
        if(i==begin)a.firstSource=original;
        if(paired && beside) {
            line(x+w/2,y+8,x+w/2,y+sourceHeight-7,c.line);
            source(x+20+col,y,sourceHeight,item.second,item.otherOffset,other);
        }
        y+=sourceHeight;
        if(paired && !beside) {
            y+=6;
            source(x+10,y,size(other),item.second,item.otherOffset,other);
            y+=size(other);
        }
        if(expanded) {
            y+=10;
            for(auto& row:explanation) {text(x+21,y,f.sans,16,c.secondary,row,w-42);y+=22;}
            y+=10;
        }
        y+=21;
    }
    pager(y+5);
    finish(x,y+(last?90:48));
}
} // namespace wiki
