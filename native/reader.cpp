#include "app.h"
#include "markup.h"
#include "imgui_internal.h"
#include <cctype>

namespace wiki {
namespace ui=ImGui;
void Ui::theme(bool value) {
    dark=value;
    c=Palette{};
    if(dark) {
        c.paper=rgb(0x1a1f1c);c.side=rgb(0x202622);c.surface=rgb(0x252c28);c.ink=rgb(0xf1f1e6);
        c.text=rgb(0xdde2d9);c.secondary=rgb(0xbec6bc);c.muted=rgb(0xa0aca3);c.line=rgb(0x3a453d);
        c.hover=rgb(0x303a33);c.active=rgb(0x324a3c);c.accent=rgb(0xacd6b9);c.tint=rgb(0x222f27);
        c.quote=rgb(0xcbdac6);c.primary=rgb(0x3a7259);c.danger=rgb(0xffada2);c.removed=rgb(0x472e2a);
    }
    auto& style=ui::GetStyle();
    style.WindowPadding={0,0};style.ItemSpacing={0,0};style.FramePadding={0,0};
    style.WindowBorderSize=style.FrameBorderSize=style.ChildBorderSize=0;
    style.ScrollbarSize=9; style.ScrollbarRounding=6;style.GrabMinSize=25;
    auto color=[&](ImGuiCol slot,Color v){style.Colors[slot]=ui::ColorConvertU32ToFloat4(v);};
    color(ImGuiCol_WindowBg,c.paper); color(ImGuiCol_Text,c.text); color(ImGuiCol_TextDisabled,c.muted);
    // Leave layout, selection and IME handling with ImGui. Paint the caret once below.
    color(ImGuiCol_InputTextCursor,0);
    color(ImGuiCol_FrameBg,0);color(ImGuiCol_FrameBgHovered,0);color(ImGuiCol_FrameBgActive,0);
    color(ImGuiCol_TextSelectedBg,dark?rgb(0x3f6150):rgb(0xc4ddc9));
    color(ImGuiCol_ScrollbarBg,0);color(ImGuiCol_ScrollbarGrab,c.line);color(ImGuiCol_ScrollbarGrabHovered,c.muted);
    color(ImGuiCol_ScrollbarGrabActive,c.secondary);color(ImGuiCol_PopupBg,c.surface); color(ImGuiCol_Border,c.line);
}
void Ui::box(Rect r,Color color,float radius,Color border) {
    auto list=ui::GetWindowDrawList(); auto a=pt(r.x,r.y),b=pt(r.x+r.w,r.y+r.h);
    list->AddRectFilled(a,b,color,radius*scale);
    if(border) list->AddRect(a,b,border,radius*scale,0,scale);
}
void Ui::line(float x,float y,float x2,float y2,Color color,float thickness) {
    ui::GetWindowDrawList()->AddLine(pt(x,y),pt(x2,y2),color,thickness*scale);
}
void Ui::dot(float x,float y,float radius,Color color) {
    ui::GetWindowDrawList()->AddCircleFilled(pt(x,y),radius*scale,color,20);
}
void Ui::glyph(G which,float x,float y,float size,Color color) {
    int i=(int)which;
    float left=(i%8)*64.f+1,top=(i/8)*64.f+1;
    ui::GetWindowDrawList()->AddImage(atlas,pt(x,y),pt(x+size,y+size),
        {left/512,top/384},{(left+62)/512,(top+62)/384},color);
}
float Ui::measure(ImFont* font,float size,string_view value) const {
    if(value.empty()) return 0;
    return font->CalcTextSizeA(faceSize(font,size),FLT_MAX,0,value.data(),value.data()+value.size()).x/scale;
}
string Ui::fit(ImFont* font,float size,string_view value,float width) const {
    if(value.empty() || width<1) return "";
    if(measure(font,size,value)<=width) return string(value);
    const char* end=nullptr;
    font->CalcTextSizeA(faceSize(font,size),std::max(1.f,(width-measure(font,size,"…"))*scale),0,value.data(),value.data()+value.size(),&end);
    return string(value.data(),end)+"…";
}
void Ui::text(float x,float y,ImFont* font,float size,Color color,string_view value,float limit) {
    if(value.empty() || y+size<0 || y*scale>ui::GetIO().DisplaySize.y) return;
    string clipped;
    if(limit>0) {clipped=fit(font,size,value,limit);value=clipped;}
    float px=faceSize(font,size);
    ui::GetWindowDrawList()->AddText(font,px,pt(x,y+(size-px/scale)*.5f),color,value.data(),value.data()+value.size());
}
bool Ui::hit(Rect r,bool* hovered,const char* tip) {
    cursor(r.x,r.y);
    ui::PushID(++serial);
    bool clicked=ui::InvisibleButton("##tap",pt(std::max(1.f,r.w),std::max(1.f,r.h)));
    bool over=ui::IsItemHovered();
    if(hovered) *hovered=over;
    if(over) {
        ui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if(tip && ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding,pt(9,6));
            ui::SetTooltip("%s",tip);
            ui::PopStyleVar();
        }
    }
    ui::PopID();
    return clicked;
}
bool Ui::button(Rect r,G icon,string_view label,bool primary,const char* tip,bool border) {
    bool over;
    bool result=hit(r,&over,tip);
    Color bg=primary?(over?rgb(0x264936):c.primary):(over?c.hover:(border?c.surface:0));
    if(bg) box(r,bg,7,border?c.line:0);
    Color fg=primary?rgb(0xffffff):c.secondary;
    float size=label.empty()?19.f:17.f;
    float labelSize=17.f;
    float total=size+(label.empty()?0:8+measure(f.bold,labelSize,label));
    float x=r.x+(r.w-total)/2;
    glyph(icon,x,r.y+(r.h-size)/2,size,fg);
    text(x+size+8,r.y+(r.h-labelSize)/2-1,f.bold,labelSize,fg,label);
    return result;
}
bool Ui::flat(Rect r,string_view label,bool emphasis) {
    bool over;
    auto clicked=hit(r,&over);
    if(over || emphasis) box(r,emphasis?c.active:c.hover,6);
    float width=measure(f.bold,16,label);
    text(r.x+(r.w-width)/2,r.y+(r.h-16)/2-1,f.bold,16,emphasis?c.accent:c.secondary,label);
    return clicked;
}
#include "clipboard.inl"

