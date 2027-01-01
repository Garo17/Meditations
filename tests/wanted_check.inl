    void wantedInput(App& app) {
        auto& io=ui::GetIO();
        auto& index=app.wanted;
        bool reopen=mode.find("--wanted-reopen")!=string::npos;
        app.scale=1;
        if(n==1) {
            io.AddFocusEvent(true);
            app.theme(false);
            if(reopen) {
                require(app.view==View::Wanted && app.currentWiki==2,"Wanted tab did not reopen in its own subwiki");
                return;
            }
            app.saveSubwiki("Travel notes",false);
            app.db().save({"ferry","Autumn crossing","The first snow fell as our ship entered [[Atlas::Northwatch#Harbour]]."});
            Page gone{"old","Old crossing","[[Atlas::Closed port]]"};
            gone.deleted=true;app.db().save(gone);
            app.saveSubwiki("Atlas",false);
            auto original=app.db().save({"city","Old name","! Harbour"});
            original.title="Port Royal";app.db().save(original);
            app.db().save({"hash","C#","! Syntax"});
            app.db().save({"examples","Notes on navigation",
                "[[Old name]] [[Port Royal#Missing]] [[#Absent]] [[C#]] [[C##Syntax]] [[Missing wiki::Lost]]\n"
                "[[Travel notes::Southport]] [website](https://example.org) [[https://example.org]]\n"
                "`[[Inline]]`\n```\n[[Fenced]]\n```"});
            Page trash{"gone","Harbour office","[[Deleted source]] [[Northwatch]]"};
            trash.deleted=true;app.db().save(trash);
            app.db().save({"tower","The old lighthouse",
                "![Bell tower]\n[Bell tower] [Bell tower] [Bell tower]\n[Café du Port] [CAFÉ DU PORT]\n"
                "[Harbour office] [Amber coast] [Salt marsh] [Western isles]"});
            app.db().save({"road","The coastal road",
                "The road to [Northwatch] follows the cliffs along the [Amber coast]."});
            Page boat{"ferry","Last ferry","! Departures\nWe left [[the port|Northwatch#Harbour]] and returned to "
                "[[the port|NORTHWATCH]] before sunset."};
            boat.updated="2099-01-01T12:00:00.000Z";
            app.db().save(boat,SaveMode::FinishDraft);
            app.reload(true);app.go(View::All);
            oldVersion=int(app.db().history().size());
            return;
        }
        auto click=[&](int tick,float x,float y) {
            if(n<tick-1 || n>tick+1)return;
            io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
        };
        auto room=app.width-app.left;
        auto w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2);
        float top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        float row=top+56+49+42;
        auto& tab=app.tabs.at(app.currentTab);
        if(reopen) {
            if(n==3)require(tab.wantedFilter=="watch" && tab.wantedExpanded=="northwatch" &&
                index.visible.size()==1 && index.lines.size()==4,"Lost filter, open passages or results at restart");
            click(5,x+w-95,row+53+28);
            if(n==8) {
                require(app.view==View::Edit && app.editPage.title=="Northwatch" && app.editPage.body.empty() &&
                    app.tabs.size()==2 && app.tabs.front().view==View::Wanted,"Create did not start the missing article in a new tab");
                app.editPage.body="! Harbour\nA sheltered anchorage.";app.checkpoint();app.selectTab(0);
            }
            if(n==11) {
                auto page=app.resolve("Northwatch");
                require(page && index.visible.empty() && !index.articles.contains("northwatch") &&
                    tab.wantedExpanded.empty() && app.linkedFrom.at(app.byId.at(page->id)).size()==3,
                    "New article did not replace the wanted entry with normal backlinks");
                auto p=*page;p.deleted=true;app.db().save(p);app.reload();
            }
            if(n==13) {
                require(index.visible.size()==1 && index.visible.front()->second.sources==3,
                    "Trashing a destination failed to restore its wanted references");
                app.switchSubwiki(1);app.go(View::Wanted);
            }
            if(n==15) {
                require(index.visible.size()==1 && index.visible.front()->first=="southport",
                    "A missing remote article must appear in the destination subwiki");
                app.db().save({"south","Southport","A fishing town."});app.reload();
            }
            if(n==17) {
                require(index.visible.empty() && !index.links,"Empty backlog retained stale entries");
                dashboardCapture="wanted-empty";
                log("PASS wanted session restore, creating a page, backlink conversion, trash, empty list and destination scope.");
            }
            if(n==18) {
                Page p{"list","Gazetteer",""};
                for(int i=0;i<10000;++i)p.body+="[Village "+std::to_string(i)+"]\n";
                app.db().save(p);app.refreshAfterCommand();
            }
            if(n==21) {
                auto sheet=ui::FindWindowByName("Meditations")->DC.ChildWindows.back();
                require(index.visible.size()==10000 && sheet->ScrollMax.y>520000 && io.MetricsRenderVertices<50000,
                    "Large wanted list truncated or offscreen entries drawn");
                ui::SetScrollY(sheet,sheet->ScrollMax.y);
            }
            click(24,x+75,app.height-77);
            if(n==28) {
                require(tab.wantedExpanded=="village 9999" && index.lines.size()==1,"Last missing article was unreachable");
                log("PASS 10,000 wanted articles, refreshed list, scrolling and last passage.");
                closeRequested=true;
            }
            return;
        }
        click(3,92,app.height<850?307.f:337.f);
        if(n==6) {
            require(app.view==View::Wanted && app.tabTitle(app.currentTab)=="Wanted articles","Sidebar did not open Wanted articles");
            require(index.visible.size()==7 && index.links==15,"Wanted includes code, URLs, existing aliases, missing sections, Trash or other wikis");
            require(index.visible[0]->first=="northwatch" && index.visible[1]->first=="amber coast" &&
                index.visible[2]->first=="bell tower" && index.visible[3]->first=="café du port",
                "Wanted ranking must count unique articles and break ties by title");
            auto& entry=index.visible[0]->second;
            auto& refs=entry.passages;
            require(entry.sources==3 && refs.size()==4 && refs[0].section=="Harbour" && refs[3].source.wiki==1 &&
                refs[0].source.page==refs[3].source.page,"Repeated links, headings or colliding cross-wiki IDs miscounted");
            auto& a=refs[0].source;auto& b=refs[1].source;
            require(a.context==b.context && a.label.first<b.label.first &&
                a.context.substr(a.label.first,a.label.second-a.label.first)=="the port" &&
                b.offset==app.find("ferry")->body.find("the port|NORTHWATCH"),"Repeated labels lost their positions");
            dashboardCapture="wanted";
        }
        click(8,x+88,row+23);
        if(n==11) {
            require(tab.wantedExpanded=="northwatch" && index.lines.size()==4,"Wanted did not expand every passage");
            dashboardCapture="wanted-passages";
        }
        click(13,x+95,row+53+57+68+28);
        if(n==16) {
            require(app.view==View::Read && app.id=="ferry" && !app.pendingReference &&
                app.referenceOffset==app.find("ferry")->body.find("the port|NORTHWATCH"),"Wrong source occurrence opened");
            app.navigate(false);
        }
        if(n==18)require(app.view==View::Wanted && tab.wantedExpanded=="northwatch","Back lost expanded passages");
        click(20,x+95,row+53+57+3*68+28);
        if(n==23) {
            require(app.view==View::Read && app.currentWiki==1 && app.id=="ferry" &&
                app.referenceOffset==app.find("ferry")->body.find("Atlas::Northwatch"),"Cross-wiki passage opened in the wrong wiki");
            app.switchSubwiki(2);
        }
        if(n>=25 && n<=29) {io.DisplaySize={910,800};app.scale=1.25f;app.theme(true);}
        if(n==28)dashboardCapture="wanted-compact";
        if(n==30)app.theme(false);
        click(33,x+w-120,top+26);
        if(n==35)io.AddInputCharactersUTF8("watch");
        if(n==38)require(index.visible.size()==1 && tab.wantedFilter=="watch" && tab.wantedExpanded.empty(),
            "Filtering missing titles failed");
        click(40,x+88,row+23);
        if(n==43) {
            require(tab.wantedExpanded=="northwatch" && int(app.db().history().size())==oldVersion,
                "Review changed article history or lost expanded title");
            log("PASS wanted ranking, aliases, section links, excerpts, exact source jumps, filtering, Back and cross-wiki references.");
            closeRequested=true;
        }
    }
