#pragma once
#include <cstdint>
#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <map>
#include <string>
#include <vector>
#include <optional>
#include <string_view>
#include <utility>

namespace wiki {
using std::string;
using std::vector;
using std::string_view;
using std::wstring;
namespace fs = std::filesystem;
using Strings = vector<string>;
inline constexpr string_view contentsTag="TableOfContents";
inline string foldSetting(string_view id) {return "folds_v1:"+string(id);}
using Fields = std::map<string,string>;
bool validFields(const Fields& fields);
string fieldText(const Fields& fields);

wstring wide(string_view text);
string utf8(std::wstring_view text);
string key(string_view s);
string trim(string_view s);
// Non-overlapping [start,end) byte ranges in the original UTF-8 text.
vector<std::pair<size_t,size_t>> matches(string_view text,string_view term,bool matchCase);
string join(const Strings& items, string_view separator);
Strings split(string_view s, char delimiter);
Strings tagsFromText(string_view s);
Strings fieldValues(string_view s);
string tagsToText(const Strings& tags);
bool sameTags(const Strings& a, const Strings& b);
bool has(const Strings& items, string_view name);
string timestamp();
string dateLabel(string_view iso, bool time = false);
string uuid();
string readFile(const fs::path& path);
void writeFile(const fs::path& path, string_view contents);

struct Subwiki {
    string id, name;
};

struct Notepad {
    struct Note {
        string id=uuid(),title,body;
        int caret=-1;
    };
    vector<Note> notes;
    size_t current=0;
    bool open=false;
};

using CalendarDate=std::chrono::year_month_day;
struct CalendarEvent {
    string id,title,details;
    int minutes=-1; // Local wall clock, or all day.
    bool empty() const {return title.empty() && details.empty() && minutes<0;}
};
using CalendarDays=std::map<CalendarDate,vector<CalendarEvent>>;
int dateNumber(CalendarDate date);
CalendarDate calendarDate(int number);

struct LibraryBackup {
    fs::path file;
    string created,checksum;
    size_t wikis=0,pages=0,revisions=0;
    string automaticDay;
};

struct Page {
    string id, title, body, created, updated, writer, subwikiId;
    Strings tags, aliases;
    Fields fields;
    std::map<string,string> tiddlyFields;
    bool cover=false, favorite=false, deleted=false, example=false;
    int version=0, from=0;
    int64_t seq=0;
    bool byCodex=false; // History attribution only, independent of the draft writer.
    bool empty() const;
    bool sameContent(const Page& other) const;
    bool showTagChange(const Page& other) const;
    string description(const Page* previous) const;
};

struct TiddlyImport {
    vector<Page> pages;
    int skipped=0;
};
struct BodyReplacement {
    string wiki,id;
    int64_t seq=0;
    string before,after;
};
TiddlyImport parseTiddlyWiki(string_view contents);

enum class SaveMode { Normal, FinishDraft, Codex };

class Database {
    struct Impl;
    std::shared_ptr<Impl> impl;
    string scope="main";
    string settingKey(string_view name) const;
    void prepareBackup() const;
    LibraryBackup writeBackup(const fs::path& directory,bool beforeRestore,string_view automaticDay) const;
    void rotateDailyBackups(const fs::path& directory,const string& day) const;
    size_t updateReferences(const Page& prior,Page& next,const vector<Page>& local,SaveMode mode);
    Database()=default;
public:
    explicit Database(const fs::path& folder, string_view starter);
    static Database openExisting(const fs::path& folder,bool writable);
    Database subwiki(string_view id,bool migrate=true) const;
    const string& subwikiId() const {return scope;}
    string movePage(string_view id,string_view destination);
    vector<Page> all() const;
    vector<Page> activePages(string_view wikiId) const;
    void replaceBodies(const vector<const BodyReplacement*>& edits);
    vector<Page> crossLinkCandidates() const;
    vector<Page> history(string_view id={}) const;
    void visitHistory(const std::function<bool(const Page&)>& visit) const;
    std::optional<Page> get(string_view id) const;
    vector<Page> linkTitles(string_view wikiId) const;
    std::optional<Page> previewById(string_view wikiId,string_view id) const;
    std::optional<Page> previewPage(string_view wikiId,string_view title) const;
    string setting(string_view name) const;
    void setting(string_view name, string_view value);
    Notepad loadNotepad() const;
    void saveNotepad(const Notepad& pad,bool bodyChanged,string_view removed);
    CalendarDays calendarEvents() const;
    void saveCalendarEvent(CalendarDate date,const CalendarEvent& event);
    void deleteCalendarEvent(const string& id);
    vector<Subwiki> subwikis() const;
    void addSubwiki(const Subwiki& wiki);
    void renameSubwiki(string_view id,string_view name);
    vector<Subwiki> deleteSubwiki(string_view id);
    Strings contentsOrder() const;
    void setContentsOrder(const Strings& ids);
    void checkpoint(const Page& page);
    std::optional<Page> recover();
    Page save(Page page,SaveMode mode=SaveMode::Normal,int restore=0,size_t* references=nullptr);
    void removeExamples();
    string backup() const;
    LibraryBackup backupLibrary(const fs::path& directory,bool beforeRestore=false) const;
    std::future<void> startDailyBackup(const fs::path& directory,string day) const;
    static LibraryBackup inspectBackup(const fs::path& file);
    void restoreLibrary(const LibraryBackup& backup);
    string tiddlyWikiJson() const;
    int importBackup(string_view contents);
    Subwiki importTiddlyWiki(string_view name,vector<Page>& pages);
};
} // namespace wiki
