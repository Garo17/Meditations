#pragma once
#include "wiki.h"
#include <thread>
#include <set>
#include <unordered_map>

namespace wiki {
struct ArticleStats {
    struct Month {
        int64_t versions=0,words=0,pages=0;
    };
    struct Series {
        int64_t words=0,versions=0;
        std::set<string> days;
        std::map<int,Month> months;
        void record(const string& day,int64_t change,int pages);
        void accumulate();
    };
    struct Entry {
        size_t index,incoming;
        string title;
        Series history;
    };
    struct Report {
        Series all;
        std::unordered_map<string,Entry> articles;
        vector<string> order;
        int sorted=-1;
    };
    std::optional<Report> report;
    string error;
    std::future<Report> result;
    std::jthread worker;
};
}