bool Ui::field(const char* id,Rect r,string& value,const char* hint,ImFont* font,float size,bool focus,ImGuiInputTextFlags flags) {
    float px=faceSize(font,size);
    ui::PushFont(font,px);
    ui::PushStyleVar(ImGuiStyleVar_FramePadding,pt(0,(r.h-px/scale)*.5f));
    ui::PushStyleColor(ImGuiCol_Text,c.ink);
    cursor(r.x,r.y);
    ui::SetNextItemWidth(r.w*scale);
    if(focus) ui::SetKeyboardFocusHere();
    ImGuiID input=ui::GetID(id);
    // A field may select all on keyboard focus. Let a mouse drag set its
    // own range immediately, even on the first click into that field.
    if(ui::IsMouseClicked(0))flags&=~ImGuiInputTextFlags_AutoSelectAll;
    if(textCommand.target==input && textCommand.frame==ui::GetFrameCount())
        flags=(flags & ~ImGuiInputTextFlags_AutoSelectAll)|ImGuiInputTextFlags_CallbackAlways;
    auto menuCommand=[](ImGuiInputTextCallbackData* data)->int{
        static_cast<Ui*>(data->UserData)->applyTextCommand(*data);
        return 0;
    };
    bool changed=ui::InputTextWithHint(id,hint,&value,flags,menuCommand,this);
    inputCaret();
    inputMenu(input,value);
    ui::PopStyleColor();ui::PopStyleVar();ui::PopFont();
    return changed;
}
void Ui::drawCaret(ImDrawList* list,ImVec2 pos,float height) {
    const auto a=list->GetClipRectMin(),b=list->GetClipRectMax();
    if(pos.x<a.x || pos.x>b.x || pos.y>=b.y || pos.y+height<=a.y) return;
    if(caret.blink) {
        // Preserve the original 2:1 visible/hidden rhythm at every speed.
        double elapsed=(ui::GetTime()-caretStart)*1000;
        double phase=elapsed<0?elapsed:std::fmod(elapsed,caret.periodMs);
        double lit=caret.periodMs*2.0/3;
        bool visible=phase<lit;
        double remaining=(visible?lit:caret.periodMs)-phase;
        caretDelay=std::min(caretDelay,(DWORD)std::ceil(remaining));
        if(!visible) return;
    }
    // Keep full-width carets inside the field, even at the ends of a line.
    float x=std::max(a.x,std::min(pos.x,b.x-caret.pixels));
    list->AddRectFilled({x,pos.y+1},{x+caret.pixels,pos.y+height-1},c.ink);
}
void Ui::inputCaret() {
    if(!ui::IsItemActive()) return;
    const auto& g=*ui::GetCurrentContext();
    const auto& ime=g.PlatformImeData;
    if(!ime.WantTextInput || g.InputTextState.ID!=ui::GetItemID()) return;
    // ImGui places the IME anchor one pixel left of the actual insertion point.
    ImVec2 pos{ime.InputPos.x+1,ime.InputPos.y};
    if(ui::IsItemActivated() || ui::IsItemEdited() || ui::IsItemClicked() ||
       pos.x!=lastCaretPos.x || pos.y!=lastCaretPos.y)
        caretStart=ui::GetTime()+.30;
    lastCaretPos=pos;
    // Center a wide caret between letters, leaving the last character unobscured at the end.
    if(g.InputTextState.GetCursorPos()<g.InputTextState.TextLen && pos.x>=ui::GetItemRectMin().x)
        pos.x=std::max(ui::GetItemRectMin().x,pos.x-(caret.pixels-1)/2);
    auto list=ui::GetWindowDrawList();
    ImRect clip(ui::GetItemRectMin(),ui::GetItemRectMax());
    // The multiline text and selection live in a scrolling child window.
    auto& children=g.CurrentWindow->DC.ChildWindows;
    if(!children.empty() && children.back()->ChildId==ui::GetItemID()) {
        auto child=children.back();
        list=child->DrawList;
        clip.ClipWith(child->InnerClipRect);
    }
    list->PushClipRect(clip.Min,clip.Max,true);
    drawCaret(list,pos,ime.InputLineHeight);
    list->PopClipRect();
}
Color Ui::tagColor(string_view tag) const {
    auto k=key(tag);
    if(k=="mindfulness") return rgb(0x6a9779);
    if(k=="journal") return rgb(0xdc9169);
    if(k=="ideas") return rgb(0xd2aa51);
    if(k=="reading") return rgb(0x779cc4);
    if(k=="philosophy") return rgb(0x9e8cc3);
    static constexpr Color options[]={rgb(0x6995bd),rgb(0x78a283),rgb(0xde986a),rgb(0xb685ae),rgb(0xbf9a48)};
    unsigned n=0; for(unsigned char ch:k)n=n*31+ch;
    return options[n%5];
}
float Ui::chip(float x,float y,string_view tag,bool& clicked,float limit) {
    Color col=tagColor(tag);
    float w=std::min(limit,chipWidth(tag));
    bool over;
    clicked=hit({x,y,w,28},&over);
    box({x,y,w,28},(col&0xffffff)|((over?85u:44u)<<24),14);
    dot(x+14,y+14,3.5f,col);
    text(x+24,y+6,f.bold,15,dark?c.text:c.secondary,tag,w-30);
    return w;
}

