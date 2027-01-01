// Included by wiki.cpp in namespace wiki. A full backup is a stream of JSON
// records, in a fixed order. Keep memory proportional to one revision, even
// for libraries with many years of history. No SQL comes from the file.
namespace {
struct BackupTable {
    const char *name,*select,*insert;
    int pageColumn=-1;
    void validate(const Json& row) const {
        if(pageColumn<0)return;
        // The live decoder also checks IDs, tag types and custom fields.
        auto data=Json::parse(row.at(pageColumn).get_ref<const string&>());
        auto page=decode(data,row[0].get_ref<const string&>());
        if(pageColumn==2 && (row[1]!=page.id || page.version<1))
            throw runtime_error("A page or revision has an invalid ID or version.");
    }
};
constexpr BackupTable backupTables[]={
    {"subwikis","SELECT id,name FROM subwikis ORDER BY rowid",
        "INSERT INTO subwikis(id,name) VALUES(?,?)"},
    {"pages","SELECT subwiki_id,id,data FROM pages",
        "INSERT INTO pages(subwiki_id,id,data) VALUES(?,?,?)",2},
    {"history","SELECT subwiki_id,page_id,data,seq FROM history ORDER BY seq",
        "INSERT INTO history(subwiki_id,page_id,data,seq) VALUES(?,?,?,?)",2},
    {"draft","SELECT subwiki_id,data FROM draft",
        "INSERT INTO draft(subwiki_id,data) VALUES(?,?)",1},
    {"settings","SELECT name,value FROM settings",
        "INSERT INTO settings(name,value) VALUES(?,?)"}
};
constexpr auto backupFormat="meditations-library-1";
constexpr string_view dailyPrefix="Meditations-auto-";
constexpr auto badBackup="The full backup is incomplete or damaged. Choose another copy.";

struct BackupDigest {
    BCRYPT_HASH_HANDLE hash=nullptr;
    static void check(NTSTATUS result) {
        if(!BCRYPT_SUCCESS(result))throw runtime_error("Could not calculate the backup checksum.");
    }
    BackupDigest(){check(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash,nullptr,0,nullptr,0,0));}
    BackupDigest(const BackupDigest&)=delete;
    BackupDigest& operator=(const BackupDigest&)=delete;
    ~BackupDigest(){BCryptDestroyHash(hash);}
    void add(string_view line) {
        check(BCryptHashData(hash,(PUCHAR)line.data(),static_cast<ULONG>(line.size()),0));
        UCHAR lf='\n';
        check(BCryptHashData(hash,&lf,1,0));
    }
    string finish() {
        UCHAR digest[32];
        check(BCryptFinishHash(hash,digest,sizeof(digest),0));
        constexpr char hex[]="0123456789abcdef";
        string out;
        for(auto byte:digest){out+=hex[byte>>4];out+=hex[byte&15];}
        return out;
    }
};

// With no destination, verify the header, record counts and checksum only.
// Repeat the check during restore, inside the replacement transaction.
LibraryBackup readLibrary(const fs::path& file,sqlite3* destination=nullptr) {
    std::ifstream input(file,std::ios::binary);
    if(!input)throw runtime_error("Cannot read the selected backup file.");
    char first[1024];
    input.getline(first,sizeof(first));
    auto header=Json::parse(first,nullptr,false);
    if(!input || !header.is_object() || header["format"]!=backupFormat)
        throw runtime_error("Choose a full .meditations backup. Use Import backup for a single subwiki.");
    if(!header["created"].is_string() || header["created"].get_ref<const string&>().size()!=24)
        throw runtime_error(badBackup);
    BackupDigest digest;
    digest.add(first);
    string line;
    for(const auto& table:backupTables) {
        if(!header[table.name].is_number_unsigned())throw runtime_error(badBackup);
        auto count=header.at(table.name).get<size_t>();
        std::optional<Statement> insert;
        if(destination)insert.emplace(destination,table.insert);
        for(size_t i=0;i<count;++i) {
            if(!std::getline(input,line) || line.empty() || line[0]!='[')throw runtime_error(badBackup);
            digest.add(line);
            if(!destination)continue;
            auto row=Json::parse(line);
            auto st=insert->st;
            if(!row.is_array() || row.size()!=sqlite3_bind_parameter_count(st))throw runtime_error(badBackup);
            table.validate(row);
            for(size_t j=0;j<row.size();++j) {
                const auto& value=row[j].get_ref<const string&>();
                if(sqlite3_bind_text(st,int(j)+1,value.data(),int(value.size()),SQLITE_TRANSIENT)!=SQLITE_OK)
                    throw runtime_error(sqlite3_errmsg(destination));
            }
            insert->step();
            sqlite3_reset(st);
        }
    }
    auto checksum=digest.finish();
    if(!std::getline(input,line) || input.eof() || line!="\""+checksum+"\"" ||
       input.peek()!=EOF || input.bad() || header.at("subwikis")==0)throw runtime_error(badBackup);
    return {file,header.at("created").get<string>(),checksum,header.at("subwikis").get<size_t>(),
            header.at("pages").get<size_t>(),header.at("history").get<size_t>(),header.value("automaticDay","")};
}
} // namespace

