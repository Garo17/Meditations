#include "meaning.h"
#include "markup.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace wiki::meaning {
namespace {
// Small English concept groups give even a new or very short wiki a way
// to match related vocabulary. Keep the word itself as a separate feature
// so an exact match carries more evidence than sharing a topic.
constexpr string_view topics[]={
    "vehicles car auto automobile motorcar vehicle sedan truck lorry automotive engine driving motorist",
    "repair repairs fix fixing fixed maintenance mend restore servicing mechanic",
    "travel trip journey voyage expedition travelling traveling tourism vacation holiday",
    "walking walk stroll wander hike hiking hiker trekking trek footpath trail ramble backpacking",
    "bicycles bike bicycle cyclist cycling biking",
    "railway railroad locomotive train tram rail",
    "flight fly aircraft airplane aeroplane plane aviation pilot airport flying",
    "sailing sailor boat ship vessel fleet naval navy seafaring maritime voyage harbour harbor port",
    "maps map cartography atlas geography navigation compass chart",
    "coast seaside shoreline shore ocean sea beach marine coastal tide waves",
    "water river stream creek brook lake pond waterfall wetland aquatic",
    "forests forest woodland wood tree grove jungle rainforest timber",
    "mountains mountain peak summit hill ridge cliff alpine climbing",
    "gardening garden plants flower planting growing horticulture botany vegetable",
    "nature environment ecology conservation wildlife outdoors wilderness natural",
    "winter cold frost freezing frozen snow snowy ice icy blizzard chilly",
    "summer heat hot sunny sunshine warmth warm drought",
    "weather rain rainy rainfall storm thunder wind climate clouds forecast",
    "night evening twilight dusk sunset midnight nocturnal darkness",
    "morning dawn sunrise daybreak breakfast",
    "cats cat kitten feline kitty",
    "dogs dog puppy pup canine hound",
    "horses horse steed pony equine cavalry riding",
    "birds bird avian wing feather eagle raven hawk crow",
    "animals animal creature beast fauna wildlife pet",
    "family parent child sibling brother sister mother father daughter son relative kin",
    "ancestry ancestor genealogy descent lineage heir inheritance descendant dynasty bloodline heritage",
    "friendship friend companion companionship ally comrade",
    "romance love romantic lover relationship marriage wedding married spouse couple",
    "childhood kid child children youth teenager school adolescence",
    "home house residence apartment dwelling cottage household housing",
    "cities city town village settlement metropolis urban capital municipality",
    "architecture structure building construction design cathedral tower palace",
    "fortresses fortress stronghold castle citadel fort bastion",
    "royalty king queen prince princess crown throne monarch monarchy royal ruler emperor empress sovereign kingdom",
    "government politics political leadership state council parliament minister election",
    "society culture social community citizen population civilization civilisation",
    "nations nation country homeland empire border territory province region",
    "trade merchant commerce market trading economy economic business industry",
    "finance money cost price income salary payment spending budget wealth gold currency",
    "history historical past era ancient medieval antiquity chronology timeline",
    "war warfare conflict battle combat fighting fight army military invasion siege soldier warrior troops",
    "weapons weapon sword blade spear bow gun rifle pistol armament",
    "rebellion uprising revolution revolt rebel resistance insurgency",
    "peace diplomacy treaty alliance truce negotiation ceasefire",
    "law legal justice court judge trial prison crime criminal police",
    "mysteries mystery secret hidden clue detective investigation puzzle riddle",
    "religion faith belief worship church temple prayer sacred priest ritual",
    "mythology myth deity god goddess divine legend folklore mythical",
    "magic magical wizard witch mage wizardry sorcery spell arcane enchantment sorcerer sorceress warlock",
    "fantasy dragon elf elves dwarf dwarves fairy monster dungeon mythical",
    "horror terror frightening scary terrifying fear nightmare ghost haunted supernatural",
    "space astronomy universe cosmos cosmic galaxy planet star orbit orbital moon solar astronaut spaceship spacecraft",
    "science scientific research experiment theory discovery laboratory physics chemistry biology",
    "future futuristic cyberpunk dystopia android robot robotics alien extraterrestrial",
    "technology computer computing digital hardware software machine device tech",
    "programming coding code developer development algorithm compiler debugging programmer",
    "internet website web online browser network networking server",
    "gaming game videogame gamer gameplay console pc arcade multiplayer",
    "strategy tactical tactics rts turnbased planning",
    "adventure exploration explore exploring quest journey expedition discovery",
    "characters protagonist hero villain character antagonist companion npc",
    "stories story narrative tale fiction plot novel storytelling chapter lore",
    "reading read book novel literature library author literary",
    "writing writer author prose poem poetry essay manuscript draft composing",
    "diary journal journaling memoir memories recollection memory remember reminiscence blog logbook",
    "movies movie film cinema cinematic director filmmaking actor screen",
    "television tv episode show series sitcom broadcast streaming",
    "music song soundtrack composer album musician melody instrument band concert",
    "art artist drawing painting sketch illustration visual artwork portrait",
    "photography photo photograph camera picture image photographer",
    "ideas thought idea imagination inspiration creativity creative concept",
    "mindfulness mindful meditation meditate meditating breathing breath awareness attention contemplation stillness",
    "calm quiet peace peaceful silence silent relaxation relax relaxing serene tranquil serenity",
    "solitude alone lonely loneliness isolation solitary",
    "philosophy philosophical stoicism stoic wisdom ethics morality meaning",
    "happiness happy joy joyful delight cheerful glad pleasure gratitude grateful",
    "sadness sad unhappy grief grieving loss sorrow mourning depression despair",
    "death dying died dead mortality grave funeral burial afterlife",
    "anger angry rage fury furious frustration annoyed",
    "anxiety anxious stress stressful worry worried nervous panic fear tension",
    "health medical doctor hospital medicine treatment illness disease patient healing",
    "sleep sleeping asleep dream dreaming rest insomnia tired fatigue",
    "exercise workout training fitness gym run running jogging sport",
    "food eat eating meal cuisine dish recipe cooking cook kitchen dinner lunch baking",
    "education learning learn study studying teaching teacher school university college student",
    "work career job employment profession office workplace employee",
    "time schedule calendar routine daily habit goal productivity task deadline"
};

// A light inflection pass for English. Keep other scripts intact.
string stem(string word) {
    if(word.size()<4 || word.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=word.npos)return word;
    if(word.size()>4 && word.ends_with("ies"))word.replace(word.size()-3,3,"y");
    else if(word.ends_with("ches") || word.ends_with("shes") || word.ends_with("sses") || word.ends_with("xes"))
        word.resize(word.size()-2);
    else if(word.back()=='s' && !word.ends_with("ss") && !word.ends_with("us") && !word.ends_with("is"))word.pop_back();
    if((word.size()>5 && word.ends_with("ing")) || (word.size()>4 && word.ends_with("ed"))) {
        word.resize(word.size()-(word.back()=='g'?3:2));
        if(word.back()==word[word.size()-2] && string_view("bdgmnprt").find(word.back())!=string::npos)
            word.pop_back();
    }
    return word;
}

struct Lexicon {
    std::unordered_set<string> skip;
    std::unordered_map<string,Strings> related;
    Lexicon() {
        for(auto& s:split(
            "a an and another any are as at be been being also about after again all am around away back because before "
            "both but by can cannot could day did do does doing don down each even ever every few first for from get "
            "go going got had has have he her here him his how if in into is it its just know last like made make many "
            "may me might more most much my need never new no not now of off often on once one only or other our out "
            "own put quite really same see she should so some something still such than that the their them then there "
            "these they think this those through to too two up us very was we well were what when where which who why "
            "will with would you your page pages notes note article articles tableofcontents untitled", ' '))
            skip.insert(std::move(s));
        for(auto group:topics) {
            auto names=split(group,' ');
            auto topic="~"+names.front();
            for(auto& name:names) {
                auto& labels=related[stem(std::move(name))];
                if(labels.empty() || labels.back()!=topic)labels.push_back(topic);
            }
        }
    }
};

using Term=uint32_t;
struct Dimension { Term term; float weight; };
using Vector=vector<Dimension>;
struct Count { float strength=0; string label; };
using Counts=std::unordered_map<string,Count>;

// Fold once per input. Unicode dashes, apostrophes and quotation marks
// separate words the same way their ASCII counterparts do.
void tokenize(string_view text,float strength,Counts& counts,std::stop_token stop) {
    static const Lexicon lexicon;
    auto folded=key(text);
    string_view s=folded;
    auto word=[&](size_t i) {
        unsigned char ch=s[i];
        if(ch<128)return ch>='a' && ch<='z';
        if(ch==0xe2 && i+2<s.size() && ((unsigned char)s[i+1]==0x80 || (unsigned char)s[i+1]==0x81))return false;
        return !s.substr(i).starts_with("\xc2\xa0");
    };
    for(size_t i=0;i<s.size();) {
        if(stop.stop_requested())return;
        if(!word(i)) {
            ++i;
            while(i<s.size() && ((unsigned char)s[i]&192)==128)++i;
            continue;
        }
        if(syntax::web(s.substr(i))) {
            i=s.find_first_of(" \t\r\n",i);
            continue;
        }
        size_t begin=i++;
        while(i<s.size() && word(i))++i;
        if(i-begin<2 || i-begin>64)continue;
        string raw(s.substr(begin,i-begin));
        if(lexicon.skip.contains(raw))continue;
        auto root=stem(raw);
        auto& entry=counts[root];
        entry.strength+=strength;
        if(entry.label.empty() || entry.label.size()>raw.size())entry.label=std::move(raw);
        auto related=lexicon.related.find(root);
        if(related!=lexicon.related.end())
            for(const auto& topic:related->second)counts[topic].strength+=strength;
    }
}

Counts features(const Page& page,std::stop_token stop) {
    Counts counts;
    tokenize(page.title,5,counts,stop);
    for(const auto& tag:page.tags)tokenize(tag,3,counts,stop);
    for(const auto& alias:page.aliases)tokenize(alias,2,counts,stop);
    for(const auto& [name,value]:page.fields) {
        tokenize(name,.4f,counts,stop);
        tokenize(value,2,counts,stop);
    }
    syntax::Lines lines{page.body};
    while(lines.next() && !stop.stop_requested()) {
        if(lines.code)continue;
        while(!lines.text.empty() && !stop.stop_requested()) {
            auto part=syntax::nextSpan(lines.text,lines.embed);
            if(part.kind==syntax::Span::Code || part.kind==syntax::Span::Note)continue;
            if(part.kind==syntax::Span::PageLink) {
                auto target=part.target;
                if(auto sep=target.find("::");sep!=target.npos)target.remove_prefix(sep+2);
                tokenize(target,2,counts,stop);
                if(part.text==part.target)continue;
            }
            tokenize(part.text,lines.heading?2.f:1.f,counts,stop);
        }
    }
    return counts;
}

void normalize(Vector& terms) {
    float norm=0;
    for(const auto& t:terms)norm+=t.weight*t.weight;
    if(norm>0) {
        float factor=1.f/std::sqrt(norm);
        for(auto& t:terms)t.weight*=factor;
    }
}

struct Hit {
    size_t page;
    float score;
    Term reason;
    bool inferred;
    bool operator<(const Hit& other) const {
        return score!=other.score?score>other.score:page<other.page;
    }
};
} // namespace

