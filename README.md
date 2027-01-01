# Meditations for Windows

Meditations is an offline personal wiki for Windows. You write notes as pages, link related pages together and search across them. You can keep a journal, a book catalogue and research for a novel in separate [subwikis](#subwikis) within one library on your computer.

For example, you might link to `[[The Hobbit]]` whenever you mention the book in your reading journal. The book’s page automatically lists those entries under **Linked from**, so you can revisit what you thought of it each time you read it.

## Getting started

Double-click **Meditations.exe** in a writable folder on Windows 10 or 11 (x64). On first launch, Meditations creates `Data\Meditations.sqlite3` next to the executable.

Press **Ctrl+N** to [write your first page](#writing). Type `[[Page title]]` to [link to another page](#wiki-links-and-headings), then choose **Done**. If the page doesn’t exist yet, click the red link to start writing it.

For a portable copy, close the app before moving it and its Data folder together. The [Centralised Launcher](#centralised-launcher) installation uses a fixed path.

See [Meditations ideas](IDEAS.md) for proposed features.

## Tabs

Click **+** or press **Ctrl+T** to open **All pages** in a new tab with search ready. Click a page to open it in the current tab. To keep the current page or search results open, **Ctrl-click** or **middle-click** a page in the sidebar, results, a wiki link or **Linked from**. **Ctrl+Enter** opens the selected search result in a new tab.

- Use **Ctrl+Tab** and **Ctrl+Shift+Tab** to cycle through tabs. If the strip fills up, the down arrow on the right lists every open tab.
- Right-click a tab and choose **Pin tab**, or click the icon beside its title. Pins stay on the left. Following a link from a pinned page opens another tab. Click the pin to unpin it.
- Close a tab with its **×**, a middle-click or **Ctrl+W**. With several tabs open, right-click a tab and choose **Close all tabs**. If you have pins, **Close unpinned tabs** leaves them open. Unpin a tab before closing it. Closing tabs keeps your pages and their history.
- Closing the last tab leaves the main view blank. The subwiki stays blank when you return or restart Meditations. Use the sidebar toggle beside **+** to hide or show the sidebar. Select a page, start a search or press **Ctrl+T** to open a tab again.
- Switching tabs saves your edit. Return to the tab to continue writing. Each subwiki remembers its tabs, pins and selected tab. When you reopen a subwiki or restart Meditations, saved pages open for reading. If the app finds an interrupted edit, it opens the recovered page for editing.

## Calendar

Choose **Calendar** beside **Notepad** in the sidebar or press **Ctrl+Shift+D**. All subwikis in a library share one calendar. Select a day to see its events and the next few events coming up. Click an upcoming event to jump to that day.

- Use the month arrows or **Page Up** and **Page Down**. Click the month name to choose a month and year. The arrow keys move by day or week. **Today** or **Home** returns to the current local date.
- Double-click a day, or select it and choose **New event** or press **Ctrl+N**. Enter a title and optional details. Events default to **All day**. To add a start time, click **All day**, enter a 24-hour time such as `14:15` and choose **Set**.
- Click an event in the day's list to edit it. **Move** lets you choose a new day, including in another month. **Cancel** leaves it in place. **Delete event** asks for confirmation.
- Changes save automatically. **Done** or **Esc** returns to the day's list. **Back to wiki** returns to your previous page. Close Meditations with Calendar open to resume on the selected day.

Calendar events are local to Meditations. Full library backups include them. Single-subwiki exports, page search and page histories omit them.

## Notepad

Choose **Notepad** above **Quick backup** in the sidebar or press **Ctrl+Shift+N** from any subwiki. Start typing in the first note. Click **Untitled note** to give it a title, or leave the title blank to use the first line as its tab label.

- Choose **+ New note** or press **Ctrl+T** for another note. Click a tab or use **Ctrl+Tab** and **Ctrl+Shift+Tab** to switch. The down arrow lists all notes when the strip fills up.
- Click **Back to wiki** or press **Esc** to return to your page. Meditations saves changes as you type and remembers the selected note. Close Meditations with the notepad open to resume there on restart.
- Use the trash icon beside the title to delete a note. Deleting a note with text requires confirmation and bypasses wiki Trash.

The notepad holds plain text shared across all subwikis in this library. Notes stay separate from page search and revision history. Full library backups include the notepad. Single-subwiki exports omit it.

## Back and Forward

Use the arrows beside the sidebar toggle, **Alt+Left** and **Alt+Right**, or your mouse’s Back and Forward buttons. Hover over an arrow to see the next destination. Right-click it to jump several steps at once.

Each tab has its own navigation history. New tabs start with an empty history. Going back and opening a different page clears the forward list only in that tab. Switching tabs, pinning a tab or restarting Meditations keeps your place. Each tab remembers up to 100 previous destinations, including scroll positions, searches, tags and field filters. Closing a tab clears its navigation history.

Navigating away saves any pending edit. Returning opens the latest saved page for reading. Use **History** on a page to compare or restore earlier versions.

## Subwikis

Every page belongs to one subwiki. **Main** is the default for starter pages and existing pages without a subwiki. New pages, drafts and imported single-subwiki backups belong to the selected subwiki.

Click the subwiki name at the top of the sidebar and choose **New subwiki**. Enter a name such as **Journal** or **Novel idea**, then press **Enter**. To rename any subwiki, including **Main**, switch to it and choose **Rename current subwiki** from the same menu. Its pages and table of contents stay together.

To delete any subwiki, including **Main**, switch to it and choose **Delete current subwiki** from the same menu. Check the name and choose **Delete permanently**. This removes all its pages, drafts, history and trash. You can’t undo it. [Export a Meditations backup](#exporting-one-subwiki) first if you want to keep a copy.

Meditations opens the first remaining subwiki. If you delete the last one, a new empty subwiki called **Untitled** opens. You can rename it. Deleted starter pages stay gone.

To move a page, open it and choose **⋯ → Move to subwiki**, then select a destination. The page opens there with its tags, favorite status and revision history. If the destination has a page with the same title, rename one first. Linked pages and child pages stay where they are. Links and nested contents resolve within the destination.

Each subwiki has its own **Table of contents**. Tag a page `TableOfContents` to add it. Drag titles to set their order. Moving a tagged page removes it from the old list and adds it to the destination list. Each subwiki remembers its own order and whether the list is collapsed.

Each new subwiki starts empty. Pages, quick search, tags, favorites, contents, history and trash stay within the selected subwiki. [Discover](#search-and-discovery) can search across subwikis. Links stay local unless you [name another subwiki](#wiki-links-and-headings). You can use the same page title in several subwikis. Switching saves your current edit. Meditations remembers the selected subwiki and its open tabs. Appearance and caret settings apply everywhere.

## Exporting one subwiki

Click the subwiki name at the top of the sidebar. Click the **download arrow** beside the subwiki you want to export, choose a format and save the JSON file. You can export another subwiki without leaving the page you’re editing.

- **Meditations backup** includes every revision, trashed pages, favorites, imported fields and table of contents order. To restore it separately, create a new subwiki, switch to it and choose **Settings → Import backup**.
- **TiddlyWiki JSON** includes the latest text, tags, creation and modification dates and custom TiddlyWiki fields for active pages. It omits trash and earlier revisions. Import it into TiddlyWiki or use **Settings → Import TiddlyWiki** to open it as a new subwiki in Meditations. Page text is exported as written, without converting Markdown into wikitext.

## Importing a TiddlyWiki

Choose **Settings → Import TiddlyWiki** and select an unencrypted single-file wiki (`.html` or `.htm`) or a TiddlyWiki JSON export. Meditations opens **All pages** in a new subwiki named after the file. Importing `Journal.html` again creates **Journal (2)**. You can rename it from the subwiki menu. The source file and existing subwikis stay intact.

- Each imported tiddler starts with one revision. **Created** and **Updated** use the original creation and modification times. If only one date is usable, it fills both. If neither is usable, the import time fills both. **⋯ → Page details** also shows original date fields, including custom dates such as `due`. They travel with the page through edits and JSON backups.
- Multiword tags stay together. In the editor, quotes protect a comma or a literal leading hash, as in `"Paris, France", "#notes"`. The usual case-insensitive tag matching applies. Titles that differ only by case get numbered to keep each page accessible.
- Images, system tiddlers (`$:/`), plugins and common binary attachments are skipped. The importer removes common inline image markup. It keeps other wiki text as source, including `[[Page title]]` links. TiddlyWiki macros and widgets do not run.

For an encrypted wiki, open it in TiddlyWiki and export the pages as JSON first. If the file is unreadable or contains no importable pages, Meditations leaves the subwiki list unchanged.

## Appearance

**System** is the default. Meditations follows the Windows app color setting and switches themes while you work. To keep a particular theme, choose **Settings → Appearance → Light** or **Dark**. Meditations remembers your choice. Select **System** to resume following Windows.

Open **Settings** at the bottom of the sidebar or press **Ctrl+,**. Under **Text caret**, turn blinking on or off, drag **Blink speed** from slow to fast, and pick a thickness from 1 to 6 pixels. The live preview shows the width and the duration of a full blink. Turning blinking off keeps your chosen speed. **Reset** restores the default 1-pixel caret with a 1.2-second blink cycle.

Changes apply immediately to search, page titles, tags, and the editor. Meditations remembers your choices when you close the app.

## Writing

- Drag across text in a page, preview or revision to select it. Hold the pointer near the top or bottom to scroll. **Ctrl+C** copies the displayed text, including link labels and paragraph breaks. **Ctrl+A** selects all displayed page text, skipping folded sections. **Esc** clears a selection in the reader.
- In the editor and text fields, **Ctrl+X** cuts a selection and **Ctrl+V** pastes at the caret or replaces the selection. You can also right-click for clipboard commands. To copy a page with its original markup, choose **⋯ → Copy page text**.
- Press **Ctrl+N** or select **New page**. You can start with the body and add a title later. Blank editors create no pages.
- The app writes a recovery draft to SQLite on each edit. Outside the title field, a pause of about 850 ms creates a dated revision. Continuous typing creates a revision about every eight seconds. Switching pages or closing the app also finishes the revision. **Done** or **Ctrl+Enter** takes you back to the reader.
- Separate tags with commas. Tags are case-insensitive, so `Journal`, `journal` and `JOURNAL` count as one tag. Click a tag to see all matching pages. **Ctrl+K** searches titles, tags, fields and text. Use the arrow keys and Enter to open a result.
- Add `TableOfContents` to a page’s tags to list it under **Table of contents** in the left sidebar. Click a title to open it or the section heading to collapse the list. Removing the tag or moving a page to Trash hides it. Restoring a tagged page brings it back.
- Drag a top-level title up or down and release at the insertion line. Hold near the top or bottom of the list to scroll. Press **Esc** or drop outside the list to cancel. Pages start in alphabetical order. After the first move, Meditations saves the order automatically and adds newly tagged pages at the end. The order travels with JSON backups and does not change article dates or history.
- To nest pages, tag **Cars** with `TableOfContents`, **Van** with `Cars`, and **Camper** with `Van`. Click the arrow beside a title to expand or collapse its children. Click the title to open the page. Children are sorted alphabetically and can appear under several parents. Renaming a parent automatically updates its children's tags.
- Type `[Page title]` to link pages or start a line with `!` for a heading. See [Wiki links and headings](#wiki-links-and-headings) for examples.
- The editor supports a Markdown subset including headings, emphasis, lists, quotes, code and labelled web addresses. Preview shows the formatted page. **Export Markdown** saves a copy of the source.
- **Settings → Move examples to trash** removes untouched starter pages from your active wiki.

### Formatting, lists and tables

Use **Insert** in the editor for a nested bullet, hard line breaks, a quotation block, a table, strikethrough, superscript or underline. Use **Preview** to check the result. Existing Markdown and imported wiki markup can appear together on a page.

| Write | Result |
| --- | --- |
| `''bold''` or `**bold**` | **Bold** |
| `//italic//` or `*italic*` | *Italic* |
| `~~finished~~` | Strikethrough |
| `km^^2^^` | km² |
| `__important__` | Underline |

Pair both markers on the same line. Wrap a literal example in backticks. **Ctrl+B** and **Ctrl+I** still insert Markdown.

Add one star per level and a space before the item. A missing space keeps `*Item` and `**Item` out of the list.

```text
* North shore
** East bank
*** Salt marsh
* South shore
```

Press **Enter** to start a new line. One or more blank lines create a paragraph gap. For a break within a table cell or a line of source text, type `<br>`, `<br/>` or `<br />`. Backticks keep these tags visible as examples. Other HTML and character entities stay as written.

Put three double quotes on their own lines around a passage to preserve each line break, including consecutive blank lines. Inline formatting and links work inside the block.

```text
"""
First line
Second line


Last line
"""
```

Start and end each table row with a vertical bar. Prefix a header cell with `!`, append `h` after the last bar of a header row, or add a Markdown divider such as `| --- | --- |` immediately after the first row. A labelled link or inline code can contain a bar without splitting the cell.

```text
| !Place | !Area | !Notes |
| [[Island|Atlas]] | 18 km^^2^^ | //Low tide// only |
| Cove | 5 km^^2^^ | Bring a map |
```

Copying a rendered table separates cells with tabs. **Copy page text** keeps the original markup.

### Quotations

Start a short quotation with `> `. For a longer passage, select the text and choose **Insert → Quotation block**, or put `<<<` on a line before and after it. Add a source after either marker if you want to credit the author.

```text
<<<
At sunrise we could see the lighthouse again.

By noon the fog had covered the shore.
<<< Field journal
```

The quotation keeps its line breaks, inline formatting and wiki links. A source appears beside a dash at the top or bottom of the block, wherever you wrote it. A single unmatched marker stays visible.

### Copying external addresses

Hover over an HTTP, HTTPS or FTP address and click the copy icon at its end. A checkmark confirms the copy. For a labelled address such as `[Map](https://example.org/map)` or `[[Map|https://example.org/map]]`, hover over **Map**. The icon copies the address, including any part that wraps onto another line. Selecting text and pressing **Ctrl+C** copies the displayed text as usual.

External addresses never open a browser. Internal wiki links still open their destinations.

### Inline table of contents

On a page called **Writings**, put `<<toc>>` on its own line. Tag **Essays** and **Poetry** with `Writings`, then tag **A long walk** with `Essays`. In the reader or **Preview**, click the arrow beside **Essays** to see **A long walk**. Click any title to open that page.

| Write | What appears |
| --- | --- |
| `<<toc>>` | Pages tagged with this page’s title |
| `<<toc Writings>>` | The same tree on any page in this subwiki |
| `<<toc "My Writings">>` | A tree for a tag containing spaces |
| `<<toc Writings flat>>` | Just the pages tagged `Writings`, without nested children |
| `<<toc Writings expanded>>` | The tree with every branch initially open |
| `<<toc "Gaming: All" heading="Master list" count>>` | An expandable list headed **Master list (12 items)** if 12 pages have that tag |
| `<<toc "Bucket List: Tier 0" also="Gaming: All" heading="Master list" count>>` | Only games tagged with both tags, with a count of the matches |
| `<<toc Books also="History" exclude="Read" exclude="On loan" flat>>` | History books without either the `Read` or `On loan` tag |
| `<<toc field="Bucket List=Tier 1" heading="Tier 1" count>>` | Pages whose Bucket List field contains Tier 1 |
| `<<toc field="Platform=Amiga" field="Status=Played" flat>>` | Pages with both field values, including games with multiple platforms or statuses |
| `<<toc field="Platform=Amiga" exclude-field="Bucket List=Tier 0">>` | Amiga pages without Tier 0, including pages without a Bucket List field |
| `<<toc "Gaming: All" field="Year=2004" or field="Game year=2004" count>>` | Games with a shared Year field, plus pages with a game-specific year, counted once each |
| `<<toc "Gaming: All" flat sort=created reverse>>` | Directly tagged pages, newest first |
| `<<toc Writings heading="Recently edited" sort=modified reverse>>` | A tree with the most recently edited pages first at each level |

**Insert → Table of contents** inserts `<<toc>>`. Select a tag name in the editor first to use that tag instead. You can combine quotes with a mode, as in `<<toc "My Writings" flat>>`. To include a literal double quote inside a quoted tag, type it twice.

Start with a tag or `field="Name=Value"`. Keep the conditions and display options on one line.

- `heading="Master list"` puts a plain-text heading above this list. Double a quote inside the heading to display it literally.
- `count` adds the number of direct matches to the heading. Without `heading`, it uses the first tag or, for a field first, the current page title. Expanding a branch leaves the count unchanged.
- `field="Name=Value"` matches a single complete value, ignoring case. It also matches an item in a comma-separated field. Quote a comma inside a value in the field editor. For example, a field containing `"Action, adventure", Puzzle` matches both `field="Genre=Action, adventure"` and `field="Genre=Puzzle"`. Use `exclude-field="Name=Value"` to omit pages with that item.
- All conditions in a group must match. Start another group with `or` followed by a quoted tag or a required field. A page matching several groups appears once at the top level. Display options apply to the whole list.
- Repeat `also="Tag"` to require every additional tag. Repeat `exclude="Tag"` to omit any page with one of the excluded tags. Matching ignores case. Filters apply to the top level before counting and sorting. Expanding a matching page still shows its normal children. Use `flat` to show only direct matches.
- Choose `flat` or `expanded`, or leave both out to start with branches closed.
- Each level sorts alphabetically by default. Use `sort=created` or `sort=modified` for oldest first, with alphabetical order for ties. Add `reverse` to flip the order at every level, including alphabetical lists.

Lists update automatically as tags or fields change. A page can appear under several parents, and circular paths stop before repeating a page. Each list expands independently of the sidebar. **Ctrl+F** opens branches to reveal a match. Copying the displayed list includes only visible titles, indented by level.

When you rename a parent page, Meditations updates matching tag names in these blocks, including `also` and `exclude`, along with the tags on its children. Custom headings stay as written. Saved revisions show the original block as written. Wrap an example in backticks to display it literally.

## Wiki links and headings

Type `[[` in the page body to search titles and aliases. Use **↑** or **↓** to select a suggestion, then **Enter** or **Tab** to insert it. You can also click a suggestion. **Esc** dismisses the list and keeps what you typed. To write a link to a new page, type its name and finish with `]]`.

Type `#` after a page title to search its headings, or start with `[[#` for headings on the page you’re writing. Type a subwiki name followed by `::` to search another subwiki. If you enter a display label and a vertical bar first, selecting a destination keeps the label.

Use **Preview** or **Done** to follow links. Hover over a wiki link or a **Linked from** entry to see the page title and the first few lines without opening it. A preview from another subwiki includes its name. Imported TiddlyWiki pages use the same rules. The editor and backups keep the original text.

| Write | Result |
| --- | --- |
| `[Reading List]` or `[[Reading List]]` | Opens **Reading List** in this subwiki. |
| `[[books to read\|Reading List]]` | Shows **books to read** and opens **Reading List**. |
| `[[Journal::Reading List]]` | Switches to **Journal** and opens its **Reading List**. |
| `[[Reading List#Books]]` | Jumps to **Books** on the **Reading List** page. |
| `[[#Books]]` | Jumps to **Books** on this page. |
| `[[my books\|Journal::Reading List#Books]]` | Shows **my books** and opens the section in **Journal**. |
| `! Overview` | Creates a first-level heading. |
| `!!Books` | Creates a second-level heading. The space is optional. |
| `!!! [[Reading List]]` | Creates a third-level heading that links to **Reading List**. |

Use one to six exclamation marks at the start of a line. Markdown headings such as `## Books` also work. For web addresses, see [Copying external addresses](#copying-external-addresses). Wrap an example in backticks to show the markup literally.

When reading or previewing a page, click the arrow or heading text to collapse a section and its subsections. Click again to reopen it. Nested sections keep their own settings. Links in headings still open their targets, so use the arrow when the entire heading is a link.

Use **⋯ → Collapse all headings** or **Expand all headings** in the page reader. Meditations remembers collapsed sections for each page across restarts without changing the article or its history. Section links, references and **Ctrl+F** open the sections needed to show the destination.

Section links preview the text beneath the heading. They match the visible heading text regardless of case and jump to the first match. A marker appears beside the destination. **Back** and **Forward** work between sections of the same page. If a whole title or alias contains `#`, that exact title takes precedence.

**Red links with dashed underlines** have a missing page, section or subwiki. Hover for details. Following a missing page link starts an editor with the page title filled in. A missing heading opens the existing page and shows a notice. A missing subwiki never creates a local page.

**Renaming a page** updates matching tags in its subwiki and links that point to it, including links from other subwikis. Finish editing the title by leaving the field, pressing **Ctrl+S** or choosing **Done**. For example, renaming **Cars** to **Vehicles** changes `[[guide|Cars#History]]` to `[[guide|Vehicles#History]]`. Each affected page gets one revision in History. Ordinary prose, code, web links, Trash and the special `TableOfContents` tag stay unchanged.

The previous title remains an alias unless another page uses it. When a new title contains link delimiters such as `[`, `]` or `|`, or a literal page title would capture a section link, Meditations keeps the existing link working through its alias. Renaming a subwiki still requires updating links that use its old name.

At the bottom of a page, **Linked from** shows a sentence from each page that links here, including the subwiki name for cross-wiki links. Expand **Unlinked mentions** to see other pages in this subwiki that use the title or an alias in ordinary text. The count appears as that section comes into view. Mentions ignore code, existing links, partial words and trashed pages. Each list shows one example per source page. Click a row to jump to the example, or **Ctrl-click** to open it in a new tab. Finding a mention leaves the source text unchanged.

## Transclusion

Use **Insert → Embed article or section** in the editor, or start a line with `{{` to search for a page. Type `#` to choose a heading. Press **Enter** or **Tab** to insert a suggestion. Keep the embed on its own line.

| Write | What appears in the reader and preview |
| --- | --- |
| `{{Railway station}}` | The current body of **Railway station** |
| `{{Survey log#Coast}}` | The text under **Coast**, including subordinate headings |
| `{{Field notes::Survey log#Coast}}` | The same section from the **Field notes** subwiki |

Click the strip above an embed to open its source. Links inside the embed resolve in the source subwiki. Changes appear wherever that content is embedded without adding a revision to the host. **Ctrl+F** finds words inside embeds. Returning to the editor from a match in embedded content places the caret on its embed line.

An embed counts as a link for **Linked from**, **Wanted articles**, renames and maintenance. A missing destination or circular reference shows a notice. A single view expands up to five levels, 100 embeds and 4 MiB of source text. A full revision in **History** shows the saved embed address so later source edits cannot change the historical text. Copying the page source, Markdown export and backups keep the original markup.

## Footnotes and citations

Put the caret after a sentence or select a passage. Choose **Insert → Footnote** or **Insert → Citation**. Meditations adds a marker and selects a placeholder at the end of the page. Replace the placeholder with your note or source. **Insert → Use again** lists existing references so you can cite one several times.

You can also type named references. Keep each definition on one line. A citation can include a page number or other locator after a comma.

```text
Start at the quay.[^walk] Follow the old track.[@guide, p. 6]
The last boat leaves at dusk.[@guide]

[^walk]: Allow an hour for the walk.
[@guide]: R. Grey, *Coastal paths*, 1927. [[Station plan]] · [Archive](https://example.org)
```

The reader numbers references in order of first use. Hover over a number to preview its text, click it to jump to **Notes and sources**, then use the return arrow to go back to the exact occurrence. Reusing a key keeps its number. Footnotes and citations have separate keys. Each embedded article keeps its own definitions, even when a section uses a note defined elsewhere on its source page.

Missing, duplicate and unused definitions are flagged in the reader. Use double brackets to link to a literal title such as `[[@guide]]`. Wrap examples in backticks to show their syntax.

## Article statistics

Choose **All pages → Article statistics** to see totals and rankings for the current subwiki. Select **Linked from**, **Words** or **Revisions** to sort the list. Click a title for its statistics or the arrow to read it. From an article, click the word count beside the update date or choose **⋯ → Article statistics**.

- **Activity** counts saved revisions, including autosaves, metadata changes and Codex edits. **Active days** counts distinct local dates with a saved revision.
- **Words** and **Articles** show totals at the end of each month, using the available revision history of currently active articles. The chart ends with the latest recorded month. Use the arrows to browse earlier years and hover over a month for its value.
- Words include headings, displayed link labels and note text. Citation markers, hidden link targets and embedded content add no words to the host. **Linked from** counts distinct source articles, including other subwikis.
- A page in Trash is excluded along with its history. A single imported snapshot supplies one point in time. Meditations cannot infer earlier edits from it.

## Search and discovery

**Ctrl+K** searches the current subwiki. Choose **Discover** in the sidebar to filter or save a search. **Ctrl+Shift+F** opens Discover with **All subwikis** selected. Results show the source subwiki, last edit date and word count. Opening a result in another subwiki switches to it. Return to the original subwiki to resume your search. Search excludes Trash and reports unavailable subwikis.

**Filters** lets you set inclusive date ranges, minimum and maximum word counts, and a field that should be missing. Dates use local time. Word counts cover visible body text, including headings and link labels. You can also type filters in either search box.

| Example | Results |
| --- | --- |
| `created:>=2024-01-01 modified:<2025-01-01` | Created on or after January 1, 2024 and last edited before January 1, 2025 |
| `words:>=1000 words:<3000` | Articles of 1,000 to 2,999 words |
| `movies missing:"Release year"` | Pages matching movies without a Release year field |
| `"town square" year:>=1990` | The exact phrase and a numeric Year field of 1990 or later |

Custom field names take precedence over typed operators with the same name. The **Filters** panel always uses the article's dates and length.

Choose **Save** to name a search. **Saved searches** reopens it against current pages. Save under the same name to update it or click the trash icon beside the name to remove it. Each subwiki keeps its own list, including any searches of all subwikis saved there.

Switch to **Meaning** and describe a topic, or open **⋯ → Similar pages** on any active page. The two-page icon beside a result also finds similar pages. Meditations compares article text, tags, links, fields and headings using English concept groups and terms that occur together in your wiki. This works offline. Results are approximate and can miss paraphrases or suggest a different sense of a word.

Use the **die** beside Discover for a random active page in the current subwiki. **Random page** inside Discover chooses from the current results.

### Find on a page

Press **Ctrl+F** while reading or editing. Type a phrase to highlight matches in the rendered article. **Enter** or **F3** advances to the next occurrence. Hold **Shift** to go backwards. **Esc** closes the bar. During editing, Find temporarily shows the formatted page. Closing it returns you to the match in the editor.

### Find and replace

Press **Ctrl+H** or choose **Find and replace** in Discover. When you start from search results, you can restrict replacements to those pages. Alternatively choose the current subwiki or all subwikis. This is a literal search of page body source, including markup, link targets and code. Titles, fields and tags stay unchanged. A blank replacement removes the matching text.

Choose **Preview** to compare each change. Use the arrows to check multiple occurrences, clear the checkbox on any page you want to skip, then choose **Apply changes** and confirm the count. Each changed page gains one revision in History. If a selected page has changed since the preview or has a pending draft, the entire update stops. Resolve the edit and preview again.

## Wanted articles

Choose **Wanted articles** below **History** in the sidebar or open it from **Maintenance**. The list ranks missing pages in the current subwiki by how many different articles link to them. Ties are alphabetical. **Links** counts every occurrence. Use **Filter missing titles** to narrow the list.

For example, if one article mentions `[[Northwatch]]` twice and another links to `[[the port|Northwatch#Harbour]]`, **Northwatch** has two referring articles and three links. Click the title to see all three passages. The highlight marks the link in each passage, even when its label differs from the title.

- Click a passage to jump to the exact reference. **Ctrl-click** or **middle-click** opens it in a new tab. Use **Back** to return to the list after opening a local passage. Opening a reference from another subwiki switches to it. Switch back to resume your list.
- **Create article** opens a new editor tab with the missing title filled in. Normal autosave applies. Once saved, the page leaves the list and its sources appear under **Linked from**.
- A link to `[[Atlas::Northwatch]]` counts in **Atlas**. Matching uses the reader’s rules for titles, aliases and sections. Code, web links and sources in Trash are excluded. Missing headings on existing pages and unknown subwikis appear under **Maintenance → Broken links**. Ignoring a finding there leaves the writing list unchanged.

## Wiki maintenance

Choose **Maintenance** above Settings in the sidebar or press **Ctrl+Shift+M**. Meditations checks the active subwiki locally. You can keep writing during a scan. Changes to the pages invalidate the results, so the next visit checks the updated wiki. **Rescan** runs the checks again on demand.

Select a check to see its findings. Select it again to return to all checks. **Filter findings** searches page titles, check names, reasons and excerpts. Click the arrow beside a finding to expand its evidence. Open a source page to review it in context, or Ctrl-click each source to compare two tabs. Use **Back** to return to the results.

| Check | What to review |
| --- | --- |
| Duplicate pages | Matching text, unusually high word overlap, alternate names and titles that look like copies. |
| Duplicate passages | Repeated passages of at least 12 words with at least six distinct words, within one page or across pages. An identical article is listed under duplicate pages. |
| Orphaned pages | Pages without incoming wiki links, a parent page through tags or a place at the top of the table of contents. Links from other subwikis count. |
| Broken links | Missing page, heading or subwiki destinations. The scan understands aliases and section links and skips external URLs. |
| Suspicious tags | Malformed brackets or separators and possible spelling or spacing variants. The results show example pages using the tags. |
| Empty pages | Pages without body text. A category can still be useful when its body is blank. |
| Possible conflicts | Disagreements between dates in titles, tags, fields and lists, or similar statements with different values or opposite meanings. |
| Unfinished articles | Drafts, temporary notes, TODOs, unfinished checkboxes, bare headings and possible cut-off sentences. One example is shown per article. |

**Ignore** moves an individual finding out of Open. To reverse that choice, switch to **Ignored** and choose **Restore**. These decisions are saved locally for each subwiki, separately from the page histories. The scanner excludes Trash. It never merges, edits or deletes a page.

The text checks use patterns and word comparisons. They can miss paraphrases or flag deliberate repeats and changes over time. A possible conflict is a prompt to compare sources. Meditations does not choose which account is correct.

## Fields and values

On a movie page, keep **Movies** as a regular tag. Choose **Edit → Add field**, enter `Year` in **Field** and `1999` in **Value**, then choose **Add**. On the next movie you can pick **Year** from the field dropdown. Click a field while editing to change or remove it.

For several values, enter them in one field separated by commas. For example, enter `PC, PS3` under **Platform**. Click **PC** or **PS3** on the page or in search results to filter by that value. Click **Platform** on the same label to search for the complete list. Editing still shows the original text. To keep a comma inside one value, use quotes as in `"Paris, France", Tokyo`.

Click **Year** under **Fields** in the sidebar to see all pages with a year, earliest first. Click the **Year 1999** label on a page to see just that year. To sort only movies, open the **Movies** tag and use **Sort by field** at the top right. Choose **Asc** or **Desc** beside **Year**. Numbers sort numerically, text sorts alphabetically and pages without the field come last. Open the same menu to return to **Default order**.

Use **Ctrl+K** or **Discover** to combine field filters with other search terms. Filters match whole values, ignore case and allow spaces around commas.

| Search | Matches |
| --- | --- |
| `Platform:PC` | Pages with PC on its own or in a list such as PC, PS3 |
| `Platform:PC Platform:PS3` | Pages with both platforms, in any order, including lists with additional platforms |
| `Platform:"PC, PS3"` | The complete list as entered, in that order and spacing |
| `year:1999` | Pages with 1999 as one of their years |
| `year:` | Any page with a Year field |
| `year:>=1990 year:<2000` | Pages with at least one year from 1990 through 1999 |
| `"Release year":1999 director:"Jane Doe"` | Both fields, with quotes around multiword names or values |

Fields travel with revisions, backups and page moves. TiddlyWiki JSON stores them in the custom `meditations-fields` property so they can be imported back without changing the original tiddler fields.

## History and backups

Select **History** on a page for its versions or in the sidebar for all pages. Click a version for a comparison or full text. **Restore version** records a new version. **⋯ → Page details** shows creation and update times. Dates are stored in UTC and shown in local time.

Changes made through the [headless interface](#headless-wiki-edits) show **Codex** in both History views. Compare and restore them like any other version.

### Back up all subwikis

Meditations automatically backs up the entire library once per local calendar day. It runs in the background on the first launch of the day or shortly after midnight if the app stays open. If the app is closed or the computer is asleep, the next launch or wake creates a backup for the current day.

The **three most recent automatic backups** live in `Backups\Automatic`. Meditations verifies a new backup before removing an older one. If a backup fails, it shows a warning under **Settings → Full backups** and retries after 15 minutes. Automatic cleanup leaves manual backups and pre-restore copies alone.

Click **Quick backup** in the sidebar or under **Settings → Full backups**. Meditations saves your current edit and writes a new, dated `.meditations` file to the `Backups` folder beside the executable. It includes every subwiki, the notepad, calendar events, page history, trash, drafts, fields, tags, favorites, saved searches, tabs and settings. Earlier backups stay in place.

Use the arrow beside **Quick backup** or **Settings → Open backups** to find the file. Copy it to another drive for protection against disk loss. The file contains readable text and should be kept private.

To load a copy, choose **Settings → Full backups → Restore all…**. For a daily backup, open the **Automatic** subfolder. Select the `.meditations` file and check the date and page count. **Restore all** replaces the entire library and its settings. Before making the change, Meditations saves your current library in `Backups` with a filename starting with `Meditations-before-restore-`. You can restore that file to undo the change. If Meditations cannot save this copy or verify the selected backup, the restore stops.

### Back up one subwiki

Use **Settings → Single subwiki backups → Create backup** to save a portable JSON file for the **current subwiki**, including earlier versions and trashed pages. Switch to the destination subwiki before choosing **Settings → Import backup**. It merges matching histories and keeps conflicting pages as copies.

### Local storage and older installations

Pages and their histories are stored in `Data\Meditations.sqlite3`. When upgrading from the separate-file version, keep `Data\Subwikis` in place. Meditations brings each previous subwiki into the shared database when you first open it or make a full backup. The original files stay in place. If you prefer to copy the entire `Data` folder, close Meditations first. There is no automatic cloud sync.

If a Windows version already created a Data folder, keep it alongside Meditations.exe. To migrate from the early browser edition, open the original project’s **index.html** in your previous browser profile. Export the wiki and select that JSON file in **Settings → Import backup**. The HTML file is a migration utility only.

## Headless wiki edits

Ask Codex to edit a page by naming the subwiki, page and change. The local helper `MeditationsWiki.exe` works directly with the existing library beside it. It never starts the desktop app, opens a window or listens on a network port. If Meditations is already open for reading, it refreshes after a change. While the editor is open, finish with **Done** before sending a write.

From PowerShell in the installation folder, use `wiki.ps1` to send one request. For example, these commands find a page and read its current text.

```powershell
(.\wiki.ps1 @{op='wikis'}).wikis
(.\wiki.ps1 @{op='search'; wiki='main'; query='Reading'}).pages
$page = .\wiki.ps1 @{op='get'; wiki='main'; title='Reading List'}
$page.body
```

To append a line to that page and inspect its revisions, use the ID and revision sequence returned by `get`.

```powershell
$change = .\wiki.ps1 @{
    op='edit'; wiki=$page.wiki; id=$page.id; seq=$page.seq
    body=$page.body + "`n- Read the next chapter"
}
(.\wiki.ps1 @{op='history'; wiki=$page.wiki; id=$page.id}).history
```

| Operation | Request |
| --- | --- |
| `wikis` | Lists subwiki IDs and names. Use the returned ID as `wiki` in every other operation. |
| `search` | Optional `query` uses the sidebar search syntax. Omit it to list active pages. Results include `total`, with `offset` starting at 0 and `limit` defaulting to 50 (maximum 500). |
| `get`, `history` | Supply `id` or `title`. Title lookup also follows aliases. History lists versions oldest first. |
| `create` | Supply a unique `title` and optionally `body`, `tags` and `fields`. |
| `edit` | Supply `id`, the latest `seq` and any of `title`, `body`, `tags` and `fields`. Omitted properties stay unchanged. Each supplied property replaces its full value. Tags are an array of strings and fields are an object of string values. |

Each changed page receives one normal revision, including pages updated by a rename. The result includes `changed`, `version`, `seq` and `referencesUpdated`. An identical save leaves history unchanged. A stale sequence, duplicate title, page in Trash or affected recovery draft stops the write. Read the latest page before retrying.

Other clients can run `MeditationsWiki.exe` with one UTF-8 JSON object on standard input and close the stream. The helper returns one JSON object on standard output with `ok` and exits with code 0 on success or 1 on failure. Failed requests include an `error` message. Use `--help` for a summary. The helper and script can be used without the desktop executable once the library exists.

## Building and testing

The repository includes the source, tests, embedded examples, artwork and documentation. `.gitignore` excludes new files by default. When adding a new source folder or resource, review it and update the list in `.gitignore`. Keep your library, backups and imports private. Avoid Git cleanup options that delete ignored files in a live installation.

The executable is C++20 with Win32, WGL, OpenGL, Dear ImGui and Windows SQLite. Artwork, starter text and dependency notices are embedded. There is no browser, .NET or JavaScript runtime in the desktop app.

The C++ sources are in `native`. Run `native\build.cmd all` from the project root with Visual Studio 2022 C++ Build Tools and a Windows SDK. This builds `Meditations.exe`, `MeditationsWiki.exe` and an isolated test executable under `build\cpp`. The bundled dependencies are Dear ImGui 1.92.5 and nlohmann/json 3.12.0. See `LICENSES.txt` for their terms and the icon licenses.

Run `.\tests\run.ps1` from PowerShell after building. It uses a new test folder, opens hidden OpenGL windows, simulates typing, exits during a pending edit and reopens the database. It checks normal restart, recovery, search, tagging, history, trash and JSON import. Tab tests cover keyboard and mouse navigation, independent Back and Forward lists, edits, pins, reading position, overflow, subwiki isolation and session restore. The suite also simulates Windows theme notifications, operates the caret controls and checks the rendered thickness, timing and steady mode across restarts in both themes. Browser and C# prototypes from this workspace are archived in `build\previous`.

Selection tests use an in-memory clipboard to check dragging across formatted text, scrolling, copying, cutting, pasting, context menus and undo without changing the Windows clipboard.

The maintenance tests scan disposable subwikis, including a 10,000-page collection. They cover all eight checks, navigation to sources, rescans after edits, cross-wiki links, and restoring ignored findings after a restart.

The Wanted articles tests cover ranking by distinct articles, repeated links, exact passage navigation, subwiki boundaries, filtering, reopening a list, creating the missing page and updating backlinks.

The references tests cover live embeds, section boundaries, cross-subwiki navigation, circular references, renames, footnote navigation and inserting and reusing citations. The statistics tests check monthly totals against known revisions, then restart and edit a page to check that the figures update.

The inline contents tests check title-based and named lists, quoted tags and headings, direct counts, date and title ordering, reversal, flat and expanded trees, circular and shared branches, title navigation, search, selection, preview, embedded lists, renames and insertion.

The full backup tests save and restore the 10,000-page collection. They also check the sidebar button, pending edits, empty subwikis, duplicate page IDs across subwikis, cancellation, damaged files, recovery copies and reopening after a restore.

The headless tests run the helper in a disposable folder without `Meditations.exe`. Run them separately with `.\tests\commands.ps1`. They cover conflicts, draft protection, Unicode text, live refresh, attribution, backups and restoring a version.

## Centralised Launcher

The **Apps → Meditations** preset runs `Meditations.exe` directly from the project root and uses that folder as its working directory. No `Latest Build.lnk` is required. Coordinate a preset change before moving or renaming either path.

1. [Build and run the isolated tests](#building-and-testing). After they pass, close Meditations and copy `build\cpp\Meditations.exe` and `build\cpp\MeditationsWiki.exe` into the project root alongside `wiki.ps1`. Leave `Data` untouched. A nested build or ZIP alone won’t update **Apps**.
2. Confirm both root files are nonempty. From the project root, verify matching hashes with `Get-FileHash .\Meditations.exe, .\build\cpp\Meditations.exe, .\MeditationsWiki.exe, .\build\cpp\MeditationsWiki.exe`. Press **F5** or refocus the launcher and check availability under **Apps**.

### Optional editions

Publish one shortcut per edition as `Launch Options\<menu label>.lnk` under the project root. Only direct entries appear. Verify the nonempty target file, arguments and **Start in** directory Windows will use, plus required assets. Rename shortcuts to relabel them and remove retired links. Avoid names starting with `.` or `~` and the reserved labels **Main Game** and **Latest Build**.

Reopen the menu to rescan. Entries sort naturally, with submenus above 12 options. The launcher rechecks links and targets at launch and disables broken options individually.

### Display name and media

The optional `Launcher Title.txt` beside the executable changes only the display name and project media label. Use one printable UTF-8 line of at most 1,024 bytes including the line ending. Missing, empty, invalid or oversized files default to **Meditations**. Press **F5** or refocus to refresh.

**Media** scans `output`, `outputs`, `generated_images`, `generated_audio`, `generated_videos`, `Art` and `Builds` recursively under the root, plus the archive folder separately. Supported nonempty images, audio and video appear newest first by modification time. Avoid entries starting with `.` or `~`, temporary, cache, backup and dependency folders, symlinks and junctions. For other locations use **Media → Folders → Add folder**. Press **F5**, refocus or wait 30 seconds with **Media** visible.

For local launcher rules, see the launcher's `README.md` and the adjacent `projects.py`, `recent_media.py` and `launcher.py`. Normal publishing requires no launcher edits. Preserve user overrides in `projects.json` and folder settings in `media-folders.json`.
