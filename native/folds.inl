// Included by reader.cpp in namespace wiki. Reading and editor preview share
// a single outline. Old revisions always render in full.
void App::prepareFolds(const Page& page) {
    if(folds.wiki==db().subwikiId() && folds.page==page.id && folds.body==page.body)return;
    folds={};
    folds.wiki=db().subwikiId();
    folds.page=page.id;
    folds.body=page.body;
    auto& sections=folds.sections;
    std::unordered_map<string,size_t> counts;
    syntax::Lines lines{page.body};
    size_t parent=string::npos;
    while(lines.next()) {
        if(!lines.heading) {
            if(parent!=string::npos && (lines.code || lines.toc || !lines.text.empty()))sections[parent].collapsible=true;
            continue;
        }
        while(parent!=string::npos && sections[parent].level>=lines.heading)
            parent=sections[parent].parent;
        FoldState::Section section;
        section.parent=parent;
        section.level=lines.heading;
        section.start=size_t(lines.text.data()-page.body.data());
        section.name=syntax::headingName(lines.text);
        // Use the ancestry and occurrence of each heading, so ordinary text
        // edits do not move a fold and repeated sibling names stay independent.
        if(parent!=string::npos) {
            sections[parent].collapsible=true;
            section.path=sections[parent].path;
        }
        auto label=key(section.name);
        section.path+="/"+std::to_string(section.level)+":"+std::to_string(label.size())+":"+label;
        auto occurrence=++counts[section.path];
        section.path+=":"+std::to_string(occurrence);
        parent=sections.size();
        sections.push_back(std::move(section));
    }
    if(sections.empty())return;
    try {
        auto paths=split(db().setting(foldSetting(page.id)),'\n');
        std::set<string> closed(paths.begin(),paths.end());
        for(auto& section:sections)section.collapsed=section.collapsible && closed.contains(section.path);
    } catch(const std::exception& e) {error=e.what();}
}

void App::saveFolds() {
    folds.changed=false;
    if(folds.wiki!=db().subwikiId())return;
    Strings paths;
    for(auto& section:folds.sections)if(section.collapsed)paths.push_back(section.path);
    try {db().setting(foldSetting(folds.page),join(paths,"\n"));}
    catch(const std::exception& e) {error=e.what();}
}

void App::foldAll(bool collapse) {
    for(auto& section:folds.sections) {
        if(section.collapsible && section.collapsed!=collapse) {
            section.collapsed=collapse;
            folds.changed=true;
        }
    }
    if(folds.changed) {
        sheetScroll=0;
        top=tabsChanged=true;
    }
}

// Open just the path to a requested heading or passage, once per jump.
void App::FoldState::reveal(size_t offset) {
    if(offset==string::npos)return;
    auto it=std::upper_bound(sections.begin(),sections.end(),offset,
        [](size_t position,const Section& s){return position<s.start;});
    if(it==sections.begin())return;
    for(size_t i=size_t(it-sections.begin()-1);i!=string::npos;i=sections[i].parent) {
        if(sections[i].collapsed) {
            sections[i].collapsed=false;
            changed=true;
        }
    }
}

void App::foldControl(FoldState::Section& section,float x,float y,float w,float h,float leading) {
    if(!section.collapsible)return;
    float gutter=std::min(34.f,x-left-1);
    float mid=y+leading*.5f;
    float cx=x-gutter*.55f;
    section.toggle={x-gutter,y,gutter,leading};
    section.label={x,y,w,h};
    if(y+h<bar || y>height) {++serial;return;}
    // The inline links have already registered their hit areas and retain
    // precedence. The rest of the row and its gutter toggle the section.
    bool hover;
    if(hit({x-gutter,y,w+gutter,h},&hover,section.collapsed?"Expand section":"Collapse section") && !selection.dragged) {
        section.collapsed=!section.collapsed;
        folds.changed=true;
    }
    bool closed=section.collapsed;
    float edge=std::min(26.f,gutter-3);
    if(closed || hover)box({cx-edge/2,mid-edge/2,edge,edge},hover?c.active:c.tint,6);
    glyph(closed?G::ChevronRight:G::ChevronDown,cx-10,mid-10,20,closed || hover?c.accent:c.muted);
}
