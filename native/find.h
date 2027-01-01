#pragma once
#include "wiki.h"

namespace wiki {
struct App;
struct ArticleFind {
    bool open=false,focus=false,jump=false;
    string term;
    size_t index=0;
    using Range=std::pair<size_t,size_t>;
    vector<Range> matches;
    std::optional<Range> selection;
    struct {float x,y,w,h;} box{};

    // Build a searchable projection from the words the reader actually lays
    // out. Byte positions stay tied to the source, even across hidden markup.
    string body,visible;
    vector<uint32_t> offsets;
    bool collecting=false;
    const char* origin=nullptr; // set only while rendering the article body
    size_t scan=0;
    void collect(string_view word,bool spaced);
    void search();
    void move(bool back);
    void close(App& app);
};
} // namespace wiki
