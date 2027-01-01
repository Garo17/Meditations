#pragma once
#include "wiki.h"
#include "maintenance.h"
#include "find.h"
#include "replace.h"
#include "discovery.h"
#include "reading.h"
#include "statistics.h"
#include "res/icons.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include <windows.h>
#include <functional>
#include <map>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <array>
#include <future>
#include <set>
#include <thread>

namespace wiki {
namespace syntax {struct Toc;}
using Color = ImU32;
using G = Glyph;
constexpr Color rgb(unsigned hex) {
    return IM_COL32((hex>>16)&255,(hex>>8)&255,hex&255,255);
}
struct Palette {
    Color paper=rgb(0xfffefa),side=rgb(0xf6f6f0),surface=rgb(0xffffff),ink=rgb(0x232922),
          text=rgb(0x343932),secondary=rgb(0x50574f),muted=rgb(0x70766d),
          line=rgb(0xe2e4db),hover=rgb(0xedeee7),active=rgb(0xe1ece2),accent=rgb(0x315e4c),
          primary=rgb(0x315b4a),tint=rgb(0xf1f5ed),quote=rgb(0x425b48),danger=rgb(0xa63c2e),
          removed=rgb(0xffefea),gold=rgb(0xcf9226);
};
struct Fonts {
    ImFont *sans=nullptr,*bold=nullptr,*serif=nullptr,*italic=nullptr,*mono=nullptr,*boldItalic=nullptr;
};
struct Rect { float x,y,w,h; };
struct CaretStyle {
    static constexpr int fastest=400, slowest=2000, step=100, maxWidth=6;
    bool blink=true;
    int periodMs=1200, pixels=1;
    bool operator==(const CaretStyle&) const = default;
};
struct Ui {
    Fonts f;
    Palette c;
    CaretStyle caret;
    double caretStart=0;
    DWORD caretDelay=INFINITE;
    ImVec2 lastCaretPos{};
    float scale=1;
    bool dark=false;
    ImTextureID atlas=0, cover=0;
    int serial=0;
    void theme(bool value);
    ImVec2 pt(float x,float y) const { return {std::round(x*scale),std::round(y*scale)}; }
    void cursor(float x,float y) { ImGui::SetCursorScreenPos(pt(x,y)); }
    void box(Rect r,Color color,float radius=0,Color border=0);
    void line(float x,float y,float x2,float y2,Color color,float thickness=1);
    void dot(float x,float y,float radius,Color color);
    void glyph(G which,float x,float y,float size,Color color);
    float faceSize(ImFont* font,float size) const {
        // Segoe's ascent includes more whitespace than Georgia at the same em.
        return std::round((font==f.sans || font==f.bold ? 1.11f : 1.f)*size*scale);
    }
    float measure(ImFont* font,float size,string_view text) const;
    string fit(ImFont* font,float size,string_view text,float width) const;
    void text(float x,float y,ImFont* font,float size,Color color,string_view value,float limit=0);
    bool hit(Rect r,bool* hovered=nullptr,const char* tip=nullptr);
    bool button(Rect r,G icon,string_view label={},bool primary=false,const char* tip=nullptr,bool border=false);
    bool flat(Rect r,string_view label,bool emphasis=false);
    bool field(const char* id,Rect r,string& text,const char* hint,ImFont* font,float size,
               bool focus=false,ImGuiInputTextFlags flags=0);
    struct TextCommand {
        ImGuiID target=0;
        int first=0,last=0,frame=0;
        ImGuiKey action=ImGuiKey_None;
    } textCommand;
    bool copyFailed=false;
    ImGuiKey textMenu(ImGuiID id,bool editable,bool hasSelection,bool hasText);
    void inputMenu(ImGuiID id,string_view value,bool multiline=false);
    bool applyTextCommand(ImGuiInputTextCallbackData& data);
    void inputCaret();
    void drawCaret(ImDrawList* list,ImVec2 pos,float height);
    Color tagColor(string_view tag) const;
    float chipWidth(string_view tag) const {return measure(f.bold,15,tag)+36;}
    float chip(float x,float y,string_view tag,bool& clicked,float limit);
};

enum class View {Read,Edit,All,Stars,Trash,Tag,History,Revision,Settings,Maintenance,Discover,Replace,Wanted,Statistics};
enum class Appearance {System,Light,Dark};
struct App : Ui {
    HWND window;
    Database& library;
    fs::path folder;
    vector<Subwiki> subwikis;
    size_t currentWiki=0;
    Database selected;
    Database& db() {return selected;}
    enum class WikiMenu {List,Create,Rename,Export,Delete} wikiMenu=WikiMenu::List;
    enum class ExportFormat {Backup,TiddlyWiki};
    size_t exportIndex=0;
    string wikiName;
    bool focusWiki=false;
    void switchSubwiki(size_t index,string movedPage={});
    void saveSubwiki(string name,bool rename);
    void deleteSubwiki();
    string nameError(string_view name,bool rename) const;
    void subwikiMenu(float height);
    void movePage(size_t index);
    void subwikiList(float x,float y,float height,bool moving);
    void updateCaption();
    Notepad pad;
    size_t firstNote=0;
    bool focusNote=false,padDirty=false,bodyChanged=false;
    string removedNote;
    void toggleNotepad();
    void selectNote(size_t index);
    void deleteNote();
    void saveNotes();
    void notepad();
    struct Calendar {
        CalendarDays days;
        CalendarDate selected{};
        std::optional<CalendarEvent> edit;
        std::optional<CalendarDate> moveFrom;
        string time;
        bool open=false,dirty=false,focus=false,top=true;
        int pickerYear=0;
    } cal;
    void loadCalendar();
    void toggleCalendar();
    void selectDate(CalendarDate date,bool browse=false);
    void editEvent(CalendarEvent event={});
    void saveEvent();
    void removeEvent();
    void calendar();
    void monthGrid(float x,float width);
    void agenda(float x,float width);
    void eventEditor(float x,float width);
    vector<Page> pages,log;
    vector<int> prior;
    std::unordered_map<string,size_t> byId,byTitle;
    struct Backlink {
        size_t wiki;
        string page,title,context;
        size_t offset=string::npos;
        std::pair<size_t,size_t> label{}; // Byte range in the displayed excerpt.
    };
    vector<vector<Backlink>> linkedFrom;
    // A wanted article belongs to the destination subwiki. Keep every
    // passage, even when the reader's backlinks would show only one.
    struct WantedIndex {
        struct Passage {
            Backlink source;
            string section;
        };
        struct Article {
            string title;
            size_t sources=0;
            vector<Passage> passages;
        };
        std::unordered_map<string,Article> articles;
        size_t links=0;
        vector<decltype(articles)::const_iterator> visible;
        std::optional<string> filter;
        string laidOut;
        float wrapWidth=0,wrapScale=0;
        vector<vector<string_view>> lines;
    } wanted;
    void wantedArticles(float x,float y,float w);
    ArticleStats stats;
    void advanceStats();
    void statistics(float x,float y,float w);
    vector<Backlink> mentions;
    string mentionsPage;
    bool mentionsOpen=false;
    void findMentions(const Page& target);
    vector<std::pair<string,Backlink>> incoming;
    Strings searchIndex;
    vector<std::optional<SearchInfo>> searchInfo;
    struct FieldValue {
        string text;
        std::optional<double> number;
        explicit FieldValue(string_view value);
    };
    struct FieldColumn {
        string name;
        std::map<size_t,FieldValue> values;
        int active=0;
    };
    std::map<string,FieldColumn> columns;
    string sortField;
    bool descending=false,fieldsOpen=true;
    struct FieldEditor {
        string original,name,value;
        bool focus=true;
    } fieldEditor;
    Strings contents;
    // Sidebar branches and in-page lists share the same ordered tag index.
    // A tag can also serve as a list root without a page of that name.
    struct ContentsIndex {
        Strings titles;
        std::unordered_map<string,vector<size_t>> tags;
        void build(const vector<Page>& pages);
        const vector<size_t>& tagged(const string& name) const;
        const vector<size_t>& at(size_t page) const;
    } contentsChildren;
    struct ContentsBranch {
        bool open=false;
        std::map<string,ContentsBranch> children;
    };
    std::map<string,ContentsBranch> contentsTrees;
    struct ContentsDrag {
        string page;
        bool moving=false,cancelled=false,scrolling=false;
    } drag;
    std::map<string,std::pair<string,int>> topics;
    vector<decltype(topics)::const_iterator> topicRows;
    struct CollectionLayout {
        struct Row {size_t page; float top; int firstHit;};
        vector<Row> rows;
        Strings terms;
        string query,tag,problem;
        View view=View::All;
        float width=0,scale=0,height=0;
    };
    std::optional<CollectionLayout> collectionLayout;
    // Inactive tabs keep navigation state only. The selected editor owns the
    // subwiki's one recovery draft and flushes it before another tab takes over.
    struct Location {
        View view=View::All;
        string page,tag,query,sort,section;
        bool descending=false,preview=false,full=false;
        int searchPick=0,caret=-1;
        int64_t revision=0;
        float scroll=0,readerScroll=0;
        maintenance::Review review;
        string wantedFilter,wantedExpanded;
        int metric=0,period=0,ranking=0;
        SearchSpec discovery;
        int resultPick=0;
        Location forHistory() const;
        bool samePlace(const Location& other) const;
    };
    struct Tab : Location {
        bool pinned=false;
        ReplaceState replacement;
        vector<Location> back,forward;
    };
    vector<Tab> tabs;
    size_t currentTab=0,firstTab=0,menuTab=0;
    bool tabsChanged=false;
    int bodyCaret=-1,restoreCaret=-1;
    float sheetScroll=0;
    static constexpr float tabBarHeight=44;
    float toolbarY() const {return (bar+tabBarHeight)*.5f;}
    float browseFoot() const {return height-(height<850?183:198);}
    void rememberTab();
    void showTab(bool resume=true);
    void navigate(bool forward,size_t steps=1);
    void searchChanged(bool hadQuery);
    void navigationButtons(float mid);
    void selectTab(size_t index);
    void newTab();
    void closeTab(size_t index);
    void closeAllTabs();
    void pinTab(size_t index);
    void detachPageTabs(const string& pageId);
    void saveTabs();
    void restoreTabs(const string& last,const string& recovered,const string& moved);
    void tabBar();
    string tabTitle(size_t index) const;
    void pageClick(bool clicked,const string& pageId,std::optional<size_t> wiki={},size_t offset=string::npos);
    View view=View::All;
    Appearance appearance=Appearance::System;
    bool windowsDark=false;
    string id,tag,query,historyPage,editTags,status,note,error,toast,editorId;
    Page editPage;
    int pick=0,searchPick=0;
    bool side=true,contentsOpen=true,recentOpen=true,tagsOpen=true;
    bool dirty=false,pending=false,preview=false;
    bool editingTitle=false,finishedTitle=false;
    ImGuiID tagsInput=0,bodyInput=0;
    bool top=true,focusEditor=false,focusSearch=false,fullRevision=false,menu=false;
    double lastInput=0,firstInput=0,toastEnd=0;
    float width=0,height=0,left=0,bar=0;
    std::function<void()> next;
    struct Request {
        string before,after,placeholder;
        bool block=false,active=false;
        char note=0;
        string reuse;
    } format;
    void insertMenu(float x,float y,float w);
    struct Completion {
        ImGuiID input=0;
        int frame=0,begin=0,end=0,pick=0,first=0;
        bool dismiss=false,accept=false,embed=false;
        string query;
        Strings options;
        Rect bounds{};
    } completion;

