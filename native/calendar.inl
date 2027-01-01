// Included by app.cpp. Calendar dates are local days, independent of page
// timestamps, the active subwiki and its tab history.
namespace {
constexpr const char* monthNames[]={"January","February","March","April","May","June",
    "July","August","September","October","November","December"};
constexpr const char* weekNames[]={"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"};
CalendarDate localToday() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return std::chrono::year(t.wYear)/t.wMonth/t.wDay;
}
int weekColumn(CalendarDate date) {
    return int(std::chrono::weekday(std::chrono::sys_days(date)).iso_encoding())-1;
}
CalendarDate shiftMonth(CalendarDate date,int offset) {
    auto target=date+std::chrono::months(offset);
    if(int(target.year())<1 || int(target.year())>9999)return date;
    if(!target.ok())target=target.year()/target.month()/std::chrono::last;
    return target;
}
string monthName(CalendarDate date) {return monthNames[unsigned(date.month())-1];}
string dayLabel(CalendarDate date) {return std::to_string(unsigned(date.day()))+" "+monthName(date);}
string timeLabel(int minutes) {
    if(minutes<0)return "All day";
    char value[16];
    std::snprintf(value,sizeof(value),"%02d:%02d",minutes/60,minutes%60);
    return value;
}
int readTime(string_view value) {
    auto colon=value.find(':');
    if((colon!=1 && colon!=2) || value.size()!=colon+3)return -1;
    int hour=0,minute=0;
    for(size_t i=0;i<value.size();++i) {
        if(i==colon)continue;
        if(value[i]<'0' || value[i]>'9')return -1;
        auto& part=i<colon?hour:minute;
        part=part*10+value[i]-'0';
    }
    return hour<24 && minute<60?hour*60+minute:-1;
}
string eventTitle(const CalendarEvent& event) {
    auto name=trim(event.title);
    if(!name.empty())return name;
    auto first=trim(event.details.substr(0,event.details.find_first_of("\r\n")));
    return first.empty()?"Untitled event":first;
}
void forgetEvent(CalendarDays& days,CalendarDate date,const string& id) {
    auto it=days.find(date);
    if(it==days.end())return;
    std::erase_if(it->second,[&](const auto& event){return event.id==id;});
    if(it->second.empty())days.erase(it);
}
void rememberEvent(CalendarDays& days,CalendarDate date,const CalendarEvent& item) {
    auto& entries=days[date];
    auto pos=std::lower_bound(entries.begin(),entries.end(),item,[](const auto& a,const auto& b){
        return a.minutes==b.minutes?a.id<b.id:a.minutes<b.minutes;
    });
    entries.insert(pos,item);
}
}

void App::loadCalendar() {
    auto saved=library.setting("calendar_open_v1");
    int number=0;
    auto result=std::from_chars(saved.data(),saved.data()+saved.size(),number);
    if(result.ec!=std::errc{} || result.ptr!=saved.data()+saved.size())return;
    cal.selected=calendarDate(number);
    if(!cal.selected.ok())return;
    try {
        cal.days=library.calendarEvents();
        cal.open=true;
    } catch(const std::exception&) {error="Cannot read the calendar. Saved events have been left untouched.";}
}

void App::toggleCalendar() {
    flush();
    ui::ClearActiveID();
    if(!cal.open) {
        saveTabs();
        if(!cal.selected.ok())cal.selected=localToday();
        cal.days=library.calendarEvents();
        library.setting("calendar_open_v1",std::to_string(dateNumber(cal.selected)));
        selection={};
    } else {
        library.setting("calendar_open_v1","");
        if(cal.moveFrom)cal.selected=*cal.moveFrom;
        cal.moveFrom.reset();
        cal.edit.reset();
        cal.days.clear();
        if(view==View::Edit && query.empty()) {
            focusEditor=true;
            restoreCaret=bodyCaret;
        }
    }
    cal.open=!cal.open;
    cal.top=true;
    updateCaption();
}

void App::saveEvent() {
    if(!cal.dirty)return;
    const auto& item=*cal.edit;
    if(item.empty())library.deleteCalendarEvent(item.id);
    else library.saveCalendarEvent(cal.selected,item);
    forgetEvent(cal.days,cal.selected,item.id);
    if(!item.empty())rememberEvent(cal.days,cal.selected,item);
    cal.dirty=false;
    error.clear();
}

