    Rect cellLink{},bareURL{},namedURL{},ftpURL{},wrappedURL{};
    void formatInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.03f;
        app.scale=1;
        static const string body=
            "! ''Coastal'' survey\n"
            "* North shore\n** East bank\n*** Salt marsh\n"
            "The //first// walk was ~~cancelled~~ __rescheduled__ for ''Friday''.\n"
            "| !Place | !Area | !Notes |\n"
            "| [[Island|Atlas]] | 18 km^^2^^ | //Low tide// only |\n"
            "| Cove | 5 km^^2^^ | Bring a map and check the weather forecast before leaving. |\n"
            "\"\"\"\nHigh water\n\n\nLast light\n\"\"\"\n"
            "*Not a bullet\n**Still plain\n*Italic* and **bold**.\n"
            "| Item | Value |\n| --- | --- |\n| Code | `x|y` |\n";
        if(n==1) {
            useTestClipboard();
            io.AddFocusEvent(true);
            app.theme(false);
            require(syntax::bulletDepth("*** Deep")==3 && !syntax::bulletDepth("***") &&
                !syntax::bulletDepth("**Tight") && !syntax::bulletDepth("*\tTabbed") &&
                !syntax::bulletDepth("*No space"),"A list must have a space after its marker");
            auto table=syntax::tableRow("| !Place | [[Map|Atlas]] | `a|b` ||");
            require(table.cells.size()==4 && table.cells[0].header && table.cells[0].text=="Place" &&
                table.cells[1].text=="[[Map|Atlas]]" && table.cells[2].text=="`a|b`" &&
                table.cells.back().text.empty(),"Link, code or empty table cell split incorrectly");
            require(syntax::tableRow("|Title|Year|h").cells[1].header &&
                syntax::tableRow("|---|:---:|").divider && syntax::tableRow("| unfinished").cells.empty(),
                "A table header, rule or incomplete row was misread");
            require(syntax::excerpt("** Item\n|!Title|!Year|\n|[[Leaf|Book]]|''2025''|")=="Item Title Year Leaf 2025",
                "Excerpt included table markup, link target or bullet markers");
            require(syntax::excerpt("https://a.org/__a__ http://b.org //yes// `^^2^^` ~~open __incomplete")==
                "https://a.org/__a__ http://b.org yes ^^2^^ ~~open __incomplete","URI, code or incomplete markup changed");
            Strings urls;
            syntax::formatted("See (https://a.org/wiki/B_(D)). FTP://b.org/test, [ref](http://a.org/c_(d)) "
                              "[[archive|ftp://files/x]] `https://code.org`", [&](syntax::Span part,unsigned) {
                if(part.kind==syntax::Span::WebLink)urls.emplace_back(part.target);
            });
            require(urls==Strings{"https://a.org/wiki/B_(D)","FTP://b.org/test","http://a.org/c_(d)","ftp://files/x"},
                "External targets included punctuation, code, or lost nested parentheses");
            require(syntax::excerpt("<<<Author\nA<br>B<br/>C<br />D\n<<<\n`<br>` &gt;\n<<< missing")==
                "Author A B C D <br> &gt; <<< missing","Breaks, literal entities or incomplete quotation changed");
            require(syntax::excerpt("```\n<<<\n<br>\n```\n<<<\nText\n<<<Source")=="<<< <br> Text Source",
                "A fenced marker opened a quote or a closing attribution disappeared");
            require(syntax::excerpt("\"\"\"One\r\nTwo\r\n\"\"\"\r\n\"\"\"")=="One Two \"\"\"" &&
                syntax::excerpt("```\n\"\"\"\n|!Code|\n\"\"\"\n```")=="\"\"\" |!Code| \"\"\"",
                "Hard breaks lost attached text, hid an unmatched delimiter or changed fenced code");
            require(syntax::headingName("''Bold'' //Light// __Line__ ~~Done~~ km^^2^^ *old* **new**")==
                "Bold Light Line Done km2 old new","Visible heading text disagrees with reader");
            require(syntax::headingName("**bold *italic*** / ***both***")=="bold italic / both" &&
                !syntax::isTableRow("|h"),"Mixed Markdown emphasis or unfinished table rendered incorrectly");
            unsigned matched=0;
            syntax::formatted("''//__~~^^[[site|Atlas]]^^~~__//''",[&](syntax::Span s,unsigned style) {
                if(s.kind==syntax::Span::PageLink && s.target=="Atlas")matched=style;
            });
            require(matched==(syntax::Bold|syntax::Italic|syntax::Underline|syntax::Strike|syntax::Superscript),
                "Nested styles did not reach a wiki link");
            app.saveSubwiki("Formatting",false);
            app.db().save({"island","Atlas","! Islands\nA map."});
            app.db().save({"host","Field notes",body});
            app.reload();app.go(View::Read,"host");
        }
        if(n==4)dashboardCapture="formatting";
        auto ctrl=[&](int tick,ImGuiKey key) {
            if(n==tick || n==tick+1) {
                io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
                io.AddKeyEvent(key,n==tick);
            }
        };
        ctrl(5,ImGuiKey_A);
        if(n==7) {
            auto& sel=app.selection;
            auto run=[&](string_view text) {
                for(auto& r:sel.runs)
                    if(string_view(sel.content).substr(r.begin,r.end-r.begin)==text)return r;
                throw std::runtime_error("Missing formatted word: "+string(text));
            };
            require(run("North").bounds.x<run("East").bounds.x && run("East").bounds.x<run("Salt").bounds.x,
                "Nested items were not indented");
            require(run("first").font==app.f.italic && run("Friday").font==app.f.bold &&
                run("2").size<run("km").size,"Italic, bold or superscript face missing");
            require(run("Place").bounds.x==run("Island").bounds.x && run("Area").bounds.x==run("18").bounds.x,
                "Table columns did not align");
            cellLink=run("Island").bounds;
        }
        ctrl(8,ImGuiKey_C);
        if(n==10) {
            require(clipboard.find("• North shore\n\t• East bank\n\t\t• Salt marsh")!=string::npos &&
                clipboard.find("The first walk was cancelled rescheduled for Friday.")!=string::npos &&
                clipboard.find("Place\tArea\tNotes\nIsland\t18 km2\tLow tide only\nCove\t5 km2")!=string::npos &&
                clipboard.find("High water\n\n\nLast light\n*Not a bullet\n**Still plain\nItalic and bold.")!=string::npos &&
                clipboard.ends_with("Item\tValue\nCode\tx|y"),"Rendered copy lost hierarchy, hard breaks, styles or table cells");
        }
        if(n>=11 && n<=13) {
            io.AddMousePosEvent(cellLink.x+5,cellLink.y+10);
            if(n!=11)io.AddMouseButtonEvent(0,n==12);
        }
        if(n==16) {
            require(app.id=="island","Table link did not open the labelled destination");
            app.go(View::Read,"host");
        }
        if(n==18) {
            app.foldAll(true);
            app.articleFind.open=true;app.articleFind.term="Low tide";
        }
        if(n==22) {
            auto& find=app.articleFind;
            require(find.matches.size()==1 && app.reading.sourceAt(find.matches[0].first)==body.find("Low tide") &&
                !app.folds.sections[0].collapsed,"Find lost a formatted table cell under a fold");
            find={};app.edit("host");app.preview=true;
        }
        if(n>=23 && n<=26) {app.theme(true);app.scale=1.25f;io.DisplaySize={965,880};}
        if(n==26) {
            dashboardCapture="formatting-preview";
            require(app.editPage.body==body && app.db().history("host").size()==1,"Preview rewrote a page");
        }
        if(n>=27)io.DisplaySize={1424,903};
        if(n==27) {
            app.theme(false);
            app.edit({},"New table");
            app.preview=false;
        }
        auto click=[&](int tick,float x,float y) {
            if(n<tick-1 || n>tick+1)return;
            io.AddMousePosEvent(x,y);
            if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
        };
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2),top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        auto insert=[&](int tick,int option) {
            click(tick,x+342,top+147);
            click(tick+4,x+385,top+130+36+7+105+34+35*option+17);
        };
        insert(32,2);
        if(n==40) {
            require(app.editPage.body=="|!Name |!Value |\n| Item | Value |","Insert table did not create a grid");
            io.AddInputCharactersUTF8("City");
        }
        if(n==43) {
            require(app.editPage.body.starts_with("|!City |"),"Table placeholder was not selected");
            app.edit({},"New lines");
        }
        insert(48,1);
        if(n==56) {
            require(app.editPage.body=="\"\"\"\nFirst line\nSecond line\n\"\"\"","Hard line breaks not inserted");
            io.AddInputCharactersUTF8("New text");
        }
        if(n==59) {
            require(app.editPage.body=="\"\"\"\nNew text\n\"\"\"","Line break placeholder was not selected");
            log("PASS nested bullets, hard breaks, inline wiki styles, tables, markup safety, selection, links, find, preview and Insert.");
            require(ui::GetActiveID()==app.bodyInput,"Expected focus in the body before Ctrl+Enter");
        }
        ctrl(59,ImGuiKey_Enter);
        if(n==62) {
            auto saved=app.db().get(app.id);
            require(app.view==View::Read && saved && saved->body=="\"\"\"\nNew text\n\"\"\"",
                "Ctrl+Enter did not finish the body edit intact");
            app.edit();
        }
        if(n==66)io.AddInputCharactersUTF8("Title only");
        ctrl(69,ImGuiKey_KeypadEnter);
        if(n==72) {
            auto saved=app.db().get(app.id);
            require(app.view==View::Read && saved && saved->title=="Title only" && saved->body.empty(),
                "Ctrl+Keypad Enter did not finish the title edit");
            app.edit(app.id);
        }
        if(n==76 || n==77)io.AddKeyEvent(ImGuiKey_Enter,n==76);
        if(n==79)require(app.view==View::Edit && app.editPage.body=="\n","Plain Enter did not insert a newline");
        ctrl(79,ImGuiKey_F);
        if(n==83)require(app.articleFind.open,"Find did not open during editing");
        ctrl(83,ImGuiKey_Enter);
        if(n==86) {
            auto saved=app.db().get(app.id);
            require(app.view==View::Read && saved && saved->body=="\n","Find intercepted Ctrl+Enter during editing");
            log("PASS Ctrl+Enter and Ctrl+Keypad Enter finish edits from the body, title and Find. Plain Enter inserts a newline.");
            app.db().save({"address","Field journal",
                "https://example.org/a?b=1&c=2\n[Guide](https://example.org/map_(east))\nftp://example.org/files\n"
                "<<<\nAlong the [[coast|Atlas]]<br/>at dusk.\n\nThe lighthouse.\n<<<Diary\n"
                "|Harbor<br />Pier|\n<<< Observer\nWind<br>Rain\n<<<"});
            app.reload();app.go(View::Read,"address");
        }
        ctrl(90,ImGuiKey_A);
        if(n==92) {
            auto& sel=app.selection;
            require(sel.selected().ends_with("https://example.org/a?b=1&c=2\nGuide\nftp://example.org/files\n"
                "Along the coast\nat dusk.\n\nThe lighthouse.\nDiary\nHarbor\nPier\nObserver\nWind\nRain"),
                "Quotation, attribution, table or break was lost in selected text");
            for(auto& r:sel.runs) {
                auto word=string_view(sel.content).substr(r.begin,r.end-r.begin);
                if(word.starts_with("https://"))bareURL=r.bounds;
                if(word=="Guide")namedURL=r.bounds;
                if(word.starts_with("ftp://"))ftpURL=r.bounds;
            }
            require(bareURL.w && namedURL.w && ftpURL.w,"External addresses were not selectable");
            clipboard="untouched";
        }
        click(94,namedURL.x+4,namedURL.y+10);
        if(n==97)require(clipboard=="untouched" && app.id=="address","Clicking the label copied or navigated");
        click(99,bareURL.x+bareURL.w+10,bareURL.y+12);
        if(n==98)dashboardCapture="address-hover";
        if(n==102) {
            require(clipboard=="https://example.org/a?b=1&c=2" && app.copiedUntil>ui::GetTime(),"Bare address copy failed");
            dashboardCapture="address-copied";
        }
        click(104,namedURL.x+namedURL.w+10,namedURL.y+12);
        if(n==107)require(clipboard=="https://example.org/map_(east)","Label copied instead of its address");
        click(109,ftpURL.x+ftpURL.w+10,ftpURL.y+12);
        if(n==112) {
            require(clipboard=="ftp://example.org/files","FTP copy failed");
            app.articleFind.open=true;app.articleFind.term="dusk";
        }
        static const string longAddress="http://example.org/"+string(185,'x')+"?page=2";
        if(n==116) {
            auto& find=app.articleFind;
            require(find.matches.size()==1 && app.reading.sourceAt(find.matches.front().first)==app.reading.source.find("dusk"),
                "Find inside a quotation after a break lost its source position");
            log("PASS quotations, attributions, inline breaks, address selection, HTTP(S) and FTP copy buttons and search.");
            app.articleFind={};
            app.db().save({"long-address","Archive",longAddress});
            app.reload();app.go(View::Read,"long-address");
        }
        ctrl(120,ImGuiKey_A);
        if(n==122) {
            auto& sel=app.selection;
            require(sel.selected().ends_with(longAddress) && sel.runs.size()>2,"Long URL did not wrap or was truncated");
            wrappedURL=sel.runs.back().bounds;
        }
        click(124,wrappedURL.x+wrappedURL.w+10,wrappedURL.y+12);
        if(n==127) {
            require(clipboard==longAddress,"Copying a wrapped URL lost part of the address");
            app.edit({},"Quotations");
        }
        insert(132,7);
        if(n==140) {
            require(app.editPage.body=="<<<\nQuotation\n<<<","Insert did not create a quotation block");
            io.AddInputCharactersUTF8("Harbor lights");
        }
        if(n==144) {
            require(app.editPage.body=="<<<\nHarbor lights\n<<<","Quote placeholder was not selected");
            app.preview=true;
        }
        if(n==147) {
            require(app.reading.rows.size()==3 && app.reading.rows[0].kind==Reading::QuoteStart &&
                app.reading.rows[2].kind==Reading::QuoteEnd,"Preview did not recognize the inserted quotation");
            log("PASS wrapped address copy, Insert quotation block and preview.");
            closeRequested=true;
        }
    }
