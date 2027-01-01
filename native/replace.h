#pragma once
#include "wiki.h"
#include <set>

namespace wiki {
struct ReplaceQuery {
    string find,with;
    bool matchCase=false,allWikis=false,onlyResults=false;
    bool operator==(const ReplaceQuery&) const = default;
};
struct ReplaceRow {
    struct Hit {size_t before,length,after;};
    BodyReplacement edit;
    string wikiName,title;
    vector<Hit> hits;
    size_t current=0;
    bool selected=true;
};
struct ReplaceState : ReplaceQuery {
    std::set<std::pair<string,string>> results;
    vector<ReplaceRow> rows;
    std::optional<ReplaceQuery> previewed;
    Strings skipped;
    string summary;
    size_t page=0;
    bool focus=true;
    void clearPreview();
    void preview(Database& db,const vector<Subwiki>& wikis);
    void apply(Database& db);
};
} // namespace wiki