void Database::Impl::checkLibrary() {
    if(run("SELECT value FROM settings WHERE name='subwiki_schema'")!="1" ||
       !run("SELECT 1 FROM settings WHERE name GLOB 'legacy:*'").empty() ||
       !run("SELECT 1 FROM subwikis WHERE id IS NULL OR id='' OR name='' LIMIT 1").empty() ||
       !run("SELECT 1 FROM pages p WHERE NOT EXISTS (SELECT 1 FROM history h "
            "WHERE h.subwiki_id=p.subwiki_id AND h.page_id=p.id) LIMIT 1").empty() ||
       !run("PRAGMA foreign_key_check").empty())
        throw runtime_error("Some subwiki data is missing or inconsistent. The operation was cancelled.");
}

void Database::prepareBackup() const {
    // A library upgraded from separate databases may still have unopened
    // subwikis. Bring each one in, or fail without publishing a partial file.
    for(const auto& wiki:subwikis())subwiki(wiki.id);
}

LibraryBackup Database::backupLibrary(const fs::path& directory,bool beforeRestore) const {
    prepareBackup();
    return writeBackup(directory,beforeRestore,{});
}

LibraryBackup Database::writeBackup(const fs::path& directory,bool beforeRestore,string_view automaticDay) const {
    fs::create_directories(directory);
    const auto temporary=directory/(uuid()+".tmp");
    try {
        std::ofstream out(temporary,std::ios::binary);
        if(!out)throw runtime_error("Cannot create a file in the Backups folder.");
        BackupDigest digest;
        auto write=[&](const string& line) {
            digest.add(line);
            out<<line<<'\n';
            if(!out)throw runtime_error("Could not write the full backup. Check free space.");
        };
        // A read transaction holds one consistent snapshot across all five
        // tables while the editor can still commit new changes in WAL mode.
        Impl::Tx tx(*impl,true);
        impl->checkLibrary();
        Json header={{"format",backupFormat},{"created",timestamp()}};
        if(!automaticDay.empty())header["automaticDay"]=automaticDay;
        for(auto& table:backupTables)
            header[table.name]=std::stoull(impl->run(("SELECT COUNT(*) FROM "+string(table.name)).c_str()));
        write(header.dump());
        for(auto& table:backupTables) {
            Statement rows(impl->db,table.select);
            int columns=sqlite3_column_count(rows.st);
            while(rows.step()) {
                Json row=Json::array();
                for(int i=0;i<columns;++i)row.push_back(rows.text(i));
                table.validate(row);
                write(row.dump());
            }
        }
        tx.commit();
        out<<'"'<<digest.finish()<<"\"\n";
        out.close();
        if(!out)throw runtime_error("Could not finish the full backup. Check free space.");
        auto backup=inspectBackup(temporary);
        auto stamp=backup.created;
        std::replace(stamp.begin(),stamp.end(),':','-');
        string stem=string(beforeRestore?"Meditations-before-restore-":"Meditations-")+stamp;
        if(!automaticDay.empty())stem=string(dailyPrefix)+string(automaticDay);
        for(int i=1;;++i) {
            backup.file=directory/(stem+(i==1?"":"-"+std::to_string(i))+".meditations");
            if(MoveFileExW(temporary.c_str(),backup.file.c_str(),MOVEFILE_WRITE_THROUGH))return backup;
            auto code=GetLastError();
            if(code!=ERROR_ALREADY_EXISTS && code!=ERROR_FILE_EXISTS)
                throw runtime_error("Cannot save the full backup. Check the Backups folder.");
        }
    } catch(...) {
        DeleteFileW(temporary.c_str());
        throw;
    }
}

