// Included by dashboard.cpp. Only active articles contribute. Growth is the
// net change between saved bodies, never a sum of autosaved word counts.
void ArticleStats::Series::record(const string& day,int64_t change,int pageChange) {
    words+=change;
    ++versions;
    if(day.size()!=10)return;
    days.insert(day);
    auto& bucket=months[std::stoi(day.substr(0,4))*12+std::stoi(day.substr(5,2))-1];
    ++bucket.versions;
    bucket.words+=change;
    bucket.pages+=pageChange;
}
void ArticleStats::Series::accumulate() {
    int64_t words=0,pages=0;
    for(auto& [m,month]:months) {
        words+=month.words;pages+=month.pages;
        month.words=words;month.pages=pages;
    }
}
void App::advanceStats() {
    if(stats.report || !stats.error.empty())return;
    using Report=ArticleStats::Report;
    try {
        if(!stats.result.valid()) {
            Report report;
            for(size_t i=0;i<pages.size();++i)if(!pages[i].deleted) {
                auto& p=pages[i];
                report.articles.emplace(p.id,ArticleStats::Entry{i,linkedFrom[i].size(),key(p.title)});
                report.order.push_back(p.id);
            }
            std::packaged_task<Report(std::stop_token)> task(
                [data=folder,wiki=db().subwikiId(),r=std::move(report)](std::stop_token stop)mutable {
                    auto source=Database::openExisting(data,false).subwiki(wiki,false);
                    string previous,lastDay;
                    bool active=false;
                    source.visitHistory([&](const Page& p) {
                        if(stop.stop_requested())return false;
                        auto it=r.articles.find(p.id);
                        if(it==r.articles.end())return true;
                        auto& series=it->second.history;
                        if(previous!=p.id) {previous=p.id;active=false;lastDay.clear();}
                        SearchInfo info(p);
                        // Keep the sequence authoritative for backdated imports.
                        lastDay=std::max(info.modified,lastDay);
                        int64_t delta=(p.deleted?0:int64_t(info.words))-series.words;
                        int pages=int(!p.deleted)-int(active);
                        r.all.record(lastDay,delta,pages);
                        series.record(lastDay,delta,pages);
                        active=!p.deleted;
                        return true;
                    });
                    r.all.accumulate();
                    for(auto& [id,article]:r.articles)article.history.accumulate();
                    return std::move(r);
                });
            stats.result=task.get_future();
            stats.worker=std::jthread(std::move(task));
        }
        if(stats.result.wait_for(std::chrono::milliseconds(0))==std::future_status::ready) {
            stats.report=stats.result.get();
            stats.worker.join();
        } else caretDelay=std::min(caretDelay,DWORD(30));
    } catch(const std::exception& e) {stats.error=e.what();}
}

