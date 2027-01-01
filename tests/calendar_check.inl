// Run in a fresh library, including a second process for the immediate-close test.
void calendarInput(App& app) {
    auto& io=ui::GetIO();
    io.DeltaTime=.04f;
    app.scale=1;
    auto& cal=app.cal;
    auto click=[&](int tick,float x,float y) {
        if(n<tick-1 || n>tick+1)return;
        io.AddMousePosEvent(x*app.scale,y*app.scale);
        if(n>=tick)io.AddMouseButtonEvent(0,n==tick);
    };
    auto stroke=[&](int tick,ImGuiKey key,bool ctrl=false,bool shift=false) {
        if(n!=tick && n!=tick+1)return;
        if(ctrl)io.AddKeyEvent(ImGuiMod_Ctrl,n==tick);
        if(shift)io.AddKeyEvent(ImGuiMod_Shift,n==tick);
        io.AddKeyEvent(key,n==tick);
    };
    if(n==1)io.AddFocusEvent(true);
    const auto leap=calendarDate(20280229),march=calendarDate(20280301);
    const string name="Café by the river",details="Bring the sketchbook 水";
    if(mode.find("--calendar-reopen")!=string::npos) {
        app.scale=1.25f;
        io.DisplaySize={900,625};
        if(n==1) {
            require(cal.open && cal.selected==march && cal.days.size()==2,"Calendar session or month lost across restart");
            auto& event=cal.days.at(march).at(0);
            require(event.title==name && event.minutes==855 && event.details==details+"!",
                "Reschedule, time, Unicode details or final keystroke lost across restart");
            app.setAppearance(Appearance::Dark);
            originalBackup=app.library.backupLibrary(app.backupFolder());
        }
        if(n==4)dashboardCapture="calendar-small";
        if(n==6) {
            auto event=cal.days.at(march).at(0);
            app.library.deleteCalendarEvent(event.id);
            require(!app.library.calendarEvents().contains(march),"Event deletion not persisted");
            app.toggleCalendar();
            app.restoreBackup(originalBackup);
            require(cal.open && cal.days.at(march).at(0).details==details+"!" && cal.days.at(leap).size()==1,
                "Full backup did not restore independent calendar events");
        }
        if(n==9) {
            app.toggleCalendar();
            app.switchSubwiki(0);
            app.deleteSubwiki();
            app.toggleCalendar();
            require(cal.days.size()==2 && app.db().history().empty(),"Deleting Main affected calendar events");
            app.selectDate(calendarDate(20271231));
        }
        stroke(11,ImGuiKey_RightArrow);
        if(n==14)require(cal.selected==calendarDate(20280101),"Day navigation missed year boundary");
        stroke(15,ImGuiKey_Home);
        if(n==18) {
            SYSTEMTIME now;
            GetLocalTime(&now);
            require(dateNumber(cal.selected)==now.wYear*10000+now.wMonth*100+now.wDay,"Today is not local");
            app.selectDate(calendarDate(20270228));
        }
        click(20,100,99);
        click(24,292,150);
        click(28,164,195);
        if(n==31) {
            require(cal.selected==calendarDate(20280228),"Month and year picker failed at 125% DPI");
            dashboardCapture="calendar-upcoming";
        }
        click(32,580,320);
        if(n==35)require(cal.selected==leap,"Upcoming event did not jump to the correct day");
        click(36,100,191);
        click(39,100,191);
        if(n==42)require(cal.edit && cal.edit->empty(),"Double-click failed to open a new event");
        stroke(43,ImGuiKey_Escape);
        if(n==46) {
            require(!cal.edit && cal.open && app.library.calendarEvents().size()==2,"Blank editor left a phantom event");
            log("PASS calendar restart, last keystroke, full restore, deletion, Main removal, year boundary, local date, month picker and upcoming events.");
            closeRequested=true;
        }
        return;
    }
    if(n==1) {
        app.setAppearance(Appearance::Light);
        app.go(View::Read,"noticing");
        require(!cal.open && app.library.calendarEvents().empty(),"Fresh library already has a calendar session");
    }
    if(n==2)dashboardCapture="calendar-sidebar";
    click(4,app.left*.75f,app.height-175);
    if(n==8) {
        require(cal.open,"Sidebar did not open Calendar");
        app.selectDate(calendarDate(20280131));
    }
    float split=app.width-std::clamp(app.width*.295f,272.f,450.f);
    float cell=(split-60)/7;
    click(10,split-48,100);
    if(n==13)require(cal.selected==leap,"January 31 did not clamp to leap day");
    click(14,app.width-90,30);
    if(n==19)io.AddInputCharactersUTF8(name.c_str());
    stroke(21,ImGuiKey_Enter);
    if(n==24)io.AddInputCharactersUTF8(details.c_str());
    if(n==26) {
        auto item=app.library.calendarEvents().at(leap).at(0);
        require(item.title==name && item.details==details,"Calendar title or details did not autosave");
    }
    click(27,split+65,250);
    stroke(31,ImGuiKey_A,true);
    if(n==34)io.AddInputCharactersUTF8("14:15");
    click(36,split+188,390);
    if(n==39) {
        require(cal.edit && cal.edit->minutes==855,"Start time was not applied");
        dashboardCapture="calendar-event";
    }
    stroke(40,ImGuiKey_Escape);
    stroke(43,ImGuiKey_N,true);
    if(n==47)io.AddInputCharactersUTF8("Library books due");
    click(49,app.width-70,30);
    if(n==52) {
        require(!cal.edit && cal.days.at(leap).size()==2 && cal.days.at(leap)[0].minutes==-1 &&
            cal.days.at(leap)[1].title==name,"Multiple events or chronological order failed");
        dashboardCapture="calendar-month";
    }
    click(54,split+78,300);
    if(n==57)require(cal.edit && cal.edit->title==name,"Clicking an agenda event failed");
    click(58,split+192,250);
    click(61,split-48,100);
    if(n==64)require(cal.moveFrom==leap && cal.selected==calendarDate(20280329),"Month navigation lost the event being moved");
    click(65,30+cell*2.5f,192);
    if(n==68) {
        require(cal.selected==march && cal.days.at(leap).size()==1 && cal.days.at(march).at(0).details==details,
            "Cross-month move did not transfer just one event");
    }
    stroke(69,ImGuiKey_Escape);
    if(n==72) {
        require(!cal.open && app.view==View::Read && app.id=="noticing" && app.db().backup().find(name)==string::npos,
            "Calendar changed the page or leaked into single-wiki backup");
        app.saveSubwiki("Other",false);
        app.side=false;
    }
    stroke(74,ImGuiKey_D,true,true);
    if(n==78) {
        require(cal.open && cal.days.size()==2 && app.pages.empty() && app.db().history().empty(),
            "Calendar did not stay independent of subwikis");
        app.editEvent(cal.days.at(march).at(0));
    }
    click(81,split+164,321);
    stroke(84,ImGuiKey_End,true);
    if(n==87) {
        io.AddInputCharactersUTF8("!");
        log("PASS calendar month grid, leap day, agenda, autosave, time, move, wiki return and independent storage.");
        closeRequested=true;
    }
}
