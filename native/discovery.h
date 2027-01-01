#pragma once
#include "wiki.h"
#include <future>
#include <set>
#include <thread>

namespace wiki {
namespace meaning {class Index;}
std::optional<double> fieldNumber(string_view s);
string pageSearchText(const Page& page);
struct SearchSpec {
    string text,seed,createdFrom,createdTo,modifiedFrom,modifiedTo,minWords,maxWords,missing;
    bool all=false,semantic=false,filters=false;
    int sort=0;
    bool operator==(const SearchSpec&) const=default;
};
struct SavedSearch {string name;SearchSpec spec;};

struct SearchInfo {
    string created,modified;
    size_t words=0;
    explicit SearchInfo(const Page& p);
};
// Parsed once per query. Both the sidebar and Discover use the same field
// operators, quoting rules and filters.
struct SearchQuery {
    struct Condition {string name,op,value;};
    struct FieldFilter {
        struct Bound {string op;std::optional<double> limit;};
        Strings values;
        vector<Bound> bounds;
        bool matches(string_view stored) const;
    };
    std::map<string,FieldFilter> fields;
    vector<Condition> ranges;
    Strings terms,missing;
    string problem;
    SearchQuery(const SearchSpec& spec,const std::set<string>& columns);
    bool matches(const Page& p,const SearchInfo* info=nullptr) const;
};

struct SearchCatalog {
    struct Item {
        size_t wiki;
        Page page;
        string title,text;
        std::optional<SearchInfo> info;
    };
    vector<Item> items;
    std::set<string> fields;
    Strings unavailable;
    std::shared_ptr<meaning::Index> meaning;
    bool all=false;
};
struct Discovery {
    struct Result {size_t item;string reason;std::optional<string> excerpt;};
    vector<Result> rows;
    vector<SavedSearch> saved;
    string saveName,problem,error;
    bool focus=false,focusName=false,preparing=false;
    std::optional<SearchSpec> applied;
    std::shared_ptr<SearchCatalog> catalog;
    std::future<void> prepared;
    std::jthread worker;
};
} // namespace wiki