void App::statistics(float x,float y,float w) {
    advanceStats();
    auto& t=tabs[currentTab];
    const auto* p=find(id);
    bool compact=w<625;
    float right=x+w;
    text(x,y,f.serif,compact?32:42,c.ink,"Article statistics",w);
    y+=compact?46:56;
    if(!stats.report) {
        if(stats.error.empty()) {
            text(x,y,f.sans,17,c.muted,"Counting words and revisions…",w);top=true;
        } else {
            text(x,y,f.sans,16,c.danger,stats.error,w);
            if(button({x,y+40,105,35},G::RotateCcw,"Retry",false,nullptr,true))next=[this]{stats={};};
        }
        finish(x,y+120);return;
    }
    auto& r=*stats.report;
    if(p && !r.articles.contains(id))p=nullptr;
    auto& s=p?r.articles.at(id).history:r.all;
    if(p) {
        if(button({right-147,y-5,147,35},G::ArrowLeft,"All articles",false,"Subwiki statistics",true))
            next=[this]{go(View::Statistics);};
        text(x,y+2,f.bold,19,c.accent,p->title,w-160);
    } else text(x,y+2,f.sans,17,c.secondary,subwikis[currentWiki].name+"   /   Active articles",w);
    y+=45;
    float col=(w-10*(compact?1:3))/(compact?2:4);
    auto metric=[&](int i,string name,size_t count) {
        Rect b{x+(i%(compact?2:4))*(col+10),y+(compact?i/2*82:0),col,compact?72.f:83.f};
        box(b,c.surface,8,c.line);
        text(b.x+15,b.y+10,f.bold,15,c.secondary,name,col-25);
        text(b.x+15,b.y+32,f.serif,compact?26:32,c.ink,countLabel(count),col-25);
    };
    if(p)metric(0,"Linked from",r.articles.at(id).incoming);
    else metric(0,"Articles",r.articles.size());
    metric(1,"Words",s.words);metric(2,"Revisions",s.versions);metric(3,"Active days",s.days.size());
    y+=compact?177:106;
    if(s.months.empty()) {
        text(x,y,f.sans,17,c.secondary,"No saved activity to show yet.",w);finish(x,y+70);return;
    }
    const int latest=s.months.rbegin()->first,earliest=s.months.begin()->first;
    t.period=std::clamp(t.period,0,(latest-earliest)/12);
    int last=latest-12*t.period,first=last-11;
    auto monthName=[](int m,bool year) {
        static constexpr const char* names[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        return string(names[(m%12+12)%12])+(year?" "+std::to_string(m/12):"");
    };
    auto period=monthName(first,true)+" – "+monthName(last,true);
    text(x,y+6,f.bold,18,c.ink,period,w-90);
    float arrows=compact?right-78:x+measure(f.bold,18,period)+12;
    if(earliest<first && button({arrows,y,34,33},G::ArrowLeft,{},false,"Previous 12 months",true))
        {++t.period;tabsChanged=true;}
    if(t.period && button({arrows+41,y,34,33},G::ArrowRight,{},false,"Next 12 months",true))
        {--t.period;tabsChanged=true;}
    if(compact)y+=43;
    const char* names[]={"Activity","Words","Articles"};
    int count=p?2:3;
    float mx=compact?x:right-92*count;
    box({mx,y-2,92.f*count,38},c.side,7,c.line);
    for(int i=0;i<count;++i)if(flat({mx+3+i*92,y+1,86,32},names[i],t.metric==i))
        {t.metric=i;tabsChanged=true;}
    y+=49;
    text(x,y,f.sans,15,c.secondary,t.metric==0?"Saved revisions per month":
        t.metric==1?"Words at the end of each month":"Articles at the end of each month",w);
    y+=31;
    int64_t values[12]{},peak=1;
    for(int i=0;i<12;++i) {
        auto it=s.months.upper_bound(first+i);
        if(it==s.months.begin())continue;
        auto& [month,b]=*--it;
        values[i]=t.metric==0?(month==first+i?b.versions:0):t.metric==1?b.words:b.pages;
        peak=std::max(peak,values[i]);
    }
    float step=w/12,baseline=y+124;
    for(int i=0;i<=2;++i)line(x,y+62*i,right,y+62*i,c.line);
    for(int i=0;i<12;++i) {
        float cx=x+(i+.5f)*step;
        float h=values[i]?std::max(3.f,102.f*values[i]/peak):0;
        auto label=countLabel(values[i]);
        auto tip=monthName(first+i,true)+"  ·  "+label;
        bool over;
        hit({cx-step/2,y,step,150},&over,tip.c_str());
        if(over)box({cx-step*.47f,y,step*.94f,124},c.hover,4);
        if(h)box({cx-step*.31f,baseline-h,step*.62f,h},over?c.accent:c.primary,4);
        float lw=measure(f.bold,14,label);
        if(values[i] && lw<step-2)text(cx-lw/2,baseline-h-20,f.bold,14,c.text,label);
        auto name=monthName(first+i,false);
        text(cx-measure(f.sans,14,name)/2,baseline+9,f.sans,14,c.muted,name);
    }
    y=baseline+58;
    if(p) {
        size_t links=0,notes=0,sources=0,embeds=0;
        syntax::Lines lines{p->body};
        while(lines.next()) {
            if(lines.code)continue;
            if(!lines.embed.empty()) {++embeds;continue;}
            if(!lines.heading)if(auto note=syntax::definition(lines.text))
                (note->target.starts_with('@')?sources:notes)++;
            while(!lines.text.empty())if(syntax::nextSpan(lines.text).kind==syntax::Span::PageLink)++links;
        }
        text(x,y,f.serif,25,c.ink,"Article details");
        if(button({right-119,y-4,119,35},G::History,"History",false,"Page history",true))
            next=[this]{go(View::History,id);};
        y+=45;
        auto detail=[&](string name,string value) {
            line(x,y,right,y,c.line);
            text(x+7,y+12,f.sans,16,c.secondary,name);
            text(x+155,y+12,f.bold,16,c.text,value,w-160);
            y+=42;
        };
        detail("Created",dateLabel(p->created,true));detail("Updated",dateLabel(p->updated,true));
        detail("Wiki links",countLabel(links));detail("Embeds",countLabel(embeds));
        detail("Footnotes",countLabel(notes));detail("Sources",countLabel(sources));
    } else {
        text(x,y,f.serif,25,c.ink,t.ranking==0?"Most linked articles":t.ranking==1?"Longest articles":"Most revised articles",w);
        y+=40;
        const float col=compact?75:109;
        box({x,y,w,36},c.side,6);
        text(x+12,y+9,f.bold,15,c.secondary,"Article",w-3*col-20);
        const char* titles[]={"Linked from","Words","Revisions"};
        for(int i=0;i<3;++i) {
            auto label=compact && !i?"From":titles[i];
            if(flat({right-col*(3-i),y+2,col,32},label,t.ranking==i)) {t.ranking=i;tabsChanged=true;}
        }
        if(r.sorted!=t.ranking) {
            auto value=[&](const ArticleStats::Entry& row)->int64_t {
                return !t.ranking?int64_t(row.incoming):t.ranking==1?row.history.words:row.history.versions;
            };
            std::sort(r.order.begin(),r.order.end(),[&](auto& a,auto& b) {
                auto& l=r.articles.at(a);auto& rgt=r.articles.at(b);
                return value(l)!=value(rgt)?value(l)>value(rgt):l.title<rgt.title;
            });
            r.sorted=t.ranking;
        }
        y+=39;
        for(auto& id:r.order) {
            if(y+46<bar || y>height) {y+=46;serial+=2;continue;}
            auto& row=r.articles.at(id);
            auto& article=pages[row.index];
            bool over;
            if(hit({x,y,w-3*col-36,46},&over,"View this article’s statistics"))
                next=[this,id]{go(View::Statistics,id);};
            if(over)box({x,y,w,46},c.hover,6);
            text(x+11,y+13,f.bold,17,c.accent,article.title,w-3*col-50);
            pageClick(button({right-3*col-35,y+6,32,33},G::ArrowUpRight,{},false,"Open article"),id);
            size_t values[]={row.incoming,size_t(row.history.words),size_t(row.history.versions)};
            for(int i=0;i<3;++i) {
                auto label=countLabel(values[i]);
                text(right-col*(2.5f-i)-std::min(col-3,measure(f.sans,16,label))/2,y+14,f.sans,16,c.text,label,col-3);
            }
            y+=46;line(x,y,right,y,c.line);
        }
    }
    finish(x,y+55);
}