void App::selectDate(CalendarDate date,bool browse) {
    if(!date.ok() || int(date.year())<1 || int(date.year())>9999)return;
    saveEvent();
    if(cal.moveFrom && browse) {
        cal.selected=date;
        return;
    }
    if(cal.moveFrom && date!=*cal.moveFrom) {
        const auto& item=*cal.edit;
        library.saveCalendarEvent(date,item);
        forgetEvent(cal.days,*cal.moveFrom,item.id);
        rememberEvent(cal.days,date,item);
    }
    cal.selected=date;
    cal.moveFrom.reset();
    cal.edit.reset();
    cal.top=true;
    ui::ClearActiveID();
    library.setting("calendar_open_v1",std::to_string(dateNumber(date)));
}

void App::editEvent(CalendarEvent event) {
    saveEvent();
    if(event.id.empty())event.id=uuid();
    cal.edit=std::move(event);
    cal.focus=true;
}

void App::removeEvent() {
    auto& item=*cal.edit;
    if(!item.empty() && !confirm(wide("Delete “"+fit(f.sans,17,eventTitle(item),320)+"” from the calendar?").c_str()))return;
    library.deleteCalendarEvent(item.id);
    forgetEvent(cal.days,cal.selected,item.id);
    cal.edit.reset();
    cal.top=true;
}

void App::calendar() {
    ui::PushID("calendar");
    auto leave=[this]{toggleCalendar();};
    auto done=[this]{selectDate(cal.moveFrom.value_or(cal.selected));};
    auto add=[this]{editEvent();};
    auto& io=ui::GetIO();
    if(!menu) {
        auto press=[](ImGuiKey key){return ui::IsKeyPressed(key,false);};
        if(press(ImGuiKey_Escape)) {
            ui::ClearActiveID(); // InputText would otherwise revert autosaved text.
            if(cal.edit)next=done;else next=leave;
        } else if(io.KeyCtrl && ((io.KeyShift && press(ImGuiKey_D)) || press(ImGuiKey_W)))next=leave;
        else if(io.KeyCtrl && press(ImGuiKey_N) && !cal.moveFrom)next=add;
        else if(!cal.edit && !io.KeyCtrl && !io.KeyAlt) {
            int delta=press(ImGuiKey_LeftArrow)?-1:press(ImGuiKey_RightArrow)?1:
                      press(ImGuiKey_UpArrow)?-7:press(ImGuiKey_DownArrow)?7:0;
            if(delta)next=[this,delta]{selectDate(std::chrono::sys_days(cal.selected)+std::chrono::days(delta));};
            if(press(ImGuiKey_PageUp))next=[this]{selectDate(shiftMonth(cal.selected,-1));};
            if(press(ImGuiKey_PageDown))next=[this]{selectDate(shiftMonth(cal.selected,1));};
            if(press(ImGuiKey_Home))next=[this]{selectDate(localToday());};
            if(press(ImGuiKey_Enter))next=add;
        }
    }
    if(button({16,12,148,36},G::ArrowLeft,"Back to wiki",false,"Back to wiki (Ctrl+Shift+D)"))next=leave;
    line(178,18,178,42,c.line);
    glyph(G::CalendarDays,199,20,20,c.accent);
    text(229,17,f.bold,22,c.ink,"Calendar");
    if(cal.edit) {
        if(!cal.moveFrom) {
            glyph(cal.dirty?G::Info:G::CheckCircle2,width-251,22,16,cal.dirty?c.danger:c.accent);
            text(width-227,20,f.sans,16,cal.dirty?c.danger:c.secondary,cal.dirty?"Unsaved":cal.edit->empty()?"Autosave on":"Saved");
        }
        if(button({width-132,11,110,38},cal.moveFrom?G::X:G::Check,cal.moveFrom?"Cancel":"Done",!cal.moveFrom,"Esc",true))next=done;
    } else if(button({width-165,11,143,38},G::Plus,"New event",true,"Add an event (Ctrl+N)"))next=add;
    float panel=std::clamp(width*.295f,272.f,450.f),split=width-panel;
    float margin=width<940?16:30,padX=panel<320?18:26;
    box({split,60,panel,height-60},c.side);
    line(split,60,split,height,c.line);
    line(0,60,width,60,c.line);
    monthGrid(margin,std::max(1.f,split-2*margin));
    if(cal.edit)eventEditor(split+padX,panel-2*padX);
    else agenda(split+padX,panel-2*padX);
    ui::PopID();
}