    App(HWND hwnd, Database& database,fs::path data,Fonts fonts,ImTextureID icons,ImTextureID banner,bool useDark);
    void applyAppearance();
    void setAppearance(Appearance mode);
    void systemChanged(bool useDark);
    void setCaret(CaretStyle value);
    float caretSettings(float x,float y,float w);
    void reload(bool refreshIncoming=false);
    void reloadAfterSave(const Page& saved);
    void followTagRename(const string& previous,const string& title);
    void refreshAfterCommand();
    void indexLinks(bool refreshIncoming);
    void moveContents(const string& page,size_t slot);
    void dragContents(const vector<float>& gaps,float rowHeight,float clipTop,float clipBottom);
    const Page* find(string_view pageId) const;
    const Page* resolve(string_view title) const;
    struct LinkTarget {size_t wiki; string_view title,section;};
    enum class LinkState {Found,MissingPage,MissingSection,MissingWiki,Unavailable};
    struct RemoteIndex {
        vector<Page> titles;
        std::unordered_map<string,size_t> names;
        std::optional<ContentsIndex> contents;
        bool unavailable=false;
    };
    mutable std::map<size_t,RemoteIndex> remoteIndexes;
    std::optional<Page> remotePreview;
    std::unordered_map<string,LinkState> sectionStates;
    string pendingSection;
    size_t referenceOffset=string::npos;
    bool pendingReference=false;
    void scrollToText(float y);
    const vector<Page>& linkTitles(size_t wiki) const;
    const Page* linkInfo(size_t wiki,string_view title) const;
    const Page* linkPage(size_t wiki,string_view title);
    LinkState linkState(string_view address,const Page* source=nullptr);
    std::optional<LinkTarget> linkTarget(string_view address,size_t origin) const;
    struct LinkPreview {
        ImGuiID item=0;
        int frame=0;
        double showAt=0;
        string address,title,excerpt,wiki;
        bool muted=false;
        Rect bounds{};
    } linkPreview;
    void showLinkPreview(string_view address,Rect link,std::optional<size_t> sourceWiki={});
    void loadLinkPreview(std::optional<size_t> sourceWiki);
    void message(string text);
    void checkpoint();
    void flush();
    void go(View dest,string param={},bool separate=false,string search={},string section={});
    void edit(string pageId={},string title={},bool separate=false);
    void finishEdit();
    void saveNewState(Page p,int restored=0);
    void openLink(string title,bool separate=false);
    void loadHistory(int64_t revision=0);
    void exportMarkdown();
    void exportSubwiki(size_t index,ExportFormat format,fs::path path={});
    void loadLibrary();
    fs::path backupFolder() const {return folder.parent_path()/L"Backups";}
    void openBackups();
    void quickBackup(bool beforeRestore=false);
    struct DailyBackup {
        std::future<void> work;
        string day,problem;
        ULONGLONG retryAt=0;
    } daily;
    DWORD checkDailyBackup(const SYSTEMTIME& local,ULONGLONG ticks);
    std::optional<LibraryBackup> pendingRestore;
    void chooseRestore(fs::path path={});
    void restorePrompt();
    void restoreBackup(const LibraryBackup& backup);
    void importFile();
    void importTiddlyWiki(const fs::path& path);
    bool confirm(const wchar_t* text);
    void shortcut();
    // Offsets are UTF-8 bytes of the rendered text, independent of wrapping.
    // Only the runs intersecting the viewport need geometry.
    struct TextSelection {
        struct Run {
            Rect bounds;
            ImFont* font;
            float size;
            size_t begin,end;
        };
        vector<Run> runs;
        string content;
        size_t anchor=0,head=0;
        float clipTop=0,clipBottom=0;
        bool collecting=false,pressed=false,dragged=false;
        void begin(App& app);
        void add(Rect rect,ImFont* font,float size,string_view text);
        void finish(App& app,float x,float w);
        string_view selected() const;
    } selection;
    ArticleFind articleFind;
    bool findShortcut();
    void findBar();
    void findSelection(ImGuiInputTextCallbackData& data);
    void replaceDashboard(float x,float y,float w);
    Discovery discovery;
    void invalidateDiscovery();
    void discover(bool all=false,string seed={});
    void openReplace();
    void randomPage(bool results=false);
    void loadSearches();
    void storeSearches(vector<SavedSearch> saved);
    bool searchResults(const SearchSpec& spec);
    void discoveryDashboard(float x,float y,float w);
    void savedSearchMenu(float x,float y,float w,SearchSpec& spec);
    void frame();
    void sidebar();
    void sidebarToggle(float mid);
    void header();
    void sheet();
    void sortMenu(float& right,float mid);
    void sortBy(string name,bool reverse);
    void filterField(const string& name,const string& value={});
    void filterCollection(CollectionLayout& layout);
    enum class ChipMode {Browse,ReadOnly,EditFields};
    float chips(const Page& page,float x,float& y,float w,ChipMode mode,int* measureHits=nullptr);
    bool fieldPopup();
    void collection(float x,float y,float w);
    void editor(float x,float y,float w,float bottom);
    void timeline(float x,float y,float w);
    void version(float x,float y,float w);
    void settings(float x,float y,float w);
    struct Dashboard {
        bool ready=false;
        string error,scanned;
        size_t active=0,unchecked=0,ignoredCount=0,unavailable=0;
        std::array<size_t,(size_t)maintenance::Check::Count> counts{};
        vector<maintenance::Finding> rows;
        vector<maintenance::Link> links;
        std::set<string> ignored;
        vector<size_t> visible;
        Strings search;
        std::optional<maintenance::Review> applied;
        std::array<Rect,(size_t)maintenance::Check::Count> cards{};
        Rect ignoredButton{},openButton{},firstSource{},firstIgnore{},filterBox{},rescanButton{};
        std::atomic<int> phase=0;
        std::future<maintenance::Results> result;
        std::jthread worker;
    } audit;
    void invalidateAudit();
    void rescan();
    void advanceAudit();
    void ignoreFinding(string key,bool ignore);
    void maintenanceDashboard(float x,float y,float w);
    void finish(float x,float y);
    struct FoldState {
        struct Section {
            size_t start=0,parent=string::npos;
            int level=0;
            string name,path;
            bool collapsible=false,collapsed=false,hidden=false;
            Rect toggle{},label{};
        };
        string wiki,page,body;
        vector<Section> sections;
        bool changed=false;
        void reveal(size_t offset);
    } folds;
    void prepareFolds(const Page& page);
    void saveFolds();
    void foldAll(bool collapse);
    void foldControl(FoldState::Section& section,float x,float y,float w,float h,float leading);
    Reading reading;
    size_t copiedAddress=string::npos;
    double copiedUntil=0;
    const Reading::Row* readingRow=nullptr;
    void prepareReading(const Page& page,bool live);
    void appendContents(Reading& doc,size_t scope,size_t raw,const syntax::Toc& toc,size_t& work,size_t& bytes);
    string readingAddress(string_view address) const;
    float markup(float x,float y,float w,const Page& page,bool links=true);
    float article(float x,float y,float w,const Page& page,bool links=true);
    enum class Markup {Plain,ReadOnly,Interactive,Contents};
    float paragraphs(float x,float y,float w,string_view text,ImFont* face,float size,float leading,Color color,
                     Markup mode=Markup::Plain,bool indexOnly=false,string_view marker={},char join='\n',size_t indent=0);
    float table(float x,float y,float w,size_t& row,Markup mode,bool indexOnly);
    void formatSelection(Request request);
};
} // namespace wiki
