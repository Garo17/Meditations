// Included by reader.cpp. Build the plain text on demand, using the exact
// spans and line breaks the renderer chose. A soft wrap has no text of its own.
string_view App::TextSelection::selected() const {
    auto [a,b]=std::minmax(anchor,head);
    return b<=content.size()?string_view(content).substr(a,b-a):string_view{};
}

void App::TextSelection::begin(App& app) {
    auto& io=ui::GetIO();
    auto clip=ui::GetWindowDrawList();
    clipTop=clip->GetClipRectMin().y/app.scale;
    clipBottom=clip->GetClipRectMax().y/app.scale;
    if(io.AppFocusLost || (!io.MouseDown[0] && !io.MouseReleased[0]))pressed=false;
    if(!app.menu && (io.MouseClicked[0] || ui::GetInputTextState(ui::GetActiveID()))) {
        pressed=false;
        anchor=head=0;
    }
    // Check the final position as well. A fast drag can move and release
    // between frames, before ImGui has recorded an intermediate drag event.
    float dx=io.MousePos.x-io.MouseClickedPos[0].x,dy=io.MousePos.y-io.MouseClickedPos[0].y;
    dragged=pressed && (dragged || dx*dx+dy*dy>=9*app.scale*app.scale);
    collecting=pressed || anchor!=head || io.MouseClicked[0] || io.MouseReleased[1] ||
               (io.KeyCtrl && ui::IsKeyPressed(ImGuiKey_A,false)) || ui::IsPopupOpen("##selection");
    content.clear();
    runs.clear();
}

void App::TextSelection::add(Rect rect,ImFont* font,float size,string_view text) {
    size_t first=content.size();
    content+=text;
    if(rect.y+rect.h>clipTop && rect.y<clipBottom)
        runs.push_back({rect,font,size,first,content.size()});
}

void App::TextSelection::finish(App& app,float x,float w) {
    if(!collecting)return;
    collecting=false;
    auto& io=ui::GetIO();
    const float mx=io.MousePos.x/app.scale,my=io.MousePos.y/app.scale;
    const bool inside=!app.menu && mx>=x-6 && mx<=x+w+6 && my>=clipTop && my<clipBottom &&
        ui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    auto slice=[&](const Run& run){return string_view(content).substr(run.begin,run.end-run.begin);};
    if(((inside && (io.MouseClicked[0] || io.MouseReleased[1])) || dragged) &&
       !runs.empty() && ui::IsMousePosValid()) {
        // Choose a line first, then a word. Empty space beyond a short line
        // belongs to that line, even if the next one is much longer.
        const Run* nearest=&runs.front();
        float dy=FLT_MAX,dx=FLT_MAX;
        for(auto& run:runs) {
            auto r=run.bounds;
            float v=std::max({r.y-my,0.f,my-r.y-r.h+.01f});
            float h=std::max({r.x-mx,0.f,mx-r.x-r.w});
            if(v<dy || (v==dy && h<dx)) {dy=v;dx=h;nearest=&run;}
        }
        if(inside && dy<=2 && io.MouseReleased[1])ui::OpenPopup("##selection");
        if(dragged || (io.MouseClicked[0] && dy<=2)) {
            auto& run=*nearest;
            auto rect=run.bounds;
            auto value=slice(run);
            size_t at=run.begin;
            if(my>=rect.y+rect.h || (my>=rect.y && mx>=rect.x+rect.w))at=run.end;
            else if(my>=rect.y && mx>rect.x)
                at+=textOffset(run.font,app.faceSize(run.font,run.size),value,(mx-rect.x)*app.scale);
            if(io.MouseClicked[0]) {anchor=at;pressed=true;}
            head=at;
        }
    }
    if(dragged) {
        ui::SetMouseCursor(ImGuiMouseCursor_TextInput);
        if(io.MouseDown[0] && ui::IsMousePosValid()) {
            float edge=std::min(my-clipTop,clipBottom-my);
            if(edge<22) {
                float speed=std::clamp((22-edge)*20,80.f,950.f);
                float delta=std::max(1.f,speed*app.scale*std::min(io.DeltaTime,.05f));
                float scroll=std::clamp(ui::GetScrollY()+(my<clipTop+22?-delta:delta),0.f,ui::GetScrollMaxY());
                if(scroll!=ui::GetScrollY()) {
                    ui::SetScrollY(scroll);
                    app.caretDelay=1;
                }
            }
        }
    }
    if(!io.MouseDown[0])pressed=false;
    if(app.folds.changed || std::max(anchor,head)>content.size())anchor=head=0;
    const bool shortcuts=!app.menu && !ui::GetActiveID() && io.KeyMods==ImGuiMod_Ctrl;
    bool all=shortcuts && ui::IsKeyPressed(ImGuiKey_A,false);
    bool copy=shortcuts && (ui::IsKeyPressed(ImGuiKey_C,false) || ui::IsKeyPressed(ImGuiKey_Insert,false));
    auto action=app.textMenu(ui::GetID("##selection"),false,anchor!=head,!content.empty());
    copy|=action==ImGuiKey_C;
    all|=action==ImGuiKey_A;
    if(all) {anchor=0;head=content.size();}
    if(anchor==head)return;
    if(copy)ui::SetClipboardText(string(selected()).c_str());

    // Draw once per selected line. A translucent overlay also works over
    // quote backgrounds, search hits and links without changing text layout.
    auto [a,b]=std::minmax(anchor,head);
    auto color=app.dark?IM_COL32(110,205,161,77):IM_COL32(26,139,96,65);
    Rect line{};
    for(auto& run:runs) {
        if(run.end<=a || run.begin>=b)continue;
        auto r=run.bounds;
        auto edge=[&](size_t pos){return r.x+app.measure(run.font,run.size,slice(run).substr(0,pos-run.begin));};
        float left=a<=run.begin?r.x:edge(a);
        float right=b>=run.end?r.x+r.w:edge(b);
        if(line.h && r.y==line.y)line.w=right-line.x;
        else {
            if(line.h)app.box(line,color);
            line={left,r.y,right-left,r.h};
        }
    }
    if(line.h)app.box(line,color);
}
