    // The isolated runner exercises the data commit directly so the test
    // cannot approve a confirmation dialog in a real desktop session.
    void replaceInput(App& app) {
        auto& io=ui::GetIO();
        if(n==1) {
            io.AddFocusEvent(true);
            app.theme(false);
            string example="🌿 CAfÉ cafe café";
            auto ranges=wiki::matches(example,"café",false);
            require(ranges.size()==2 && example.substr(ranges[0].first,ranges[0].second-ranges[0].first)=="CAfÉ" &&
                ranges[1].first==example.rfind("café"),"Unicode matches lost byte offsets or accent distinctions");
            app.saveSubwiki("Travel notes",false);
            app.db().save({"square","Market square","The quickest way to Café Marais is through the market."});
            app.saveSubwiki("Town archive",false);
            Page first{"square","A walk by the river","☕ Meet at Café Marais after the walk.\r\nCAFÉ MARAIS is open on Sundays."};
            first.tags={"Café Marais"};first.fields={{"Venue","Café Marais"}};
            app.db().save(first);
            app.db().save({"guide","Visitor guide","There are tables outside [[Café Marais]]."});
            Page retired{"past","Old itinerary","Café Marais"};retired.deleted=true;app.db().save(retired);
            app.reload(true);
            app.openReplace();
            auto& r=app.tabs[app.currentTab].replacement;
            r={};
            r.find="Café Marais";r.with="Café des Arts";
            r.matchCase=true;
            r.preview(app.db(),app.subwikis);
            require(r.rows.size()==2 && app.db().activePages(app.db().subwikiId()).size()==2,
                "Replacement preview included another subwiki or trash");
            for(auto& row:r.rows)require(row.hits.size()==1,"Case-sensitive replacement matched wrong spelling");
            r.matchCase=false;
            r.results.emplace(app.db().subwikiId(),"square");r.onlyResults=true;
            r.preview(app.db(),app.subwikis);
            require(r.rows.size()==1 && r.rows[0].hits.size()==2 &&
                r.rows[0].edit.after=="☕ Meet at Café des Arts after the walk.\r\nCafé des Arts is open on Sundays.",
                "Replacement changed formatting or missed a Unicode match");
            r.onlyResults=false;r.allWikis=true;
            r.preview(app.db(),app.subwikis);
            require(r.rows.size()==3 && app.db().history().size()==3,"All-wiki preview wrote edits or omitted pages");
            for(auto& row:r.rows)if(row.edit.id=="guide")row.selected=false;
        }
        if(n==5)dashboardCapture="replace";
        if(n==7) {
            auto& r=app.tabs[app.currentTab].replacement;
            auto& here=app.db();
            auto away=app.library.subwiki(app.subwikis.at(app.subwikis.size()-2).id);
            auto reject=[&] {
                bool rejected=false;
                try {r.apply(here);}catch(const std::exception&) {rejected=true;}
                require(rejected && away.history("square").size()==1 && here.history("square").size()==1,
                    "Unsafe replacement was allowed or rolled back only some pages");
            };
            auto pending=*here.get("square");pending.body+=" Pending edit.";
            here.checkpoint(pending);
            reject();
            here.checkpoint(Page{});
            r.with="Not previewed";reject();r.with="Café des Arts";
            r.apply(here);
            auto saved=*here.get("square");
            require(saved.version==2 && saved.tags==Strings{"Café Marais"} && saved.fields.at("Venue")=="Café Marais" &&
                saved.body.find("Café des Arts")!=string::npos && away.get("square")->version==2 &&
                here.get("guide")->version==1 && here.get("past")->version==1 && !r.previewed,
                "Replacement lost metadata, changed unchecked pages or added extra revisions");
            r.find="Café des Arts";r.with.clear();r.preview(here,app.subwikis);
            saved.favorite=true;here.save(saved);
            bool stale=false;
            try {r.apply(here);}catch(const std::exception&) {stale=true;}
            require(stale && away.get("square")->version==2,"Stale preview did not roll back earlier edits");
            r.preview(here,app.subwikis);
            r.apply(here);
            require(here.get("square")->body=="☕ Meet at  after the walk.\r\n is open on Sundays." &&
                away.get("square")->body=="The quickest way to  is through the market.",
                "Deleting matches damaged text around them");
            app.reload(true);
            app.go(View::Read,"guide");
        }
        if(n==10 || n==11) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==10);
            io.AddKeyEvent(ImGuiKey_H,n==10);
        }
        if(n==14) {
            require(app.view==View::Replace,"Ctrl+H failed to open Find and replace");
            log("PASS replacement preview, subwiki and result scopes, Unicode, per-page selection, history, stale edits and draft rollback.");
            closeRequested=true;
        }
    }
