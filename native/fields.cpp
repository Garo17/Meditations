#include "app.h"

namespace wiki {
namespace ui=ImGui;
namespace {
// Quote names and values independently so a chip always searches for its literal value.
string quoteTerm(const string& s) {
    if(s.find_first_of(" \t:\"<>")==s.npos) return s;
    string quoted="\"";
    for(char ch:s) {
        if(ch=='"') quoted+=ch;
        quoted+=ch;
    }
    return quoted+"\"";
}
}

App::FieldValue::FieldValue(string_view value):text(key(value)),number(fieldNumber(text)) {}

void App::sortBy(string name,bool reverse) {
    sortField=std::move(name);
    descending=reverse;
    collectionLayout.reset();
    top=true;
    sheetScroll=0;
    searchPick=0;
}
void App::filterField(const string& name,const string& value) {
    go(View::All,{},false,quoteTerm(name)+":"+quoteTerm(value));
    side=true;
    if(value.empty()) sortBy(key(name),false);
}

void App::filterCollection(CollectionLayout& layout) {
    const string target=key(query);
    std::set<string> names;
    if(!query.empty())for(auto& [name,column]:columns)names.insert(name);
    SearchQuery plan(SearchSpec{query},names);
    layout.terms=plan.terms;
    layout.problem=plan.problem;
    for(size_t i=0;i<pages.size();++i) {
        const auto& p=pages[i];
        if(!query.empty()) {
            const SearchInfo* info=nullptr;
            if(!plan.ranges.empty() && plan.problem.empty() && !p.deleted) {
                if(!searchInfo[i])searchInfo[i].emplace(p);
                info=&*searchInfo[i];
            }
            if(!plan.matches(p,info) ||
               !std::all_of(layout.terms.begin(),layout.terms.end(),
                   [&](auto& t){return searchIndex[i].find(t)!=string::npos;})) continue;
        } else if(p.deleted!=(view==View::Trash) || (view==View::Stars && !p.favorite) ||
                  (view==View::Tag && !has(p.tags,tag))) continue;
        layout.rows.push_back({i});
    }
    if(auto column=columns.find(sortField);column!=columns.end()) {
        const auto& values=column->second.values;
        // Keep ties in the original newest-first order, with missing values last either way.
        std::stable_sort(layout.rows.begin(),layout.rows.end(),[&](auto& a,auto& b) {
            auto left=values.find(a.page),right=values.find(b.page);
            if(left==values.end() || right==values.end()) return left!=values.end();
            if(descending) std::swap(left,right);
            auto& x=left->second;
            auto& y=right->second;
            if(x.number && y.number) return *x.number<*y.number;
            if(x.number || y.number) return x.number.has_value();
            return x.text<y.text;
        });
    } else if(!query.empty()) {
        std::stable_partition(layout.rows.begin(),layout.rows.end(),[&](const auto& row){
            return key(pages[row.page].title).find(target)!=string::npos;
        });
    }
}

void App::sortMenu(float& right,float mid) {
    bool trash=query.empty() && view==View::Trash;
    if(columns.empty()) return;
    if(!trash && sortField.empty() && std::none_of(columns.begin(),columns.end(),
        [](auto& item){return item.second.active>0;})) return;
    string label="Sort by field";
    if(!sortField.empty()) label=fit(f.bold,17,columns.at(sortField).name,150)+(descending?"  ↓":"  ↑");
    float span=measure(f.bold,17,label)+52;
    if(button({right-span,mid-18,span,36},G::ArrowUpDown,label,false,"Sort by field",true))
        ui::OpenPopup("##sort");
    if(ui::IsPopupOpen("##sort")) {
        ui::SetNextWindowPos(pt(right-338,mid+22));
        auto visible=[&](const auto& item){return trash || item.second.active || item.first==sortField;};
        auto count=std::count_if(columns.begin(),columns.end(),visible);
        ui::SetNextWindowSize(pt(338,56+40.f*std::min<size_t>(7,count)));
        ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10*scale);
        ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
        if(ui::BeginPopup("##sort",ImGuiWindowFlags_NoMove)) {
            auto pos=ui::GetWindowPos();
            float x=pos.x/scale+10,y=pos.y/scale+8-ui::GetScrollY()/scale;
            auto option=[&](Rect r,const string& k,bool reverse,const char* caption) {
                if(flat(r,caption,k==sortField && descending==reverse)) {
                    sortBy(k,reverse);
                    ui::CloseCurrentPopup();
                }
            };
            option({x,y,307,34},"",false,"Default order");
            y+=40;
            for(auto& item:columns) {
                if(!visible(item)) continue;
                auto& [k,col]=item;
                text(x+6,y+8,f.sans,17,c.text,col.name,148);
                option({x+160,y,69,34},k,false,"Asc");
                option({x+234,y,73,34},k,true,"Desc");
                y+=40;
            }
            finish(x,y+4);
            ui::EndPopup();
        }
        ui::PopStyleVar(2);
    }
    right-=span+12;
}