void App::monthGrid(float x,float w) {
    using namespace std::chrono;
    auto selected=cal.selected,today=localToday();
    auto jump=[this](CalendarDate date){next=[this,date]{selectDate(date,true);};};
    string heading=monthName(selected)+" "+std::to_string(int(selected.year()));
    float size=w<495?24.f:34.f;
    float span=std::min(measure(f.serif,size,heading)+32,w-163);
    bool over;
    if(hit({x,79,span,42},&over,"Choose month and year")) {
        cal.pickerYear=int(selected.year());
        ui::OpenPopup("##months");
    }
    text(x,100-size/2,f.serif,size,c.ink,heading,span-26);
    glyph(G::ChevronDown,x+span-23,92,17,over?c.accent:c.muted);
    if(flat({x+w-158,82,76,36},"Today"))jump(today);
    if(button({x+w-76,82,36,36},G::ArrowLeft,{},false,"Previous month (Page Up)",true))jump(shiftMonth(selected,-1));
    if(button({x+w-36,82,36,36},G::ArrowRight,{},false,"Next month (Page Down)",true))jump(shiftMonth(selected,1));
    ui::SetNextWindowPos(pt(x,124));
    ui::SetNextWindowSize(pt(306,222));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::BeginPopup("##months",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
        auto pos=ui::GetWindowPos();
        float px=pos.x/scale+12,py=pos.y/scale+10;
        if(button({px,py,36,34},G::ArrowLeft,{},false,"Previous year") && cal.pickerYear>1)--cal.pickerYear;
        if(button({px+246,py,36,34},G::ArrowRight,{},false,"Next year") && cal.pickerYear<9999)++cal.pickerYear;
        auto label=std::to_string(cal.pickerYear);
        text(px+141-measure(f.bold,19,label)/2,py+6,f.bold,19,c.ink,label);
        for(int i=0;i<12;++i) {
            if(flat({px+(i%3)*95,py+44+(i/3)*40,91,36},string_view(monthNames[i]).substr(0,3),
                cal.pickerYear==int(selected.year()) && i+1==int(unsigned(selected.month())))) {
                jump(shiftMonth(selected,(cal.pickerYear-int(selected.year()))*12+i+1-int(unsigned(selected.month()))));
                ui::CloseCurrentPopup();
            }
        }
        ui::EndPopup();
    }
    ui::PopStyleVar(2);
    CalendarDate first=selected.year()/selected.month()/1;
    int offset=weekColumn(first);
    auto start=sys_days(first)-days(offset);
    int length=int(unsigned((first.year()/first.month()/last).day()));
    int rows=std::max(5,(length+offset+6)/7);
    float topY=164,cellW=w/7,cellH=std::max(1.f,(height-topY-22)/rows);
    for(int i=0;i<7;++i)
        text(x+i*cellW+9,133,f.bold,15,i>=5?c.muted:c.secondary,string_view(weekNames[i]).substr(0,3));
    for(int i=0;i<rows*7;++i) {
        CalendarDate date=start+days(i);
        float px=x+(i%7)*cellW,py=topY+(i/7)*cellH;
        bool current=date==selected,adjacent=date.month()!=selected.month();
        auto found=cal.days.find(date);
        size_t count=found==cal.days.end()?0:found->second.size();
        Rect cell{px,py,cellW,cellH};
        if(hit(cell,&over))next=[this,date]{selectDate(date);};
        if(over && ui::IsMouseDoubleClicked(0) && !cal.moveFrom && int(date.year())>=1 && int(date.year())<=9999)
            next=[this,date]{selectDate(date);editEvent();};
        if(current || over || i%7>=5)box(cell,current?c.active:over?c.hover:c.side);
        if(current)box({px+1,py+1,cellW-2,cellH-2},0,4,c.accent);
        string number=std::to_string(unsigned(date.day()));
        if(date==today)dot(px+21,py+19,14,c.primary);
        auto font=current || date==today?f.bold:f.sans;
        text(px+21-measure(font,17,number)/2,py+9,font,17,date==today?rgb(0xffffff):adjacent?c.muted:current?c.accent:c.ink,number);
        if(!count)continue;
        int slots=std::max(0,int((cellH-38)/23));
        if(!slots || cellW<74) {
            for(size_t n=0;n<std::min<size_t>(count,3);++n)dot(px+13+n*9,py+cellH-10,3,c.accent);
            continue;
        }
        size_t visible=std::min<size_t>(count,slots);
        if(count>visible)--visible;
        for(size_t j=0;j<visible;++j) {
            const auto& item=found->second[j];
            float y=py+36+j*23;
            box({px+5,y,cellW-10,21},current?c.paper:c.active,4);
            box({px+5,y+2,3,17},c.accent,1);
            string prefix=item.minutes>=0 && cellW>115?timeLabel(item.minutes)+" ":"";
            text(px+12,y+2,f.sans,14,c.accent,prefix+eventTitle(item),cellW-21);
        }
        if(count>visible)text(px+9,py+37+visible*23,f.bold,14,c.secondary,"+"+std::to_string(count-visible)+" more",cellW-15);
    }
    for(int i=0;i<=7;++i)line(x+i*cellW,topY,x+i*cellW,topY+rows*cellH,c.line);
    for(int i=0;i<=rows;++i)line(x,topY+i*cellH,x+w,topY+i*cellH,c.line);
}

