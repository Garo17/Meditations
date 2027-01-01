// Only compiled into the isolated test executable. Render through the same WGL
// driver and queue key and pointer events through Dear ImGui's normal input API.
struct NativeCheck {
    int n=0;
    string mode=utf8(GetCommandLineW());
    bool resume=mode.find("--recover")!=string::npos;
    bool restart=mode.find("--restart")!=string::npos;
    bool browse=mode.find("--browse")!=string::npos;
    bool large=mode.find("--large")!=string::npos;
    bool tabs=mode.find("--tabs")!=string::npos;
    bool reopenTabs=mode.find("--tabs-reopen")!=string::npos;
    bool blankTabs=mode.find("--tabs-blank")!=string::npos;
    bool navigation=mode.find("--navigation")!=string::npos;
    bool reopenNavigation=mode.find("--navigation-reopen")!=string::npos;
    bool fields=mode.find("--fields")!=string::npos;
    bool appearance=mode.find("--appearance")!=string::npos;
    bool controls=mode.find("--controls")!=string::npos;
    bool contents=mode.find("--contents")!=string::npos;
    bool reopenContents=mode.find("--contents-reopen")!=string::npos;
    bool tree=mode.find("--tree")!=string::npos;
    bool wikis=mode.find("--wikis")!=string::npos;
    bool reopenWikis=mode.find("--wikis-reopen")!=string::npos;
    bool deleting=mode.find("--delete")!=string::npos;
    bool reopenDeletion=mode.find("--delete-reopen")!=string::npos;
    bool emptyDeletion=mode.find("--delete-empty")!=string::npos;
    bool membership=mode.find("--membership")!=string::npos;
    bool tiddly=mode.find("--tiddly")!=string::npos;
    bool markup=mode.find("--markup")!=string::npos;
    bool formatting=mode.find("--formatting")!=string::npos;
    bool renaming=mode.find("--rename")!=string::npos;
    bool finding=mode.find("--find")!=string::npos;
    bool editClipboard=mode.find("--edit-clipboard")!=string::npos;
    bool readingSelection=mode.find("--selection")!=string::npos;
    bool folding=mode.find("--fold")!=string::npos;
    bool reopeningFolds=mode.find("--fold-reopen")!=string::npos;
    bool backingUp=mode.find("--backup")!=string::npos;
    bool notes=mode.find("--notepad")!=string::npos;
    bool calendarCheck=mode.find("--calendar")!=string::npos;
    bool reopeningBackup=mode.find("--backup-reopen")!=string::npos;
    bool dailyChecks=mode.find("--daily")!=string::npos;
    bool reopenDaily=mode.find("--daily-reopen")!=string::npos;
    bool replacing=mode.find("--replace")!=string::npos;
    bool discovering=mode.find("--discover")!=string::npos;
    bool reopenDiscovery=mode.find("--discover-reopen")!=string::npos;
    bool dashboard=mode.find("--maintenance")!=string::npos;
    bool reopenDashboard=mode.find("--maintenance-reopen")!=string::npos;
    bool wanted=mode.find("--wanted")!=string::npos;
    bool references=mode.find("--references")!=string::npos;
    bool toc=mode.find("--toc")!=string::npos;
    bool statistics=mode.find("--statistics")!=string::npos;
    bool exports=mode.find("--exports")!=string::npos;
    bool reopenMembership=mode.find("--membership-reopen")!=string::npos;
    bool reorder=mode.find("--order")!=string::npos;
    bool reopenOrder=mode.find("--order-reopen")!=string::npos;
    string oldDate;
    int oldVersion=0;
    bool steady=mode.find("--steady")!=string::npos;
    bool carets=steady || mode.find("--carets")!=string::npos;
    int lastBlink=0,cycles=0,previousWidth=0;
    bool on=false,off=false,again=false;
    string title;
    static void log(string line) {
        std::ofstream(home()/L"check.log",std::ios::app)<<line<<"\n";
    }
    static void capture(string name) {
        int w=(int)ui::GetIO().DisplaySize.x,h=(int)ui::GetIO().DisplaySize.y;
        vector<unsigned char> pixels((size_t)w*h*4);
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        for(size_t i=0;i<pixels.size();i+=4){std::swap(pixels[i],pixels[i+2]);pixels[i+3]=255;}
        BITMAPFILEHEADER file{};file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);
        file.bfSize=file.bfOffBits+(DWORD)pixels.size();
        BITMAPINFOHEADER info{};info.biSize=sizeof(info);info.biWidth=w;info.biHeight=h;
        info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=(DWORD)pixels.size();
        std::ofstream out(home()/(name+".bmp"),std::ios::binary);
        out.write((char*)&file,sizeof(file));out.write((char*)&info,sizeof(info));
        out.write((char*)pixels.data(),pixels.size());
    }
    // Feed the normal notification handler without changing the Windows profile.
    static void announce(App& app,bool dark) {
        testWindowsDark=dark;
        SendMessageW(app.window,WM_SETTINGCHANGE,0,reinterpret_cast<LPARAM>(L"ImmersiveColorSet"));
        require(appearanceChanged,"The Windows theme notification was not delivered");
    }
    void appearanceInput(App& app) {
        auto& io=ui::GetIO();
        if(n==1) {
            require(app.appearance==Appearance::System && app.dark==windowsAppDark(),"Default Windows theme mismatch");
            io.AddFocusEvent(true);app.go(View::Settings);announce(app,false);
        }
        if(n==3) announce(app,true);
        if(n==13) announce(app,false);
        auto choose=[&](int tick,int index) {
            if(n<tick-1 || n>tick+1) return;
            float w=std::min(std::clamp(app.width*.62f,760.f,910.f),
                app.width-app.left-std::clamp((app.width-app.left)*.14f,42.f,130.f));
            float x=app.left+(app.width-app.left-w)/2+4+std::min(112.f,(w-8)/3)*(index+.5f);
            float y=app.bar+std::clamp(app.height*.041f,24.f,46.f)+74+21+37+22;
            io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(n!=tick-1)io.AddMouseButtonEvent(0,n==tick);
        };
        choose(7,1);choose(11,0);choose(16,2);
    }
    // Count solid ink columns at the insertion point in an empty text field.
    // Exclude the placeholder text, whose color differs from the caret.
    int measuredCaret(const App& app) {
        auto& ime=ui::GetCurrentContext()->PlatformImeData;
        require(ime.WantTextInput,"Expected an active text input");
        int x=(int)ime.InputPos.x+1,h=(int)ime.InputLineHeight-4;
        int y=(int)ui::GetIO().DisplaySize.y-(int)ime.InputPos.y-h-2;
        constexpr int columns=CaretStyle::maxWidth+1;
        vector<Color> pixels(h*columns);
        glReadPixels(x,y,columns,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        int width=0;
        for(int j=0;j<columns;++j) {
            int count=0;
            for(int i=0;i<h;++i)
                if((pixels[i*columns+j]&0xffffff)==(app.c.ink&0xffffff)) ++count;
            if(count*4>=h*3) ++width;
        }
        return width;
    }
    void controlInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.05f;
        app.scale=1;
        if(n==1) {
            require(app.caret==CaretStyle{},"Unexpected caret defaults");
            io.AddFocusEvent(true);app.side=false;announce(app,false);
        }
        if(n==2 || n==3) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==2);
            io.AddKeyEvent(ImGuiKey_Comma,n==2);
        }
        if(n==4) {
            require(app.view==View::Settings,"Settings shortcut failed with sidebar hidden");
            app.side=true;
        }
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2);
        float y=app.bar+std::clamp(app.height*.041f,24.f,46.f)+292;
        float start=x+128,end=x+std::round(w*.59f),cell=(end-start-8)/6;
        auto click=[&](int tick,float a,float b){
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(a,b);
            if(n==tick || n==tick+1) io.AddMouseButtonEvent(0,n==tick);
        };
        click(7,start+4+5.5f*cell,y+116);
        if(n==9 || n==10) io.AddMousePosEvent(start+50,y+67);
        if(n==10) io.AddMouseButtonEvent(0,true);
        if(n==11 || n==12) io.AddMousePosEvent(end-48,y+67);
        if(n==12) io.AddMouseButtonEvent(0,false);
        if(n==15) {app.go(View::Read,"noticing");app.focusSearch=true;}
        click(52,88,app.height-30);
        click(56,start+20,y+18);
        click(59,start+50,y+67);
        click(62,start+4+3.5f*cell,y+116);
        if(n==64) announce(app,true);
        if(n>=65 && n<=67) {app.scale=1.25f;io.DisplaySize={960,888};}
        click(71,start+20,y+18);
        click(75,x+w-45,y-29);
        click(79,start+4+3.5f*cell,y+116);
        click(82,end-48,y+67);
        click(85,start+20,y+18);
    }
    void inspectControls(App& app) {
        if(n==8) require(app.caret.pixels==6,"Thickness button failed");
        if(n==10) require(app.caret.periodMs==2000,"Slow end of slider failed");
        if(n==14) {
            require(app.caret.periodMs==400 && app.caretDelay<=267,"Dragging to fast failed");
            capture("fast");
        }
        if(n>=19 && n<=50) {
            int width=measuredCaret(app);
            require(width==0 || width==6,"Fast caret thickness mismatch");
            if(previousWidth==6 && width==0) {
                if(lastBlink) {
                    require(n-lastBlink==8,"Fast caret did not repeat every 400 ms");
                    cycles++;
                }
                lastBlink=n;
            }
            previousWidth=width;
        }
        if(n==54) require(cycles>=2 && app.view==View::Settings,"Fast blinking or sidebar Settings failed");
        if(n==64) {
            require(app.caret==CaretStyle{false,400,4} && app.caretDelay==INFINITE,"Disabled slider or steady preview failed");
            capture("steady");
        }
        if(n==67)capture("compact");
        if(n==73)require(app.caret==CaretStyle{true,400,4},"Blink toggle lost the chosen speed");
        if(n==77)require(app.caret==CaretStyle{},"Reset caret settings failed");
        if(n==88) {
            require(app.caret==CaretStyle{false,400,4},"Settings did not update");
            log("PASS Settings shortcut, toggle, drag, 400 ms blink, 6 px width, disabled speed, reset.");
            closeRequested=true;
        }
    }
    void caretInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.1f;
        int field=((n-1)/28)%4, step=(n-1)%28;
        if(n==1 && steady) {
            require(app.caret==CaretStyle{false,400,4},"Caret settings did not persist across restart");
            io.AddFocusEvent(true);
        } else if(n==1) {
            require(app.appearance==Appearance::Dark && app.dark,"Manual theme didn't persist");
            io.AddFocusEvent(true);
            app.setAppearance(Appearance::System);
            require(app.db().setting("theme")=="system","System preference didn't persist");
        }
        if(step==0) {
            on=off=again=false;
            announce(app,n>112);
            if(field==0) {app.go(View::Read,"noticing");app.focusSearch=true;}
            else app.edit();
        }
        if(field>=2 && step>=2 && step<=4) {
            float x=app.left+(app.width-app.left)*.4f;
            float y=app.bar+std::clamp(app.height*.041f,24.f,46.f)+(field==2?87:222);
            io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(step!=2)io.AddMouseButtonEvent(0,step==3);
        }
    }
    void inspectCaret(App& app) {
        int field=((n-1)/28)%4, step=(n-1)%28;
        if(step<6)return;
        require(app.dark==(n>112),"Live system change failed");
        int width=measuredCaret(app);
        if(steady) {
            require(width==4 && app.caretDelay==INFINITE,"Steady caret width or blink timer mismatch");
            if(n==224) {
                log("PASS saved 4 px steady caret in all four fields, light and dark, after restart.");
                closeRequested=true;
            }
            return;
        }
        require(width<=1,"Wrong default caret thickness");
        if(width) {on=true;if(off)again=true;}
        if(!width && on) off=true;
        if(step==6 && field==3) capture(app.dark?"dark-caret":"light-caret");
        if(step==27) {
            const char* fields[]={"search","title","tags","body"};
            string label=string(app.dark?"dark ":"light ")+fields[field];
            require(on && off && again,("Caret didn't blink in "+label).c_str());
            log("PASS "+label+" caret visible / hidden / visible");
        }
        if(n==224)closeRequested=true;
    }
    // Four navigation rows precede the table of contents in the sidebar.
    static float contentsHeading(const App& app) {return app.height<850?348.f:387.f;}
    static float contentsStart(const App& app) {return contentsHeading(app)+(app.height<850?31:36);}
    void contentsInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        auto ids=[&]() -> const Strings& { return app.contents; };
        if(reopenContents) {
            if(n==3) {
                require(app.contents.size()==25 && ids().back()=="chapter-22" && app.id=="chapter-22",
                    "Table of contents did not survive restart");
                log("PASS table of contents and selected article after restart.");
                closeRequested=true;
            }
            return;
        }
        if(n==1) {
            io.AddFocusEvent(true);
            require(app.contents.empty() && app.contentsOpen,"Expected an expanded, empty table of contents");
            app.go(View::Read,"noticing");announce(app,false);
        }
        if(n==3) {
            for(const char* id:{"reading","field","commonplace"}) {
                auto p=*app.find(id);p.tags.push_back("TableOfContents");app.db().save(p);
            }
            auto unlisted=*app.find("walk");
            unlisted.tags.push_back("TableOfContentsExtra");unlisted.body+=" TableOfContents";
            app.db().save(unlisted);app.reload();
            require(ids()==Strings{"commonplace","field","reading"},"Contents tag match or sort failed");
        }
        if(n==6)app.edit("noticing");
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        click(9,app.left+(app.width-app.left)*.55f,app.bar+std::clamp(app.height*.041f,24.f,46.f)+87);
        if(n==12)io.AddInputCharactersUTF8(", #TableOfContents, tableofcontents");
        if(n==13)app.lastInput-=1;
        if(n==14)require(!app.dirty && ids()==Strings{"commonplace","field","reading","noticing"},
            "Typing a tag did not update the table of contents on autosave");
        bool compact=app.height<850;
        float heading=contentsHeading(app);
        float rows=contentsStart(app),line=compact?33.f:37.f;
        click(16,90,rows+3.5f*line);
        if(n==18) {
            require(app.view==View::Read && app.id=="noticing","Clicking a new contents entry failed");
            announce(app,true);
        }
        click(20,75,heading+15);
        if(n==22)require(!app.contentsOpen,"Collapsing contents failed");
        click(23,75,heading+15);
        click(26,90,rows+1.5f*line);
        if(n==28) {
            require(app.contentsOpen && app.id=="field","Opening an article from contents failed");
            auto p=*app.find("field");p.title="A Brief Guide";app.saveNewState(p);
            require(ids().front()=="field","Renaming did not reorder contents");
            app.edit("field");app.editTags="Journal";app.checkpoint();app.lastInput-=1;
        }
        if(n==30) {
            require(ids()==Strings{"commonplace","reading","noticing"},"Untagged article still listed");
            auto p=*app.find("reading");p.deleted=true;app.saveNewState(p);
            require(ids()==Strings{"commonplace","noticing"},"Trashed article still listed");
            p=*app.find("reading");p.deleted=false;app.saveNewState(p);
            require(ids()==Strings{"commonplace","reading","noticing"},"Restored article missing");
            for(int i=1;i<=22;i++) {
                Page extra;
                extra.id="chapter-"+std::to_string(i);
                extra.title=string(i<10?"Volume 0":"Volume ")+std::to_string(i);
                extra.tags={"tableofcontents"};app.db().save(extra);
            }
            app.reload();
            require(app.contents.size()==25,"Missing contents entries beyond the recent page limit");
        }
        // Scroll two rows to keep the tenth item above the sidebar footer.
        if(n>=31 && n<=34) {
            auto sidebar=ui::FindWindowByName("Meditations")->DC.ChildWindows.front();
            if(n==31)ui::SetScrollY(sidebar,line*2);
            click(33,90,rows+9.5f*line-sidebar->Scroll.y);
        }
        if(n==35) {
            require(app.view==View::Read && app.id=="chapter-7","Tenth contents entry did not open");
            app.recentOpen=false;app.tagsOpen=false;
        }
        if(n>=37 && n<=40)io.AddMouseWheelEvent(0,-5);
        // Once scrolled to the bottom only two collapsed groups follow the last row.
        float foot=app.browseFoot();
        click(43,90,foot-2*(compact?42:54)-10-line/2);
        if(n==45) {
            require(app.view==View::Read && app.id=="chapter-22","Last article was unreachable by scrolling");
            log("PASS contents filtering, autosave, order, collapse, 25 links, scrolling, rename, untag, trash and restore.");
            closeRequested=true;
        }
    }
    void orderInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.05f;
        app.scale=n<36?1.f:1.25f;
        if(reopenOrder) {
            if(n==3) {
                require(app.contents.size()==30 && app.contents.front()=="part-25" &&
                    app.contents.back()=="commonplace" && app.contents==app.db().contentsOrder(),
                    "Manual contents order did not survive restart");
                log("PASS custom order after restart.");
                closeRequested=true;
            }
            return;
        }
        const Strings initial{"commonplace","morning","reading","noticing"};
        const Strings moved{"commonplace","morning","noticing","reading"};
        if(n==1) {
            io.AddFocusEvent(true);announce(app,true);
            for(auto p:app.pages) {
                bool listed=has(p.tags,"TableOfContents");
                if(listed==has(initial,p.id))continue;
                if(listed)std::erase_if(p.tags,[](const string& t){return key(t)=="tableofcontents";});
                else p.tags.push_back("TableOfContents");
                app.db().save(p);
            }
            app.reload();app.go(View::Read,"noticing");
            require(app.contents==initial,"Unexpected initial order");
            oldDate=app.find("reading")->updated;
            oldVersion=app.find("reading")->version;
        }
        float line=app.height<850?33.f:37.f;
        float start=contentsStart(app);
        auto mouse=[&](float x,float y){io.AddMousePosEvent(x*app.scale,y*app.scale);};
        auto gesture=[&](int tick,int from,int to,bool cancel=false,bool outside=false) {
            if(n<tick || n>tick+4)return;
            float x=outside && n>=tick+2?app.left+80:100;
            mouse(x,start+line*((n<tick+2?from:to)+.5f));
            if(n==tick+1 || n==tick+4)io.AddMouseButtonEvent(0,n==tick+1);
            if(cancel && (n==tick+3 || n==tick+4))io.AddKeyEvent(ImGuiKey_Escape,n==tick+3);
        };
        gesture(3,2,0);
        if(n==6)require(app.contents==initial && app.db().contentsOrder().empty(),"Moved before drop");
        if(n==8)require(app.contents==Strings{"reading","commonplace","morning","noticing"} &&
            app.id=="noticing","Dragging up did not insert at the first gap");
        gesture(9,0,3);
        if(n==14)require(app.contents==moved && app.db().contentsOrder()==moved,"Dragging down did not persist");
        gesture(15,0,2,false,true);
        gesture(20,3,1,true);
        gesture(25,1,1);
        if(n==27)mouse(140,start+1.5f*line);
        if(n==30) {
            auto p=app.find("reading");
            require(app.contents==moved && app.db().contentsOrder()==moved && app.id=="noticing",
                "A cancelled drag changed order or opened a page");
            require(p->version==oldVersion && p->updated==oldDate,"Reordering changed an article");
            mouse(92,start+1.5f*line);
        }
        if(n==31 || n==32)io.AddMouseButtonEvent(0,n==31);
        if(n==34) {
            require(app.id=="morning","Clicking after drag failed");
            auto p=*app.find("reading");p.title="A Catalog";app.saveNewState(p);
            require(app.contents==moved,"Rename changed custom order");
            p=*app.find("commonplace");p.deleted=true;app.saveNewState(p);
            require(app.contents==Strings{"morning","noticing","reading"},"Trashed page stayed visible");
            p=*app.find("commonplace");p.deleted=false;app.saveNewState(p);
            require(app.contents==moved,"Restore lost the old position");
            p=*app.find("walk");p.tags.push_back("TableOfContents");app.saveNewState(p);
            require(app.contents.size()==5 && app.contents.back()=="walk","Newly tagged page did not append");
            Database copy(home()/L"OrderRestore",resource(101));
            copy.importBackup(app.db().backup());
            require(copy.contentsOrder()==app.contents,"Backup lost the custom order");
            log("PASS drag up/down, click, Escape, outside drop, unchanged history, rename, restore, new tags and backup.");
        }
        if(n==35) {
            for(int i=1;i<=25;i++) {
                Page p;p.id="part-"+std::to_string(i);
                p.title=string(i<10?"Part 0":"Part ")+std::to_string(i);
                p.tags={"TableOfContents"};app.db().save(p);
            }
            app.reload();app.recentOpen=app.tagsOpen=false;
        }
        // Hold at either edge without additional pointer movement, at 125% DPI.
        float foot=app.browseFoot();
        if(n==38)mouse(86,start+line/2);
        if(n==39 || n==76)io.AddMouseButtonEvent(0,n==39);
        if(n==40)mouse(86,foot-3);
        if(n==78) {
            require(app.contents.back()=="commonplace","Auto-scroll down failed");
            mouse(86,foot-6-line*1.5f);
        }
        if(n==79 || n==116)io.AddMouseButtonEvent(0,n==79);
        if(n==80)mouse(86,184);
        if(n==118) {
            require(app.contents.front()=="part-25" && app.contents.size()==30,"Auto-scroll up failed");
            log("PASS bidirectional auto-scroll across 30 articles at 125% DPI.");
            closeRequested=true;
        }
    }
    void treeInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        bool compact=app.height<850;
        auto center=[&](int row){return contentsStart(app)+(row+.5f)*(compact?33.f:37.f);};
        auto click=[&](int tick,float x,int row){
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,center(row));
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        if(n==1) {
            io.AddFocusEvent(true);
            auto add=[&](string title,Strings tags) {
                Page p;p.id=key(title);p.title=title;p.tags=tags;app.db().save(p);
            };
            add("Cars",{"TableOfContents","Cars","Camper"});
            add("Trucks",{"TableOfContents"});
            add("Van",{"cArS","Trucks"});
            add("Camper",{"Van"});
            app.db().setContentsOrder({"cars","trucks"});
            app.reload();app.go(View::Read,"trucks");
        }
        click(3,34,0);
        if(n==5)require(app.id=="trucks","Expanding Cars opened its article");
        click(6,100,1);
        if(n==8)require(app.id=="van","Van missing under Cars");
        click(9,50,1);
        click(12,100,2);
        if(n==14) {
            require(app.id=="camper","Grandchild did not open");
            // Camper links back to Cars. The only available row here should open Camper.
            app.go(View::Read,"cars");
        }
        click(15,66,2);
        if(n==17)require(app.id=="camper","A circular tag created another expandable row");
        click(18,34,3);
        click(21,100,4);
        if(n==23)require(app.id=="van","Van missing under its second parent");
        click(24,34,0);
        click(27,100,1);
        if(n==29)require(app.id=="trucks","Closing Cars did not hide the entire branch");
        click(30,34,0);
        if(n==33 || n==34)io.AddMousePosEvent(100,center(3));
        if(n==34)io.AddMouseButtonEvent(0,true);
        if(n==35 || n==36)io.AddMousePosEvent(100,center(0));
        if(n==36)io.AddMouseButtonEvent(0,false);
        if(n==38) {
            require(app.contents.front()=="trucks","Dragging past an expanded branch failed");
            app.edit("van");app.editTags="Cars";app.checkpoint();app.lastInput-=1;
        }
        click(41,100,3);
        if(n==43) {
            require(app.id=="camper" && app.view==View::Read,"Autosave lost expansion or kept a stale child");
            auto van=*app.find("van");van.deleted=true;app.saveNewState(van);
            require(app.contentsChildren.at(app.byId.at("cars")).empty(),"Trashed or self-tagged child appeared");
            log("PASS recursive contents, independent branches, cycles, collapse, drag, autosave and trash.");
            closeRequested=true;
        }
    }
    void wikiInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        if(reopenWikis) {
            if(n!=2)return;
            require(app.subwikis.at(1).name=="Daily journal" && app.subwikis.at(2).name=="Novel idea",
                "Rename changed subwiki order after restart");
            require(app.currentWiki==1,"Selected subwiki was not reopened");
            require(app.view==View::Edit && app.editPage.body=="Recovered entry","Subwiki draft recovery failed");
            auto backup=app.db().backup();
            require(backup.find("Recovered entry")!=string::npos && backup.find("Novel text")==string::npos,
                "Backup included another wiki");
            app.go(View::History);
            require(app.log.size()==2,"Wrong subwiki history");
            app.switchSubwiki(2);
            require(app.log.empty() && app.view==View::Read && app.find(app.id) &&
                app.find(app.id)->body=="Novel text","Switch failed to finish or reopen a pending edit");
            require(app.db().history().size()==1 && app.contents.empty() && app.topics.empty(),
                "History, contents or tags leaked");
            app.switchSubwiki(0);
            require(app.find("noticing") && app.find("noticing")->body!="Recovered entry" &&
                app.find("cars"),"Original wiki was modified");
            log("PASS subwiki selection, rename, restart, draft recovery, isolated backup and original wiki.");
            closeRequested=true;
            return;
        }
        if(n==1) {
            io.AddFocusEvent(true);app.theme(false);app.query="cars";
            require(app.subwikis.size()==1 && app.find("cars"),"Missing original wiki");
        }
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        auto enter=[&](int tick){
            if(n==tick || n==tick+1)io.AddKeyEvent(ImGuiKey_Enter,n==tick);
        };
        click(3,100,42);
        click(7,100,157);
        if(n==11)io.AddInputCharactersUTF8("  Journal  ");
        enter(13);
        if(n==15) {
            require(app.currentWiki==1 && app.subwikis.at(1).name=="Journal" && app.query.empty() &&
                app.pages.empty() && app.view==View::All,"New subwiki was not empty or Enter opened a search result");
            require(!app.nameError(" jOURNAL ",false).empty() && !app.nameError(" ",false).empty(),
                "Duplicate or blank subwiki accepted");
            Page p;p.id="noticing";p.title="Notes";p.body="Journal text";p.favorite=true;
            p.tags={"TableOfContents","Daily"};app.saveNewState(p);
        }
        click(17,100,42);
        click(21,100,195);
        if(n==25)io.AddInputCharactersUTF8("Novel idea");
        click(27,254,216);
        if(n==29) {
            require(app.currentWiki==2 && app.subwikis.at(2).name=="Novel idea" && !app.resolve("Notes")
                && app.topics.empty() && app.contents.empty(),"Subwiki creation leaked pages");
            app.openLink("Notes");app.editPage.body="Novel text";app.checkpoint();
        }
        click(31,100,42);
        click(35,100,147);
        if(n==37) {
            require(app.currentWiki==1 && app.id=="noticing" && app.contents==Strings{"noticing"} &&
                app.resolve("Notes") && app.resolve("Notes")->favorite,"Subwiki switch lost state");
            app.theme(true);
        }
        click(39,100,42);
        click(43,100,271);
        if(n==47)io.AddInputCharactersUTF8("Daily journal");
        enter(49);
        if(n==51) {
            require(app.subwikis.at(1).name=="Daily journal" && app.resolve("Notes"),"Rename failed");
            app.edit(app.id);app.editPage.body="Recovered entry";app.checkpoint();
            require(app.dirty && !app.pending,"Subwiki checkpoint failed");
            log("PASS creating and switching subwikis, duplicate names, same page titles and rename.");
            ExitProcess(0);
        }
    }
    void deletionInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        io.DeltaTime=.016f; // Keep the pending edit below the autosave threshold.
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        auto checkSurvivor=[&] {
            require(app.subwikis.size()==1 && app.subwikis.front().name=="Keep" && app.currentWiki==0 &&
                app.db().subwikiId()==app.subwikis.front().id && app.library.setting("subwiki")==app.db().subwikiId(),
                "Deletion did not leave the surviving subwiki selected");
            require(app.pages.size()==1 && app.id=="noticing" && app.find(app.id) && app.find(app.id)->body=="Keep me" &&
                app.db().history(app.id).size()==2 && app.contents==Strings{"noticing"} && !app.contentsOpen &&
                app.tabs.size()==1 && app.tabs.front().pinned && app.view==View::Read && !app.dirty &&
                app.incoming.empty() && !app.linkTarget("Main::Removed",0),
                "Surviving page, history, contents, tab or links changed after deletion");
            require(app.appearance==Appearance::Light && app.caret==CaretStyle{false,600,4},
                "Deleting Main reset global settings");
        };
        auto checkRemoved=[](Database& old) {
            require(old.all().empty() && old.history().empty() && !old.recover() && old.setting("tabs").empty() &&
                old.setting("last").empty() && old.setting("contents_open").empty() && old.contentsOrder().empty() &&
                old.setting("import:noticing:test").empty(),"Deleted subwiki left pages, revisions, a draft or settings behind");
        };
        auto checkEmpty=[&] {
            require(app.subwikis.size()==1 && app.subwikis.front().name=="Untitled" && app.currentWiki==0 &&
                app.db().subwikiId()!="main" && app.pages.empty() && app.db().history().empty() &&
                app.view==View::All && app.tabs.size()==1 && !app.tabs.front().pinned && app.contentsOpen,
                "Deleting the last subwiki did not leave a clean, empty workspace");
        };
        if(emptyDeletion) {
            if(n!=1)return;
            checkEmpty();
            app.edit({},"Fresh page");app.flush();
            require(app.pages.size()==1 && app.resolve("Fresh page"),"Could not write after deleting the last subwiki");
            log("PASS empty replacement survived restart without restoring Main or starter pages.");
            app.saveSubwiki("Middle",false);
            app.saveSubwiki("End",false);
            app.edit({},"Reference");app.editPage.body="[[Untitled::Fresh page]]";app.checkpoint();
            app.switchSubwiki(1);
            app.deleteSubwiki();
            require(app.subwikis.size()==2 && app.currentWiki==0 && app.subwikis.at(1).name=="End" &&
                app.incoming.size()==1 && app.incoming.front().second.wiki==1,
                "Deleting a middle subwiki invalidated a surviving backlink");
            app.openLink("End::Reference");
            require(app.currentWiki==1 && app.view==View::Read && app.find(app.id)->title=="Reference",
                "Cross-wiki navigation failed after deletion");
            log("PASS deletion preserved links between two remaining subwikis.");
            closeRequested=true;
            return;
        }
        if(n==1) {
            io.AddFocusEvent(true);
            if(reopenDeletion) {
                checkSurvivor();
                // A newly created namesake must work independently of the original Main.
                app.saveSubwiki("Main",false);
                require(app.pages.empty() && app.db().subwikiId()!="main","Reusing the name Main restored old data");
                auto old=app.db();
                app.edit({},"Transient");
                app.deleteSubwiki();
                checkRemoved(old);
                checkSurvivor();
                app.edit("noticing");app.editPage.body="Pending final edit";app.checkpoint();
                app.toastEnd=0;
            } else {
                require(app.subwikis.size()==1 && app.find("noticing"),"Expected a fresh Main");
                app.setAppearance(Appearance::Light);app.setCaret({false,600,4});
                app.db().setting("contents_open","0");app.db().setContentsOrder({"noticing"});
                app.db().setting("import:noticing:test","copy");
                Page p;p.id="removed";p.title="Removed";p.body="[[Keep::Survivor]]";app.db().save(p);
                Page trash;trash.id="trashed";trash.title="Discard";trash.deleted=true;app.db().save(trash);
                app.saveSubwiki("Keep",false);
                Page kept;kept.id="noticing";kept.title="Survivor";kept.tags={"TableOfContents"};
                kept=app.db().save(kept);kept.body="Keep me";app.saveNewState(kept);
                app.pinTab(app.currentTab);app.db().setting("contents_open","0");
                require(!app.incoming.empty(),"Missing test backlink from Main");
                app.switchSubwiki(0);
                app.edit("noticing");app.editPage.body="Pending edit";app.checkpoint();
            }
        }
        click(3,100,42);
        // With two entries, a second click here lands on Delete permanently.
        click(7,206,reopenDeletion?233:271);
        if(!reopenDeletion)click(9,206,271);
        if(n==11)require(app.menu && app.wikiMenu==App::WikiMenu::Delete && app.find("noticing") &&
            app.subwikis.size()==(reopenDeletion?1:2),"Clicking the delete action bypassed confirmation");
        if(reopenDeletion) {
            click(12,206,310);
            if(n==15) {
                checkEmpty();
                log("PASS deleted Main stayed deleted on restart, reused its name, deleted a secondary and the last subwiki.");
                closeRequested=true;
            }
            return;
        }
        click(12,75,267);
        if(n==15)require((!app.menu || app.wikiMenu!=App::WikiMenu::Delete) && app.subwikis.size()==2 &&
            app.currentWiki==0 && app.find("trashed") && app.dirty &&
            app.view==View::Edit && app.editPage.body=="Pending edit","Cancelling deletion changed Main or its editor");
        if(n==15 || n==16)io.AddKeyEvent(ImGuiKey_Escape,n==15);
        click(19,100,42);
        click(23,100,271);
        click(27,206,267);
        if(n==30) {
            checkRemoved(app.library);
            checkSurvivor();
            log("PASS subwiki deletion confirmation, cancel, Main removal, pending edit, trash, duplicate page ID and surviving state.");
            closeRequested=true;
        }
    }
    void membershipInput(App& app) {
        app.scale=1;
        auto& io=ui::GetIO();
        if(reopenMembership) {
            if(n!=2)return;
            require(app.currentWiki==2 && app.subwikis.at(0).name=="Home" &&
                app.contents==Strings{"b","a","noticing"} && app.contentsOpen,"Destination contents not saved");
            auto copy=app.db().backup();
            app.switchSubwiki(1);
            require(!app.contentsOpen && app.contents==Strings{"a","b"} && !app.find("noticing"),
                "Source contents or collapse state not saved");
            app.switchSubwiki(0);
            require(app.contents.front()=="trucks" && app.find("noticing"),"Main contents changed");
            app.saveSubwiki("Import",false);
            app.db().importBackup(copy);app.reload();
            require(app.contents==Strings{"b","a","noticing"} &&
                app.find("noticing")->subwikiId==app.db().subwikiId(),"Import did not adopt destination membership");
            auto moved=app.db().movePage("noticing","main");
            require(moved!="noticing" && app.library.get("noticing") && app.library.history(moved).size()==3 &&
                !app.db().get("noticing"),"An ID collision lost or mixed histories");
            log("PASS independent contents after restart, import ownership, ID collisions and history.");
            closeRequested=true;
            return;
        }
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        if(n==1) {
            io.AddFocusEvent(true);
            require(app.currentWiki==0 && app.subwikis.front().name=="Main" &&
                std::all_of(app.pages.begin(),app.pages.end(),[](const Page& p){return p.subwikiId=="main";}),
                "Default membership missing");
            app.saveSubwiki("Home",true);
            for(size_t i:{1,2}) {
                app.switchSubwiki(i);
                for(string id:{"a","b"}) {
                    Page p;p.id=id;p.title="Chapter "+id;p.tags={"TableOfContents"};app.db().save(p);
                }
                Page child;child.id="child";child.title="Child";child.tags={i==1?"Chapter a":"Chapter b"};
                app.db().save(child);
                app.db().setContentsOrder(i==1?Strings{"a","noticing","b"}:Strings{"b","a"});
            }
            app.switchSubwiki(1);
            require(app.contentsChildren.at(app.byId.at("a")).size()==1,"Source child missing");
            bool rejected=false;
            try{app.movePage(2);}catch(const std::runtime_error&){rejected=true;}
            require(rejected && app.db().history("noticing").size()==2,"Title conflict should preserve source");
            auto p=*app.find("noticing");p.title="Entry";app.saveNewState(p);
            app.theme(false);
        }
        click(3,85,contentsHeading(app)+15);
        if(n==6)require(!app.contentsOpen,"Source contents did not collapse before the move");
        click(7,app.width-40,app.toolbarY());
        click(11,app.width-140,app.toolbarY()+143);
        click(15,app.width-180,app.toolbarY()+164);
        if(n==17) {
            require(app.currentWiki==2 && app.id=="noticing" && app.db().history(app.id).size()==3 &&
                app.find(app.id)->subwikiId==app.subwikis.at(2).id && app.find(app.id)->favorite,
                "Page menu move lost membership, favorite or revisions");
            require(app.contentsOpen && app.contents==Strings{"b","a","noticing"} &&
                app.contentsChildren.at(app.byId.at("a")).empty() &&
                app.contentsChildren.at(app.byId.at("b")).size()==1,"Destination order or children incorrect");
            auto source=app.library.subwiki(app.subwikis.at(1).id);
            require(source.history("noticing").empty() && source.contentsOrder()==Strings{"a","b"} &&
                source.backup().find("Recovered entry")==string::npos,"Moved page leaked into old wiki");
            log("PASS default Main, rename, page move, duplicate title, independent contents and children.");
            closeRequested=true;
        }
    }
    void tiddlyInput(App& app) {
        if(n==4) {
            app.go(View::Settings);
            ui::GetIO().AddMousePosEvent(app.width*app.scale*.6f,app.height*app.scale*.6f);
        }
        if(n==6) ui::GetIO().AddMouseWheelEvent(0,-30);
        if(n!=1) return;
        if(mode.find("--tiddly-reopen")!=string::npos) {
            auto p=app.resolve("Field notes");
            require(p && p->created=="2015-05-31T12:34:56.007Z" && p->tiddlyFields.at("due")=="2028-03-02" &&
                p->version==2 && p->tags.size()==4 && p->tags[1]=="New York, NY","TiddlyWiki metadata lost on restart");
            log("PASS TiddlyWiki restart and edit persistence.");
            closeRequested=true;
            return;
        }
        auto initial=app.library.subwikis().size();
        auto original=app.db();
        auto count=original.all().size();
        auto base=app.subwikis.front().name;
        auto file=home()/wide(base+".html");
        writeFile(file,R"wiki(<!doctype html><!-- <div id="storeArea"> -->
            <script>const unused = '<div id="storeArea">';</script>
            <script type='application/json' class='tiddlywiki-tiddler-store'>[
              {"title":"Field notes","created":"20150531123456007","modified":"20240229091011230",
               "due":"2028-03-02","started":"20010701","tags":"Journal [[New York, NY]] #exact [[two words]]",
               "text":"Before [img[photo]]{{photo}}<img src=\"data:image/png;base64,SECRET\">![alt](pic.jpg)<$image source=\"photo\"/>after \u003c3"},
              {"title":"photo","type":"image/png","text":"SECRET"},
              {"title":"$:/core","text":"SECRET"},
              {"title":"diagram.svg","type":"image/svg+xml","text":"SECRET"},
              {"title":"Another page","tags":["TableOfContents","A B"],"modified":"2020-04-01T00:10:00+02:00"}
            ]</script><div id="storeArea" style="display:none;"></div>)wiki");
        app.importTiddlyWiki(file);
        require(app.subwikis.size()==initial+1 && app.subwikis.back().name==base+" (2)" &&
            app.pages.size()==2 && app.contents.size()==1 && original.all().size()==count,"TiddlyWiki subwiki isolation failed");
        auto imported=app.currentWiki;
        require(app.resolve("Field notes") && app.resolve("Another page"),"Imported titles missing");
        auto p=*app.resolve("Field notes");
        require(p.tags==Strings{"Journal","New York, NY","#exact","two words"} &&
            p.created=="2015-05-31T12:34:56.007Z" && p.updated=="2024-02-29T09:10:11.230Z" &&
            p.tiddlyFields.at("started")=="20010701" && p.body=="Before after <3","Lost TiddlyWiki text, tags or dates");
        require(app.resolve("Another page")->created=="2020-03-31T22:10:00.000Z","UTC offset or missing date fallback failed");
        app.edit(p.id);
        app.editPage.body+="!";
        app.checkpoint();
        app.flush();
        auto history=app.db().history(p.id);
        require(history.size()==2 && history[0].created==p.created && history[0].updated==p.updated &&
            history[1].tags==p.tags && history[1].tiddlyFields==p.tiddlyFields,"Edit changed imported fields");
        auto backup=app.db().backup();
        require(backup.find("SECRET")==string::npos,"Image or system payload in backup");
        Database copy(home()/L"tiddly-backup",{});
        require(copy.importBackup(backup)==2 && copy.get(p.id)->created==p.created &&
            copy.get(p.id)->tags==p.tags && copy.get(p.id)->tiddlyFields==p.tiddlyFields &&
            copy.history(p.id).front().updated==p.updated,"TiddlyWiki backup round-trip failed");
        writeFile(file,R"wiki(<div id=storeArea>
            <div title="A &amp; B" created="200411230302" modified="20130101225530" tags="[[one &amp; two]]">
            <pre>Hello &lt;world&gt; &#x1F44B;</pre>
            </div></div>)wiki");
        app.importTiddlyWiki(file);
        auto classic=app.resolve("A & B");
        require(classic && app.subwikis.back().name==base+" (3)" && classic->created=="2004-11-23T03:02:00.000Z" &&
            classic->updated=="2013-01-01T22:55:30.000Z" && classic->body=="Hello <world> 👋" &&
            classic->tags==Strings{"one & two"},"Legacy TiddlyWiki HTML import failed");
        auto json=home()/L"Journal export.json";
        writeFile(json,"\xef\xbb\xbf" R"([{"title":"One","created":"20201112"},{"title":"one","text":"你好"}])");
        app.importTiddlyWiki(json);
        require(app.pages.size()==2 && app.resolve("One") && app.resolve("one (2)") && app.resolve("one (2)")->body=="你好" &&
            app.resolve("One")->updated=="2020-11-12T00:00:00.000Z","JSON dates or title collisions failed");
        for(auto bad:{"<html>Unrelated</html>","<pre id='encryptedStoreArea'>...</pre>",
            R"([{"title":"Oops"},{"text":"Missing title"}])",R"([{"title":"Only","type":"image/jpeg"}])",
            R"(<script class="tiddlywiki-tiddler-store">[{</script>)"}) {
            writeFile(file,bad);
            bool rejected=false;
            try {app.importTiddlyWiki(file);} catch(const std::runtime_error&) {rejected=true;}
            require(rejected && app.library.subwikis().size()==initial+3 && app.pages.size()==2,"Failed import left a partial wiki");
        }
        // Force serialization to fail after the first row has been inserted.
        vector<Page> broken={p,p};
        broken.back().body="\xff";
        bool rolledBack=false;
        try {app.library.importTiddlyWiki("Broken",broken);} catch(const std::exception&) {rolledBack=true;}
        require(rolledBack && app.library.subwikis().size()==initial+3,"Failed write left a partial wiki");
        app.switchSubwiki(imported);
        app.go(View::Read,p.id);
        log("PASS TiddlyWiki HTML, classic, JSON, images, dates, tags, edits, backups, name conflicts and rejection.");
    }
    static void checkRename() {
        Database other(home()/L"RenameChecks",{});
        other.addSubwiki({"guide","Field guide"});
        auto db=other.subwiki("guide");
        auto target=db.save({"hill","Café hill","! Route\n[Café hill] and [[#Route]]"});
        db.save({"literal","Café hill#Map","A separate page."});
        db.save({"occupied","East ridge","An unrelated place."});
        const string untouched="Café hill [Café hillside] [[Café hill#Map]] [[Café hill|Other]] "
            "[[Main::Café hill]] [Café hill](https://example.org) `[Café hill]`\r\n```\r\n[[Café hill]]\r\n```";
        Page source{"notes","Walks","!! [CAFÉ HILL] [[Café hill]] [[view | Café hill#Route ]]\r\n"+untouched};
        source.tags={"Paths","café hill","North hill","Café hillside"};
        source.fields={{"Location","Café hill"}};
        db.save(source);
        Page tagOnly{"child","Picnic","Café hill"};
        tagOnly.tags={"Café hill"};db.save(tagOnly);
        other.save({"hill","Café hill","A local name."});
        Page remote{"notes","Journal","[Café hill] [[walk|field guide::Café hill#Route]]"};
        remote.tags={"Café hill"};remote=other.save(remote);
        remote.body+="\nPending notes.";other.checkpoint(remote);
        target.title="North hill";target=db.save(target);
        require(target.body=="! Route\n[North hill] and [[#Route]]" && target.version==2,
            "Renamed page lost a self-link or added a separate self-reference revision");
        auto versions=db.history("notes");
        require(versions.size()==2 && versions.front().body==source.body && versions.front().tags==source.tags &&
            versions.back().body=="!! [North hill] [[North hill]] [[view | North hill#Route ]]\r\n"+untouched &&
            versions.back().tags==Strings{"Paths","North hill","Café hillside"} && versions.back().fields==source.fields,
            "Rename missed a link or tag, rewrote unrelated text, or damaged history");
        auto journal=other.get("notes");
        require(journal && journal->tags==remote.tags && journal->body=="[Café hill] [[walk|field guide::North hill#Route]]" &&
            other.history("hill").size()==1,"Rename missed a qualified link or changed another wiki's local references");
        auto pending=other.recover();
        require(pending && pending->id=="notes" && pending->version==3 && pending->body==journal->body+"\nPending notes.",
            "Rename reverted pending work or created a conflict copy in another subwiki");
        db.save({"alias-note","Alternate name","[[Café hill]]"});
        target.title="NORTH HILL";db.checkpoint(target);
        auto recovered=db.recover();
        auto child=db.get("child");
        require(recovered && recovered->body.find("[NORTH HILL]")!=string::npos &&
            child && child->tags==Strings{"NORTH HILL"} && child->body=="Café hill" && !db.recover(),
            "Draft recovery lost a case-only rename or changed unlinked prose");
        auto tagHistory=db.history("child");
        require(tagHistory.size()==3 && child->description(&tagHistory[1])=="Edited tags",
            "Automatic tag capitalization change was missing from History");
        require(db.get("alias-note")->body=="[[NORTH HILL]]","An active alias was missed");
        db.save({"replacement","Café hill","Another page."});
        db.save({"other-note","A later name","[[Café hill]]"});
        recovered->title="East ridge";target=db.save(*recovered);
        require(target.title=="East ridge (2)" && db.get("child").value().tags==Strings{target.title} &&
            db.get("notes").value().body.starts_with("!! [East ridge (2)]") && db.history("occupied").size()==1,
            "References did not follow the final unique title");
        require(db.get("other-note")->body=="[[Café hill]]","An alias shadowed by a new title was rewritten");
        auto label=db.save({"special","TableOfContents","An ordinary page title."});
        Page root{"root","Index","[TableOfContents]"};root.tags={"TableOfContents"};db.save(root);
        label.title="Chapters";db.save(label);
        require(db.get("root")->tags==root.tags && db.get("root")->body=="[Chapters]",
            "A page title rename changed a reserved contents tag or missed a regular link");
        auto sharp=db.save({"sharp","C#","! Syntax"});
        db.save({"lesson","Tutorial","[[C##Syntax]] [[basics|C#]]"});
        sharp.title="Main::Language";sharp=db.save(sharp);
        require(db.get("lesson")->body=="[[Main::Language#Syntax|Field guide::Main::Language#Syntax]] [[basics|Field guide::Main::Language]]",
            "A literal subwiki prefix or hash in a title sent links to the wrong destination");
        log("PASS automatic tag and link updates, cross-wiki scope, markup, history, recovered renames and title collisions.");
    }
    static void checkMarkup() {
        for(int level=1;level<=6;++level) {
            string source=string(level,'!')+"Notes\r\n"+string(level,'!')+"  Notes\n"+string(level,'#')+" Notes";
            syntax::Lines lines{source};
            for(int i=0;i<3;++i)
                require(lines.next() && lines.heading==level && lines.text=="Notes","Heading level or text incorrect");
        }
        syntax::Lines plain{"!\n!!!\n!!!!!!! Too many\nWow!\n#tag\n![alt](photo)\n```\n!! Code\n```"};
        while(plain.next()) require(!plain.heading,"Punctuation, code or an image became a heading");
        Strings links;
        syntax::pageLinks("!![[ View | Café ]] and [River] [web](https://example.org) [[web|https://example.org]]\n"
            "`[[Example]]` [] [[ ]] [[bad|]] [[broken] [unsafe](file:///test) [[Later]]\n"
            "```text\n[[Code]] [Code]\n```\n[[never\nmatched]]\n[bad](unfinished [[Good]] [web](https://example.org)",
            [&](string_view target){links.emplace_back(target);});
        require(links==Strings{"Café","River","Later","Good"},"Bad link boundary or phantom backlink");
        require(syntax::excerpt("!! [[Walk|River path]]\nSee [Garden] and [the map](https://example.org)!")==
            "Walk See Garden and the map!","List excerpt leaked heading, URL or target markup");
        auto part=syntax::section("! **Old** [[Mill|Trail map]]\r\nPath\n!! Walk\nBridge\n# Road\nGate","OLD MILL");
        require(part && part->name=="Old Mill" && part->content=="Path\n!! Walk\nBridge",
            "Section lookup lost the rendered heading, a nested section or the next heading boundary");
    }
    float hoverX=0,hoverY=0;
    void linkFixtures(App& app) {
        string stretch;
        for(int i=0;i<40;++i) stretch+="Another bend in the path.\n";
        auto archive=std::find_if(app.subwikis.begin(),app.subwikis.end(),
            [](const Subwiki& w){return w.name=="Trail archive";});
        require(archive!=app.subwikis.end(),"Missing archive for section tests");
        auto other=app.library.subwiki(archive->id);
        Page remote{"ledger","Old ledger",stretch+"!! The bank\nWalk the [[garden route|Trail journal::Tea notes#South gate]].\n"+stretch};
        remote=other.save(remote);remote.title="River ledger";other.save(remote);
        Page page{"notebook","Tea notes","! Opening\n```\n!! South gate\n!! Hidden\n```\n"+stretch+
            "!! South gate\nRed sandstone pillars.\n"+stretch+"## North gate\nWhite stone steps.\n"+stretch};
        page=app.db().save(page);page.title="Café notebook";app.db().save(page);
        app.db().save({"plants","Café plants","Flowers beside the path."});
        Page trash{"lost","Café relic","A lost page about orchids."};trash.deleted=true;app.db().save(trash);
        app.db().save({"literal-hash","Plants#Guide","A title containing a hash."});
        app.db().save({"plans","Gate plans","[[South entrance|Tea notes#South gate]] opens at dawn.\n"
            "[[Unmapped clearing]]\n[[Lost entrance|Café notebook#East gate]]\n[[Café relic]]\n"
            "[[Missing archive|Unknown wiki::River path]]\n[[The bank|Trail archive::Old ledger#The bank]]\n"
            "[[Café notebook#North gate]] closes at dusk."});
        page=app.db().save({"orchid","Åster","An orchid in the shade."});
        page.title="Orchid";app.db().save(page);
        app.db().save({"wildlife","Field notes",stretch+"Found an ORCHID on a walk.\n"+stretch});
        app.db().save({"older","Early observations",stretch+"Nearby, an åster.\n"+stretch});
        app.db().save({"ignore","Examples","Orchids réorchid preÅster `Orchid` https://example.org/Orchid\n"
            "[[Orchid|River path]] [Orchid](https://example.org)\n```\nOrchid\n```"});
        app.reload(true);
        app.go(View::Read,"plans");
        using State=App::LinkState;
        require(app.linkState("Tea notes#SOUTH GATE")==State::Found &&
            app.linkState("Plants#Guide")==State::Found &&
            app.linkState("Trail archive::Old ledger#The bank")==State::Found,
            "Section alias, heading case, hash in a title or remote heading failed");
        require(app.linkState("Café notebook#Hidden")==State::MissingSection &&
            app.linkState("Café relic")==State::MissingPage &&
            app.linkState("Unmapped clearing#Trees")==State::MissingPage &&
            app.linkState("Unknown wiki::River path")==State::MissingWiki,
            "Misclassified a fenced heading, trash, missing page or missing subwiki");
        const auto& from=app.linkedFrom.at(app.byId.at("notebook"));
        require(from.size()==2,"Section backlinks were lost or duplicated");
        for(const auto& s:from) {
            require(s.context.find("[[")==string::npos && s.context.find("Tea notes")==string::npos &&
                ((s.page=="plans" && s.context.find("South entrance opens at dawn")!=string::npos) ||
                 (s.page=="ledger" && s.context.find("Walk the garden route")!=string::npos)),
                "A contextual backlink lost its label, surrounding sentence or source");
        }
    }
    void linkInput(App& app,int step,float x,float body) {
        auto& io=ui::GetIO();
        io.DeltaTime=.1f;
        auto click=[&](int tick,float a,float b) {
            if(step>=tick-1 && step<=tick+1)io.AddMousePosEvent(a,b);
            if(step==tick || step==tick+1)io.AddMouseButtonEvent(0,step==tick);
        };
        if(step==1) {io.AddMousePosEvent(0,0);linkFixtures(app);}
        if(step>=4 && step<=9)io.AddMousePosEvent(x+18,body+15);
        if(step==10) {
            auto& tip=app.linkPreview;
            require(tip.bounds.w>0 && tip.title.find("South gate")!=string::npos &&
                tip.excerpt.find("Red sandstone pillars")!=string::npos,"Section preview missed the heading or its text");
        }
        click(10,x+18,body+15);
        if(step==15) {
            require(app.id=="notebook" && app.sheetScroll>1100 && app.sheetScroll<1850,
                "Section link failed to scroll or matched a fenced heading");
            app.openLink("#North gate");
        }
        if(step==19) {
            require(app.id=="notebook" && app.sheetScroll>2300,"Same-page Markdown section did not scroll");
            app.navigate(false);
        }
        if(step==23) {
            require(app.id=="notebook" && app.sheetScroll>1100 && app.sheetScroll<1850,"Back lost first section");
            app.navigate(true);
        }
        if(step==27) {
            require(app.id=="notebook" && app.sheetScroll>2300,"Forward lost second section");
            app.openLink("Café notebook#Missing");
            require(app.view==View::Read && app.id=="notebook","Missing section created a phantom page");
            app.openLink("Trail archive::Old ledger#The bank");
        }
        if(step==31) {
            require(app.id=="ledger" && app.sheetScroll>1100,"Remote section missed its alias or scroll position");
            app.openLink("Trail journal::Orchid");
        }
        float toggle=body+31+36+21;
        if(step==34)require(app.mentionsPage==app.id && app.mentions.size()==2 && !app.mentionsOpen,
            "Mention count was unavailable before expanding the list");
        click(35,x+35,toggle+16);
        if(step==38) {
            require(app.mentionsOpen && app.mentions.size()==2,"Mentions missed plain text or included code, links, URLs or parts of words");
            for(const auto& m:app.mentions)
                require((m.page=="wildlife" && m.context.find("ORCHID")!=string::npos) ||
                    (m.page=="older" && m.context.find("åster")!=string::npos),"Mention missed the title or Unicode alias in context");
            title=app.mentions.front().page;
        }
        click(40,x+35,toggle+44+36);
        if(step==43) {
            require(app.view==View::Read && app.id==title && app.sheetScroll>1100 && app.sheetScroll<1800,
                "Mention did not open the matching line in its source");
            app.openLink("New clearing#Trees");
            require(app.view==View::Edit && app.editPage.title=="New clearing","New page retained a section suffix");
            app.go(View::Read,app.editPage.id);
            app.edit({},"Trip diary");
        }
        auto press=[&](int tick,ImGuiKey k) {
            if(step==tick || step==tick+1)io.AddKeyEvent(k,step==tick);
        };
        if(step==47)io.AddInputCharactersUTF8("Visit [[");
        if(step==48) {
            require(has(app.completion.options,"Gate plans") && !has(app.completion.options,"Café relic"),
                "Opening brackets did not suggest active pages");
            io.AddInputCharactersUTF8("Caf");
        }
        if(step==49)require(app.completion.options.size()==2 && has(app.completion.options,"Café notebook") &&
            has(app.completion.options,"Café plants"),"Completion search missed titles or included trash");
        press(50,ImGuiKey_DownArrow);
        if(step==52) {
            require(app.completion.pick==1,"Down arrow missed a suggestion");
            title="Visit [["+app.completion.options.at(1)+"]]";
        }
        press(52,ImGuiKey_Enter);
        if(step==55) {
            require(app.editPage.body==title,"Enter inserted a newline or the wrong suggestion");
            io.AddInputCharactersUTF8(" [[the path|Café notebook#So");
        }
        press(58,ImGuiKey_Tab);
        if(step==61) {
            title+=" [[the path|Café notebook#South gate]]";
            require(app.editPage.body==title,"Tab lost a link label or failed to insert the section");
            io.AddInputCharactersUTF8(" [[Trail archive::River led");
        }
        auto r=app.completion.bounds;
        click(65,r.x+30,r.y+48);
        if(step==69) {
            title+=" [[Trail archive::River ledger]]";
            require(app.editPage.body==title,"Click failed to complete a qualified link");
            io.AddInputCharactersUTF8(" [[Caf");
        }
        press(72,ImGuiKey_Escape);
        if(step==75) {
            require(app.view==View::Edit && app.editPage.body==title+" [[Caf" && !app.completion.bounds.w,
                "Escape changed the draft or left autocomplete open");
            io.AddInputCharactersUTF8("eteria]]");
        }
        if(step==78) {
            app.flush();
            auto saved=app.db().get(app.id);
            require(saved && saved->body==title+" [[Cafeteria]]","Dismissal lost editor focus or autosave");
            io.AddInputCharactersUTF8(" `[[Caf");
        }
        if(step==80) {
            require(!app.completion.input,"Inline code opened the suggestions menu");
            io.AddInputCharactersUTF8("]]`\n!! Trees\n[[#Tr");
        }
        press(83,ImGuiKey_Enter);
        if(step==86) {
            require(app.editPage.body.ends_with("!! Trees\n[[#Trees]]"),"Local heading in an unsaved draft was not selectable");
            log("PASS intelligent wiki linking, section navigation and history, link states, contexts, mentions and completion.");
            closeRequested=true;
        }
    }
    void markupInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        if(n>=65 && n<=77) {app.scale=1.25f;io.DisplaySize.y=760;}
        if(n==1) {
            io.AddFocusEvent(true);
            app.theme(false);
            checkRename();
            checkMarkup();
            app.saveSubwiki("Trail archive",false);
            Page archived;archived.id="archive";archived.title="Old path";archived.body="An older route.";
            archived=app.db().save(archived);
            archived.title="River path";app.db().save(archived);
            auto archive=app.db().subwikiId();
            auto oldPath=app.db().previewPage(archive,"OLD PATH");
            require(oldPath && oldPath->id=="archive","Remote preview missed an alias");
            Page newer;newer.id="newer";newer.title="Old path";newer=app.db().save(newer);
            oldPath=app.db().previewPage(archive,"Old path");
            require(oldPath && oldPath->id=="newer","Alias shadowed an existing title in a preview");
            newer.deleted=true;app.db().save(newer);
            oldPath=app.db().previewPage(archive,"Old path");
            require(oldPath && oldPath->id=="archive","Preview exposed a trashed page");
            auto file=home()/L"Trail journal.json";
            writeFile(file,R"wiki([
                {"title":"Weekend walks","text":"!![[Downstream|River path]]\n[Hill garden] overlooks the old mill.\n[[Draw a map|Trail map]] for the next walk.\n\n! Field notes\nLook for kingfishers near the weir.\n!!! Further reading\nSee [[Hill garden]] or the [park guide](https://example.org)."},
                {"title":"River path","text":"Start by the stone bridge."},
                {"title":"Hill garden","text":"The gate is open from dawn until dusk."}
            ])wiki");
            app.importTiddlyWiki(file);
            auto source=app.resolve("Weekend walks");
            require(source && source->body.starts_with("!![[Downstream|River path]]"),"Import lost wiki markup");
            require(app.linkedFrom.at(app.byTitle.at("hill garden")).size()==1,"Duplicate backlink");
            app.go(View::Read,source->id);
        }
        auto reading=[&](string_view name) {
            auto page=app.find(app.id);
            return app.view==View::Read && page && page->title==name;
        };
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+std::round((room-w)/2);
        float top=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        float body=top+std::clamp(w*.062f,38.f,54.f)+8+14+51+23;
        if(n>77) {
            if(n==78)log("PASS wiki headings, links, backlinks, preview, missing pages, code, cross-wiki navigation, wrapped hover and page previews.");
            hoverX=x;hoverY=body;
            linkInput(app,n-77,x,body);
            return;
        }
        auto click=[&](int tick,float a,float b) {
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(a,b);
            if(n==tick || n==tick+1) io.AddMouseButtonEvent(0,n==tick);
        };
        click(4,x+8,body+18); // First letter of the labelled heading.
        if(n==6) require(reading("River path"),"Heading link did not open its target");
        click(8,x+35,body+31+36+21+30+16); // First Linked from row.
        if(n==10) {
            require(reading("Weekend walks"),"Labelled backlink did not return to the source");
            app.edit(app.id);
        }
        click(12,x+w-45,top+70+52+8+17);
        if(n==14) require(app.preview,"Preview button missed");
        constexpr float headingHeight=39+4;
        hoverX=x;
        hoverY=top+70+52+8+42+19+headingHeight;
        click(16,x+8,hoverY+15);
        if(n==18) {
            require(reading("Hill garden"),"Single-bracket link failed in preview");
            app.navigate(false);
        }
        click(20,x+8,body+headingHeight+31+15);
        if(n==22) {
            require(app.view==View::Edit && app.editPage.title=="Trail map","Missing link used its label as the title");
            require(app.linkedFrom.at(app.byTitle.at("river path")).size()==1,"Wrong local backlink count");
            app.editPage.body="[[Upstream|Trail archive::River path]] and [Trail archive::RIVER PATH]\n[[std::vector]]";
            app.checkpoint();app.go(View::Read,app.editPage.id);app.theme(true);
        }
        click(25,x+8,body+15);
        if(n==27) {
            require(reading("River path") && app.id=="archive","Qualified link opened the wrong subwiki");
            const auto& sources=app.linkedFrom.at(app.byTitle.at("river path"));
            require(sources.size()==1 && sources[0].title=="Trail map","Cross-wiki backlinks leaked or duplicated");
        }
        click(29,x+35,body+31+36+21+30+16);
        if(n==31) {
            require(reading("Trail map") && app.resolve("Weekend walks"),"Cross-wiki backlink lost the source");
            auto count=app.pages.size();
            app.openLink("No such wiki::Lost");
            require(reading("Trail map") && !app.dirty,"An unknown wiki created a local page");
            app.edit(app.id);app.editPage.title="New trail map";app.checkpoint();
            app.openLink("New trail map");
            require(reading("New trail map") && app.pages.size()==count &&
                app.linkedFrom.at(app.byTitle.at("new trail map")).size()==1,"Preview or alias lookup ignored a rename");
            Page literal;literal.id="literal";literal.title="std::vector";app.db().save(literal);app.reload();
            app.openLink("std::vector");
            require(reading("std::vector") && app.linkedFrom.at(app.byTitle.at("std::vector")).size()==1,
                "An existing title with :: lost its local link");
            app.edit(app.id);
        }
        click(35,x+2*38+16,top+70+52+8+17);
        if(n==38) {
            require(app.editPage.body=="!! Heading","Heading toolbar inserted the wrong markup");
            app.flush();
            Page route;route.id="walks";route.title="Walking routes";
            route.body="[River path] or [[the long walk from the stone bridge, past the old oak trees by the water "
                       "and up to the ruined mill beyond the gardens on the hill|River path]].\n"
                       "[[The original route|Trail archive::River path]] followed the west bank.\n"
                       "[Trail map] shows the new footbridge.\n"
                       "[Mill pond] is a good place to stop for lunch.\n\n"
                       "[[Weekend walks]] has more ideas for the next trip.";
            app.saveNewState(route);
            app.toastEnd=0; // Keep the earlier missing-subwiki notice out of the hover capture.
        }
        if(n>=39) {hoverY=body;io.DeltaTime=.14f;}
        if(n==40 || n==41) io.AddMousePosEvent(x+160,body+15);
        if(n==42 || n==43) io.AddMousePosEvent(x+8,body+31+15);
        if(n==44) io.AddMousePosEvent(x+8,body+15); // Different occurrence of the same link.
        if(n==45) io.AddMousePosEvent(x+w-10,body+31+15);
        if(n>=46 && n<58) io.AddMousePosEvent(x+28,body+(2+(n-46)/4)*31+15);
        if(n==58) {
            app.theme(false);app.edit("walks");app.preview=true;
        }
        if(n>=60 && n<=71) io.AddMousePosEvent((x+45)*app.scale,(top+70+52+8+42+19+5*31+14+15)*app.scale);
        if(n==70 || n==71) io.AddMouseButtonEvent(0,n==70);
        if(n==72) {
            require(reading("Weekend walks") && !app.linkPreview.item,"Preview blocked a click or stayed open");
            app.go(View::Read,app.resolve("Hill garden")->id);
        }
        if(n>=73) io.AddMousePosEvent((x+35)*app.scale,(body+31+36+21+30+16)*app.scale);
    }
    void exportInput(App& app) {
        app.scale=1;
        auto& io=ui::GetIO();
        if(n==1) {
            io.AddFocusEvent(true);
            app.saveSubwiki("Export sample",false);
            auto data=parseTiddlyWiki(R"([{"title":"Test page","text":"Old draft","created":"20180102030405060",
                "modified":"20220304050607080","tags":"Café [[New York, NY]] #first","due":"2030-04-01"}])");
            auto page=data.pages.front();
            page.id=uuid();
            auto saved=app.db().save(page,SaveMode::FinishDraft);
            Page deleted;deleted.id=uuid();deleted.title="Trashed sample";deleted.deleted=true;
            app.db().save(deleted);
            app.reload();
            app.edit(saved.id);app.editPage.body="New text 👋";app.checkpoint();
            auto path=home()/L"current.json";
            app.exportSubwiki(app.currentWiki,App::ExportFormat::TiddlyWiki,path);
            auto entries=parseTiddlyWiki(readFile(path)).pages;
            require(entries.size()==1 && entries[0].body==app.editPage.body && entries[0].tags==page.tags &&
                entries[0].created==page.created && entries[0].updated==app.editPage.updated &&
                entries[0].updated!=page.updated && entries[0].tiddlyFields.at("due")=="2030-04-01",
                "TiddlyWiki JSON export lost current text, dates, tags or custom fields");
            auto sample=app.currentWiki;
            app.saveSubwiki("Unrelated",false);
            app.edit({},"Private page");
            app.editPage.body="Do not export this text";app.checkpoint();
            auto full=home()/L"sample.json";
            app.exportSubwiki(sample,App::ExportFormat::Backup,full);
            auto contents=readFile(full);
            Database copy(home()/L"export-restored",{});
            require(contents.find("Export sample")!=string::npos && contents.find("Do not export")==string::npos &&
                copy.importBackup(contents)==2 && copy.history(saved.id).size()==2 && copy.get(deleted.id)->deleted &&
                copy.get(saved.id)->created==page.created,"Individual backup lost history or leaked unrelated pages");
            app.exportSubwiki(sample,App::ExportFormat::TiddlyWiki,path);
            auto text=readFile(path);
            require(text.find("Do not export")==string::npos && text.find("Old draft")==string::npos &&
                text.find("Trashed sample")==string::npos && text.find("New text")!=string::npos &&
                app.dirty && app.view==View::Edit && app.currentWiki==sample+1 && app.editPage.title=="Private page",
                "Inactive subwiki export affected the editor or included private pages");
            app.go(View::All);
        }
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        click(3,100,42);
        click(7,286,108);
        if(n==10) require(app.wikiMenu==App::WikiMenu::Export && app.exportIndex==0 && app.currentWiki!=0,
            "Sidebar export icon switched wikis or targeted the wrong row");
        click(12,36,106);
        if(n==15) {
            require(app.wikiMenu==App::WikiMenu::List && app.menu,"Export back button failed");
            log("PASS individual subwiki export, full restore, TiddlyWiki round-trip, pending edits, isolation and menu.");
            closeRequested=true;
        }
    }
    void fieldInput(App& app) {
        app.scale=1;
        auto& io=ui::GetIO();
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(x,y);
            if(n==tick || n==tick+1) io.AddMouseButtonEvent(0,n==tick);
        };
        auto enter=[&](int tick) {
            if(n==tick || n==tick+1) io.AddKeyEvent(ImGuiKey_Enter,n==tick);
        };
        auto shown=[&] {
            Strings ids;
            for(auto& row:app.collectionLayout.value().rows) ids.push_back(app.pages[row.page].id);
            return ids;
        };
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        float x=app.left+(room-w)/2,y=app.bar+std::clamp(app.height*.041f,24.f,46.f);
        if(n==1) {
            io.AddFocusEvent(true);app.theme(false);
            app.saveSubwiki("Movies",false);
            Page p;p.id="film";p.title="The Matrix";p.tags={"Movies"};p.body="A science fiction film.";
            app.db().save(p);app.reload();app.edit(p.id);
        }
        click(3,x+w-198,y+87);
        if(n==7)io.AddInputCharactersUTF8("Year");
        enter(9);
        if(n==13)io.AddInputCharactersUTF8("1999");
        enter(16);
        if(n==19) {
            app.go(View::Read,"film");
            auto p=app.find("film");
            require(p->fields==Fields{{"Year","1999"}} && p->version==2 && app.topics.size()==1,
                "Adding a field through the editor failed");
            auto versions=app.db().history("film");
            require(versions[1].description(&versions[0])=="Edited fields",
                "Field change missing in history");
        }
        click(22,x+app.chipWidth("Movies")+40,y+std::clamp(w*.062f,38.f,54.f)+36);
        if(n==25) {
            require(app.query=="Year:1999" && shown()==Strings{"film"},"Field click did not filter by value");
            auto add=[&](string id,string title,string value) {
                Page p;p.id=id;p.title=title;p.body="1999";p.tags={"Movies"};
                if(!value.empty()) p.fields["year"]=value;
                app.db().save(p);
            };
            add("old","Old film","998");add("late","New film","2001");add("none","Unreleased","");
            app.reload();
        }
        if(n==27) {
            require(shown()==Strings{"film"},"Year search matched unrelated body text");
            app.go(View::Tag,"Movies");
        }
        click(30,app.width-94,app.toolbarY());
        click(34,app.width-130,app.toolbarY()+88);
        if(n==37) {
            require(shown()==Strings{"old","film","late","none"},"Numeric ascending sort or missing values");
            app.theme(true);
        }
        click(39,app.width-70,app.toolbarY());
        click(43,app.width-76,app.toolbarY()+88);
        if(n==46) {
            require(shown()==Strings{"late","film","old","none"},"Descending sort or missing values");
            app.query="Movies YEAR:>=1990 year:<2002";
        }
        if(n==48) {
            require(shown()==Strings{"late","film"},"Combined search and numeric bounds");
            app.query="year:";
        }
        if(n==50) {
            require(shown()==Strings{"late","film","old"},"Field presence search");
            app.edit("film");
        }
        click(53,x+46,y+135);
        if(n==57)io.AddInputCharactersUTF8("2000");
        enter(59);
        if(n==62) {
            app.flush();
            require(app.find("film")->fields.at("Year")=="2000","Changing a field failed");
        }
        click(64,x+46,y+135);
        click(68,app.left+room/2-120,app.bar+277);
        if(n==71) {
            app.flush();
            require(app.find("film")->fields.empty(),"Remove field failed");
            auto prior=app.db().history("film")[1];prior.version=app.find("film")->version;
            app.saveNewState(prior,2);
            auto film=*app.find("film");
            require(film.fields.at("Year")=="1999","Field restore failed");
            film.fields["Lead actor"]="A \"Quoted\" Name";
            film.fields["Score"]="9.5";
            film.fields["Title"]="example";
            film.tiddlyFields["meditations-fields"]="original";
            app.db().checkpoint(film);
            require(app.db().recover()->fields==film.fields,"Recovery dropped fields");
            app.reload();
            app.filterField("Lead actor",film.fields["Lead actor"]);
        }
        if(n==73) {
            require(shown()==Strings{"film"},"Multiword field or literal quotes broke chip search");
            app.query="9.5 Movies";
        }
        if(n==75) {
            require(shown()==Strings{"film"},"Free text search omitted field values");
            auto film=*app.find("film");
            Database copy(home()/L"field-restored",{});
            require(copy.importBackup(app.db().backup())==4 && copy.get("film")->fields==film.fields &&
                copy.history("film")[1].fields.at("Year")=="1999","Backup omitted fields");
            auto tw=parseTiddlyWiki(app.db().tiddlyWikiJson());
            auto it=std::find_if(tw.pages.begin(),tw.pages.end(),[](auto& p){return p.title=="The Matrix";});
            require(it!=tw.pages.end() && it->fields==film.fields && it->tiddlyFields.at("meditations-fields")=="original",
                "Fields did not survive TiddlyWiki export");
            app.edit("none");
        }
        float center=app.left+room/2;
        click(78,x+w-198,y+87);
        click(82,center+150,app.bar+132);
        click(86,center,app.bar+180);
        if(n==90)io.AddInputCharactersUTF8("Zoe");
        enter(92);
        if(n==95) {
            app.go(View::All);
            require(app.find("none")->fields==Fields{{"Lead actor","Zoe"}},"Reusing a field name failed");
            app.filterField("Lead actor");
        }
        if(n==97) {
            require(shown()==Strings{"film","none"} && app.sortField=="lead actor","Text field sort failed");
            Page single{"single","Solo game","PS3 appears only in the text."};
            single.fields={{"Platform","PC"}};
            app.db().save(single);
            Page game{"multi","Racing game","Shared release."};
            game.fields={{"Platform","PC, PS3"},{"Year","1988, 2002"}};
            app.db().save(game);
            app.reload();app.sortBy("",false);
            app.go(View::Read,"multi");
            auto match=[&](const string& query) {
                return SearchQuery(SearchSpec{query},{"platform","year"}).matches(game);
            };
            require(match("PLATFORM:pc platform:PS3") && match("Year:2002") &&
                match("year:>=2000 year:<2005") && !match("year:>=1990 year:<2000") &&
                !match("platform:ps") && !match("platform:PC platform:PS4"),
                "List membership, conjunction or single-item numeric bounds failed");
            require(fieldValues(" PC, ,  pC,\t#1,\"Paris, France\" , \"A \"\"quote\"\"\",")==
                Strings{"PC","#1","Paris, France","A \"quote\""},"Field list parsing lost literal values");
            int hits=0;float row=0;
            app.chips(game,0,row,130,App::ChipMode::Browse,&hits);
            require(row>=66 && hits>=7,"Wrapped list chips lost rows or click targets");
        }
        float labelWidth=app.measure(app.f.bold,15,"Platform")+20;
        float chipY=y+std::clamp(w*.062f,38.f,54.f)+36;
        click(101,x+labelWidth+app.measure(app.f.sans,15,"PC")+32,chipY);
        if(n==104) {
            require(app.query=="Platform:PS3" && shown()==Strings{"multi"},
                "Reader chip failed to select the second value");
        }
        click(107,x+39+labelWidth+13,y+164);
        if(n==110) {
            require(app.query=="Platform:PC" && shown()==Strings{"multi","single"} &&
                app.collectionLayout->rows[1].firstHit==7,"List click or virtualized hit count failed");
            app.go(View::Read,"multi");
        }
        click(113,x+20,chipY);
        if(n==116) {
            require(app.query=="Platform:\"PC, PS3\"" && shown()==Strings{"multi"},
                "Field name lost the complete list filter");
            app.edit("multi");
        }
        click(119,x+46,y+135);
        if(n==122)require(app.fieldEditor.value=="PC, PS3","Editor split the original field");
        if(n==123 || n==124)io.AddKeyEvent(ImGuiKey_Escape,n==123);
        if(n==127) {
            require(app.db().history("multi").size()==1,"Filtering or viewing a list rewrote a page");
            app.switchSubwiki(0);
            require(app.columns.empty() && app.sortField.empty(),"Field state leaked into another subwiki");
            log("PASS field editor, individual and full-list chip filters, combined search, numeric ranges, sorting, history, recovery and exports.");
            closeRequested=true;
        }
    }
    ULONGLONG scrollStart=0;
    void navigationInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        auto alt=[&](int tick,ImGuiKey key){
            if(n!=tick && n!=tick+1)return;
            io.AddKeyEvent(ImGuiMod_Alt,n==tick);io.AddKeyEvent(key,n==tick);
        };
        auto click=[&](int tick,float offset) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent(app.left+offset,app.toolbarY());
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        auto mouse=[&](int tick,int side) {
            if(n==tick || n==tick+1)SendMessageW(app.window,n==tick?WM_XBUTTONDOWN:WM_XBUTTONUP,
                MAKEWPARAM(0,side),MAKELPARAM(300,300));
        };
        if(reopenNavigation) {
            if(n!=2)return;
            require(app.tabs.size()==2 && app.currentTab==1 && app.id=="river" &&
                app.tabs[0].pinned && app.tabs[0].forward.size()==1 && app.tabs[0].forward.back().page=="brook",
                "Per-tab forward lists did not survive restart");
            app.navigate(true);
            require(app.query=="Year:2001" && app.sortField=="year" && app.descending,
                "Search and sort not restored after restart");
            app.navigate(false);app.navigate(false);
            require(app.view==View::Tag && app.tag=="Travel","Tag visit did not survive restart");
            app.selectTab(0);app.navigate(true);
            require(app.id=="brook" && app.tabs.size()==2 && app.tabs[0].pinned,"Pinned navigation created a tab");
            app.navigate(false);
            require(app.id=="river","Wrong tab history after pinning");
            app.navigate(false);
            require(app.id=="river","Back navigated beyond the first entry");
            app.selectTab(1);app.navigate(true);
            require(app.id=="river","First tab navigation changed the second trail");
            app.go(View::History,"river");app.pick=0;app.fullRevision=true;app.go(View::Revision);
            auto seq=app.log.at(app.pick).seq;
            app.go(View::Settings);app.navigate(false);
            require(app.view==View::Revision && app.log.at(app.pick).seq==seq && app.fullRevision,
                "Version visit did not restore the original revision");
            app.go(View::Read,"brook");
            auto p=*app.find("brook");p.deleted=true;app.saveNewState(p);
            require(app.tabs[0].forward.empty(),"Trashed page survived in another tab's Forward list");
            app.navigate(false);
            require(app.view==View::Revision,"Back reopened a trashed page");
            for(int i=0;i<115;++i) app.go(i%2?View::Stars:View::All);
            require(app.tabs[1].back.size()==100,"Navigation storage was not bounded");
            log("PASS independent Back and Forward across restart, tags, fields, revisions, trash and history limit.");
            closeRequested=true;
            return;
        }
        if(n==1) {
            io.AddFocusEvent(true);app.saveSubwiki("Navigation",false);app.theme(false);
            Page p;p.id="path";p.title="Walking the coast";p.tags={"Travel"};
            for(int i=0;i<65;++i)p.body+="A long walk beside the sea.\n\n";
            app.db().save(p);
            p.id="brook";p.title="Brook";p.body="A blue stream.";p.fields={{"Year","2002"}};app.db().save(p);
            p.id="river";p.title="River";p.body="A blue river.";p.fields={{"Year","2001"}};app.db().save(p);
            app.reload();app.go(View::Read,"path");
        }
        auto& first=app.tabs.front();
        if(n==4)ui::SetScrollY(ui::FindWindowByName("Meditations")->DC.ChildWindows.back(),683);
        if(n==7) {
            require(app.sheetScroll>600,"Expected scrolling before link");
            app.openLink("Brook");
        }
        click(9,85);
        if(n==13) require(app.id=="path" && app.sheetScroll>600 && first.forward.size()==1,
            "Toolbar Back lost reading position");
        click(14,120);
        if(n==16)require(app.id=="brook" && first.forward.empty(),"Forward button did not open Brook");
        alt(17,ImGuiKey_LeftArrow);
        if(n==20)require(app.id=="path","Alt+Left failed");
        alt(21,ImGuiKey_RightArrow);
        if(n==23)require(app.id=="brook","Alt+Right failed");
        mouse(24,XBUTTON1);
        if(n==26)require(app.id=="path","Mouse Back failed or fired twice");
        mouse(27,XBUTTON2);
        if(n==29) {
            require(app.id=="brook","Mouse Forward failed or fired twice");
            app.edit("brook");app.editPage.body="A blue stream after the rain.";app.checkpoint();
        }
        alt(31,ImGuiKey_LeftArrow);
        if(n==33) {
            require(!app.dirty && app.id=="path" && first.forward.size()==1 &&
                app.db().get("brook")->body=="A blue stream after the rain.","Back lost edits or added an edit stop");
            SendMessageW(app.window,WM_APPCOMMAND,0,MAKELPARAM(0,APPCOMMAND_BROWSER_FORWARD));
        }
        if(n==36) {
            require(app.id=="brook" && app.view==View::Read,"Browser forward command failed");
            app.navigate(false);
            auto p=*app.find("path");p.favorite=true;app.saveNewState(p);
            require(first.forward.size()==1 && first.back.size()==1,"Favorite added a navigation step");
            app.openLink("River",true);
            require(app.tabs.size()==2 && app.tabs[1].back.empty() && app.tabs[1].forward.empty(),
                "New tab inherited the previous history");
            app.openLink("Brook");app.navigate(false);app.pinTab(1);
            app.selectTab(1);
            require(app.id=="path" && app.tabs[1].forward.size()==1,"Tab switch or pin lost forward entries");
            app.go(View::Tag,"Travel");
            require(app.tabs[1].forward.empty() && app.tabs[0].forward.size()==1,"Branch cleared the wrong Forward list");
            app.go(View::Read,"river");
            app.focusSearch=true;
        }
        if(n==39)io.AddInputCharactersUTF8("bl");
        if(n==41)io.AddInputCharactersUTF8("ue");
        if(n==43 || n==44)io.AddKeyEvent(ImGuiKey_DownArrow,n==43);
        if(n==46 || n==47)io.AddKeyEvent(ImGuiKey_Enter,n==46);
        if(n==48)require(app.query.empty() && app.id=="river","Search did not open its second result");
        alt(49,ImGuiKey_LeftArrow);
        if(n==51) require(app.query=="blue" && app.searchPick==1,"Search or highlighted row not restored");
        alt(52,ImGuiKey_LeftArrow);
        if(n==55) {
            require(app.query.empty() && app.id=="river" && app.tabs[1].back.back().tag=="Travel",
                "Typing search added one history entry per character");
            app.navigate(true);app.navigate(true);
            require(app.query.empty() && app.id=="river","Search traversal lost its destination");
            app.navigate(false);app.navigate(false);
            app.filterField("Year","2001");app.sortBy("year",true);app.navigate(false);
            require(app.id=="river" && app.tabs[1].forward.size()==1,"Field filter introduced a phantom visit");
            auto original=app.currentWiki;
            app.switchSubwiki(0);app.switchSubwiki(original);
            require(app.tabs.size()==2 && app.tabs[1].forward.back().query=="Year:2001",
                "Switching wikis mixed histories");
        }
        if(n>=59) {app.scale=1.25f;app.theme(true);}
        auto jump=[&](int tick,float offset) {
            if(n>=tick-1 && n<=tick+1)
                io.AddMousePosEvent((app.left+offset)*app.scale,app.toolbarY()*app.scale);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(1,n==tick);
            if(n>=tick+2 && n<=tick+4)
                io.AddMousePosEvent((app.left+offset+90)*app.scale,(app.toolbarY()+80)*app.scale);
            if(n==tick+3 || n==tick+4)io.AddMouseButtonEvent(0,n==tick+3);
        };
        jump(61,85);
        if(n==67)require(app.id=="path" && app.tabs[1].forward.size()==3,"Back menu did not jump two visits");
        jump(69,120);
        if(n==75) {
            require(app.id=="river" && app.tabs[1].back.back().tag=="Travel" &&
                app.tabs[1].forward.size()==1 && app.tabs[1].forward.back().query=="Year:2001",
                "Forward menu lost intervening visits");
            log("PASS toolbar, multi-step jumps, mouse side buttons, shortcuts, edit save, branching, scroll, search and subwiki isolation.");
            closeRequested=true;
        }
    }
    void tabInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=1;
        if(reopenTabs) {
            if(n!=2) return;
            require(app.tabs.size()==3 && app.currentTab==2 && app.id=="cedar" && app.view==View::Read &&
                app.tabs.front().pinned && app.tabs.front().page=="start" && app.tabs[1].query=="Cedar",
                "Tab order, pin, search or selection was not restored");
            require(app.find("cedar")->body=="Café 🌿 in the woods","Saved tab text missing after restart");
            app.selectTab(0);
            require(app.id=="start" && app.view==View::Read,"Pinned page did not reopen");
            app.pinTab(2);
            require(app.currentTab==0 && app.tabs[1].page=="cedar" && app.tabs[1].pinned,"Pin group out of order");
            app.pinTab(1);
            app.go(View::Read,"start",true);
            auto copy=*app.find("start");
            copy.deleted=true;app.saveNewState(copy);
            require(app.tabs.size()==3 && app.view==View::Trash && app.tabs[0].page=="cedar" &&
                app.tabs[1].query=="Cedar" && !app.tabs[0].pinned,
                "Trashed page left stale tabs");
            copy=*app.find("start");copy.deleted=false;app.saveNewState(copy);
            app.pinTab(app.currentTab);
            app.pinTab(0);
            app.closeTab(0);
            app.closeTab(0);
            app.closeTab(0);
            require(app.tabs.empty() && app.currentTab==0 && app.pages.size()==3,
                "Closing the last tab reopened a tab or lost pages");
            app.restoreTabs("cedar","","");
            require(app.tabs.size()==3,"Failed reading saved session");
            app.go(View::Read,"creek",true);
            app.go(View::Read,"creek",true);
            app.movePage(app.subwikis.size()-1);
            require(app.tabs.size()==1 && app.id=="creek" && app.view==View::Read,
                "Moved page did not open alone in the blank subwiki");
            app.switchSubwiki(app.subwikis.size()-2);
            require(app.tabs.size()==3 && app.id=="cedar" && !app.find("creek"),"Moved page left stale tabs");
            app.db().setting("tabs","{");
            app.restoreTabs("cedar","","");
            require(app.tabs.size()==1 && app.id=="cedar","Malformed tab preference blocked fallback");
            app.edit("cedar");app.editPage.body="A quiet evening.";app.checkpoint();
            app.closeTab(0);
            require(app.tabs.empty() && !app.dirty && app.db().get("cedar")->body=="A quiet evening.",
                "Closing the only editor lost its pending edit");
            auto original=app.currentWiki;
            app.switchSubwiki(app.subwikis.size()-1);
            require(app.id=="creek","Blank workspace leaked into another subwiki");
            app.switchSubwiki(original);
            require(app.tabs.empty(),"Switching subwikis reopened the last closed tab");
            log("PASS restored tabs, pin order, trash, move, last-tab close and malformed preference fallback.");
            closeRequested=true;
            return;
        }
        auto shortcut=[&](int tick,ImGuiKey key,bool back=false) {
            if(n!=tick && n!=tick+1) return;
            io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
            if(back)io.AddKeyEvent(ImGuiMod_Shift,n==tick);
            io.AddKeyEvent(key,n==tick);
        };
        auto click=[&](int tick,float x,float y,int button=0) {
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(n==tick || n==tick+1) io.AddMouseButtonEvent(button,n==tick);
        };
        if(blankTabs) {
            auto blank=[&]{return app.tabs.empty() && app.currentTab==0 && app.id.empty() && app.query.empty();};
            if(n==1) {
                io.AddFocusEvent(true);
                require(blank() && app.find("cedar") && app.find("cedar")->body=="A quiet evening.",
                    "Restart failed to preserve the blank workspace and edited page");
                app.navigate(false);app.navigate(true);
            }
            shortcut(3,ImGuiKey_W);
            shortcut(6,ImGuiKey_Tab);
            shortcut(9,ImGuiKey_Tab,true);
            if(n==11) require(blank(),"Closing or cycling tabs opened a tab in the blank workspace");
            click(13,app.left+75,24);
            if(n==15) require(app.tabs.size()==1 && app.view==View::All && app.tabs[0].back.empty(),
                "Plus failed to open a fresh tab from blank");
            click(17,app.left+215,24);
            if(n==19) require(blank(),"Close button did not close the last tab");
            shortcut(20,ImGuiKey_N);
            if(n==22) require(app.tabs.size()==1 && app.view==View::Edit,"Ctrl+N failed from blank");
            click(24,app.left+100,24,2);
            if(n==26) require(blank() && app.pages.size()==2,"Closing an empty editor created a page or tab");
            shortcut(27,ImGuiKey_K);
            if(n==30) io.AddInputCharactersUTF8("Ce");
            if(n==31) io.AddInputCharactersUTF8("dar");
            if(n==32) require(app.query=="Cedar" && app.tabs.size()==1 && app.tabs[0].back.empty(),
                "First search from blank lost focus or added a history entry");
            if(n==33 || n==34) io.AddKeyEvent(ImGuiKey_Enter,n==33);
            if(n==36) {
                require(app.tabs.size()==1 && app.id=="cedar" && app.view==View::Read,
                    "Searching from blank did not open a page");
                app.pinTab(0);app.newTab();app.newTab();
            }
            click(39,app.left+322,24,1);
            click(43,app.left+383,117);
            if(n==45) {
                require(app.tabs.size()==1 && app.tabs[0].pinned && app.id=="cedar",
                    "Close unpinned tabs did not preserve the pin");
                app.pinTab(0);app.edit("cedar",{},true);
                app.editPage.body="Quiet again.";app.checkpoint();
            }
            click(48,app.left+100,24,1);
            click(52,app.left+161,117);
            if(n==54) require(blank() && !app.dirty && app.db().get("cedar")->body=="Quiet again.",
                "Close all tabs did not save the active editor and leave a blank workspace");
            shortcut(55,ImGuiKey_T);
            if(n==57) {
                require(app.tabs.size()==1 && app.view==View::All,"Ctrl+T failed from blank");
                app.closeTab(0);
            }
            click(60,86,app.height<850?199:220);
            if(n==62) {
                require(app.tabs.size()==1 && app.view==View::All && app.tabs[0].back.empty(),
                    "Sidebar navigation from blank created a phantom history entry");
                app.closeTab(0);
            }
            click(65,app.left+34,24);
            if(n==67) require(blank() && !app.side,"Hiding the sidebar from blank failed");
            click(69,34,24);
            if(n==71) {
                require(blank() && app.side,"Sidebar could not be reopened from blank");
                log("PASS blank workspace, restart, closing all tabs, pins, shortcuts, search and sidebar.");
                closeRequested=true;
            }
            return;
        }
        if(n==1) {
            io.AddFocusEvent(true);
            app.saveSubwiki("Tabs",false);app.theme(false);
            Page p;p.id="start";p.title="The walking journal";p.body="[[Creek]]";
            for(int i=0;i<90;++i) p.body+="\n\nA quiet path under the canopy.";
            app.db().save(p);
            p.id="cedar";p.title="Cedar";p.body="";app.db().save(p);
            p.id="creek";p.title="Creek";p.body="A walk by the river.";app.db().save(p);
            app.reload();app.go(View::Read,"start");
        }
        shortcut(3,ImGuiKey_T);
        if(n==6) {
            require(app.tabs.size()==2 && app.view==View::All,"Ctrl+T did not open a tab");
            io.AddInputCharactersUTF8("Cedar");
        }
        if(n==8) {
            require(app.query=="Cedar","New tab did not focus search");
            io.AddKeyEvent(ImGuiMod_Ctrl,true);
        }
        click(10,app.left+250,app.bar+135);
        if(n==12) {
            io.AddKeyEvent(ImGuiMod_Ctrl,false);
            require(app.tabs.size()==3 && app.id=="cedar" && app.currentTab==2,"Ctrl-click did not open a page");
        }
        shortcut(14,ImGuiKey_Tab);
        if(n==16) require(app.currentTab==0 && app.id=="start","Forward tab wrap failed");
        shortcut(17,ImGuiKey_Tab,true);
        if(n==19) require(app.currentTab==2 && app.id=="cedar","Reverse tab wrap failed");
        click(21,app.left+100,24,1);
        click(25,app.left+161,49);
        if(n==27) {
            require(app.tabs[0].pinned && app.currentTab==2,"Tab menu pin changed selection or failed");
            app.edit("cedar");
        }
        if(n==30) io.AddInputCharactersUTF8("Café 🌿");
        click(33,app.left+100,24);
        if(n==35) {
            require(!app.dirty && app.currentTab==0 && app.id=="start" &&
                app.db().get("cedar")->body=="Café 🌿","Clicking another tab lost a pending edit");
        }
        shortcut(36,ImGuiKey_W);
        if(n==38) {
            require(app.tabs.size()==3 && app.currentTab==0,"Ctrl+W closed a pinned tab");
            app.openLink("Creek");
            require(app.tabs.size()==4 && app.id=="creek" && app.tabs[0].page=="start",
                "Following a link replaced a pin");
        }
        shortcut(40,ImGuiKey_W);
        if(n==43) {
            require(app.view==View::Edit && app.currentTab==2 && app.editPage.body=="Café 🌿","Editor did not resume");
            io.AddInputCharactersUTF8(" in the woods");
        }
        shortcut(46,ImGuiKey_Tab,true);
        if(n==48) {
            require(app.currentTab==1 && app.query=="Cedar" && app.db().get("cedar")->body=="Café 🌿 in the woods",
                "Ctrl+Shift+Tab lost the editor caret, edit or search state");
            app.selectTab(0);
        }
        if(n==51) ui::SetScrollY(ui::FindWindowByName("Meditations")->DC.ChildWindows.back(),585);
        if(n==54) {
            require(app.sheetScroll>500,"Tab test did not scroll");
            app.selectTab(1);
        }
        if(n==57) app.selectTab(0);
        if(n==60) {
            require(app.sheetScroll>500,"Reading position lost on tab switch");
            app.selectTab(2);
            app.go(View::Read,"cedar");
        }
        click(63,app.left+10+3*222+21,24);
        if(n==65) require(app.tabs.size()==4 && app.view==View::All,"Plus button did not open a tab");
        click(67,app.left+10+3*222+83,24,2);
        if(n==69) {
            require(app.tabs.size()==3 && app.id=="cedar","Middle click did not close tab");
            app.go(View::All,{},true);
        }
        click(72,app.left+250,app.bar+135,2);
        if(n==74) {
            require(app.tabs.size()==5 && app.view==View::Read,"Middle click did not open a page");
            app.closeTab(4);app.closeTab(3);
            for(int i=0;i<7;++i) app.go(View::Read,i%2?"creek":"start",true);
            app.theme(true);
        }
        if(n>=75 && n<87) app.scale=1.5f;
        click(79,app.width-26,23);
        click(83,app.width-235,69);
        if(n==85) {
            require(app.currentTab==0 && app.id=="start","Overflow menu failed at 150% DPI");
            while(app.tabs.size()>3) app.closeTab(app.tabs.size()-1);
            app.selectTab(2);
            auto original=app.currentWiki;
            app.saveSubwiki("Separate tabs",false);
            require(app.view==View::All && app.tabs.size()==1 && app.pages.empty(),"Tab leaked into new subwiki");
            app.closeTab(0);
            app.switchSubwiki(original);
            require(app.tabs.size()==3 && app.id=="cedar" && app.tabs[0].pinned,"Subwiki tabs lost");
        }
        if(n==89) {
            log("PASS new tab, Ctrl-click, middle click, cycling, pins, editor save, cursor, scroll, search, overflow and subwiki isolation.");
            closeRequested=true;
        }
    }
    void largeInput(App& app) {
        auto& io=ui::GetIO();
        app.scale=n>=19?1.25f:1.f;
        if(n==1) {
            io.AddFocusEvent(true);
            vector<Page> batch(10000);
            for(size_t i=0;i<batch.size();++i) {
                auto& p=batch[i];
                p.title="Entry "+std::to_string(i);
                p.body="Sample body "+string(1000,'a');
                p.updated="2025-01-01T12:00:00Z";
                if(i%2) p.tags={"Topic "+std::to_string(i)};
                if(i%4==3) p.tags.insert(p.tags.end(),{string(70,'W'),"Wrapped"});
            }
            app.subwikis.push_back(app.library.importTiddlyWiki("Large",batch));
            app.switchSubwiki(app.subwikis.size()-1);
            app.go(View::All);
        }
        if(n>=2 && n<=13) io.AddMousePosEvent(700,400);
        if(n==4) scrollStart=GetTickCount64();
        if(n>=4 && n<=13) io.AddMouseWheelEvent(0,-1);
        auto sheet=[](){
            return ui::FindWindowByName("Meditations")->DC.ChildWindows.back();
        };
        if(n==14) {
            log("10,000 pages, 10 scroll frames: "+std::to_string(GetTickCount64()-scrollStart)+
                " ms, vertices in last frame: "+std::to_string(io.MetricsRenderVertices));
            require(io.MetricsRenderVertices<50000,"Offscreen pages were drawn");
            require(sheet()->Scroll.y>0 && sheet()->ScrollMax.y>1000000,"Large collection was truncated");
            ui::SetScrollY(sheet(),sheet()->ScrollMax.y);
        }
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        click(17,700,app.height-100);
        if(n==19) {
            require(app.view==View::Read && app.id==app.pages.back().id,"Last page click missed");
            app.go(View::All);
        }
        // The oversize second chip forces the third onto a separate line.
        float room=app.width-app.left;
        float w=std::min(std::clamp(app.width*.62f,760.f,910.f),room-std::clamp(room*.14f,42.f,130.f));
        click(22,app.left+(room-w)/2+55,app.bar+std::clamp(app.height*.041f,24.f,46.f)+72+78+66+14);
        if(n==24) {
            require(app.view==View::Tag && app.tag=="Wrapped","Wrapped tag missed at 125% DPI");
            app.query="Entry";
        }
        if(n==27) {
            app.searchPick=9999;
            io.AddKeyEvent(ImGuiKey_DownArrow,true);
        }
        if(n==28) io.AddKeyEvent(ImGuiKey_DownArrow,false);
        if(n==30) {
            require(sheet()->Scroll.y>1000000,"Keyboard did not scroll to distant result");
            app.searchPick=0;
            io.AddKeyEvent(ImGuiKey_Enter,true);
        }
        if(n==31) {
            require(app.view==View::Read && app.id==app.pages.front().id,"Offscreen search selection failed");
            io.AddKeyEvent(ImGuiKey_Enter,false);
            auto sidebar=ui::FindWindowByName("Meditations")->DC.ChildWindows.front();
            require(sidebar->ScrollMax.y>150000,"Long sidebar tag list was truncated");
            ui::SetScrollY(sidebar,sidebar->ScrollMax.y);
        }
        click(34,80,app.browseFoot()-26);
        if(n==36) {
            require(app.view==View::Tag && app.tag==app.topics.rbegin()->second.first,"Last sidebar tag missed");
            log("PASS large collection scrolling, last page, wrapped tags, keyboard search and last sidebar tag.");
            scrollStart=GetTickCount64();
            app.go(View::Maintenance);
        }
        if(n>36 && app.view==View::Maintenance) {
            require(app.audit.error.empty(),app.audit.error.c_str());
            if(!app.audit.ready)return;
            require(app.audit.active==10000 && app.audit.counts[int(maintenance::Check::Orphans)]==10000 &&
                    app.audit.counts[int(maintenance::Check::Pages)]==9999,"Large scan missed orphaned or identical pages");
            log("PASS 10,000-page background maintenance scan in "+std::to_string(GetTickCount64()-scrollStart)+" ms.");
            scrollStart=GetTickCount64();
            app.discover();
            app.tabs[app.currentTab].discovery.text="sample words:3";
        } else if(n>36 && app.view==View::Discover) {
            auto& d=app.discovery;
            require(d.error.empty(),d.error.c_str());
            if(!d.applied)return;
            require(d.rows.size()==10000 && io.MetricsRenderVertices<50000,
                "Large filtered search lost pages or drew offscreen rows");
            log("PASS 10,000-page filtered search in "+std::to_string(GetTickCount64()-scrollStart)+" ms.");
            auto start=GetTickCount64();
            auto copy=app.library.backupLibrary(home()/L"Backups");
            auto saved=GetTickCount64();
            Database empty(home()/L"large-restore",{});
            empty.restoreLibrary(copy);
            require(copy.pages>=10000 && copy.wikis==app.subwikis.size() &&
                empty.subwiki(app.db().subwikiId()).all().size()==10000,"Large full backup missed pages");
            log("PASS full backup with 10,000-page subwiki in "+std::to_string(saved-start)+
                " ms, restored and checked in "+std::to_string(GetTickCount64()-saved)+" ms.");
            closeRequested=true;
        }
    }
    int reviewStep=0;
    string dashboardCapture,ignoredKey;
    void seedDashboard(App& app) {
        // Main and Trail journal share page IDs to catch scope leakage.
        auto note=app.db().save({"weather","Weather journal","! Winter\n[[Trail journal::Mailbox]]"});
        note.title="Weather log";app.db().save(note);
        app.saveSubwiki("Trail journal",false);
        auto add=[&](string id,string name,string body,Strings tags={"Field guide"}) {
            Page p{id,name,body};
            p.tags=tags;app.db().save(p);
        };
        add("guide","Field guide","! Landscape\nFollow the north shore to the bird hide.",{"TableOfContents"});
        add("weather","Mailbox","This page has an incoming link from Main.",{});
        add("alone","Loose leaf","A sketch without an index entry.",{"Botany"});
        add("child","Bird hide","The key is under the bench.");
        add("empty","Blank notebook"," \t\n");
        add("todo","Winter walks","TODO: research the ice sheet.");
        add("bullet","Café plans","Café stops along the route.\n* **TODO**: check opening hours.");
        add("draft","Draft route","The final route goes over the hill because");
        add("temp","Seasonal log","! Temporary notes\nTake a spare pair of socks.");
        add("broken","Unmapped paths","[[Lost cabin]] and [[Field guide#Lakes]] and [[Main::Weather log#Spring]]");
        add("remote","Source notes","[[Field guide#Landscape]] and [[Main::Weather journal#Winter]]");
        add("absent","Lost journal","[[No such wiki::Field guide]]");
        add("local","Local map","[[#Waterfalls]]\n!! Waterfalls\nWalk upstream.");
        add("wrong","Old map","[[#Waterfalls]]");
        add("alias","Map notes","[[Main::Weather log]] and [Field guide].");
        add("example","Code samples","`[[Lost cabin]]` and `TODO: test`\n```\n[[Fake]]\n! Temporary notes\nTBD\n```");
        Page trash{"deleted","Retired route","TODO: replace [[Missing]] with [[Loose leaf]]"};
        trash.deleted=true;app.db().save(trash);
        const string copy="At dawn the keeper walks down the winding trail to light the lamps before the first boats reach the sheltered harbour.";
        add("lantern","Lantern duty",copy);
        add("keeper","Keeper's log",copy);
        add("dawn","Dawn","The sky was grey over the ridge.");
        add("dawn-copy","Dawn (2)","Watch the sunrise from the farm.");
        const string repeat="The coastal railway leaves the town square each morning and crosses the river on a narrow bridge near the lighthouse.";
        add("crossing","Bridge plans","The original route curved inland beside a quiet pasture before turning north through a tunnel in the cliffs.\n\n"+repeat);
        add("timetable","Rail timetable",repeat+"\n\nOnly two services run on Sunday. The final train returns just after sunset and carries mail to the port.");
        const string twice="Pack a waterproof jacket, two bottles of water, a warm hat and a head torch for the overnight hike.";
        add("gear","Packing list",twice+"\n\n! Equipment\n\n"+twice);
        add("sample","Example passage","```\n"+repeat+"\n"+copy+"\n```");
        add("bad","Lost bracket","An imported category.",{"[[Gaming: All"});
        add("game","Tactics","The hardest part is planning several moves ahead.",{"Gaming: Stratgey"});
        add("castle","Castle walls","Defend the walls with the archers.",{"Gaming: Strategy"});
        add("port","Harbour watch","Build docks first.",{"Gaming: Strategy"});
        add("doom","Doom (1991)","An early shooter.",{"Gaming: 1993"});
        add("old","Census","The capital of Erebos has 420 inhabitants.");
        add("new","Village notes","The capital of Erebos has 600 inhabitants.");
        add("island","Island guide","The city of Sol is inhabited.");
        add("survey","Island survey","The city of Sol is not inhabited.");
        app.reload(true);
        app.go(View::All);
    }
    static bool reported(const App& app,maintenance::Check kind,string_view id,string_view other={}) {
        for(auto& row:app.audit.rows) {
            if(row.kind!=kind)continue;
            const auto& a=app.pages.at(row.first).id;
            string_view b;
            if(row.second!=string::npos)b=app.pages.at(row.second).id;
            if((id==a && (other.empty() || other==b)) || (id==b && (other.empty() || other==a)))return true;
        }
        return false;
    }
    void checkDashboard(const App& app) {
        using C=maintenance::Check;
        for(auto& row:app.audit.rows) {
            require(!row.key.empty() && !row.reason.empty(),"Maintenance row lacks a key or explanation");
            require(!app.pages.at(row.first).deleted &&
                (row.second==string::npos || !app.pages.at(row.second).deleted),"Maintenance included a trashed page");
            auto& source=app.pages.at(row.first);
            if(row.kind==C::Unfinished && source.id=="bullet")
                require(row.offset==source.body.find("TODO"),"Unfinished task points at markup instead of the visible word");
        }
        require(reported(app,C::Pages,"lantern","keeper"),"Duplicate articles with different names missed");
        require(reported(app,C::Pages,"dawn","dawn-copy"),"Numbered title missed");
        require(reported(app,C::Passages,"crossing","timetable") && reported(app,C::Passages,"gear","gear"),
            "Repeated paragraph missed across pages or within one page");
        require(!reported(app,C::Passages,"sample") && !reported(app,C::Pages,"sample"),
            "Fenced examples treated as copied prose");
        require(reported(app,C::Orphans,"alone") && !reported(app,C::Orphans,"child") &&
            !reported(app,C::Orphans,"guide") && !reported(app,C::Orphans,"weather"),
            "Orphans did not respect parent tags, contents roots, deleted sources or incoming cross-wiki links");
        require(reported(app,C::Links,"broken") && !reported(app,C::Links,"remote") &&
            !reported(app,C::Links,"alias") && !reported(app,C::Links,"example"),
            "Broken-link detection mishandled code, sections or remote aliases");
        require(reported(app,C::Links,"absent") && reported(app,C::Links,"wrong") && !reported(app,C::Links,"local"),
            "Missing subwiki missed or same-page headings resolved outside their source");
        require(reported(app,C::Empty,"empty") && !reported(app,C::Empty,"sample"),"Blank-body detection failed");
        require(reported(app,C::Unfinished,"todo") && reported(app,C::Unfinished,"bullet") && reported(app,C::Unfinished,"draft") &&
            reported(app,C::Unfinished,"temp") && !reported(app,C::Unfinished,"example"),
            "Missing TODO, trailing clause, temporary note or false positive in code");
        require(reported(app,C::Tags,"bad") && reported(app,C::Tags,"game") && !reported(app,C::Tags,"alone"),
            "Malformed tag or transposition missed, or a rare plain tag flagged");
        require(reported(app,C::Conflicts,"doom") && reported(app,C::Conflicts,"old","new"),
            "Conflicting years or population claims missed");
        require(reported(app,C::Conflicts,"island","survey"),"Opposite statements about the same city missed");
    }
    void dashboardInput(App& app) {
        using C=maintenance::Check;
        auto& io=ui::GetIO();
        auto& audit=app.audit;
        app.scale=1;
        if(n==1) {
            io.AddFocusEvent(true);
            app.theme(false);
            if(!reopenDashboard)seedDashboard(app);
            else require(app.view==View::Maintenance,"Maintenance view did not survive restart");
            oldVersion=(int)app.db().history().size();
            return;
        }
        require(audit.error.empty(),audit.error.c_str());
        require(n<2000,"Dashboard scan did not finish");
        if(app.view==View::Maintenance && !audit.ready)return;
        int step=++reviewStep;
        auto click=[&](int tick,Rect r) {
            if(step<tick-1 || step>tick+1)return;
            require(r.w>0 && r.h>0,("Missing dashboard control at step "+std::to_string(tick)).c_str());
            io.AddMousePosEvent((r.x+r.w/2)*app.scale,(r.y+r.h/2)*app.scale);
            if(step>=tick)io.AddMouseButtonEvent(0,step==tick);
        };
        auto review=[&]() -> maintenance::Review& {return app.tabs.at(app.currentTab).review;};
        auto unchanged=[&] {
            require((int)app.db().history().size()==oldVersion,"Review actions changed wiki history");
        };
        if(reopenDashboard) {
            if(step==3) {
                require(audit.ignored.size()==1 && audit.visible.empty() && review().filter=="lantern" &&
                    review().category==(int)C::Pages,"Ignored finding or review filters lost after restart");
                ignoredKey=*audit.ignored.begin();
            }
            click(5,audit.ignoredButton);
            if(step==8)require(review().ignored && audit.visible.size()==1 &&
                audit.rows.at(audit.visible.front()).key==ignoredKey,"Ignored filter lost the original row");
            click(10,audit.firstIgnore);
            click(14,audit.openButton);
            if(step==17) {
                require(!review().ignored && audit.ignored.empty() && audit.visible.size()==1,"Restore failed");
                unchanged();
                app.edit("lantern");
                app.editPage.body="A new chapter about cloud formations in the mountains.";
                app.checkpoint();
                app.navigate(false);
            }
            if(step==21) {
                require(app.view==View::Maintenance && !reported(app,C::Pages,"lantern","keeper"),
                    "Edited duplicate remained after returning to Maintenance");
                log("PASS dashboard restart, stored filters, restoring ignored findings and edit invalidation.");
                closeRequested=true;
            }
            return;
        }
        click(3,{51,app.height-(app.height<820?72.f:80.f)-10,28,20});
        if(step==7) {
            require(app.view==View::Maintenance && audit.ready,"Sidebar did not open Maintenance");
            checkDashboard(app);
            dashboardCapture="maintenance";
        }
        click(10,audit.cards[(int)C::Pages]);
        if(step==13) {
            require(review().category==(int)C::Pages && !audit.visible.empty(),"Category selection failed");
            for(auto i:audit.visible)require(audit.rows.at(i).kind==C::Pages,"Category leaked unrelated findings");
        }
        click(15,audit.filterBox);
        if(step==17)io.AddInputCharactersUTF8("lantern");
        if(step==20) {
            require(audit.visible.size()==1 && review().filter=="lantern","Maintenance filter missed page title");
            auto& row=audit.rows.at(audit.visible.front());
            ignoredKey=row.key;
            title=app.pages.at(row.first).id;
            require(title=="lantern" || title=="keeper","Unexpected duplicate pair");
        }
        click(22,audit.firstSource);
        if(step==25) {
            require(app.view==View::Read && app.id==title,"Dashboard source failed to open");
            app.navigate(false);
        }
        if(step==28)require(app.view==View::Maintenance && review().category==(int)C::Pages &&
            review().filter=="lantern" && audit.visible.size()==1,"Back lost the review filters");
        click(30,audit.firstIgnore);
        if(step==33)require(audit.ignored.contains(ignoredKey) && audit.visible.empty(),"Ignoring did not hide the finding");
        click(35,audit.ignoredButton);
        if(step==38) {
            require(audit.visible.size()==1 && review().ignored,"Ignored scope missed the row");
            dashboardCapture="maintenance-ignored";
        }
        click(40,audit.rescanButton);
        if(step==44) {
            require(audit.ignored.contains(ignoredKey) && audit.visible.size()==1,"Rescan forgot the ignored item");
            unchanged();
        }
        click(46,audit.openButton);
        if(step==49) {
            app.switchSubwiki(0);
            app.go(View::Maintenance);
        }
        if(step==53) {
            require(audit.ignored.empty() && !reported(app,C::Pages,"lantern"),"Review state leaked across subwikis");
            app.switchSubwiki(1);
        }
        if(step>=54) {
            io.DisplaySize={870,740};app.scale=1.25f;app.theme(true);
        }
        if(step==57) {
            require(app.view==View::Maintenance && audit.ignored.contains(ignoredKey),"Subwiki lost the review state");
            dashboardCapture="maintenance-compact-dark";
        }
        if(step==59) {
            unchanged();
            log("PASS all eight checks, sidebar, source navigation, filters, ignored state, rescan and subwiki isolation.");
            closeRequested=true;
        }
    }
    #include "find_check.inl"
    #include "edit_clipboard_check.inl"
    #include "selection_check.inl"
    #include "format_check.inl"
    #include "fold_check.inl"
    #include "backup_check.inl"
    #include "notepad_check.inl"
    #include "calendar_check.inl"
    #include "daily_check.inl"
    #include "meaning_check.inl"
    #include "discover_check.inl"
    #include "wanted_check.inl"
    #include "research_check.inl"
    #include "toc_check.inl"
    #include "replace_check.inl"
    #include "commands_check.inl"
    void renameInput(App& app) {
        auto& io=ui::GetIO();
        io.DeltaTime=.016f;
        if(n==1) {
            io.AddFocusEvent(true);
            app.saveSubwiki("Rename test",false);
            Page root{"dock","Old dock","See [[Old dock]]."},child{"posts","Pilings","[Old dock]"};
            root.tags={"TableOfContents","Old dock"};child.tags={"Old dock"};
            app.db().save(root);app.db().save(child);app.reload();
            app.go(View::Tag,"Old dock");
            app.edit("dock");
        }
        auto click=[&](int tick,float y) {
            if(n>=tick-1 && n<=tick+1)io.AddMousePosEvent((app.left+(app.width-app.left)*.4f)*app.scale,
                (app.bar+std::clamp(app.height*.041f,24.f,46.f)+y)*app.scale);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        click(4,28);
        if(n==7 || n==8) {
            io.AddKeyEvent(ImGuiMod_Ctrl,n==7);
            io.AddKeyEvent(ImGuiKey_A,n==7);
        }
        if(n==10)io.AddInputCharactersUTF8("New");
        if(n==12)app.lastInput-=1;
        if(n==14) {
            require(app.dirty && !app.pending && app.editPage.title=="New" &&
                app.db().get("dock").value().title=="Old dock" && app.db().history("posts").size()==1,
                "A pause while typing a title committed a partial rename");
            io.AddInputCharactersUTF8(" harbour");
        }
        click(17,222);
        if(n==21) {
            auto child=app.find("posts");
            require(!app.dirty && app.view==View::Edit && app.editPage.version==2 &&
                app.editPage.body=="See [[New harbour]]." && tagsFromText(app.editTags)==Strings{"TableOfContents","New harbour"},
                "Leaving the title failed to refresh the live body or tag editor");
            require(child && child->version==2 && child->body=="[New harbour]" && child->tags==Strings{"New harbour"} &&
                app.contentsChildren.at(app.byId.at("dock")).size()==1 && app.linkedFrom.at(app.byId.at("dock")).size()==1,
                "Rename lost a child or a backlink in the active wiki");
            app.navigate(false);
            require(app.view==View::Tag && app.tag=="New harbour","Back opened the stale tag after renaming");
            log("PASS editing a title, delayed rename, live self-references, nested contents, backlinks and tag history.");
            closeRequested=true;
        }
    }
    void input(App& app) {
        auto& io=ui::GetIO();
        n++;
        if(commandsSeed || commandsLive){commandsInput(app);return;}
        if(renaming){renameInput(app);return;}
        if(finding){findInput(app);return;}
        if(editClipboard){editClipboardInput(app);return;}
        if(readingSelection){selectionInput(app);return;}
        if(formatting){formatInput(app);return;}
        if(folding){foldInput(app);return;}
        if(notes){notepadInput(app);return;}
        if(calendarCheck){calendarInput(app);return;}
        if(backingUp){backupInput(app);return;}
        if(dailyChecks){dailyInput(app);return;}
        if(replacing){replaceInput(app);return;}
        if(discovering){discoverInput(app);return;}
        if(wanted){wantedInput(app);return;}
        if(references){referenceInput(app);return;}
        if(toc){tocInput(app);return;}
        if(statistics){statisticsInput(app);return;}
        if(dashboard){dashboardInput(app);return;}
        if(navigation){navigationInput(app);return;}
        if(tabs){tabInput(app);return;}
        if(fields){fieldInput(app);return;}
        if(large){largeInput(app);return;}
        if(exports){exportInput(app);return;}
        if(markup){markupInput(app);return;}
        if(tiddly){tiddlyInput(app);return;}
        if(deleting){deletionInput(app);return;}
        if(membership){membershipInput(app);return;}
        if(wikis){wikiInput(app);return;}
        if(tree){treeInput(app);return;}
        if(reorder){orderInput(app);return;}
        if(contents){contentsInput(app);return;}
        if(appearance){appearanceInput(app);return;}
        if(controls){controlInput(app);return;}
        if(carets){caretInput(app);return;}
        if(n==1) {
            log(string("OpenGL ")+(const char*)glGetString(GL_VERSION)+" / "+(const char*)glGetString(GL_RENDERER));
            io.AddFocusEvent(true);
            if(!resume&&!restart) {
                app.go(View::Read,"noticing");
                title="Test "+uuid().substr(0,8);app.db().setting("test-title",title);
            } else title=app.db().setting("test-title");
        }
        if(browse) {
            if(n==3)app.focusSearch=true;
            if(n==6)io.AddInputCharactersUTF8("cormorant");
            if(n==9 || n==10)io.AddKeyEvent(ImGuiKey_Enter,n==9);
            if(n==12)app.go(View::Read,"noticing");
            if(n>=14 && n<=16) {
                float w=std::min(std::clamp(app.width*.62f,760.f,910.f),
                    app.width-app.left-std::clamp((app.width-app.left)*.14f,42.f,130.f));
                float y=app.bar+std::clamp(app.height*.041f,24.f,46.f)+std::clamp(w/4.64f,126.f,202.f)
                    +23+std::clamp(w*.062f,38.f,54.f)+8+14+12;
                io.AddMousePosEvent((app.left+(app.width-app.left-w)/2+35)*app.scale,y*app.scale);
                if(n!=14)io.AddMouseButtonEvent(0,n==15);
            }
            if(n==19) {
                auto count=app.pages.size();
                app.edit();app.go(View::All);
                require(app.pages.size()==count,"Empty editor created a phantom page.");
                app.edit();
                app.editPage.body="Untitled autosave test";
                app.checkpoint();app.go(View::All);
                require(app.find(app.id) && app.find(app.id)->title.starts_with("Untitled page"),"Missing untitled note.");
                auto page=*app.find(app.id);
                auto old=page.title;
                page.title="Renamed "+uuid(); app.saveNewState(page);
                require(app.resolve(old) && app.resolve(old)->id==page.id,"Wiki alias was lost.");
                app.go(View::All);
                app.theme(true);
            }
            return;
        }
        if(restart)return;
        if(resume) {
            if(n==4)app.go(View::Read,app.editPage.id);
            if(n==6)app.go(View::History,app.id);
            if(n==9){app.pick=(int)app.log.size()-1;app.fullRevision=false;app.go(View::Revision);}
            if(n==12)app.go(View::Settings);
            if(n==15){
                auto first=app.log.empty()?app.db().history(app.id)[0]:app.log[0];
                first.version=app.find(app.id)->version;
                app.saveNewState(first,1);
                require(app.find(app.id)->version==3 && app.find(app.id)->body=="Initial thoughts","Restore failed");
                auto p=*app.find(app.id); p.favorite=true;app.saveNewState(p);
                p=*app.find(app.id);p.deleted=true;app.saveNewState(p);
                p=*app.find(app.id);p.deleted=false;app.saveNewState(p);
                require(app.find(app.id)->version==6 && app.find(app.id)->favorite,"Trash or favorites history failed");
                auto contents=app.db().backup();
                require(app.db().importBackup(contents)==0,"Import should skip an identical backup");
                Database other(home()/L"Restored",resource(101));
                other.importBackup(contents);
                require(other.get(app.id)->sameContent(*app.find(app.id)) && other.history(app.id).size()==6,"Backup round-trip failed");
                app.edit(app.id);
            }
            if(n==18)io.AddInputCharactersUTF8("Closing now. ");
            return;
        }
        auto click=[&](int tick,float x,float y) {
            if(n>=tick-1 && n<=tick+1) io.AddMousePosEvent(x*app.scale,y*app.scale);
            if(n==tick || n==tick+1)io.AddMouseButtonEvent(0,n==tick);
        };
        click(5,98,app.height<850?145.f:158.f);
        float x=app.left+(app.width-app.left-std::min(std::clamp(app.width*.62f,760.f,910.f),app.width-app.left-110))/2+80;
        float y=app.bar+app.height*.041f;
        if(n==10)io.AddInputCharactersUTF8(title.c_str());
        click(13,x,y+86);
        if(n==16)io.AddInputCharactersUTF8("Journal, DEMO, demo");
        click(19,x,y+222);
        if(n==22)io.AddInputCharactersUTF8("Initial thoughts");
        if(n==25)app.lastInput-=1;
        if(n==28)io.AddInputCharactersUTF8(" — interrupted edit 👋");
    }
    void checkTags(App& app) {
        const string backup=R"({"format":"meditations-1","revisions":[
            {"id":"tag-a","title":"Tag A","body":"","version":1,"updated":"2025-01-01T12:00:00Z","tags":["Café","CAFÉ"]},
            {"id":"tag-b","title":"Tag B","body":"","version":1,"updated":"2025-01-02T12:00:00Z","tags":["café"]}
        ]})";
        require(app.db().importBackup(backup)==2,"Tag backup import failed");
        app.reload();
        auto& topic=app.topics.at("café");
        auto a=*app.find("tag-a");
        require(topic.second==2 && a.tags==Strings{topic.first} && a.tags==app.find("tag-b")->tags,
            "Case variants produced duplicate tags, labels or page counts");
        require(has(a.tags,"CAFÉ") && !has(a.tags,"Cafe"),"Tag matching lost case or accent distinctions");
        a.tags={"CAFÉ","café"};
        require(app.db().save(a).version==1,"Case-only tag edit created a revision");
        a.body="Changed text";
        auto saved=app.db().save(a);
        require(saved.tags==Strings{"CAFÉ"},"Tag duplicates persisted on save");
        auto first=app.db().history(a.id).front();
        require(saved.description(&first)=="Edited text","Case-only tag difference appeared in history");
        string recased=backup;
        recased.replace(recased.find("Café"),string("Café").size(),"cAfÉ");
        require(app.db().importBackup(recased)==0,"Tag casing caused a backup conflict");
        log("PASS case-insensitive Unicode tags, counts, history and backup merge.");
    }
    void inspect(App& app) {
        require(app.error.empty(),app.error.c_str());
        if(commandsSeed || commandsLive) {
            if(commandsLive && n==2)capture("command-history");
            if(commandsLive && n==4)capture("command-changes");
            return;
        }
        if(renaming)return;
        if(notes && n==54) {
            require(app.pad.notes[1].body=="Bring the map\nWater 水!",
                ("Unexpected final input: "+app.pad.notes[1].body).c_str());
            log("PASS global notepad, title, autosave, multiline Unicode, switching tabs and subwikis.");
        }
        if(finding){if(n==10 || n==16)capture(n==10?"find":"find-next");return;}
        if(calendarCheck || notes || dashboard || wanted || references || toc || statistics || replacing || discovering || folding || backingUp || dailyChecks || editClipboard || readingSelection || formatting) {
            if(!dashboardCapture.empty()) {
                capture(dashboardCapture);
                dashboardCapture.clear();
            }
            return;
        }
        if(navigation) {
            if(n==12) capture("navigation-back");
            if(n==51) capture("navigation-search");
            if(n==58) capture("navigation");
            if(n==63) capture("navigation-menu");
            return;
        }
        if(blankTabs) {
            if(n==2) {
                capture("tabs-blank");
                int x=int(app.left)+8,w=int(app.width)-x-8,h=int(app.height-app.tabBarHeight)-16;
                vector<Color> pixels(size_t(w)*h);
                glReadPixels(x,8,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                require(std::all_of(pixels.begin(),pixels.end(),[&](Color pixel){
                    return (pixel&0xffffff)==(app.c.paper&0xffffff);
                }),"The workspace below the tab strip was not blank");
            }
            if(n==50) capture("tabs-close-all");
            return;
        }
        if(tabs) {
            if(n==23) capture("tab-menu");
            if(n==35) capture("tabs");
            if(n==81) capture("tabs-overflow");
            return;
        }
        if(fields) {
            if(n==15)capture("add-field");
            if(n==20)capture("read-field");
            if(n==33)capture("sort-field");
            if(n==45)capture("sorted-fields");
            if(n==56)capture("edit-field");
            if(n==85)capture("choose-field");
            if(n==100)capture("list-field");
            if(n==109)capture("list-field-results");
            return;
        }
        if(large)return;
        if(markup) {
            if(n==77+3) {
                // Inspect actual text pixels before hover, including qualified links.
                auto ink=[&](int row,Color color) {
                    Color pixels[31*100];
                    auto y=int(ui::GetIO().DisplaySize.y)-int(std::round(hoverY))-31*(row+1);
                    glReadPixels(int(hoverX),y,100,31,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                    for(Color px:pixels)if((px&0xffffff)==(color&0xffffff))return true;
                    return false;
                };
                require(ink(0,app.c.accent) && ink(5,app.c.accent),"Valid local or remote section ink incorrect");
                for(int i=1;i<=4;++i)require(ink(i,app.c.danger),"Missing target lacked a visible warning");
                capture("wiki-link-states");
            }
            if(n==77+38)capture("wiki-mentions");
            if(n==77+49)capture("wiki-autocomplete");
            // Sample the background just above the glyphs, away from the rounded corners.
            auto lit=[&](int dx,int dy=0) {
                Color color=0;
                glReadPixels(int(hoverX)+dx,int(ui::GetIO().DisplaySize.y)-int(std::round(hoverY))-dy-4,
                    1,1,GL_RGBA,GL_UNSIGNED_BYTE,&color);
                return (color&0xffffff)==(app.c.active&0xffffff);
            };
            if(n==15) require(lit(8) && lit(65),"Preview highlighted only part of Hill garden");
            if(n==41 || n==43) {
                require(lit(160) && lit(500) && lit(8,31),"Hover missed part of a wrapped link");
                require(!lit(8) && !lit(850,31),"Hover spread to a separate link or empty space");
            }
            const auto& tip=app.linkPreview;
            auto r=tip.bounds;
            if(r.w>0) require(r.x>=0 && r.y>=0 && r.x+r.w<=app.width && r.y+r.h<=app.height,"Link preview clipped");
            if(n==41 || n==44 || n==45) require(r.w==0,"Preview flashed on entry or persisted beyond a link");
            if(n==43) {
                require(r.w>0 && tip.title=="River path" && tip.excerpt=="Start by the stone bridge.",
                    "Wrapped link lost its hover delay or previewed the label");
                capture("wiki-hover");
            }
            if(n==45) require(!lit(160) && !lit(8,31),"Link stayed highlighted after pointer left");
            if(n==49) {
                require(r.w>0 && tip.wiki=="Trail archive" && tip.title=="River path" && tip.excerpt=="An older route." &&
                    app.id=="walks" && app.view==View::Read && app.subwikis[app.currentWiki].name=="Trail journal",
                    "Cross-wiki hover navigated or previewed the local page");
                capture("wiki-preview-remote");
            }
            if(n==53) require(r.w>0 && tip.title=="New trail map","Link preview did not resolve an alias");
            if(n==57) require(r.w>0 && tip.muted && !app.resolve("Mill pond") && !app.dirty && app.id=="walks",
                "Hovering a missing link created a page or displayed stale text");
            if(n==64) {
                require(app.preview && r.w>0 && tip.title=="Weekend walks" && tip.excerpt.starts_with("Downstream") &&
                    tip.excerpt.find("[[")==string::npos,"Editor link preview missing or showing raw markup");
                capture("wiki-preview-local");
            }
            if(n==69) {
                require(r.w>0 && r.y+r.h<ui::GetIO().MousePos.y/app.scale,"Preview did not flip above a low link at 125% DPI");
                capture("wiki-preview-above");
            }
            if(n==77) require(r.w>0 && tip.title=="Weekend walks" && app.id==app.resolve("Hill garden")->id,
                "Linked from preview missed the referring page");
            if(n==2) capture("wiki-reader");
            if(n==6) capture("wiki-backlink");
            if(n==14) capture("wiki-preview");
            if(n==27) capture("wiki-archive");
            return;
        }
        if(exports) {
            if(n==5) capture("export-list");
            if(n==10) capture("export-options");
            return;
        }
        if(tiddly) {
            if(n==3) capture("tiddlywiki");
            if(n==9) {capture("tiddly-settings");closeRequested=true;}
            return;
        }
        if(deleting) {
            if(n==5 && !reopenDeletion)capture("delete-menu");
            if(n==10)capture(reopenDeletion?"delete-last":"delete-confirm");
            return;
        }
        if(membership) {
            if(n==9)capture("page-actions");
            if(n==13)capture("move-subwiki");
            if(n==17)capture("moved-page");
            return;
        }
        if(wikis) {
            if(!reopenWikis && n==12)capture("wiki-create");
            if(n==29)capture("wiki-empty");
            if(n==41)capture("wiki-switch");
            return;
        }
        if(tree) {
            if(n==20)capture("contents-tree");
            return;
        }
        if(reorder) {
            if(n==6)capture("drag");
            if(n==14)capture("drop");
            if(n==75)capture("drag-end");
            if(n==115)capture("drag-start");
            return;
        }
        if(contents) {
            if(!reopenContents && n==2)capture("contents-empty");
            if(!reopenContents && n==5)capture("contents-light");
            if(n==19)capture("contents-dark");
            return;
        }
        if(appearance) {
            if(n==3)require(!app.dark,"System light mode failed");
            if(n==5) {require(app.dark,"System dark mode failed");capture("appearance");}
            if(n==9)require(!app.dark && app.appearance==Appearance::Light,"Light override failed");
            if(n==13)require(app.dark && app.appearance==Appearance::System,"Resume following Windows failed");
            if(n==14)require(!app.dark,"Windows change was ignored");
            if(n==18) {
                require(app.dark && app.appearance==Appearance::Dark,"Dark override failed");
                log("PASS system theme startup, live notifications and manual appearance controls.");
                closeRequested=true;
            }
            return;
        }
        if(controls){inspectControls(app);return;}
        if(carets){inspectCaret(app);return;}
        if(browse) {
            if(n==7) {capture("search");require(app.query=="cormorant","Search field input failed");}
            if(n==11)require(app.query.empty() && app.id=="field","Body search and Enter failed");
            if(n==18) {capture("tag");require(app.view==View::Tag && app.tag=="Mindfulness","Clicking tag failed");}
            if(n==21) {
                capture("dark");
                checkTags(app);
                log("PASS search and Enter, clickable tags, empty editor, untitled autosave, rename, dark mode.");
                if(fs::exists(home()/L"previous"/L"Meditations.sqlite3")) {
                    Database old(home()/L"previous",resource(101));
                    auto all=old.all();
                    auto row=std::find_if(all.begin(),all.end(),[](const Page& p){return p.title.starts_with("Desktop ") && p.version==3;});
                    require(row!=all.end() && row->body=="Unfinished sentence 👋","Old Windows data unreadable");
                    require(old.history(row->id).size()==3,"Old history missing");
                    log("PASS opened previous Windows test database with all edits and Unicode preserved.");
                }
                closeRequested=true;
            }
            return;
        }
        if(restart) {
            if(n==3) {
                auto p=app.find(app.id);
                require(p && p->title==title && p->version==7 && p->body.find("Closing now.")!=string::npos,"Normal restart lost text");
                log("PASS normal close and restart, seven revisions.");
                closeRequested=true;
            }
            return;
        }
        if(resume) {
            if(n==3) {
                require(app.view==View::Edit && app.editPage.title==title && app.editPage.version==2,"Did not recover the pending edit");
                require(app.editPage.body=="Initial thoughts — interrupted edit 👋","Recovery lost Unicode content");
                log("PASS recovery after abrupt termination.");
            }
            if(n==8)capture("history");
            if(n==11)capture("changes");
            if(n==14)capture("settings");
            if(n==18){
                require(app.dirty,"Normal close test must include a pending edit.");
                log("PASS history, restore, favorites, trash, backup round-trip.");
                closeRequested=true;
            }
            return;
        }
        if(n==3)capture("reader");
        if(n==8) {capture("new");require(app.view==View::Edit,"New page button did not open editor");}
        if(n==24) {
            capture("editor");
            log("Editor content: "+app.editPage.title+" | "+app.editTags+" | "+app.editPage.body);
            require(app.editPage.title==title && app.editPage.body=="Initial thoughts" && app.editPage.tags.size()==2,"Input routing failed");
        }
        if(n==27) {
            require(app.editPage.version==1 && !app.dirty,"Autosave did not finish");
            log("PASS pointer and keyboard input, tags, autosave.");
        }
        if(n==28) {
            require(app.dirty && !app.pending && app.editPage.body.ends_with("interrupted edit 👋"),"Missing immediate checkpoint");
            log("Ending the test process with a pending draft.");
            ExitProcess(0);
        }
        if(n>60)throw std::runtime_error("Test exceeded frame limit");
    }
};