// Resolve a section without following the link, changing tabs or saving a draft.
void App::loadLinkPreview(std::optional<size_t> sourceWiki) {
    auto& tip=linkPreview;
    auto target=sourceWiki?std::optional<LinkTarget>{{*sourceWiki,tip.address,{}}}:linkTarget(tip.address,currentWiki);
    tip.muted=true;
    if(!target) {
        tip.title=tip.address;
        tip.excerpt="Subwiki not found.";
        return;
    }
    tip.title=target->title;
    if(target->wiki!=currentWiki) tip.wiki=subwikis[target->wiki].name;
    const auto* page=linkPage(target->wiki,target->title);
    if(!page) {
        bool unavailable=target->wiki!=currentWiki && (remoteIndexes.at(target->wiki).unavailable ||
            linkInfo(target->wiki,target->title));
        tip.excerpt=unavailable?"Preview unavailable.":"Click to create this page.";
        return;
    }
    if(!page->title.empty()) tip.title=page->title;
    string_view body=page->body;
    if(!target->section.empty()) {
        auto match=syntax::section(body,target->section);
        if(!match) {
            tip.excerpt="Section not found · "+string(target->section);
            return;
        }
        tip.title+="  /  "+match->name;
        body=match->content;
    }
    tip.excerpt=syntax::excerpt(body,1024,'\n');
    tip.muted=tip.excerpt.empty();
    if(tip.muted) tip.excerpt=target->section.empty()?"This page is empty.":"This section is empty.";
}

void App::showLinkPreview(string_view address,Rect link,std::optional<size_t> sourceWiki) {
    if(menu || ui::IsAnyMouseDown()) return;
    auto& tip=linkPreview;
    // Called once per link, after testing all its lines. Moving between those
    // lines keeps the timer and preview, even for repeated links to one page.
    auto item=ui::GetItemID();
    if(tip.item!=item || tip.address!=address) {
        tip={};
        tip.item=item;
        tip.address=address;
        tip.showAt=ui::GetTime()+.32;
    }
    tip.frame=ui::GetFrameCount();
    if(ui::GetTime()<tip.showAt) return;
    if(tip.title.empty()) loadLinkPreview(sourceWiki);

    const float w=std::min(352.f,width-24),inner=w-34;
    if(inner<50 || height<120) return;
    const float bodySize=faceSize(f.sans,17);
    string_view rest=tip.excerpt;
    Strings lines;
    while(!rest.empty() && lines.size()<4) {
        auto end=f.sans->CalcWordWrapPosition(bodySize,rest.data(),rest.data()+rest.size(),inner*scale);
        auto part=syntax::strip(rest.substr(0,end-rest.data()));
        rest.remove_prefix(end-rest.data());
        auto next=rest.find_first_not_of(" \t\r\n");
        rest.remove_prefix(next==rest.npos?rest.size():next);
        if(!part.empty()) lines.emplace_back(part);
    }
    if(!rest.empty() && !lines.empty()) lines.back()=fit(f.sans,17,lines.back()+"…",inner);
    float subtitle=tip.wiki.empty()?0.f:21.f;
    float h=61+subtitle+22*lines.size();
    // Anchor horizontally on first display. Flip above the link near the
    // bottom of the window and keep even a very tall wrapped link clickable.
    auto mouse=ui::GetIO().MousePos;
    float x=tip.bounds.w?tip.bounds.x:std::min(link.x-8,mouse.x/scale-14);
    x=std::clamp(x,12.f,width-w-12);
    float y=link.y+link.h+8;
    if(y+h>height-12) y=link.y-h-8;
    if(y<12) y=mouse.y/scale>height/2?mouse.y/scale-h-22:mouse.y/scale+22;
    y=std::clamp(y,12.f,std::max(12.f,height-h-12));
    tip.bounds={x,y,w,h};

    // Foreground drawing keeps the card outside the article's scroll clip
    // without creating a window that could intercept a click or take focus.
    auto dl=ui::GetForegroundDrawList();
    dl->AddRectFilled(pt(x-3,y-1),pt(x+w+3,y+h+6),IM_COL32(0,0,0,dark?35:10),12*scale);
    dl->AddRectFilled(pt(x-1,y+1),pt(x+w+1,y+h+3),IM_COL32(0,0,0,dark?50:16),10*scale);
    dl->AddRectFilled(pt(x,y),pt(x+w,y+h),c.surface,9*scale);
    dl->AddRect(pt(x,y),pt(x+w,y+h),c.line,9*scale,0,scale);
    if(!tip.wiki.empty())
        dl->AddText(f.bold,faceSize(f.bold,14),pt(x+17,y+13),c.accent,fit(f.bold,14,tip.wiki,inner).c_str());
    dl->AddText(f.serif,faceSize(f.serif,23),pt(x+17,y+14+subtitle),c.ink,fit(f.serif,23,tip.title,inner).c_str());
    y+=45+subtitle;
    for(auto& line:lines) {
        dl->AddText(f.sans,bodySize,pt(x+17,y),tip.muted?c.muted:c.text,line.c_str());
        y+=22;
    }
}

void App::scrollToText(float y) {
    // Use the measured position after wrapping, cover art and tag rows.
    sheetScroll=std::max(0.f,y-bar+ui::GetScrollY()/scale-22);
    ui::SetScrollY(sheetScroll*scale);
    tabsChanged=true;
}

#include "find.inl"
#include "folds.inl"
#include "selection.inl"
#include "reading.inl"