void App::agenda(float x,float w) {
    auto date=cal.selected;
    string weekday=weekNames[weekColumn(date)];
    if(date==localToday())weekday+="  ·  Today";
    text(x,85,f.bold,17,c.accent,weekday);
    text(x,113,f.serif,w<270?29:33,c.ink,dayLabel(date),w);
    line(x,164,x+w,164,c.line);
    cursor(x-5,174);
    ui::BeginChild("##agenda",pt(w+20,std::max(1.f,height-186)),0,ImGuiWindowFlags_NoBackground);
    if(cal.top) {ui::SetScrollY(0);cal.top=false;}
    float y=186-ui::GetScrollY()/scale;
    auto day=cal.days.find(date);
    if(day==cal.days.end()) {
        glyph(G::CalendarDays,x,y+2,19,c.muted);
        text(x+28,y,f.sans,18,c.secondary,"No events");
        y+=52;
    } else for(auto& event:day->second) {
        bool details=!event.details.empty() && !event.title.empty();
        float h=details?99:73;
        Rect row{x,y,w,h};
        bool over;
        if(hit(row,&over,"Edit event"))next=[this,&event]{editEvent(event);};
        if(ui::IsItemVisible()) {
            box(row,over?c.hover:c.paper,8,c.line);
            glyph(G::Clock3,x+14,y+13,16,c.accent);
            text(x+36,y+12,f.bold,15,c.accent,timeLabel(event.minutes));
            glyph(G::Pencil,x+w-31,y+14,15,over?c.accent:c.muted);
            text(x+14,y+36,f.bold,19,c.ink,eventTitle(event),w-28);
            if(details)text(x+14,y+64,f.sans,16,c.secondary,event.details.substr(0,event.details.find_first_of("\r\n")),w-28);
        }
        y+=h+10;
    }
    auto future=cal.days.upper_bound(date);
    if(future!=cal.days.end()) {
        y+=16;
        line(x,y,x+w,y,c.line);
        text(x,y+20,f.bold,18,c.ink,"Up next");
        y+=56;
        for(int n=0;future!=cal.days.end() && n<5;++future) {
            auto when=future->first;
            string label=dayLabel(when);
            if(when.year()!=date.year())label+=" "+std::to_string(int(when.year()));
            for(auto& event:future->second) {
                if(n++>=5)break;
                bool over;
                Rect row{x-4,y,w+8,62};
                if(hit(row,&over,"Go to this day"))next=[this,when]{selectDate(when);};
                if(over)box(row,c.hover,6);
                text(x+4,y+7,f.sans,15,c.accent,label+"  ·  "+timeLabel(event.minutes),w-24);
                text(x+4,y+29,f.bold,17,c.text,eventTitle(event),w-24);
                glyph(G::ChevronRight,x+w-17,y+22,16,c.muted);
                y+=63;
            }
        }
    }
    finish(x,y+4);
    ui::EndChild();
}