// Measurement and rendering share the same wrapping, including virtualized lists.
float App::chips(const Page& page,float x,float& y,float w,ChipMode mode,int* measureHits) {
    float pen=x;
    auto place=[&](float span,int targets=1) {
        if(measureHits)*measureHits+=targets;
        if(pen>x && pen+span>x+w) {pen=x;y+=33;}
        float start=pen;
        pen+=std::min(span,w)+7;
        return start;
    };
    if(mode!=ChipMode::EditFields) for(auto& t:page.tags) {
        auto start=place(chipWidth(t));
        if(measureHits) continue;
        bool clicked;
        chip(start,y,t,clicked,w);
        if(clicked && mode==ChipMode::Browse) next=[this,t]{go(View::Tag,t);};
    }
    for(auto& [name,value]:page.fields) {
        float a=measure(f.bold,15,name);
        // Only browsing splits the chip. Editing and history show the stored text.
        if(mode==ChipMode::Browse && value.find(',')!=string::npos) {
            auto parts=fieldValues(value);
            if(parts.size()>1) {
                float label=std::min(a+20,w*.52f);
                vector<float> widths;
                for(auto& part:parts)widths.push_back(std::min(w-label,measure(f.sans,15,part)+19));
                // Repeat the name on wrapped rows so each value keeps its context.
                for(size_t first=0,last;first<parts.size();first=last) {
                    float span=label+widths[first];
                    last=first+1;
                    while(last<parts.size() && span+widths[last]<=w)span+=widths[last++];
                    float start=place(span,1+int(last-first));
                    if(measureHits)continue;
                    box({start,y,span,28},c.tint,6,c.line);
                    auto segment=[&](float width,const string& item,bool heading) {
                        bool over;
                        auto tip="Search for "+quoteTerm(name)+":"+quoteTerm(item);
                        if(hit({start,y,width,28},&over,tip.c_str()))
                            next=[this,name,item]{filterField(name,item);};
                        if(over)box({start+1,y+1,width-2,26},c.active,5);
                        if(!heading)line(start,y+5,start,y+23,c.line);
                        text(start+9,y+6,heading?f.bold:f.sans,15,heading?c.accent:c.text,
                             heading?name:item,std::max(1.f,width-18));
                        start+=width;
                    };
                    segment(label,value,true);
                    for(size_t i=first;i<last;++i)segment(widths[i],parts[i],false);
                }
                continue;
            }
        }
        float b=measure(f.sans,15,value);
        float span=std::min(w,a+b+39);
        auto start=place(span);
        if(measureHits) continue;
        float split=std::min(a+20,std::max(span-b-19,span*.52f));
        bool over;
        string tip=mode==ChipMode::EditFields?"Edit field":"Search for "+quoteTerm(name)+":"+quoteTerm(value);
        if(mode==ChipMode::ReadOnly) tip=name+": "+value;
        if(hit({start,y,span,28},&over,tip.c_str())) {
            if(mode==ChipMode::Browse) next=[this,name,value]{filterField(name,value);};
            if(mode==ChipMode::EditFields) {
                fieldEditor={name,name,value};
                ui::OpenPopup("##field-editor");
            }
        }
        box({start,y,span,28},over?c.active:c.tint,6,c.line);
        text(start+10,y+6,f.bold,15,c.accent,name,split-19);
        line(start+split,y+5,start+split,y+23,c.line);
        text(start+split+9,y+6,f.sans,15,c.text,value,span-split-18);
    }
    return pen;
}