struct Index::Model {
    struct Feature { string label; size_t frequency=0; float idf=0; };
    std::unordered_map<string,Term> vocabulary;
    vector<Feature> terms;
    vector<Vector> docs;

    void weight(Vector& v) const {
        for(auto& t:v)t.weight=std::log1p(t.weight)*terms[t.term].idf;
        normalize(v);
    }
};

void Index::build(const vector<const Page*>& pages,std::stop_token stop) {
    model.reset();
    auto data=std::make_shared<Model>();
    data->docs.resize(pages.size());
    size_t active=0;
    for(size_t i=0;i<pages.size();++i) {
        if(stop.stop_requested())return;
        if(!pages[i] || pages[i]->deleted)continue;
        auto counts=features(*pages[i],stop);
        if(counts.empty())continue;
        ++active;
        auto& doc=data->docs[i];
        doc.reserve(counts.size());
        for(auto& [name,value]:counts) {
            auto [it,fresh]=data->vocabulary.emplace(name,Term(data->terms.size()));
            if(fresh)data->terms.push_back({name.front()=='~'?name.substr(1):std::move(value.label)});
            ++data->terms[it->second].frequency;
            doc.push_back({it->second,value.strength});
        }
    }
    // Smooth the inverse document frequency for small wikis. A shared
    // topic usually appears on more pages than any spelling within it.
    for(auto& term:data->terms)term.idf=.7f+std::log((active+1.f)/(term.frequency+1.f));
    for(auto& doc:data->docs) {
        if(stop.stop_requested())return;
        data->weight(doc);
    }
    if(!stop.stop_requested())model=std::move(data);
}

