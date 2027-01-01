    bool commandsSeed=mode.find("--commands-seed")!=string::npos;
    bool commandsLive=mode.find("--commands-live")!=string::npos;
    ULONGLONG commandsStart=GetTickCount64();
    void commandsInput(App& app) {
        auto& db=app.db();
        if(commandsSeed) {
            Page gate{"gate","East gate","First visit"};
            gate.tags={"Walks"};gate.fields={{"Year","2017"}};
            gate.tiddlyFields={{"extra","keep me"}};gate.favorite=true;
            db.save(gate);
            Page walk{"directions","Directions","[[East gate]]"};
            walk.tags={"East gate"};db.save(walk);
            db.save({"west","West gate","Other entrance"});
            Page retired{"retired","Retired","No longer here"};
            retired.deleted=true;db.save(retired);
            db.addSubwiki({"travel","Travel"});
            auto remote=db.subwiki("travel");
            remote.save({"gate","East gate","Local page. [[Main::East gate]]"});
            auto draft=remote.save({"pending","Notebook","[[Main::West gate]]"});
            draft.body+=" Work in progress.";remote.checkpoint(draft);
            app.reload(true);
            app.go(View::History,"gate");
            closeRequested=true;
            return;
        }
        require(GetTickCount64()-commandsStart<17000,"Timed out waiting for the command client");
        if(n==1) {
            app.theme(false);
            auto remote=db.subwiki("travel");
            auto gate=db.get("gate");
            require(gate && gate->title=="Garden gate" && gate->body=="Second visit" && gate->favorite &&
                gate->tiddlyFields.at("extra")=="keep me" && gate->fields.at("Year")=="2017" &&
                gate->tags==Strings{"Walks"},"Command lost metadata");
            require(db.history("directions").back().byCodex && db.get("directions")->tags==Strings{"Garden gate"} &&
                remote.history("gate").back().byCodex && remote.get("gate")->body=="Local page. [[Main::Garden gate]]",
                "Missing local or remote rename revision");
            auto pending=remote.recover();
            require(pending && pending->body=="[[Main::West gate]] Work in progress." && pending->version==2 &&
                db.history("west").size()==1,"Blocked command modified a draft or leaked a revision");
            app.go(View::History,"gate");
            require(app.log.size()==2 && !app.log[0].byCodex && app.log[1].byCodex && app.prior[1]==0 &&
                app.log[1].description(&app.log[0])=="Edited title, text","Wrong desktop history");
            Database imported(home()/L"Imported",{});
            imported.importBackup(db.backup());
            require(imported.history("gate").back().byCodex,"Lost attribution on backup import");
        }
        if(n==3) {app.pick=1;app.fullRevision=false;app.go(View::Revision);}
        if(n==5)writeFile(home()/L"ready","ready");
        if(n>5 && app.view==View::Revision && app.log.size()==3) {
            require(app.pick==1 && app.log[2].byCodex && app.find("gate")->body=="Third visit" &&
                app.log[app.pick].body=="Second visit","Open revision moved or reader did not refresh");
            app.edit("gate");
            writeFile(home()/L"editing","editing");
        }
        if(app.view==View::Edit && fs::exists(home()/L"finished")) {
            require(app.editPage.body=="Third visit" && db.history("gate").size()==3,"Command raced active editor");
            app.go(View::History,"gate");
            auto restored=app.log[1];
            restored.version=app.find("gate")->version;
            app.saveNewState(restored,2);
            auto logEntries=db.history("gate");
            require(logEntries.size()==4 && !logEntries.back().byCodex && logEntries.back().from==2 &&
                app.find("gate")->body=="Second visit","Restore lost history or inherited attribution");
            log("PASS live command refresh, desktop History, backup, reference edits, draft protection and restore.");
            closeRequested=true;
        }
    }
