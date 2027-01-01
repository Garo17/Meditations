#pragma once
#include "wiki.h"
#include <stop_token>
#include <atomic>

namespace wiki::maintenance {
enum class Check {Pages,Passages,Orphans,Links,Tags,Empty,Conflicts,Unfinished,Count};
// Page indexes and source byte offsets are tied to one immutable page snapshot.
// Only the stable finding key is persisted when the reader ignores a finding.
struct Finding {
    Check kind;
    size_t first;
    size_t second=string::npos;
    string reason,detail,other;
    size_t offset=string::npos,otherOffset=string::npos;
    string evidence,key;
};
struct Link {
    size_t source,offset;
    string address;
};
struct Results {
    vector<Finding> rows;
    vector<Link> links;
};
struct Review {
    int category=-1;
    bool ignored=false;
    string filter;
    int page=0;
    string expanded;
};
void duplicates(const vector<Page>& pages,vector<Finding>& out,std::stop_token stop);
void warnings(const vector<Page>& pages,vector<Finding>& out,std::stop_token stop);
Results scan(const vector<Page>& pages,const vector<bool>& connected,std::atomic<int>& phase,std::stop_token stop);
} // namespace wiki::maintenance
