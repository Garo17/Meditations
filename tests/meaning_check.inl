// Included inside NativeCheck. Use a small, entirely in-memory corpus.
static void checkMeaning() {
    meaning::Index index;
    Page seed{"seed","Winter walks","A snowy hike through the forest."};
    Page nearby{"nearby","Cold weather trekking","A woodland trail."};
    Page garage{"garage","Car maintenance","Fixing the engine."};
    Page distant{"distant","Breakfast","Coffee and toast."};
    Page removed{"removed","Automobile repair","Winter walks."};
    removed.deleted=true;
    Page film{"film","The velvet curtain","[[Cast|Vesperflight]]"};
    film.aliases={"Le café"};
    film.fields={{"Medium","Cinema"}};
    film.tags={"Sorcery"};
    Page example{"example","Syntax","`automobile`\n```\ncar repair\n```"};
    index.build({&seed,nullptr,&nearby,&garage,&distant,&removed,&film,&example});
    garage={}; // A finished index must own the data it needs.
    auto cars=index.search("automobile repair");
    require(cars.size()==1 && cars[0].page==3 && !cars[0].reason.empty(),
        "Meaning missed different wording, misindexed a skipped page or included Trash/code");
    auto similar=index.search({},0);
    require(similar.size()==1 && similar[0].page==2 && similar[0].score>0 && similar[0].score<=1,
        "Seed search missed related prose or returned its own page");
    for(auto query:{"movies","magic","CAFÉ","Vesperflight"}) {
        auto results=index.search(query);
        require(results.size()==1 && results[0].page==6,
            "Meaning missed a field value, tag, Unicode alias or link destination");
    }
    require(index.search("the and of").empty() && index.search("unrelatedxyz").empty() &&
        index.search({},1).empty() && index.search({},5).empty(),"An empty or unavailable seed produced results");

    // These invented names cannot be associated by the English vocabulary.
    Page first{"first","Eastern ledger","Vellarin and Tarnwatch."};
    Page second{"second","Western ledger","Vellarin and Tarnwatch."};
    Page bridge{"bridge","Tarnwatch","Research."};
    index.build({&first,&second,&bridge,&distant});
    auto learned=index.search("Vellarin");
    require(learned.size()==3 && learned[0].page!=learned[1].page && learned[2].page==2 &&
        learned[0].score>=learned[1].score && learned[1].score>learned[2].score &&
        learned[2].score>0 && key(learned[2].reason).find("tarnwatch")!=string::npos,
        "Local associations were missing, duplicated or ranked ahead of direct matches");
    index.build({&first,&bridge,&distant});
    require(index.search("Vellarin").size()==1 && index.search("movies").empty(),
        "Meaning reused old vectors or inferred a relationship from a single mention");
    std::stop_source cancelled;
    cancelled.request_stop();
    require(index.search("Vellarin",string::npos,cancelled.get_token()).empty(),
        "Cancelled meaning search returned a partial result");
    log("PASS offline topic search, page similarity, fields, aliases, links, learned associations and exclusions.");
}
