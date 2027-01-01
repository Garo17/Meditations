#pragma once
#include "wiki.h"
#include <stop_token>

namespace wiki::meaning {
struct Match {
    size_t page; // Index in the input, even if other pages were skipped.
    float score;
    string reason;
};

// The index owns its vectors and vocabulary. It does not retain Page pointers.
class Index {
    struct Model;
    std::shared_ptr<const Model> model;
public:
    void build(const vector<const Page*>& pages,std::stop_token stop={});
    vector<Match> search(string_view query,size_t seed=string::npos,std::stop_token stop={}) const;
};
}
