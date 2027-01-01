#pragma once
#include "markup.h"
#include <set>

namespace wiki::syntax {
// Use the title and alias index from *before* the rename. A title containing
// '#' wins over a section with the same spelling, as in App::linkTarget.
struct Rename {
    string oldName,newTitle,targetWikiName;
    std::set<string> wikis;
    // A title takes priority over any alias. For competing aliases the first
    // page in modification order wins, just as in App::reload.
    std::map<string,bool> names;

    Rename(const Page& prior,const Page& next,const vector<Page>& pages,const vector<Subwiki>& subwikis)
        :oldName(key(prior.title)),newTitle(next.title) {
        for(const auto& w:subwikis) {
            wikis.insert(key(w.name));
            if(w.id==prior.subwikiId)targetWikiName=w.name;
        }
        for(const auto& p:pages)if(!p.deleted)names.emplace(key(p.title),p.id==prior.id);
        for(const auto& p:pages)if(!p.deleted)
            for(const auto& alias:p.aliases)names.emplace(key(alias),p.id==prior.id);
    }
    bool links(string& body,bool local) const;
};

inline bool Rename::links(string& body,bool local) const {
    const bool retag=local && body.find("<<toc")!=string::npos && oldName!=key(contentsTag);
    const bool relink=(local || body.find("::")!=string::npos) &&
        (body.find('[')!=string::npos || body.find("{{")!=string::npos) && newTitle.find_first_of("[]|")==string::npos;
    if((!retag && !relink) || oldName.empty() || newTitle.empty() ||
       newTitle.find_first_of("\r\n")!=string::npos) return false;
    const auto newName=key(newTitle),wikiName=key(targetWikiName);
    auto prefix=[](string_view address) {
        auto pos=address.find("::");
        if(pos==address.npos || address.starts_with('#') || strip(address.substr(pos+2)).empty())
            return string_view{};
        return strip(address.substr(0,pos));
    };
    auto pagePart=[&](string_view title,bool after) {
        return splitSection(title,[&](string_view name) {
            auto k=key(name);
            return (after && k==newName) || names.contains(k);
        }).first;
    };

    // All spans point into the original buffer. Copy untouched ranges verbatim,
    // including brackets, whitespace, line endings and surrounding formatting.
    string updated;
    size_t consumed=0;
    auto replace=[&](string_view source,string_view replacement) {
        if(source==replacement) return;
        size_t start=source.data()-body.data();
        updated.append(body,consumed,start-consumed);
        updated+=replacement;
        consumed=start+source.size();
    };
    Lines lines{body};
    while(lines.next()) {
        if(retag && lines.toc) {
            auto renameTag=[&](const auto& part) {
                if(!part.tag.empty() && key(part.tag)==oldName)
                    replace(part.argument,tocArgument(newTitle,part.argument.starts_with('"')));
            };
            for(const auto& group:lines.toc->groups) {
                renameTag(group);
                for(const auto& filter:group.filters)renameTag(filter);
            }
        }
        if(lines.code || !relink) continue;
        while(!lines.text.empty()) {
            bool single=lines.text.starts_with('[') && !lines.text.starts_with("[[");
            auto part=nextSpan(lines.text,lines.embed);
            if(part.kind!=Span::PageLink) continue;
            if(!lines.embed.empty() && newTitle.find_first_of("{}")!=string::npos)continue;
            auto target=part.target;
            auto wiki=prefix(target);
            bool qualified=!wiki.empty() && key(wiki)==wikiName;
            if(qualified) target=strip(target.substr(target.find("::")+2));
            else if(!local || (!wiki.empty() && wikis.contains(key(wiki)))) continue;

            auto title=pagePart(target,false);
            auto match=names.find(key(title));
            if(title.empty() || match==names.end() || !match->second) continue;
            auto suffix=target.substr(title.size());
            string address(newTitle);
            address+=suffix;
            // Keep the working alias if a literal title would capture this
            // section on the new page (e.g. another page named New#Intro).
            if(!suffix.empty() && key(pagePart(address,true))!=newName) continue;
            auto name=prefix(address);
            bool qualify=!qualified && (web(address) ||
                (!name.empty() && wikis.contains(key(name))));
            if(qualify && (wikiName.empty() || targetWikiName.starts_with('#') || web(targetWikiName) ||
                targetWikiName.find("::")!=string::npos || targetWikiName.find_first_of("[]|\r\n")!=string::npos))
                continue;
            bool labelled=part.text.data()!=part.target.data();
            // A single-bracket link must not turn into a note marker.
            // Retain its working title alias in this unusual rename.
            if(single && !qualified && !labelled && (newTitle.starts_with('^') || newTitle.starts_with('@')))continue;
            if(labelled && key(part.text)==match->first) replace(part.text,newTitle);
            if(qualify) {
                // An unqualified name like Books::Index would otherwise start
                // pointing to a different wiki, or a URL would open the web.
                string replacement=labelled || !lines.embed.empty()?string{}:address+"|";
                replacement+=string(targetWikiName)+"::"+string(newTitle);
                replace(title,replacement);
            } else replace(title,newTitle);
        }
    }
    if(!consumed) return false;
    updated.append(body,consumed);
    body.swap(updated);
    return true;
}
} // namespace wiki::syntax