// Inline layout uses the actual advance of the selected face for wrapping.
// Each link has a separate hit area per line and one shared hover state.
float App::paragraphs(float x,float y,float w,string_view input,ImFont* face,float baseSize,float leading,Color color,Markup mode,bool indexOnly,string_view marker,char join,size_t indent) {
    using syntax::Span;
    const float top=y;
    const bool collect=selection.collecting && !indexOnly;
    if(collect) {
        if(!selection.content.empty())selection.content+=join;
        if(mode==Markup::Contents)selection.content.append(indent,'\t');
        if(!marker.empty()) {
            selection.content.append(indent,'\t');
            selection.add({x-28,y,measure(f.bold,20,marker),leading},f.bold,20,marker);
            selection.content+=' ';
        }
    }
    auto linkFont=face==f.serif?face:f.bold;
    float size=baseSize,offset=(leading-size)*.5f-1;
    struct LinkWord {float x,y; string_view text;};
    vector<LinkWord> words;
    vector<Rect> rows;
    float pen=x;
    float space=0;
    auto& search=articleFind;
    if(search.collecting && !search.visible.empty()) {
        search.visible+='\n';
        search.offsets.push_back(0);
    }
    unsigned style=0,priorStyle=0;
    const char* reference=nullptr;
    if(readingRow && !readingRow->generated() && view==View::Read && referenceOffset>=readingRow->source &&
       referenceOffset-readingRow->source<readingRow->length)
        reference=reading.text.data()+readingRow->start+(referenceOffset-readingRow->source);
    auto newline=[&]{pen=x;y+=leading;space=0;priorStyle=0;};
    const float copyWidth=std::min(23.f,std::max(0.f,w-12));
    bool overAddress=false;
    auto decorate=[&](float left,float right,float top,Color ink,unsigned flags) {
        if(flags&syntax::Strike)line(left,top+size*.56f,right,top+size*.56f,ink,1.4f);
        if(flags&syntax::Underline)line(left,top+size+1,right,top+size+1,ink);
    };
    auto word=[&](string_view value,ImFont* font,const Span& span){
        if(search.collecting)search.collect(value,space>0);
        if(indexOnly) {space=0;return;}
        const bool address=span.kind==Span::WebLink;
        const float limit=address && value.data()+value.size()==span.text.data()+span.text.size()?w-copyWidth:w;
        while(!value.empty()) {
            float widthWord=measure(font,size,value);
            if(pen>x && pen+space+widthWord>x+limit) newline();
            float gap=space;
            pen+=gap;space=0;
            size_t take=value.size();
            if(widthWord>limit) {
                const char* end=value.data();
                font->CalcTextSizeA(faceSize(font,size),limit*scale,0,value.data(),value.data()+value.size(),&end);
                take=(size_t)(end-value.data());
                if(!take) {take=1;while(take<value.size() && ((unsigned char)value[take]&192)==128)++take;}
                widthWord=measure(font,size,value.substr(0,take));
            }
            if(collect)selection.add({pen,y,widthWord,leading},font,size,value.substr(0,take));
            if(reference && reference>=value.data() && reference<value.data()+take) {
                box({x-13,y+3,4,leading-6},c.accent,2);
                if(pendingReference) {
                    // Keep the page title visible if the match is on the first screen.
                    if(y+ui::GetScrollY()/scale+leading>height-40) scrollToText(y);
                    pendingReference=false;
                }
            }
            if(span.kind==Span::Code) box({pen-1,y+offset-1,widthWord+3,size+3},c.side,3);
            if(search.origin && !search.matches.empty()) {
                const size_t start=value.data()-search.origin;
                auto& hits=search.matches;
                while(search.scan<hits.size() && hits[search.scan].second<=start)++search.scan;
                for(auto i=search.scan;i<hits.size() && hits[i].first<start+take;++i) {
                    bool current=i==search.index;
                    if(current && search.jump) {
                        if(y<bar+5 || y+leading>height-5)scrollToText(y-std::min(110.f,(height-bar)*.22f));
                        search.jump=false;
                    }
                    if(y+leading<bar || y>height)continue;
                    size_t a=std::max(start,hits[i].first)-start;
                    size_t b=std::min(start+take,hits[i].second)-start;
                    float left=pen+measure(font,size,value.substr(0,a));
                    float right=pen+(b==take?widthWord:measure(font,size,value.substr(0,b)));
                    Color fill=dark?(current?rgb(0x795624):rgb(0x514932)):
                                    (current?rgb(0xffca72):rgb(0xffedb8));
                    box({left-1,y+2,right-left+2,leading-4},fill,2);
                }
            }
            if(address && ui::IsMouseHoveringRect(pt(pen-gap,y),pt(pen+widthWord,y+leading)))overAddress=true;
            if(!address && !span.target.empty() && (mode==Markup::Interactive || mode==Markup::Contents)) {
                if(rows.empty() || rows.back().y!=y) rows.push_back({pen,y,widthWord,leading});
                else rows.back().w=pen+widthWord-rows.back().x;
                words.push_back({pen,y+offset,value.substr(0,take)});
            } else {
                Color ink=span.target.empty() || address?color:c.accent;
                text(pen,y+offset,font,size,ink,value.substr(0,take));
                if(gap)decorate(pen-gap,pen,y+offset,ink,style&priorStyle);
                decorate(pen,pen+widthWord,y+offset,ink,style);
            }
            priorStyle=style;
            pen+=widthWord;
            value.remove_prefix(take);
            if(!value.empty()) newline();
        }
    };
    // Keep the address itself selectable. Only the separate copy button is
    // interactive, and its reserved space never enters Find or copied prose.
    auto copyAddress=[&](const Span& span) {
        Rect r{pen,y,copyWidth,leading};
        pen+=copyWidth;
        if(y+leading<bar || y>height) {++serial;return;}
        size_t at=span.text.data()-reading.text.data();
        bool over=false;
        if(hit(r,&over,span.text==span.target?"Copy address":nullptr) && !selection.dragged) {
            copyFailed=false;
            ui::SetClipboardText(string(span.target).c_str());
            copiedAddress=at;
            copiedUntil=copyFailed?0:ui::GetTime()+1.2;
        }
        if(over && span.text!=span.target && ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding,pt(9,6));
            ui::SetTooltip("Copy address\n%s",fit(f.sans,17,span.target,480).c_str());
            ui::PopStyleVar();
        }
        bool copied=copiedAddress==at && ui::GetTime()<copiedUntil;
        if(copied)caretDelay=std::min(caretDelay,DWORD(100));
        if(!copied && (selection.dragged || (!over && !(overAddress && ui::IsWindowHovered()))))return;
        float mid=y+leading/2;
        if(over)box({pen-copyWidth,mid-11,copyWidth,22},c.active,4);
        if(copied)glyph(G::Check,pen-20,mid-9,18,c.accent);
        else {
            auto ink=over?c.accent:c.secondary;
            box({pen-17,mid-7,10,12},0,2,ink);
            box({pen-13,mid-4,10,12},over?c.active:c.paper,2,ink);
        }
    };
    auto drawLink=[&](const Span& span) {
        // Skip offscreen lookups and dashed lines on long lists. Reserve the
        // same hit IDs so scrolling doesn't change which link owns a click.
        if(rows.back().y+leading<bar || rows.front().y>height) {
            serial+=(int)rows.size();
            rows.clear();words.clear();
            return;
        }
        bool hovered=false;
        // Generated titles are literal, including brackets, # and ::. Use
        // the indexed page ID instead of parsing the title as a link.
        std::optional<size_t> wiki;
        if(mode==Markup::Contents)wiki=reading.scopes[readingRow->scope].wiki;
        string href=wiki?string(span.target):readingAddress(span.target);
        // Test every row before painting so the last row can light up the first.
        for(auto row:rows) {
            bool over;
            bool clicked=hit(row,&over);
            hovered|=over && !selection.dragged;
            if(wiki) {
                const auto& entry=reading.entries[readingRow->index];
                pageClick(clicked && !selection.dragged,linkTitles(*wiki)[entry.page].id,*wiki);
                continue;
            }
            bool middle=ui::IsItemClicked(ImGuiMouseButton_Middle);
            if((clicked && !selection.dragged) || middle) {
                next=[this,href,separate=middle || ui::GetIO().KeyCtrl]{openLink(href,separate);};
            }
        }
        if(hovered) {
            Rect bounds=rows.front();
            bounds.h=rows.back().y+rows.back().h-bounds.y;
            showLinkPreview(href,bounds,wiki);
        }
        auto state=wiki?LinkState::Found:linkState(href);
        bool missing=state!=LinkState::Found && state!=LinkState::Unavailable;
        Color ink=missing?c.danger:c.accent;
        for(auto row:rows) {
            if(hovered) box(row,c.active,2);
            if(wiki)continue;
            float underline=row.y+offset+size;
            if(missing) {
                for(float at=row.x;at<row.x+row.w;at+=7)
                    line(at,underline,std::min(at+4,row.x+row.w),underline,ink);
            } else line(row.x,underline,row.x+row.w,underline,ink);
            decorate(row.x,row.x+row.w,row.y+offset,ink,style&syntax::Strike);
        }
        for(auto& part:words) text(part.x,part.y,linkFont,size,ink,part.text);
        rows.clear();words.clear();
    };
    Span pendingCopy{Span::Text};
    auto render=[&](Span span,unsigned flags) {
        if(pendingCopy.kind==Span::WebLink) {
            // Keep closing punctuation next to an address or link label.
            if(span.kind==Span::Text) {
                auto tail=span.text.substr(0,span.text.find_first_not_of(".,;:!?)]}'\""));
                if(!tail.empty() && pen+measure(face,size,tail)+copyWidth<=x+w) {
                    word(tail,face,{Span::Text,tail});
                    span.text.remove_prefix(tail.size());
                }
            }
            copyAddress(pendingCopy);
            pendingCopy={Span::Text};
        }
        if(span.kind==Span::Break) {
            if(search.collecting) {
                search.visible+='\n';
                search.offsets.push_back(0);
            }
            if(collect)selection.content+='\n';
            if(!indexOnly)newline();
            return;
        }
        overAddress=false;
        style=flags;
        bool raised=style&syntax::Superscript;
        size=raised?baseSize*.7f:baseSize;
        offset=raised?0.f:(leading-size)*.5f-1;
        bool bold=(style&syntax::Bold) || face==f.bold;
        bool italic=(style&syntax::Italic) || face==f.italic;
        auto emphasis=italic?(bold?f.boldItalic:f.italic):bold?f.bold:face;
        linkFont=mode==Markup::Contents?face:italic?f.boldItalic:face==f.serif && !bold?face:f.bold;
        if(span.kind==Span::Note) {
            span.target={};
            if(readingRow) {
                size_t at=span.text.data()-reading.text.data();
                auto it=reading.markers.find(at);
                if(it!=reading.markers.end()) {
                    if(indexOnly)return;
                    auto& mark=it->second;
                    auto& note=reading.notes[mark.note];
                    bool citation=note.key.front()=='@';
                    float fs=citation?15.f:14.f;
                    auto label=fit(f.bold,fs,mark.label,w-12);
                    float width=measure(f.bold,fs,label)+9;
                    if(pen>x && pen+space+width>x+w)newline();
                    pen+=space;space=0;
                    Rect r{pen,y+(citation?(leading-22)*.5f:0),width,22};
                    if(collect)selection.add(r,f.bold,fs,mark.label);
                    if(reading.jump==at) {scrollToText(y);reading.jump=string::npos;}
                    bool over=false;
                    if(mode==Markup::Interactive && hit(r,&over,note.preview.c_str()) && !selection.dragged)
                        next=[this,index=mark.note,at]{
                            auto& target=reading.notes.at(index);
                            target.last=at;reading.jump=target.destination;
                        };
                    box(r,note.missing?c.removed:over?c.active:c.tint,5);
                    text(pen+4,r.y+3,f.bold,fs,note.missing?c.danger:c.accent,label);
                    pen+=width+1;
                    return;
                }
            }
        }
        bool link=!span.target.empty() && span.kind!=Span::WebLink;
        auto s=span.text;
        for(size_t i=0;i<s.size();) {
            if(s[i]=='\n') {
                if(collect)selection.content+='\n';
                newline();++i;continue;
            }
            if(s[i]==' ' || s[i]=='\t') {
                if(collect && (!space || mode==Markup::Plain || span.kind==Span::Code))selection.content+=s[i];
                space=measure(link?linkFont:face,size," ")*(s[i]=='\t'?4.f:1.f);
                ++i;continue;
            }
            auto stop=s.find_first_of(" \t\n",i+1);
            if(stop==s.npos) stop=s.size();
            auto font=span.kind==Span::Code?f.mono:link?linkFont:emphasis;
            word(s.substr(i,stop-i),font,span);
            i=stop;
        }
        if(span.kind==Span::WebLink && !indexOnly)pendingCopy=span;
        else if(!rows.empty())drawLink(span);
    };
    if(mode==Markup::Plain)render({Span::Text,input},0);
    else if(mode==Markup::Contents)render({Span::PageLink,input,input},0);
    else syntax::formatted(input,render);
    if(pendingCopy.kind==Span::WebLink)copyAddress(pendingCopy);
    if(!indexOnly && (view==View::Read || view==View::Edit || view==View::Revision) &&
       ui::GetMouseCursor()==ImGuiMouseCursor_Arrow && ui::IsWindowHovered() &&
       ui::IsMouseHoveringRect(pt(x,top),pt(x+w,y+leading)))ui::SetMouseCursor(ImGuiMouseCursor_TextInput);
    return y+leading;
}

