    Rect tocTitle{};
    void tocInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.04f;
        app.scale=1;
        auto& doc=app.reading;
        const string body="! By genre\n<<toc>>\n\n<<toc \"My Writings\" heading=\"Correspondence\" count>>";
        if(n==1) {
            useTestClipboard();
            io.AddFocusEvent(true);
            app.theme(false);
            auto save=[&](string id,string title,Strings tags,string text="",bool deleted=false) {
                Page p{id,title,text};
                p.tags=std::move(tags);p.deleted=deleted;
                return app.db().save(p);
            };
            auto dated=[&](string title,string tag,string created,string updated) {
                Page p{uuid(),title,"",created+"-01-01T00:00:00Z",updated+"-01-01T00:00:00Z"};
                p.tags={tag};
                app.db().save(p,SaveMode::FinishDraft);
            };
            app.saveSubwiki("Archive",false);
            save("foreign","Shelf",{},"<<toc Shelf count sort=created>>\n<<toc Shelf also=\"Featured\" count>>");
            Page remote{"essays","Remote essay","","2001-01-01T00:00:00Z"};
            remote.tags={"Shelf","Featured"};
            remote.fields={{"Stage","Draft, Published"}};
            app.db().save(remote);
            save("field-source","By stage",{},"<<toc field=\"Stage=Published\" flat>>");
            dated("Another essay","Shelf","2002","2003");
            app.saveSubwiki("Notebook",false);
            save("root","Writings",{"TableOfContents","Coast"},body);
            save("poetry","Poetry",{"writings"});
            save("essays","Essays",{"WRITINGS","Essays"});
            save("walk","A long walk",{"Essays","Poetry","Coast"});
            save("coast","Coast",{"A long walk"});
            save("letters","Letters",{"My Writings"});
            save("discard","Discard",{"Writings"},"",true);
            save("preview","Preview",{},"{{Archive::Shelf}}");
            dated("Arcade","Gaming: All","2002","2003");
            dated("Board","gaming: all","2001","2004");
            dated("Zulu","Board","2001","2003");
            dated("Alpha","Board","2002","2004");
            save("discard-game","Gone",{"Gaming: All"},"",true);
            save("one","One",{"Library","Platform: Arcade","Tier 0","Played"});
            save("two","Two",{"Library","Platform: Arcade","Tier 1"});
            save("three","Three",{"Library","Platform: Arcade"});
            save("four","Four",{"Library","Tier 0","Played"});
            save("nested","Nested",{"One"});
            save("lost","Lost",{"Library","Platform: Arcade","Tier 0","Played"},"",true);
            auto fieldPage=[&](string id,string title,Strings tags,Fields fields,bool deleted=false) {
                Page p{id,title,""};
                p.tags=std::move(tags);p.fields=std::move(fields);p.deleted=deleted;
                app.db().save(p);
            };
            fieldPage("game1","First game",{"Games"},{{"Year","2000, 2004"},{"Platform","Amiga, PC"},
                {"Bucket List","Tier 1, Tier 2"},{"Genre","\"Action, adventure\", Puzzle"}});
            fieldPage("game2","Second game",{},{{"Game year","2004"},{"Platform","Amiga"},{"Genre","Puzzle game"}});
            fieldPage("hybrid","Another game",{"Games"},{{"Year","2004"},{"Game year","2004"},{"Platform","PC"}});
            fieldPage("movie","A film",{"Films"},{{"Year","2004"},{"Stage","Draft"}});
            fieldPage("gone","Deleted game",{"Games"},{{"Year","2004"},{"Platform","Amiga"}},true);
            save("game-child","Guide",{"First game"});
            auto old=save("old","Older",{});
            save("filters","Filters",{},"<<toc Library also=\"Older\" heading=\"Older\" exclude=\"older\">>");
            save("or-rename","Field renames",{},"<<toc field=\"Older=Older\" or \"Older\" exclude-field=\"Status=Older\">>");
            const string suffix=" flat heading=\"Older\" count sort=created reverse>>\r\n```\n<<toc Older>>\n```\n<<toc>>";
            save("index","Index",{},"<<toc Older"+suffix);
            save("child","Child",{"Older"});
            old.title="Old \"notes\"";
            app.db().save(old);
            auto renamed=syntax::tocArgument(old.title,true);
            require(app.db().get("or-rename")->body=="<<toc field=\"Older=Older\" or "+renamed+
                " exclude-field=\"Status=Older\">>","Rename missed a tag alternative or touched a field");
            require(app.db().get("filters")->body=="<<toc Library also="+renamed+" heading=\"Older\" exclude="+renamed+">>",
                "Rename missed a filter or rewrote the label");
            require(app.db().get("index")->body=="<<toc \"Old \"\"notes\"\"\""+suffix &&
                app.db().get("child")->tags==Strings{old.title},"Rename lost the tag, quotes, suffix or literal code");
            app.reload(true);
            auto prepare=[&](string text,bool live=true) {
                app.prepareReading(Page{"fixture","Writings",text},live);
            };
            const string master="<<toc \"Gaming: All\" heading=\"Master list\" count>>";
            const string games="<<toc \"Games\" field=\"Year=2004\" or field=\"Game year=2004\" heading=\"By year\" count>>";
            prepare(games);
            require(doc.text=="By year (3 items)\nAnother game\nFirst game\nGuide\nSecond game\n",
                "Field alternatives lost a title, counted a duplicate, included a film or hid a child");
            prepare("<<toc field=\"PLATFORM=amiga\" field=\"Bucket List=tier 2\" also=\"Games\" flat>>");
            require(doc.text=="First game\n","Combined field, value list and tag filters failed");
            prepare("<<toc field=\"Platform=Amiga\" exclude-field=\"Bucket List=Tier 1\" flat>>");
            require(doc.text=="Second game\n","Negative field condition failed on absent or multi-valued fields");
            prepare("<<toc field=\"Genre=Action, adventure\" or \"Games\" flat reverse>>");
            require(doc.text=="First game\nAnother game\n","Quoted field value, tag union or ordering failed");
            prepare("<<toc field=\"Genre=Puzzle\" flat>>");
            require(doc.text=="First game\n","Field filter accepted a substring");
            prepare("<<toc field=\"Genre=unknown\" heading=\"Missing\" count>>");
            require(doc.text=="Missing (0 items)\nNo pages match these filters.\n","Empty field query has the wrong notice");
            prepare("<<toc field=\"Year=2004\" exclude=\"Films\" flat>>");
            require(doc.text=="Another game\nFirst game\n","Tag exclusion on a field root failed");
            prepare("<<toc field=\"Year=2004\" or>>\n<<toc Games or flat>>\n<<toc field=\"=bad\">>\n"
                "<<toc Games field=\"Year=\">>\n<<toc field=Year>>\n<<toc Games exclude-field=\"oops\">>");
            require(doc.entries.empty(),"Invalid field condition broadened the list");
            prepare(games,false);
            require(doc.text==games+"\n" && doc.entries.empty(),"Field list expanded inside History");
            prepare("{{Archive::By stage}}");
            require(doc.entries.size()==1 && doc.text.find("Remote essay")!=string::npos,
                "Embedded field list did not use the remote wiki");
            prepare(master);
            bool generated=false;
            require(doc.text=="Master list (2 items)\nArcade\nBoard\nAlpha\nZulu\n" &&
                doc.sourceAt(5,&generated)==0 && generated && !doc.entries[1].open,
                "Master list counted descendants, trash, or lost its source position");
            prepare("<<toc \"Gaming: All\" expanded sort=created count heading=\"My \"\"games\"\"\">>");
            require(doc.text=="My \"games\" (2 items)\nBoard\nZulu\nAlpha\nArcade\n" && doc.entries[0].open,
                "Nested creation order, escaped heading or expanded mode failed");
            prepare("<<toc \"Gaming: All\" reverse sort=modified>>\n<<toc \"Gaming: All\" flat>>");
            require(doc.text=="Board\nAlpha\nZulu\nArcade\nArcade\nBoard\n",
                "Modified order, reversal or independent lists failed");
            prepare("<<toc \"Gaming: All\" flat reverse heading=\"Games\">>");
            require(doc.text=="Games\nBoard\nArcade\n","Heading alone or reverse title order failed");
            prepare("<<toc Missing count>>");
            require(doc.text.starts_with("Missing (0 items)\nNo pages tagged"),"Empty list missed its count");
            prepare("<<toc Library also=\"platform: ARCADE\" count also=\"Tier 0\" expanded also=\"Played\">>");
            require(doc.text=="Library (1 item)\nOne\nNested\n" && doc.entries[0].open,
                "Required tags, filtered count or nested branch failed");
            prepare("<<toc Library exclude=\"tier 1\" also=\"Platform: Arcade\" heading=\"Untiered\" exclude=\"Tier 0\" count>>");
            require(doc.text=="Untiered (1 item)\nThree\n","Combined exclusions or required tag failed");
            prepare("<<toc Library also=\"Tier 0\" reverse count flat>>");
            require(doc.text=="Library (2 items)\nOne\nFour\n","Filtering disturbed reverse order or flat mode");
            prepare("<<toc Library also=\"Played\" exclude=\"played\" count>>");
            require(doc.text=="Library (0 items)\nNo pages match these tags.\n","Conflicting filters showed matches");
            prepare("<<toc Library also=Played>>\n<<toc Library exclude=\"\">>\n<<toc Library also=\"Tier 0\"flat>>");
            require(doc.entries.empty(),"Malformed tag filters broadened the list");
            prepare(master,false);
            require(doc.text==master+"\n","History rendered a live count");
            prepare("<<toc Writings heading=\"x\"count>>\n<<toc Writings count count>>\n"
                "<<toc Writings sort=modified sort=created>>\n<<toc Writings heading=\"open>>\n"
                "<<toc Writings heading=\"x\" heading=\"y\">>\n<<toc Writings sort=unknown>>");
            require(doc.entries.empty(),"Malformed options expanded");
            prepare("<<toc Old>>");
            require(doc.entries.empty() && doc.text.find("No pages tagged")!=string::npos,"Missing tag had no empty state");
            prepare("<<toc \"Old \"\"notes\"\"\" flat>>");
            require(doc.text=="Child\n","Quoted renamed tag did not resolve");
            prepare("<<toc Writings flat>>");
            require(doc.text=="Essays\nPoetry\n" && !doc.entries[0].branch,"Flat list included nested or trashed pages");
            prepare("<<toc Writings>>\n  <<toc \"Writings\" expanded>>  \r\n");
            const string tree="Essays\nA long walk\nCoast\nPoetry\nA long walk\nCoast\n";
            require(doc.text==tree+tree && !doc.entries[0].open && doc.entries[6].open && doc.entries[7].open &&
                !doc.entries[2].branch && doc.entries[2].level==2,"Tree sort, independent modes, shared descendant or cycle failed");
            prepare("See <<toc>>\n`<<toc>>`\n```\n<<toc>>\n```\n\"\"\"\n<<toc>>\n\"\"\"\n"
                "<<tocx>>\n<<toc \"unterminated>>\n<<toc A unknown>>\n<<toc Writings flat expanded>>");
            require(doc.entries.empty() && doc.text.find("<<toc A unknown>>")!=string::npos,
                "Literal or malformed block expanded");
            prepare("<<toc>>",false);
            require(doc.text=="<<toc>>\n" && doc.entries.empty(),"A historical revision displayed current tags");
            require(syntax::excerpt("First\n<<toc \"[[Missing]]\">>\nLast")=="First Last" &&
                SearchInfo(Page{"words","Words","One word\n<<toc Writings>>"}).words==2,
                "Generated contents leaked into excerpts or word counts");
            app.go(View::Read,"root");
            return;
        }
        auto click=[&](int tick,float x,float y) {
            if(n<tick-1 || n>tick+1)return;
            io.AddMousePosEvent(x,y);
            if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
        };
        auto ctrl=[&](int tick,ImGuiKey key) {
            if(n==tick || n==tick+1) {
                io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
                io.AddKeyEvent(key,n==tick);
            }
        };
        auto locate=[&](string_view label) {
            const auto& s=app.selection;
            for(auto& r:s.runs)if(string_view(s.content).substr(r.begin,r.end-r.begin)==label)return r.bounds;
            throw std::runtime_error("Missing contents title: "+string(label));
        };
        ctrl(4,ImGuiKey_A);
        if(n==6) {
            require(doc.entries.size()==7 && doc.entries[1].hidden && !doc.entries[6].hidden &&
                app.selection.content.find("Essays\nPoetry")!=string::npos &&
                app.selection.content.ends_with("Correspondence (1 item)\nLetters"),
                "Default or multiword tag failed, or hidden text was selected");
            tocTitle=locate("Essays");
        }
        click(8,tocTitle.x-19,tocTitle.y+17);
        if(n==11) {
            require(doc.entries[0].open && !doc.entries[1].hidden && doc.entries[2].hidden && doc.entries[4].hidden,
                "Expanding did not reveal exactly one level");
            dashboardCapture="toc";
        }
        click(13,tocTitle.x-19,tocTitle.y+17);
        if(n==16) {
            require(!doc.entries[0].open && doc.entries[1].hidden,"Collapse left a child visible");
            app.foldAll(true);
            app.articleFind.open=true;app.articleFind.term="Coast";
        }
        if(n==20) {
            bool generated=false;
            auto& search=app.articleFind;
            require(search.matches.size()==2 && doc.sourceAt(search.matches[0].first,&generated)==body.find("<<toc>>") &&
                generated && !app.folds.sections[0].collapsed && !doc.entries[2].hidden && doc.entries[5].hidden,
                "Find missed a branch, opened a sibling, or pointed inside unrelated source");
            search={};app.foldAll(false);
        }
        ctrl(22,ImGuiKey_A);
        ctrl(25,ImGuiKey_C);
        if(n==28) {
            require(clipboard.find("Essays\n\tA long walk\n\t\tCoast\nPoetry")!=string::npos,
                "Copy lost contents nesting or included collapsed descendants");
            tocTitle=locate("Coast");
        }
        click(30,tocTitle.x+10,tocTitle.y+14);
        if(n==33) {
            require(app.id=="coast" && app.db().history("root").size()==1,"Title click failed or rewrote the host");
            app.edit("root");app.preview=true;app.theme(true);
        }
        if(n==36) {
            require(doc.entries.size()==7 && app.editPage.body==body,"Editor preview lost contents or changed source");
            dashboardCapture="toc-preview";
        }
        if(n==38) {
            app.theme(false);app.go(View::Read,"preview");
        }
        ctrl(41,ImGuiKey_A);
        if(n==44) {
            require(doc.entries.size()==3 && doc.text.find("Shelf (2 items)\nRemote essay\nAnother essay\nShelf (1 item)\nRemote essay")!=string::npos,
                "Embed used the host's tags, ignored filters or lost creation dates");
            tocTitle=locate("Remote");
        }
        click(46,tocTitle.x+8,tocTitle.y+12);
        if(n==50) {
            require(app.subwikis[app.currentWiki].name=="Archive" && app.id=="essays","Embedded title opened the wrong subwiki");
            app.edit({},"Draft");app.preview=false;
        }
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2),top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        click(55,x+342,top+147);
        click(59,x+385,top+130+36+7+105+34+35*3+17);
        if(n==63) {
            require(app.editPage.body=="<<toc>>","Insert missed the title-based contents block");
            log("PASS inline contents, all modes, cycles, shared pages, clicks, search, copy, preview, embeds, rename and Insert.");
            closeRequested=true;
        }
    }