void App::eventEditor(float x,float w) {
    auto& item=*cal.edit;
    if(cal.moveFrom) {
        text(x,85,f.bold,17,c.accent,"Move event");
        text(x,119,f.serif,26,c.ink,eventTitle(item),w);
        text(x,164,f.sans,17,c.secondary,dayLabel(*cal.moveFrom)+"  ·  "+timeLabel(item.minutes),w);
        line(x,202,x+w,202,c.line);
        paragraphs(x,224,w,"Select a new day on the calendar. Use the month arrows to go further.",f.sans,18,26,c.secondary);
        return;
    }
    ui::PushID(item.id.c_str());
    text(x,85,f.bold,17,c.accent,weekNames[weekColumn(cal.selected)]);
    text(x,113,f.serif,w<270?29:33,c.ink,dayLabel(cal.selected),w);
    line(x,164,x+w,164,c.line);
    auto titleId=ui::GetID("##event-title");
    bool enter=ui::GetActiveID()==titleId && (ui::IsKeyPressed(ImGuiKey_Enter,0,titleId) ||
        ui::IsKeyPressed(ImGuiKey_KeypadEnter,0,titleId));
    cal.dirty|=field("##event-title",{x,179,w,44},item.title,"Event title",f.bold,22,cal.focus);
    cal.focus=false;
    bool open=button({x,233,112,36},G::Clock3,timeLabel(item.minutes),false,"Set start time",true);
    if(open) {
        cal.time=timeLabel(item.minutes<0?540:item.minutes);
        ui::OpenPopup("##event-time");
    }
    ui::SetNextWindowPos(pt(x,275));
    ui::SetNextWindowSize(pt(224,154));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::BeginPopup("##event-time",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
        auto pos=ui::GetWindowPos();
        float px=pos.x/scale+14,py=pos.y/scale+12;
        text(px,py,f.bold,16,c.text,"Start time (24-hour)");
        box({px,py+27,196,37},c.paper,6,c.line);
        field("##time",{px+10,py+27,176,37},cal.time,"HH:MM",f.sans,19,open,ImGuiInputTextFlags_AutoSelectAll);
        auto minutes=readTime(trim(cal.time));
        if(minutes<0)text(px,py+65,f.sans,14,c.danger,"Use HH:MM, such as 09:30");
        bool clear=flat({px,py+87,87,34},"All day");
        bool set=button({px+96,py+87,100,34},G::Check,"Set",minutes>=0);
        if(clear || (minutes>=0 && (set || ui::IsKeyPressed(ImGuiKey_Enter,false)))) {
            item.minutes=clear?-1:minutes;
            cal.dirty=true;
            ui::CloseCurrentPopup();
        }
        ui::EndPopup();
    }
    ui::PopStyleVar(2);
    if(!item.empty() && button({x+121,233,104,36},G::CalendarDays,"Move",false,"Move to another day",true))
        next=[this]{cal.moveFrom=cal.selected;};
    line(x,288,x+w,288,c.line);
    cursor(x,308);
    ui::PushFont(f.sans,20*scale);
    if(enter)ui::SetKeyboardFocusHere();
    auto edit=[](ImGuiInputTextCallbackData* data)->int {
        static_cast<App*>(data->UserData)->applyTextCommand(*data);
        return 0;
    };
    cal.dirty|=ui::InputTextMultiline("##event-details",&item.details,pt(w,std::max(1.f,height-394)),
        ImGuiInputTextFlags_WordWrap|ImGuiInputTextFlags_CallbackAlways|ImGuiInputTextFlags_AllowTabInput,edit,this);
    inputCaret();
    inputMenu(ui::GetID("##event-details"),item.details,true);
    ui::PopFont();
    if(item.details.empty())text(x+3,308,f.sans,18,c.muted,"Add details…");
    if(!item.empty()) {
        line(x,height-70,x+w,height-70,c.line);
        bool over;
        Rect remove{x,height-55,134,36};
        if(hit(remove,&over))next=[this]{removeEvent();};
        if(over)box(remove,c.removed,6);
        glyph(G::Trash2,x+6,height-46,17,c.danger);
        text(x+32,height-47,f.sans,16,c.danger,"Delete event");
    }
    ui::PopID();
}
