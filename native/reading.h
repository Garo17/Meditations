#pragma once
#include "wiki.h"
#include <unordered_map>

namespace wiki {
// Text offsets always increase in reading order, including embedded text
// and endnotes. Each row maps back to the editable line that owns it.
struct Reading {
    enum Kind {Body,Embed,End,Notes,Definition,Contents,ContentsHeading,Notice,
               QuoteStart,QuoteText,QuoteEnd};
    struct Scope {size_t wiki; string title; int depth;};
    struct Row {
        size_t start,length,source,scope;
        Kind kind;
        int heading=0;
        bool code=false,hard=false;
        size_t index=0; // Definition or contents entry.
        string problem;
        bool generated() const {return scope || kind==Contents || kind==ContentsHeading || kind==Notice;}
    };
    struct Entry {
        size_t page,parent,level;
        bool open=false,branch=false,hidden=false;
    };
    struct Note {
        string key,preview;
        size_t number=0,destination=0,last=string::npos;
        bool missing=false;
    };
    struct Marker {size_t note;string label;};
    string id,source,text;
    bool live=false;
    vector<Scope> scopes;
    vector<Row> rows;
    vector<Entry> entries;
    vector<Note> notes;
    std::unordered_map<size_t,Marker> markers;
    size_t jump=string::npos;
    Row& append(string_view body,size_t raw,size_t scope,Kind kind);
    const Row* rowAt(size_t offset) const;
    size_t sourceAt(size_t offset,bool* embedded=nullptr) const;
    void revealEntry(size_t offset);
};
}
