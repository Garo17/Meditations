    void referenceInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;io.DeltaTime=.04f;
        auto& doc=app.reading;
        if(n==1) {
            io.AddFocusEvent(true);app.theme(false);
            app.saveSubwiki("Field notes",false);
            app.db().save({"harbour","Tide table","High water at six."});
            app.db().save({"log","Survey log","! Coast\nWe found a [[Tide table]] here.[^1]\n"
                "!! Wildlife\nThree herons on the east bank.\n! Inland\nHidden passage\n[^1]: Measured from shore."});
            app.db().save({"foreign","Crossing","{{Atlas::Old station}}"});
            app.saveSubwiki("Atlas",false);
            auto p=app.db().save({"station","Old station","The first trains arrived in 1890."});
            app.db().save({"plan","Station plan","{{Old station}}\n`{{Old station}}`"});
            p.title="Railway station";app.db().save(p);
            require(app.db().get("plan")->body=="{{Railway station}}\n`{{Old station}}`" &&
                app.library.subwiki(app.subwikis[1].id).get("foreign")->body=="{{Atlas::Railway station}}",
                "Page rename did not retarget local and remote embeds safely");
            app.db().save({"harbour","Harbour walk","Start at the quay.[^1] Follow the old track.[@guide, p. 6]\n"
                "{{Field notes::Survey log#Coast}}\n{{Old station}}\n"
                "The last boat leaves at dusk.[@guide]\n\n[^1]: Allow an hour for the walk.\n"
                "[@guide]: R. Grey, *Coastal paths*, 1927. [[Station plan]] · [Archive](https://example.org)"});
            app.db().save({"cycle","Circular","{{Loop}}\n{{No such place}}\n{{Railway station#Missing}}\n"
                "See [^unknown].\n[^unused]: Keep me.\n[^unused]: Keep this too.\n```\n{{Literal}} [^ignore]\n```"});
            app.db().save({"loop","Loop","{{Circular}}"});
            app.reload(true);app.go(View::Read,"harbour");
            require(app.wanted.articles.size()==1 && app.wanted.articles.contains("no such place") &&
                app.linkedFrom.at(app.byId.at("station")).size()==4,"Embeds and note IDs confused backlinks or Wanted");
            require(SearchInfo(Page{"test","Test","Three small words.[^n]\n{{Other page}}\n[^n]: One more."}).words==5,
                "A marker or embedded article inflated word count");
            return;
        }
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2),top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        float body=top+std::clamp(w*.062f,38.f,54.f)+22+51+23;
        auto click=[&](int tick,float a,float b) {
            if(n<tick-1 || n>tick+1)return;
            io.AddMousePosEvent(a,b);
            if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
        };
        if(n==4) {
            require(doc.scopes.size()==3 && doc.text.find("Three herons")!=string::npos &&
                doc.text.find("Hidden passage")==string::npos && doc.text.find("first trains")!=string::npos,
                "Alias, section bounds or nested subsection failed");
            require(doc.notes.size()==3 && doc.markers.size()==4 && doc.notes[0].preview=="Allow an hour for the walk." &&
                doc.notes[2].preview=="Measured from shore." && doc.markers.at(doc.text.find("[@guide,")).label=="[2, p. 6]" &&
                doc.markers.at(doc.text.find("[@guide]")).note==1,"Wrong note scope, order or locator");
            dashboardCapture="references";
        }
        click(6,x+19+app.measure(app.f.sans,21,"We found a ")+15,body+31+10+37+7+15);
        if(n==9) {
            require(app.currentWiki==1 && app.id=="harbour" && app.find("harbour")->title=="Tide table",
                "Embedded link used host wiki instead of source wiki");
            app.switchSubwiki(2);
        }
        if(n==11) {
            auto p=*app.find("station");p.body="A new station opened in 1903.";app.db().save(p);app.reload();
        }
        if(n==13) {
            require(doc.text.find("new station")!=string::npos && app.db().history("harbour").size()==1,
                "Live embed was stale or changed the host history");
            app.articleFind.open=true;app.articleFind.term="herons";
        }
        if(n==16) {
            require(app.articleFind.matches.size()==1 && doc.sourceAt(app.articleFind.matches[0].first)==
                app.find("harbour")->body.find("Field notes::"),"Find lost the host offset of an embed");
            app.go(View::Read,"cycle");
        }
        if(n==18)dashboardCapture="reference-errors";
        if(n==19) {
            auto has=[&](string_view s){return std::any_of(doc.rows.begin(),doc.rows.end(),[&](auto& r){return r.problem.starts_with(s);});};
            require(has("Circular") && has("Page not found") && has("Heading not found") && has("Missing definition") &&
                has("Unused") && has("Duplicate") && doc.markers.size()==1,"Missing embed or reference diagnostics");
            string longPage="A note.[^a]\n";
            for(int i=0;i<45;++i)longPage+="An intervening paragraph.\n";
            longPage+="Second.[^a]\n[^a]: A distant note.";
            app.db().save({"long","Long walk",longPage});app.reload();app.go(View::Read,"long");
        }
        click(23,x+app.measure(app.f.sans,21,"A note.")+10,body+11);
        if(n==27)require(app.sheetScroll>720 && doc.jump==string::npos,"Note did not jump to its definition");
        click(29,x+20,body+47*31+79+13-app.sheetScroll);
        if(n==29)dashboardCapture="note-destination";
        if(n==33) {
            require(app.sheetScroll<210,"Return arrow did not return to the cited passage");
            app.edit({},"Draft");
        }
        if(n==40)io.AddInputCharactersUTF8("{{Railw");
        if(n==43)require(app.completion.embed && app.completion.options==Strings{"Railway station"},"Embed completion failed");
        if(n==44 || n==45)io.AddKeyEvent(ImGuiKey_Tab,n==44);
        if(n==47) {
            require(app.editPage.body=="{{Railway station}}","Embed completion inserted incorrect delimiters");
            io.AddInputCharactersUTF8("\nA statement.");
        }
        click(51,x+342,top+147);
        if(n==54)dashboardCapture="reference-insert";
        click(56,x+385,top+130+36+7+35+17);
        if(n==59)dashboardCapture="inserted";
        if(n==60) {
            require(app.editPage.body.ends_with("A statement.[^1]\n\n[^1]: Add a note"),"Insert menu missed footnote or damaged body");
            io.AddInputCharactersUTF8("From a diary.");
        }
        if(n==63) {
            require(app.editPage.body.ends_with("[^1]: From a diary."),"Footnote placeholder not selected");
            app.flush();
            app.edit({},"Sources");
        }
        if(n==67)io.AddInputCharactersUTF8("A second statement.");
        click(70,x+342,top+147);
        click(74,x+385,top+130+36+7+70+17);
        if(n==78) {
            require(app.editPage.body.ends_with("statement.[@1]\n\n[@1]: Author, title, year"),"Citation insertion failed");
            io.AddInputCharactersUTF8("A. Writer, Memoirs.");
        }
        if(n==81) {
            require(app.editPage.body.ends_with("[@1]: A. Writer, Memoirs."),"Citation placeholder not selected");
            app.restoreCaret=1;
        }
        click(84,x+342,top+147);
        if(n==87)dashboardCapture="reuse";
        click(89,x+385,top+130+36+7+105+34+17);
        if(n==93) {
            require(app.editPage.body=="A[@1] second statement.[@1]\n\n[@1]: A. Writer, Memoirs.",
                "Use again moved the caret or duplicated the source definition");
            app.preview=true;
        }
        if(n==96) {
            require(doc.notes.size()==1 && doc.markers.size()==2,"Preview did not share repeated citation");
            app.flush();app.go(View::Read,"harbour");
        }
        if(n>=98){app.theme(true);io.DisplaySize={930,865};app.scale=1.25f;}
        if(n==101) {
            dashboardCapture="references-dark";
            log("PASS live page and section embeds, nested headings, cross-wiki links, rename, source refresh, scoped footnotes, citations, jumps, completion and Insert.");
            closeRequested=true;
        }
    }

    int statStep=0;
    void statisticsInput(App& app) {
        bool reopen=mode.find("--statistics-reopen")!=string::npos;
        auto& io=ui::GetIO();
        app.scale=1;
        if(n==1) {
            io.AddFocusEvent(true);app.theme(false);
            if(reopen) {require(app.view==View::Statistics && app.id=="trail","Article statistics did not reopen");return;}
            app.saveSubwiki("Walking journal",false);
            auto save=[&](Page p,string day) {
                p.updated=day+"T12:00:00.000Z";
                return app.db().save(p,SaveMode::FinishDraft);
            };
            auto p=save({"trail","The old trail","Two words."},"2024-10-05");
            p.body="Four words beside water.";p=save(p,"2025-02-05");
            p.body="At the jetty.[^1]\n[^1]: Low tide.";save(p,"2025-04-08");
            save({"map","Map of the valley","[The old trail] [The old trail]"},"2025-01-08");
            save({"guide","Visitor guide","{{The old trail}}"},"2025-05-02");
            save({"lake","Lake district","Water."},"2025-03-05");
            Page removed{"out","Removed","[The old trail]"};removed.deleted=true;save(removed,"2025-05-09");
            app.reload();app.go(View::All);
            return;
        }
        require(n<1200 && app.stats.error.empty(),"Statistics failed to load");
        if(app.view==View::Statistics && !app.stats.report)return;
        int step=++statStep;
        auto& tab=app.tabs.at(app.currentTab);
        if(reopen) {
            if(step==3) {
                require(tab.metric==1 && app.stats.report->articles.at("trail").history.words==5,"Statistics settings lost");
                auto page=*app.find("trail");page.body="One.";app.db().save(page);app.refreshAfterCommand();
            }
            if(step==6) {
                require(app.stats.report->all.words==8 && app.stats.report->articles.at("trail").history.words==1,
                    "Statistics did not refresh after edit");
                log("PASS article statistics, saved view and invalidation after edits.");
                closeRequested=true;
            }
            return;
        }
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2),top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        auto click=[&](int tick,float a,float b) {
            if(step<tick-1 || step>tick+1)return;
            io.AddMousePosEvent(a,b);
            if(step>=tick)io.AddMouseButtonEvent(0,step==tick);
        };
        click(3,x+w-80,top+23);
        if(step==7) {
            require(app.view==View::Statistics && app.stats.report.has_value(),"All pages statistics button failed");
            auto& r=*app.stats.report;
            require(r.all.words==12 && r.all.versions==6 && r.all.days.size()==6 && r.articles.size()==4 &&
                r.order.front()=="trail" && r.articles.at("trail").incoming==2,
                "Stats counted Trash, duplicate links, transcluded words or every old version");
            require(r.all.months.at(2025*12+1).words==10 && r.all.months.rbegin()->second.pages==4,"Growth calculation failed");
            dashboardCapture="statistics";
        }
        click(9,x+w-135,top+220);
        if(step==12)require(tab.metric==1,"Words chart control failed");
        click(14,x+84,top+566);
        if(step==17) {
            require(app.id=="trail" && app.view==View::Statistics,"Ranked article detail failed");
            dashboardCapture="article-statistics";
        }
        click(19,x+w-46,top+220);
        if(step>=22) {io.DisplaySize={920,883};app.scale=1.25f;app.theme(true);}
        if(step==25) {
            require(tab.metric==1,"Individual growth tab failed");
            dashboardCapture="statistics-dark";
            log("PASS subwiki statistics, local revision months, word growth, rankings, and individual charts.");
            closeRequested=true;
        }
    }
