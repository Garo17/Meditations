    int searchStep=0;
    void discoverInput(App& app) {
        auto& io=ui::GetIO();
        auto& d=app.discovery;
        auto spec=[&]()->SearchSpec& {return app.tabs.at(app.currentTab).discovery;};
        if(n==1) {
            io.AddFocusEvent(true);
            app.scale=1;app.theme(false);
            if(reopenDiscovery) {
                require(app.view==View::Discover && d.saved.size()==1 && spec()==d.saved[0].spec,
                    "Saved criteria or Discover session lost at restart");
            } else {
                checkMeaning();
                app.saveSubwiki("Expedition log",false);
                app.db().save({"bend","Rivershore","Silt samples from the northern bank, taken just below the footbridge."});
                app.saveSubwiki("Field notes",false);
                Page p{"bend","Rivershore birds","Two herons stood in the reeds by the landing."};
                p.created="2022-01-14T12:00:00.000Z";p.updated="2024-03-19T12:00:00.000Z";
                p.tags={"Birds"};p.fields={{"Year","2022"},{"Habitat","Wetlands, River bank"}};
                app.db().save(p,SaveMode::FinishDraft);
                Page bank{"bridge","The old railway bridge","The rivershore path turns west where the two streams meet."};
                bank.fields={{"Survey date","May"}};app.db().save(bank);
                app.db().save({"walks","Winter walks","A snowy hike through the forest."});
                app.db().save({"cold","Cold weather trekking","A woodland trail."});
                Page removed{"gone","Rivershore path","Closed."};removed.deleted=true;app.db().save(removed);
                app.reload(true);
                app.go(View::All);
                SearchInfo info(p);
                require(info.words==9 && SearchInfo(Page{"x","Title","!! The [[old pier|A lengthy hidden title]]."}).words==3,
                    "Article length counted hidden markup");
                SearchSpec range;
                range.createdFrom=range.createdTo=info.created;
                range.modifiedFrom=range.modifiedTo=info.modified;
                range.minWords=range.maxWords="9";
                range.missing="Survey date";
                require(SearchQuery(range,{}).matches(p) && !SearchQuery(range,{}).matches(bank),
                    "Date, length or missing-field boundary failed");
                range.createdTo="2022-02-29";
                require(!SearchQuery(range,{}).problem.empty(),"Accepted impossible date");
                app.query="YEAR:>=2020 created:<2023-01-01 modified:>=2023-01-01 words:9 missing:\"Survey date\" habitat:\"river bank\"";
                App::CollectionLayout layout;
                app.filterCollection(layout);
                require(layout.rows.size()==1 && app.pages.at(layout.rows[0].page).id=="bend",
                    "Combined Ctrl+K search filters failed");
                app.query.clear();
            }
            return;
        }
        require(n<2000 && d.error.empty(),d.error.empty()?"Discovery search timed out":d.error.c_str());
        if(!reopenDiscovery && (n==3 || n==4)) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==3);io.AddKeyEvent(ImGuiMod_Shift,n==3);io.AddKeyEvent(ImGuiKey_F,n==3);
        }
        if(!reopenDiscovery && n<6)return;
        if(app.view==View::Discover && d.applied!=spec())return;
        int step=++searchStep;
        auto room=app.width-app.left;
        auto w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float right=app.left+std::round((room-w)/2)+w;
        float top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        auto click=[&](int tick,float x,float y) {
            if(step<tick-1 || step>tick+1)return;
            io.AddMousePosEvent(x,y);
            if(step>=tick)io.AddMouseButtonEvent(0,step==tick);
        };
        if(reopenDiscovery) {
            if(step==2) {
                require(spec().all && spec().missing=="Survey date" && d.rows.size()==2,
                    "Reopened search failed to re-evaluate its filters");
                app.db().save({"fresh","Another rivershore","A recently surveyed bend in the river."});
                app.reload(true);
            }
            if(step==4) {
                require(d.rows.size()==3,"Edited wiki left stale search results");
                spec()={};spec().text="rivershore";spec().all=false;
            }
            if(step==6) {
                require(d.rows.size()==3,"This-subwiki scope leaked across wikis or included trash");
                spec()=d.saved[0].spec;
            }
            if(step==8) {
                app.openReplace();
                const auto& r=app.tabs[app.currentTab].replacement;
                require(r.onlyResults && r.results.size()==3 && r.find=="rivershore",
                    "Replacement was not limited to matching wiki and page ID pairs");
                app.navigate(false);
            }
            if(step==10) {
                require(app.view==View::Discover && spec()==d.saved[0].spec,"Back lost discovery settings");
                app.randomPage(true);
                auto page=app.find(app.id);
                require(page && !page->deleted && key(page->title).find("rivershore")!=string::npos,
                    "Random page ignored the search scope");
                log("PASS saved searches and scope after restart, refreshed results, replacement scope and random page.");
                closeRequested=true;
            }
            return;
        }
        if(step==1)require(app.view==View::Discover && spec().all,"Ctrl+Shift+F did not search all subwikis");
        if(step==3)io.AddInputCharactersUTF8("rivershore");
        if(step==6) {
            require(d.rows.size()==3 && spec().text=="rivershore","Global search missed a wiki, counted Trash, or lost focus");
            dashboardCapture="discover";
        }
        if(step==7)io.AddInputCharactersUTF8(" habitat:\"River bank\"");
        click(8,right-55,top+142);
        if(step==11) {
            require(spec().filters,"Filters did not expand");
            require(spec().text=="rivershore habitat:\"River bank\"","Discover did not receive the field query");
            require(d.rows.size()==1 && d.catalog->items[d.rows[0].item].page.title=="Rivershore birds",
                "Discover missed an individual field value");
            spec().text="rivershore";
            spec().missing="Survey date";
            spec().minWords="5";
        }
        if(step==14) {
            require(d.rows.size()==2 && d.catalog->items[d.rows[0].item].wiki!=d.catalog->items[d.rows[1].item].wiki,
                "Fields and words did not filter both wikis");
            dashboardCapture="discover-filters";
        }
        click(16,right-50,top+20);
        click(21,right-80,top+174);
        if(step==24) {
            require(d.saved.size()==1 && d.saved[0].name=="rivershore","Save search did not persist criteria");
            app.discover(false,"walks");
        }
        if(step==27) {
            require(!d.rows.empty() && d.catalog->items[d.rows.front().item].page.id=="cold","Similar page search failed");
            dashboardCapture="similar";
        }
        click(30,right-187,top+21);
        click(34,right-244,top+101);
        if(step==37) {
            require(spec()==d.saved[0].spec && d.rows.size()==2,"Opening a saved search lost a filter");
            app.tabsChanged=true;
        }
        if(step==38)app.discovery.focus=true;
        if(step==41 || step==42)io.AddKeyEvent(ImGuiKey_Enter,step==41);
        if(step==45) {
            require(app.view==View::Read && app.id=="bend" && app.find(app.id)->title=="Rivershore" &&
                app.subwikis[app.currentWiki].name=="Expedition log" && d.saved.empty(),
                "Enter on a remote result opened the wrong wiki or leaked a saved search");
            app.switchSubwiki(app.subwikis.size()-1);
        }
        if(step>=46) {io.DisplaySize={870,740};app.scale=1.25f;app.theme(true);}
        if(step==49)dashboardCapture="discover-dark";
        if(step==51) {
            require(app.view==View::Discover && spec()==d.saved.at(0).spec,"Lost search while visiting another wiki");
            log("PASS all-subwiki search, keyboard shortcut, same ID in two wikis, date/length/missing-field filters, saved searches and similarity.");
            closeRequested=true;
        }
    }