vector<Match> Index::search(string_view query,size_t seed,std::stop_token stop) const {
    if(!model || stop.stop_requested())return {};
    const auto& data=*model;
    Vector focus;
    Counts counts;
    tokenize(query,1,counts,stop);
    for(const auto& [name,value]:counts) {
        auto it=data.vocabulary.find(name);
        if(it!=data.vocabulary.end())focus.push_back({it->second,value.strength});
    }
    data.weight(focus);
    vector<float> direct(data.terms.size());
    for(auto t:focus)direct[t.term]=t.weight;
    if(seed!=string::npos) {
        if(seed>=data.docs.size() || data.docs[seed].empty())return {};
        for(auto t:data.docs[seed])direct[t.term]+=t.weight;
        if(!focus.empty()) {
            float norm=0;
            for(float f:direct)norm+=f*f;
            float inverse=1.f/std::sqrt(norm);
            for(auto& f:direct)f*=inverse;
        }
    } else if(focus.empty())return {};

    // Find the strongest direct articles for the word or seed vector.
    // Then learn related terms from their co-occurrences in *this* wiki.
    // Require agreement between multiple sources so one incidental match
    // can't introduce every term in a long article into a short query.
    vector<Hit> hits;
    auto rank=[&](const vector<float>& direction,float multiplier) {
        for(size_t i=0;i<data.docs.size();++i) {
            if(stop.stop_requested())return;
            if(i==seed)continue;
            float score=0,top=0;
            Term reason=0;
            for(auto t:data.docs[i]) {
                auto evidence=direction[t.term]*t.weight;
                score+=evidence;
                if(evidence>top) {reason=t.term;top=evidence;}
            }
            if(score>0)hits.push_back({i,score*multiplier,reason,multiplier<1.f});
        }
    };
    rank(direct,1.f);
    if(hits.empty() || stop.stop_requested())return {};
    auto count=std::min<size_t>(16,hits.size());
    std::partial_sort(hits.begin(),hits.begin()+count,hits.end());
    auto best=hits.front().score;
    if(count>=2) {
        struct Observation { unsigned pages=0;float weight=0; };
        std::unordered_map<Term,Observation> feedback;
        for(size_t j=0;j<count && hits[j].score>=best*.35f;++j) {
            if(stop.stop_requested())return {};
            for(auto t:data.docs[hits[j].page]) {
                if(direct[t.term]>0)continue;
                auto& observed=feedback[t.term];
                ++observed.pages;
                observed.weight+=t.weight*hits[j].score;
            }
        }
        Vector context;
        for(auto [id,observed]:feedback) {
            auto df=data.terms[id].frequency;
            // Ignore ubiquitous tags and field names as bridges.
            if(observed.pages>=2 && df>observed.pages && (df<=4 || df*2<data.docs.size()))
                context.push_back({id,observed.weight*std::sqrt(float(observed.pages)/df)});
        }
        if(!context.empty()) {
            auto limit=std::min<size_t>(context.size(),12);
            std::partial_sort(context.begin(),context.begin()+limit,context.end(),
                [](auto a,auto b){return a.weight!=b.weight?a.weight>b.weight:a.term<b.term;});
            context.resize(limit);
            normalize(context);
            std::fill(direct.begin(),direct.end(),0.f);
            for(auto t:context)direct[t.term]=t.weight;
            rank(direct,std::min(.28f,best*.5f));
        }
    }
    if(stop.stop_requested())return {};
    std::sort(hits.begin(),hits.end());
    vector<bool> shown(data.docs.size());
    vector<Match> results;
    for(const auto& hit:hits) {
        if(hit.score<best*.07f)break;
        if(shown[hit.page])continue;
        shown[hit.page]=true;
        auto prefix=hit.inferred?"Related through ":(seed!=string::npos?"Shared topic · ":"Topic · ");
        results.push_back({hit.page,std::min(1.f,hit.score),prefix+data.terms[hit.reason].label});
    }
    return results;
}
} // namespace wiki::meaning
