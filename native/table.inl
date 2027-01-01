// Included by reader.cpp. Keep cells in source order for Ctrl+F, links,
// endnotes and selection. Each row grows to fit its tallest wrapped cell.
float App::table(float x,float y,float w,size_t& row,Markup mode,bool indexOnly) {
    const auto first=row;
    const auto scope=reading.rows[first].scope;
    vector<syntax::TableRow> rows;
    size_t columns=0;
    for(size_t i=first;i<reading.rows.size();++i) {
        auto& r=reading.rows[i];
        if(r.kind!=Reading::Body || r.code || r.hard || r.heading || r.scope!=scope)break;
        auto cells=syntax::tableRow(string_view(reading.text).substr(r.start,r.length));
        if(cells.cells.empty())break;
        columns=std::max(columns,cells.cells.size());
        rows.push_back(std::move(cells));
    }
    if(rows.empty())return y;
    row+=rows.size()-1;
    if(rows.size()>1 && rows[1].divider && rows[1].cells.size()==rows[0].cells.size())
        for(auto& cell:rows[0].cells)cell.header=true;

    // Prefer natural widths for short columns, and share the remaining
    // space between longer ones. Very wide rows wrap in groups on narrow panes.
    const size_t across=std::min(columns,size_t(std::max(1.f,w/48)));
    const float average=w/across;
    const float fontSize=average<85?15:18,leading=fontSize+7;
    const float pad=average<85?5:10;
    vector<float> widths(across,0);
    if(!indexOnly) {
        for(auto& r:rows)if(!r.divider) {
            for(size_t j=0;j<r.cells.size();++j) {
                auto& cell=r.cells[j];
                float natural=0,partWidth=0;
                syntax::formatted(cell.text,[&](syntax::Span part,unsigned style){
                    if(part.kind==syntax::Span::Break) {partWidth=0;return;}
                    auto font=cell.header || style&syntax::Bold || !part.target.empty()?f.bold:f.sans;
                    partWidth+=measure(font,fontSize,part.text)+(part.kind==syntax::Span::WebLink?23:0);
                    natural=std::max(natural,partWidth);
                });
                auto& width=widths[j%across];
                width=std::max(width,std::min(natural+2*pad,380.f));
            }
        }
        float base=std::min(average*.8f,64.f),extra=0;
        for(auto& width:widths) {width=std::max(0.f,width-base);extra+=width;}
        float room=w-base*across;
        for(auto& width:widths)
            width=base+(extra<=room?width+(room-extra)/across:width*room/extra);
        y+=5;
    }

    auto draw=ui::GetWindowDrawList();
    if(!indexOnly)draw->ChannelsSplit(2);
    for(size_t i=0;i<rows.size();++i) {
        auto& r=rows[i];
        if(r.divider && i==1 && r.cells.size()==rows[0].cells.size())continue;
        readingRow=&reading.rows[first+i];
        for(size_t start=0;start<r.cells.size();start+=across) {
            size_t end=std::min(start+across,r.cells.size());
            float left=x,bottom=y;
            if(!indexOnly)draw->ChannelsSetCurrent(1);
            for(size_t j=start;j<end;++j) {
                auto& cell=r.cells[j];
                auto width=widths[j-start];
                auto next=paragraphs(left+pad,y+6,std::max(1.f,width-2*pad),cell.text,
                    cell.header?f.bold:f.sans,fontSize,leading,cell.header?c.accent:c.text,
                    mode,indexOnly,{},j?'\t':'\n');
                bottom=std::max(bottom,next+6);
                left+=width;
            }
            if(indexOnly)continue;
            draw->ChannelsSetCurrent(0);
            left=x;
            for(size_t j=start;j<end;++j) {
                float width=widths[j-start];
                box({left,y,width,bottom-y},r.cells[j].header?c.tint:i%2?c.surface:c.paper,0,c.line);
                left+=width;
            }
            y=bottom;
        }
    }
    if(indexOnly)return y;
    draw->ChannelsMerge();
    return y+8;
}
