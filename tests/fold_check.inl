// Included in NativeCheck. Use identical page IDs and headings in two
// disposable subwikis to verify that a fold belongs to just one article.
void foldInput(App& app) {
    auto& io=ui::GetIO();
    auto& sections=app.folds.sections;
    app.scale=1;
    io.DeltaTime=.016f;
    static const string body=
        "! Morning walk\r\nStart at the stone arch beside the water.\r\n"
        "!! Bird hide\nFollow the narrow path through the reeds.\n"
        "!!! Reed beds\nA kingfisher dives into the marsh.\n"
        "## Bird hide\nThe second hide looks out over the western bank.\n"
        "! [[The old mill|Old mill]]\nCross the footbridge beside the waterwheel.\n"
        "# Homeward\nReturn by the upper path.\n```\n! Literal heading\n```";
    auto unchanged=[&] {
        auto original=app.db().get("loop");
        require(original && original->body==body && app.db().history("loop").size()==1 && !app.dirty,
            "Folding edited the article or added a revision");
    };
    auto morningClosed=[&] {
        return sections.size()==6 && sections[0].collapsed && !sections[0].hidden &&
            sections[1].hidden && sections[2].hidden && sections[3].hidden &&
            !sections[4].hidden && !sections[5].hidden;
    };
    auto revealed=[&] {
        return sections.size()==6 && !sections[0].collapsed && !sections[1].collapsed &&
            !sections[2].hidden && !sections[2].collapsed && !sections[3].hidden &&
            sections[3].collapsed && sections[4].collapsed && sections[5].collapsed;
    };
    auto click=[&](int tick,size_t index,bool label=false) {
        if(n<tick-1 || n>tick+1)return;
        auto& section=sections.at(index);
        Rect r=label?section.label:section.toggle;
        require(!section.hidden && r.w>0 && r.h>0,"A visible heading has no click target");
        io.AddMousePosEvent((r.x+std::min(r.w*.5f,24.f))*app.scale,(r.y+r.h*.5f)*app.scale);
        if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
    };
    if(n==1) {
        io.AddFocusEvent(true);
        if(reopeningFolds)return;
        app.theme(false);
        app.saveSubwiki("Wetland notes",false);
        app.db().save({"loop","Wetland loop",body});
        app.db().save({"mill","Old mill","The oldest building on the walk."});
        app.reload(true);app.go(View::Read,"loop");
    }
    if(reopeningFolds) {
        if(n==4) {
            require(app.view==View::Read && app.id=="loop" && morningClosed() && !sections[4].collapsed,
                "Fold state lost after restart");
            unchanged();
        }
        if(n>=5) {io.DisplaySize={870,740};app.scale=1.25f;app.theme(true);}
        if(n==8)dashboardCapture="fold-dark";
        click(11,0);
        if(n==15) {
            require(!sections.at(0).collapsed && !sections.at(1).hidden,"125% DPI fold control missed");
            unchanged();
            auto target=app.library.subwiki(app.subwikis.back().id);
            app.db().save({"trail","Trail",body});
            target.save({"trail","Short walk",body});
            auto path=sections[1].path;
            app.db().setting(foldSetting("trail"),path);
            target.setting(foldSetting("trail"),sections[0].path);
            auto moved=app.db().movePage("trail",target.subwikiId());
            require(moved!="trail" && app.db().setting(foldSetting("trail")).empty() &&
                target.setting(foldSetting(moved))==path && target.setting(foldSetting("trail"))==sections[0].path,
                "Moving an article mixed up the two pages' folds");
            log("PASS heading folds survived restart, opened at 125% DPI and moved with a page despite an ID collision.");
            closeRequested=true;
        }
        return;
    }
    if(n==3)require(sections.size()==6 && sections[0].collapsible && sections[1].name==sections[3].name &&
        sections[4].name=="The old mill","Wiki, Markdown, linked or fenced headings parsed incorrectly");
    click(4,1);
    if(n==7)require(sections[1].collapsed && sections[2].hidden && !sections[3].hidden && !sections[3].collapsed,
        "Folding a child hid its sibling or conflated duplicate headings");
    click(9,0,true);
    if(n==12)require(morningClosed(),"Clicking the heading did not fold its subtree");
    click(14,0);
    if(n==17) {
        require(!sections[1].hidden && sections[1].collapsed && sections[2].hidden && !sections[3].collapsed,
            "Reopening the parent forgot the child fold");
        dashboardCapture="fold";
    }
    if(n==19)app.foldAll(true);
    if(n==22)require(morningClosed() && sections[4].collapsed && sections[5].collapsed,"Collapse all missed a heading");
    click(24,4,true);
    if(n==27) {
        require(app.view==View::Read && app.id=="mill","A heading captured a click intended for its link");
        app.navigate(false);
    }
    if(n==30) {
        require(morningClosed() && sections[4].collapsed,"Back lost the article folds");
        app.openLink("Wetland loop#Reed beds");
    }
    if(n==34) {
        require(revealed() && app.pendingSection.empty(),"Section link did not open just the destination branch");
        app.foldAll(true);
    }
    if(n==38 || n==39) {
        io.AddKeyEvent(ImGuiMod_Ctrl,n==38);
        io.AddKeyEvent(ImGuiKey_F,n==38);
    }
    if(n==42)io.AddInputCharactersUTF8("kingfisher");
    if(n==46)require(app.articleFind.matches.size()==1 && !app.articleFind.jump && revealed(),
        "Ctrl+F missed hidden text or opened unrelated headings");
    if(n==47 || n==48)io.AddKeyEvent(ImGuiKey_Escape,n==47);
    if(n==51) {
        require(!app.articleFind.open && revealed(),"Closing Find hid its selected match");
        app.foldAll(false);
    }
    if(n==54) {
        for(auto& s:sections)require(!s.collapsed && !s.hidden,"Expand all left a hidden section");
        app.foldAll(true);
    }
    if(n==57) {
        require(morningClosed(),"Current section link prevented a later collapse");
        app.referenceOffset=body.find("kingfisher");app.pendingReference=true;
    }
    if(n==61) {
        require(revealed() && !app.pendingReference,"Reference jump left the source passage folded");
        app.edit("loop");app.preview=true;
    }
    if(n==64)require(revealed(),"Editor preview lost the reading folds");
    click(66,0);
    if(n==69) {
        require(morningClosed(),"Preview fold control missed");
        app.go(View::Read,"mill");app.go(View::Read,"loop");
    }
    if(n==72) {
        require(morningClosed(),"Preview and reader do not share article folds");
        unchanged();
        app.saveSubwiki("Evening notes",false);
        app.db().save({"loop","Wetland loop",body});
        app.reload(true);app.go(View::Read,"loop");
    }
    if(n==75) {
        require(sections.size()==6 && !sections[0].collapsed && !sections[1].hidden && !sections[4].collapsed,
            "Fold state leaked to the same page ID in another subwiki");
        app.switchSubwiki(app.subwikis.size()-2);
    }
    if(n==78) {
        require(morningClosed() && sections[4].collapsed,"Subwiki switch lost the original article folds");
        app.foldAll(false);
    }
    auto menuClick=[&](int tick,float x,float y) {
        if(n<tick-1 || n>tick+1)return;
        io.AddMousePosEvent(app.width-x,app.toolbarY()+y);
        if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
    };
    menuClick(81,40,0);
    if(n==84)dashboardCapture="fold-menu";
    menuClick(86,140,276);
    if(n==89)require(morningClosed() && sections[4].collapsed && sections[5].collapsed,
        "Collapse all headings menu action missed");
    menuClick(91,40,0);
    menuClick(95,140,309);
    if(n==98)for(auto& s:sections)require(!s.hidden && !s.collapsed,"Expand all headings menu action missed");
    click(100,1);
    if(n==103) {
        auto revised=*app.find("loop");
        revised.body="! Before the walk\nPack a bag.\n"+body+"\n! Empty section\n";
        app.prepareFolds(revised);
        require(sections.size()==8 && !sections[1].collapsed && sections[2].collapsed &&
            !sections[4].collapsed && !sections.back().collapsible,"An edit displaced a fold or made an empty section clickable");
        app.prepareFolds(*app.find("loop"));
    }
    click(105,1);
    click(109,0);
    if(n==112) {
        require(morningClosed() && !sections[4].collapsed,"Could not leave one heading folded");
        unchanged();
        log("PASS nested heading folds, duplicate names, linked headings, Find, section and reference jumps, preview and subwiki isolation.");
        closeRequested=true;
    }
}