LibraryBackup Database::inspectBackup(const fs::path& file) {
    return readLibrary(file);
}

std::future<void> Database::startDailyBackup(const fs::path& directory,string day) const {
    if(day.size()!=10 || day[4]!='-' || day[7]!='-' || day.find_first_not_of("0123456789-")!=string::npos)
        throw runtime_error("Invalid automatic backup date.");
    // Finish any one-time legacy migration on the owning thread. The worker
    // has its own read-only SQLite connection and never touches the editor.
    prepareBackup();
    Database reader=*this;
    reader.impl=std::make_shared<Impl>();
    reader.impl->folder=impl->folder;
    return std::async(std::launch::async,[reader=std::move(reader),directory,day]{
        auto path=utf8((reader.impl->folder/L"Meditations.sqlite3").wstring());
        if(sqlite3_open_v2(path.c_str(),&reader.impl->db,SQLITE_OPEN_READONLY,nullptr)!=SQLITE_OK)
            throw runtime_error("Cannot read the library for automatic backup.");
        sqlite3_busy_timeout(reader.impl->db,3000);
        reader.rotateDailyBackups(directory/L"Automatic",day);
    });
}

void Database::rotateDailyBackups(const fs::path& directory,const string& day) const {
    fs::create_directories(directory);
    vector<LibraryBackup> copies;
    for(const auto& entry:fs::directory_iterator(directory)) {
        // Require both a managed name and the matching date inside the
        // checksummed file. Even a manual copy renamed like ours stays safe.
        auto name=utf8(entry.path().stem().wstring());
        if(!name.starts_with(dailyPrefix) || entry.path().extension()!=L".meditations" ||
           !fs::is_regular_file(entry.symlink_status()))continue;
        auto date=string_view(name).substr(dailyPrefix.size());
        if(date.size()<10)continue;
        auto suffix=date.substr(10);
        if(!suffix.empty() && (suffix.size()<2 || suffix.front()!='-' ||
            suffix.find_first_not_of("0123456789",1)!=string::npos))continue;
        try {
            auto copy=inspectBackup(entry.path());
            if(copy.automaticDay==date.substr(0,10))copies.push_back(std::move(copy));
        } catch(const runtime_error&) {
            // Never count or delete a file that cannot be verified.
        }
    }
    if(std::none_of(copies.begin(),copies.end(),[&](auto& copy){return copy.automaticDay==day;}))
        copies.push_back(writeBackup(directory,false,day));

    // Prune only once today's file has been verified and published. Always
    // protect today, including when the local clock has moved backwards.
    std::sort(copies.begin(),copies.end(),[&](const auto& a,const auto& b) {
        if(a.automaticDay==b.automaticDay)return a.created>b.created;
        if(a.automaticDay==day || b.automaticDay==day)return a.automaticDay==day;
        return a.automaticDay>b.automaticDay;
    });
    for(size_t i=3;i<copies.size();++i)
        if(!DeleteFileW(copies[i].file.c_str()) && GetLastError()!=ERROR_FILE_NOT_FOUND)
            throw runtime_error("Cannot remove an older automatic backup.");
}

void Database::restoreLibrary(const LibraryBackup& backup) {
    Impl::Tx tx(*impl);
    impl->run("DELETE FROM history");
    impl->run("DELETE FROM draft");
    impl->run("DELETE FROM pages");
    impl->run("DELETE FROM subwikis");
    impl->run("DELETE FROM settings");
    try {
        auto loaded=readLibrary(backup.file,impl->db);
        if(loaded.checksum!=backup.checksum)
            throw runtime_error("The file changed after it was selected. Select it again.");
    } catch(const Json::exception&) {throw runtime_error(badBackup);}
    impl->checkLibrary();
    tx.commit();
}