#include "table.inl"

float App::markup(float x,float y,float w,const Page& page,bool links) {
    if(links)prepareFolds(page);
    prepareReading(page,links);
    string_view body=reading.text;
    float start=y;
    auto& search=articleFind;
    if(links && search.open) {
        search.origin=body.data();
        search.scan=0;
        search.collecting=body!=search.body;
        if(search.collecting) {
            search.body=body;
            search.visible.clear();search.offsets.clear();search.matches.clear();
        }
    }
    bool blank=false;
    const FoldState::Section* destination=nullptr;
    if(links && view==View::Read && !tabs.empty()) {
        const auto& section=tabs[currentTab].section;
        if(!section.empty())for(auto& h:folds.sections)if(h.name==section) {
            destination=&h;
            if(!pendingSection.empty())folds.reveal(h.start);
            break;
        }
        if(pendingReference)folds.reveal(referenceOffset);
    }
    if(links && search.open && search.jump && !search.matches.empty()) {
        auto at=search.matches[search.index].first;
        folds.reveal(reading.sourceAt(at));
        reading.revealEntry(at);
    }
    if(links && reading.jump!=string::npos)folds.reveal(reading.sourceAt(reading.jump));
    auto mode=links?Markup::Interactive:Markup::ReadOnly;
    size_t heading=0;
    bool skip=false;
    const float originX=x,fullWidth=w;
    vector<float> embedTops;
    for(size_t row=0;row<reading.rows.size();++row) {
        auto& lines=reading.rows[row];
        readingRow=&lines;
        auto s=body.substr(lines.start,lines.length);
        int depth=reading.scopes[lines.scope].depth;
        x=originX+depth*19;w=fullWidth-depth*22;
        FoldState::Section* section=nullptr;
        if(links && lines.heading && !depth) {
            section=&folds.sections[heading++];
            auto parent=section->parent;
            section->hidden=parent!=string::npos && (folds.sections[parent].hidden || folds.sections[parent].collapsed);
            section->toggle=section->label={};
            skip=section->hidden;
        }
        if(!depth && lines.kind==Reading::Notes)skip=false;
        if(skip && !search.collecting)continue;
        if(lines.kind==Reading::Contents || lines.kind==Reading::ContentsHeading || lines.kind==Reading::Notice) {
            auto entry=lines.kind==Reading::Contents?&reading.entries[lines.index]:nullptr;
            if(entry && entry->parent!=string::npos) {
                const auto& parent=reading.entries[entry->parent];
                entry->hidden=parent.hidden || !parent.open;
            }
            bool hidden=skip || (entry && entry->hidden);
            if(hidden && !search.collecting)continue;
            if(!hidden && blank && y>start) {
                y+=14;
                if(selection.collecting)selection.content+='\n';
            }
            if(!hidden)blank=false;
            float bottom;
            if(entry) {
                float inset=std::min(entry->level*23.f,std::max(0.f,w-130));
                x+=inset;w-=inset;
                if(!hidden) {
                    bool over=false;
                    if(entry->branch && hit({x,y,32,34},&over,entry->open?"Collapse":"Expand") && !selection.dragged)
                        entry->open=!entry->open;
                    if(over)box({x+2,y+3,28,28},c.hover,6);
                    auto icon=entry->branch?(entry->open?G::ChevronDown:G::ChevronRight):G::BookOpen;
                    glyph(icon,x+7,y+8,18,over?c.accent:c.secondary);
                }
                bottom=paragraphs(x+35,y,w-35,s,f.sans,19,34,c.accent,Markup::Contents,hidden,
                                  {},'\n',std::min<size_t>(entry->level,32));
            } else if(lines.kind==Reading::ContentsHeading) {
                if(!hidden && y>start)y+=10;
                float size=depth?26.f:35.f;
                bottom=paragraphs(x,y,w,s,f.serif,size,size+9,c.ink,Markup::Plain,hidden)+4;
            } else bottom=paragraphs(x,y,w,s,f.sans,17,32,c.muted,Markup::Plain,hidden);
            if(!hidden)y=bottom;
            continue;
        }
        if(lines.kind==Reading::Embed) {
            if(skip)continue;
            y+=10;
            auto address=readingAddress(s);
            bool warning=!lines.problem.empty() && lines.problem!="Saved embed" && lines.problem!="Empty";
            bool over=false;
            Rect header{x,y,w,37};
            if(links) {
                bool clicked=hit(header,&over,address.c_str());
                bool middle=ui::IsItemClicked(ImGuiMouseButton_Middle);
                if((clicked && !selection.dragged) || middle)
                    next=[this,address,separate=middle || ui::GetIO().KeyCtrl]{openLink(address,separate);};
            }
            box(header,warning?c.removed:over?c.active:c.tint,6);
            auto ink=warning?c.danger:c.accent;
            glyph(G::Files,x+11,y+10,17,ink);
            const auto& status=lines.problem;
            auto sw=std::min(w*.49f,measure(f.sans,15,status));
            text(x+38,y+9,f.bold,16,ink,s,w-sw-86);
            if(sw)text(x+w-sw-39,y+10,f.sans,15,ink,status,sw);
            if(links)glyph(G::ArrowUpRight,x+w-27,y+10,16,ink);
            if(!depth && view==View::Read && referenceOffset==lines.source) {
                box({x-9,y+3,4,30},c.accent,2);
                if(pendingReference) {scrollToText(y);pendingReference=false;}
            }
            y+=37;
            if(lines.problem.empty()) {embedTops.push_back(y);y+=7;}
            blank=false;
            continue;
        }
        if(lines.kind==Reading::End) {
            if(!skip) {
                line(x+4,embedTops.back(),x+4,y+4,c.line,2);
                embedTops.pop_back();
                blank=false;y+=14;
            }
            continue;
        }
        if(lines.kind==Reading::Notes) {
            if(!skip) {
                y+=22;line(x,y,x+w,y,c.line);
                text(x,y+16,f.serif,depth?22:26,c.ink,"Notes and sources",w);
                y+=57;blank=false;
            }
            continue;
        }
        if(lines.kind==Reading::Definition) {
            if(skip) {
                if(!s.empty())paragraphs(x,y,w,s,f.sans,17,25,c.text,Markup::ReadOnly,true);
                continue;
            }
            auto& note=reading.notes[lines.index];
            if(reading.jump==lines.start) {scrollToText(y-42);reading.jump=string::npos;}
            if(!lines.problem.empty()) {
                text(x+5,y+2,f.bold,15,c.danger,lines.problem,w-10);y+=26;
            }
            float indent=0;
            if(note.number) {
                auto label="["+std::to_string(note.number)+"]";
                indent=measure(f.bold,16,label)+38;
                bool over=false;
                Rect r{x,y,indent-7,26};
                if(links && hit(r,&over,"Return to reference") && !selection.dragged)
                    next=[this,at=note.last]{reading.jump=at;};
                if(over)box(r,c.active,5);
                if(links)glyph(G::ArrowLeft,x+2,y+6,14,c.accent);
                text(x+20,y+4,f.bold,16,c.accent,label);
                if(selection.collecting)selection.content+="\n"+label;
            }
            if(!s.empty())y=paragraphs(x+indent,y,w-indent,s,f.sans,17,26,c.secondary,mode);
            else if(note.number)y+=26;
            y+=10;
            continue;
        }
        if(lines.kind==Reading::QuoteStart) {
            auto draw=ui::GetWindowDrawList();
            if(!skip && blank && y>start) {
                y+=14;
                if(selection.collecting)selection.content+='\n';
            }
            if(!skip)blank=false;
            float top=y+6;
            if(!skip) {
                draw->ChannelsSplit(2);
                draw->ChannelsSetCurrent(1);
                y=top+14;
            }
            // Keep attributions in source order for selection, Find and
            // jumping back to the editor. The markers themselves are hidden.
            for(;;) {
                const auto& part=reading.rows[row];
                readingRow=&part;
                auto value=body.substr(part.start,part.length);
                bool credit=part.kind!=Reading::QuoteText;
                if(!credit || !value.empty()) {
                    bool closing=part.kind==Reading::QuoteEnd;
                    if(credit && !skip) {
                        if(closing)y+=7;
                        line(x+26,y+13,x+41,y+13,c.muted);
                    }
                    auto face=credit?f.sans:part.code?f.mono:f.italic;
                    float inset=credit?50:26;
                    float bottom=paragraphs(x+inset,y,std::max(1.f,w-inset-22),value,face,
                        credit?17:part.code?17:23,credit?26:34,credit?c.secondary:c.quote,
                        part.code?Markup::Plain:mode,skip);
                    if(!skip)y=bottom+(credit && !closing?7:0);
                }
                if(part.kind==Reading::QuoteEnd || row+1==reading.rows.size())break;
                ++row;
            }
            if(!skip) {
                y+=14;
                draw->ChannelsSetCurrent(0);
                box({x,top,w,y-top},c.tint,7);
                box({x,top,3,y-top},rgb(0x71947b));
                draw->ChannelsMerge();
                y+=6;
            }
            continue;
        }
        bool ordinary=!lines.code && !lines.heading && !lines.hard;
        if(ordinary && syntax::isTableRow(s)) {
            if(!skip && blank && y>start) {
                y+=14;
                if(selection.collecting)selection.content+='\n';
            }
            if(!skip)blank=false;
            y=table(x,y,w,row,mode,skip);
            continue;
        }
        bool quote=ordinary && s.starts_with('>');
        auto digits=s.find_first_not_of("0123456789");
        bool number=ordinary && digits>=1 && digits<=6 && s.substr(digits,2)==". ";
        auto bullet=ordinary?syntax::bulletDepth(s):0;
        bool separator=ordinary && (s=="---" || s=="***");
        auto content=quote?syntax::strip(s.substr(1)):number?s.substr(digits+2):bullet?s.substr(bullet+1):s;
        if(skip) {
            // Ctrl+F builds its visible-text index only once per body. Feed
            // it folded words using the same tokenizer, without laying them out.
            if(!separator && !s.empty())paragraphs(x,y,w,content,f.sans,21,31,c.text,
                lines.code?Markup::Plain:Markup::ReadOnly,true);
            continue;
        }
        if(lines.code) {
            box({x,y,w,26},c.side,1);
            y=paragraphs(x+12,y,w-24,s,f.mono,17,26,c.text);
            continue;
        }
        if(s.empty() && !lines.hard) {blank=true;continue;}
        if(blank && y>start) {
            y+=14;
            if(selection.collecting)selection.content+='\n';
        }
        blank=false;
        if(lines.heading) {
            if(y>start) y+=10;
            static constexpr float sizes[]={35,30,25,23,21,19};
            float size=depth?std::min(26.f,sizes[lines.heading-1]):sizes[lines.heading-1];
            if(section && section==destination) {
                box({x-6,y+4,3,size+2},c.accent,2);
                if(!pendingSection.empty()) {
                    scrollToText(y);
                    pendingSection.clear();
                }
            }
            float bottom=paragraphs(x,y,w,s,f.serif,size,size+9,c.ink,mode);
            if(section) {
                foldControl(*section,x,y,w,bottom-y,size+9);
                skip=section->collapsed;
            }
            y=bottom+4;
            continue;
        }
        if(separator) {line(x,y+8,x+w,y+8,c.line);y+=18;continue;}
        if(quote) {
            auto* list=ui::GetWindowDrawList();list->ChannelsSplit(2);list->ChannelsSetCurrent(1);
            y+=6;
            float bottom=paragraphs(x+26,y+14,w-48,content,f.italic,23,34,c.quote,mode)+14;
            list->ChannelsSetCurrent(0);
            box({x,y,w,bottom-y},c.tint,7);
            box({x,y,3,bottom-y},rgb(0x71947b));
            list->ChannelsMerge();y=bottom+6;
            continue;
        }
        if(bullet || number) {
            const size_t indent=bullet?bullet-1:0;
            float inset=std::min(float(indent)*26,std::max(0.f,w-105));
            x+=inset;w-=inset;
            if(number) text(x+3,y+4,f.bold,20,c.accent,s.substr(0,digits+1));
            else if(indent%3==1)ui::GetWindowDrawList()->AddCircle(pt(x+10,y+15),3.4f*scale,c.accent,16,1.5f*scale);
            else if(indent%3==2)box({x+7,y+12,6,6},c.accent,1);
            else dot(x+10,y+15,3,c.accent);
            y=paragraphs(x+31,y,w-31,content,f.sans,21,31,c.text,mode,false,
                         number?s.substr(0,digits+1):string_view("•"),'\n',indent)+6;
        } else y=paragraphs(x,y,w,s,f.sans,21,31,c.text,mode);
    }
    readingRow=nullptr;
    if(search.collecting) {
        search.search();
        search.collecting=false;
        caretDelay=std::min(caretDelay,DWORD(1));
    }
    search.origin=nullptr;
    // A source offset may refer to markup with no rendered glyph. A jump
    // gets one layout pass, so a later click can always close the section.
    if(links && view==View::Read)pendingReference=false;
    return y;
}
float App::article(float x,float y,float w,const Page& p,bool links) {
    if(p.deleted) {
        box({x,y,w,39},c.removed,7);
        text(x+15,y+10,f.sans,17,c.danger,"This page is in the trash."); y+=58;
    }
    if(p.cover) {
        float h=std::clamp(w/4.64f,126.f,202.f);
        auto list=ui::GetWindowDrawList();
        float region=std::min(1.f,3*h/w),v=(1-region)*.48f;
        list->AddImageRounded(cover,pt(x,y),pt(x+w,y+h),{0,v},{1,v+region},0xffffffff,11*scale);
        y+=h+23;
    }
    float titleSize=std::clamp(w*.062f,38.f,54.f);
    y=paragraphs(x,y,w,p.title,f.serif,titleSize,titleSize+8,c.ink)+14;
    float pen=chips(p,x,y,w,links?ChipMode::Browse:ChipMode::ReadOnly);
    string updated="Updated "+dateLabel(p.updated);
    if(pen+measure(f.sans,16,updated)+52>x+w) {pen=x;y+=34;}
    if(pen>x) {line(pen+7,y+5,pen+7,y+23,c.line);pen+=23;}
    glyph(G::Clock3,pen,y+6,16,c.muted);
    text(pen+23,y+5,f.sans,16,c.muted,updated);
    if(links && hit({pen,y,measure(f.sans,16,updated)+25,27},nullptr,"View page history"))
        next=[this,target=p.id]{go(View::History,target);};
    if(links && !p.deleted) {
        auto i=byId.at(p.id);
        if(!searchInfo[i])searchInfo[i].emplace(p);
        auto count=searchInfo[i]->words;
        auto label=std::to_string(count)+(count==1?" word":" words");
        float sw=measure(f.sans,16,label);
        float start=pen+measure(f.sans,16,updated)+64;
        if(start+sw+27<x+w) {
            bool over;
            if(hit({start,y,sw+26,27},&over,"Article statistics"))next=[this]{go(View::Statistics,id);};
            glyph(G::ListOrdered,start,y+6,16,over?c.accent:c.muted);
            text(start+23,y+5,f.sans,16,over?c.accent:c.muted,label);
        }
    }
    y+=51;line(x,y,x+w,y,c.line);y+=23;
    if(p.body.empty()) {text(x,y,f.sans,20,c.muted,"This page is empty.");y+=32;}
    else {
        if(selection.collecting && !selection.content.empty())selection.content+='\n';
        y=markup(x,y,w,p,links);
    }
    if(links && !p.deleted) {
        auto references=[&](const vector<Backlink>& rows) {
            const auto draw=ui::GetWindowDrawList();
            const float inner=w-40;
            for(const auto& source:rows) {
                string_view context=source.context;
                const char* wrap=f.sans->CalcWordWrapPosition(faceSize(f.sans,16),context.data(),
                    context.data()+context.size(),inner*scale);
                size_t split=wrap-context.data();
                float h=split<context.size()?81.f:60.f;
                if(y+h<draw->GetClipRectMin().y/scale || y>draw->GetClipRectMax().y/scale) {
                    ++serial; // Keep hit IDs stable while scrolling.
                    y+=h;continue;
                }
                bool over;
                Rect row{x,y,w,h-3};
                pageClick(hit(row,&over),source.page,source.wiki,source.offset);
                if(over) {
                    box(row,c.hover,6);
                    showLinkPreview(source.title,row,source.wiki);
                }
                auto label=source.wiki==currentWiki?source.title:subwikis[source.wiki].name+"  /  "+source.title;
                glyph(G::FileText,x+4,y+7,17,c.accent);
                text(x+29,y+5,f.sans,18,c.accent,label,inner);
                text(x+29,y+30,f.sans,16,c.secondary,context.substr(0,split),inner);
                if(split<context.size())
                    text(x+29,y+51,f.sans,16,c.secondary,syntax::strip(context.substr(split)),inner);
                y+=h;
            }
        };
        y+=36;line(x,y,x+w,y,c.line);y+=21;
        const auto& sources=linkedFrom[byId.at(p.id)];
        if(!sources.empty()) {
            glyph(G::Link2,x,y,19,c.muted);
            text(x+29,y-1,f.bold,18,c.secondary,"Linked from  ·  "+std::to_string(sources.size()));y+=30;
            references(sources);
            y+=14;
        }
        if(mentionsPage!=p.id && y<height && y+36>bar) {
            mentionsOpen=false;
            findMentions(p);
        }
        bool open=mentionsOpen && mentionsPage==p.id,hovered;
        Rect toggle{x,y,w,36};
        if(hit(toggle,&hovered,"Find mentions of this title and its aliases in this subwiki")) {
            open=!open;
            if(open && mentionsPage!=p.id) findMentions(p);
            mentionsOpen=open;
        }
        if(hovered) box(toggle,c.hover,6);
        glyph(open?G::ChevronDown:G::ChevronRight,x+1,y+9,18,c.muted);
        string label="Unlinked mentions";
        if(mentionsPage==p.id) label+="  ·  "+std::to_string(mentions.size());
        text(x+29,y+7,f.bold,18,c.secondary,label,w-35);
        y+=44;
        if(open) {
            if(mentions.empty()) {
                text(x+29,y,f.sans,16,c.muted,"No unlinked mentions in this subwiki.",w-35);
                y+=28;
            } else references(mentions);
        }
    }
    return y;
}
} // namespace wiki