bool App::fieldPopup() {
    if(!ui::IsPopupOpen("##field-editor")) return false;
    bool changed=false;
    auto& e=fieldEditor;
    bool editing=!e.original.empty();
    ui::SetNextWindowPos(pt(left+(width-left-380)/2,bar+60));
    ui::SetNextWindowSize(pt(380,254));
    ui::PushStyleVar(ImGuiStyleVar_PopupRounding,10*scale);
    ui::PushStyleVar(ImGuiStyleVar_PopupBorderSize,scale);
    if(ui::BeginPopup("##field-editor",ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar)) {
        auto pos=ui::GetWindowPos();
        float x=pos.x/scale+18,y=pos.y/scale+15;
        text(x,y,f.bold,20,c.ink,editing?"Edit field":"Add field");
        auto input=[&](float dy,const char* label,string& s,const char* hint,bool focus,float reserve=0) {
            text(x,y+dy+10,f.bold,16,c.secondary,label);
            box({x+66,y+dy,278,39},c.paper,6,c.line);
            return field(("##"+string(label)).c_str(),{x+76,y+dy+1,258-reserve,37},s,hint,f.sans,17,focus,
                ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll);
        };
        bool reuse=std::any_of(columns.begin(),columns.end(),[](auto& item){return item.second.active>0;});
        bool advance=input(40,"Field",e.name,"e.g. Year",e.focus && !editing,reuse?36.f:0.f);
        if(reuse && button({x+306,y+42,35,35},G::ChevronDown,{},false,"Choose an existing field"))
            ui::OpenPopup("##field-names");
        if(ui::IsPopupOpen("##field-names")) {
            auto count=std::count_if(columns.begin(),columns.end(),[](auto& item){return item.second.active>0;});
            ui::SetNextWindowPos(pt(x+66,y+81));
            ui::SetNextWindowSize(pt(278,std::min(height-y-90,12+36.f*std::min<size_t>(6,count))));
            if(ui::BeginPopup("##field-names",ImGuiWindowFlags_NoMove)) {
                auto origin=ui::GetWindowPos();
                float px=origin.x/scale+6,py=origin.y/scale+6-ui::GetScrollY()/scale;
                for(auto& [k,col]:columns) if(col.active) {
                    bool over;
                    Rect row{px,py,256,36};
                    if(hit(row,&over,col.name.c_str())) {
                        e.name=col.name;
                        advance=true;
                        ui::CloseCurrentPopup();
                    }
                    if(over)box(row,c.hover,6);
                    text(px+10,py+8,f.sans,17,c.text,col.name,236);
                    py+=36;
                }
                finish(px,py+5);
                ui::EndPopup();
            }
        }
        bool enter=input(91,"Value",e.value,"e.g. 1999",advance || (e.focus && editing));
        e.focus=false;
        auto name=trim(e.name),value=trim(e.value);
        auto normalized=key(name);
        bool duplicate=std::any_of(editPage.fields.begin(),editPage.fields.end(),[&](auto& pair){
            return pair.first!=e.original && key(pair.first)==normalized;
        });
        bool valid=!duplicate && !name.empty() && !value.empty();
        if(duplicate) text(x,y+144,f.sans,15,c.danger,"That field already exists on this page.");
        else text(x,y+144,f.sans,15,c.muted,"Search with "+quoteTerm(name.empty()?"Year":name)+":"+
                  quoteTerm(value.empty()?"1999":value),344);
        if(editing && button({x,y+184,110,36},G::Trash2,"Remove")) {
            editPage.fields.erase(e.original);
            changed=true;
            ui::CloseCurrentPopup();
        }
        if(flat({x+148,y+184,86,36},"Cancel") || ui::IsKeyPressed(ImGuiKey_Escape,false))
            ui::CloseCurrentPopup();
        if(valid) {
            if(button({x+242,y+184,102,36},G::Check,editing?"Save":"Add",true) || enter) {
                if(!editing) {
                    if(auto col=columns.find(normalized);col!=columns.end() && col->second.active)
                        name=col->second.name;
                }
                editPage.fields.erase(e.original);
                editPage.fields[name]=value;
                changed=true;
                ui::CloseCurrentPopup();
            }
        } else {
            box({x+242,y+184,102,36},c.hover,7);
            text(x+275,y+192,f.bold,17,c.muted,editing?"Save":"Add");
        }
        ui::EndPopup();
    }
    ui::PopStyleVar(2);
    return changed;
}
} // namespace wiki
