<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com> -->

# UI structure and drawing order

The desktop UI takes the classic GNOME 2 HIG as a useful baseline: predictable
window controls, visible interactive targets, restrained chrome, and consistent
keyboard/mouse behaviour. The dock/tile model is intentionally more flexible.

## Navigation and layout menus

- **View → View Source** switches the current pane between the rendered
  document, raw source and XML. It reuses the loaded document
  (including database-native and unsaved documents) instead of opening a
  second page or fetching the remote URL again. Source representations are
  read-only pane-local projections, not edits to the underlying buffer.
- **Layout** holds page columns, collection layout, split/tile arrangement,
  margins, text width, line spacing, justification and style sheets. **View**
  holds reading modes, document/source representations and viewing overlays;
  edit-only **Format** remains reserved for document formatting actions.
- Vertical lines beside the scrollbar show how far selected text, saved
  highlights, notes with text ranges and find matches extend through the
  document. Half-triangles mark the start and end of the selection.
  Bars mark chapters and sections, sparks mark new items, ribbons mark
  bookmarks, bubbles mark point notes, and a bent arrow marks the reply target.
  Hover over a marker to identify it or click it to jump there.
- **View → Headings on the scrollbar** toggles the section markers
  (`ViewSettings::heading_ticks`); bookmark, annotation and search markers
  stay.
- Right-click a document **tab** to select it, move it into a document window
  or close it. A document window's **Tab** button (right of the title, left
  of the roll-up box) moves that window back to a tab. Right-click the title
  for the same command on that *specific* window, even when another window
  has focus. A finger on the title drags the window, so the button is the
  touch control. Moving a view preserves its own navigation history, source
  projection, scroll and selection. Utility panels (Bookmarks, Styles, etc.)
  cannot be converted into tabs.
- The centre tile-divider badge/right-click menu offers **Swap Panes** and
  **Join Left/Right** (or **Top/Bottom** in stacked mode). Join collapses the
  split while retaining the selected side's view and history. A Trail hover
  preview is reverted first; pending fetches for the discarded side stop.
- A link's right-click menu has **Open Link in Trail View**: it switches the
  centre to Trail (resuming a matching suspended trail) and opens the link in
  the second tile, the page holding the link staying in the first. From the
  second Trail tile it acts like a click; from the other independent tile or a
  document window that page moves to the first tile first.

## Editable documents

There is no global edit mode. A document is editable or not by what it is:
local files, `db:` documents and untitled buffers are; foreign content (web
pages, HTML, pandoc imports, cached pages), source views, invalid XML and
binary files are not (`pane_read_only`).

- Every view showing an editable document has an **edit strip** on top of
  its page, inside the tile or document window (`Pane::head_h`, reserved by
  `place_centre_rows` / the document-window layout from `edit_bar_h`). The
  main toolbar and tab strip never change with the page, so nothing above
  the page jumps when an editable document opens; the strip itself marks
  the page as editable.
- Strip groups (`edit_bar.hpp`): lock · save · undo · redo | cut · copy ·
  paste | bold · italic · link · more formatting | structure | lists |
  insert. A group wraps to the next row whole; the app and the ImGui strip
  compute the rows the same way (`edit_bar_rows`).
- **Lock** (the padlock, F2, View → Lock Document) makes an editable
  document read-only without taking its strip away: the tools grey out, the
  page does not move. The lock belongs to the buffer and its current path
  (`DocBuffer::lock_set` / `lock_path` / `lock_choice`); following a link
  to another page falls back to the default. Installed data (`data_dir()`:
  welcome, help, examples) starts locked, everything else unlocked.
- On the tab strip, the tab of a document that takes edits now (editable
  and unlocked, `buffer_takes_edits`) is green, with a green overline when
  selected; read-only and locked documents keep the grey tab and yellow
  overline (`Palette::doc_tab_edit*`, `UiState::tab_editable`).
- Links and images opened in background tabs are highlighted in amber
  until you switch to each tab for the first time.
- While text to speech is reading a document (paused counts; finished
  does not), its tab is a stronger rose, with a thick rose rule along
  the bottom of the handle and a speaker icon the size of a toolbar
  glyph (`icons/svg/speech.svg`, `Palette::doc_tab_speech*`,
  `UiState::tab_speech`). That mark wins over the green, amber and
  service tints until reading ends.
- Centre tiles' strips are the `UiPanelLayer::EditBar` layer (under every
  floating window). A document window shows its strip's tools only while it
  is focused (they draw in its `FindBar` layer as `##find_bar/edit_strip`);
  unfocused it paints a plain band of the same height. A tool on another
  view's strip focuses that view first (`UiFrameResult::edit_bar_view`).
- Service pages have a **service strip** in the same place instead (see
  "Service strips"); a page never has both, since service pages are
  read-only.
- **Restore closed tab** (Ctrl+Shift+T) reopens the most recently closed
  tab. Repeat to reopen earlier tabs from this session. Ctrl+Alt+T cycles
  the current task item while editing.
- **New Tab** (Ctrl+T or "+" on the tab strip) opens a blank page and
  focuses the empty URL bar.
- **New document** (Ctrl+N, File → New Document, the page button beside
  "+" on the tab strip) opens a blank document in a **new tab**, already
  stored in the local database (`db:`, listed under Local documents) with
  its title selected to type over; it never replaces the page in view.
  Right-clicking "+" offers New Tab, New Document, Open File… and Local
  Documents.


## Service strips

Pages of a native service (Hacker News, Lobsters, Discourse, 4chan, Stack
Exchange, Bluesky, Flarum, LessWrong, Digg, Usenet, Wikipedia, Reddit,
Lemmy, Matrix, Nostr, YouTube, PeerTube / Odysee / Dailymotion /
media.ccc.de, Internet
Archive, Wayback, and Gemini / Gopher / Spartan / Nex / Finger hosts) have
a **service strip**
on top of the page, where an editable document has its edit strip
(`Pane::head_h` with `Pane::head_service`, from `pane_head_h`). It replaces
the "Hacker News: Top · New · Best · …" lines the generated pages used to
start with (`NodeKind::Chrome` navigation regions): those pages carry no
navigation rows any more.

- `service_bar(address)` (`service_bar.hpp`, pure) derives the strip from
  the address alone, so it is there while the page loads and stays the same
  across all pages of the service. Each service describes its own:
  `hn_service_bar`, `forum_service_bar` (with the per-site
  `forum::*_service_rows`), `nntp_service_bar`; the smaller ones are in
  `service_bar.cpp`. Native refs (`hn:`, `wikipedia:`) and the services'
  web pages (`https://news.ycombinator.com/`, `https://lobste.rs/…`,
  `https://en.wikipedia.org/wiki/…`, via `native_url_for`) get the same
  strip; its links keep the page's form (web pages link to web pages,
  native views to native refs). Matrix: the page's homeserver room
  directory (plus matrix.org, and the room on an event page); Nostr:
  Recent, Groups, and the relay's groups on a group page. Small-net hosts get one strip per host
  (name, front page, a colour from the host).
- Contents: the favicon and name (opens the front page, `home`), a
  separator, the sections with the page's own highlighted (`current`);
  further rows start with their label (Digg's "Sort" and "From"). Links
  that do not fit go into a "»" menu, so the reserved height
  (`service_bar_height`: one row per `ServiceRow`) always fits.
- Language: a Wikipedia strip has a combo after the name
  (`ServiceBar::languages`). It lists the usual languages, plus the
  page's own when that code is not in the list. Choosing one opens the
  same title in that language (`wikipedia:de:Title`; English stays
  `wikipedia:Title`). The title is not translated. A web page of
  Wikipedia opens the web address. The name stays "Wikipedia"; the
  combo shows the language.
- Search: the engine that claims the address (`engine_for_address` over the
  enabled engines) gets a field on the right of the first row; Enter opens
  `search:<engine>:<query>`. A search's result page keeps its service's
  strip (`service_address`: the search's target, or for JSON engines the
  first service address among the engine's `sites`), with no section
  marked. An Internet Archive search is the exception: the strip is built
  from the search address itself (`archive_search_bar`), so Sort, Type and
  In stay marked. A new query from that field keeps those choices; a query
  from an item page starts over.
- Date: the Wayback Machine's strip (`ServiceBar::snapshot_url` set) has a
  date field in place of the search; Enter opens the snapshot nearest the
  typed date (`wayback_ref_for_date`: 2015, 2015-03, 2015-03-01, …).
- Colour: `ServiceBar::color` (a service's own accent, else
  `service_color_for(id)`, a hue from the id) tints the strip, draws its
  bottom line and tints the service's tabs (`UiState::tab_service_color`;
  the green editable tab wins). The active tab fades from a white
  highlight at its top into the strip's tint at its bottom, so it runs
  into the strip without a seam; other active tabs fade into their usual
  selected face (`shade_tab_fade`, ui.cpp). Inactive tabs fade the
  other way, from their face down to a darker foot (towards
  `Palette::shadow`), like the active tab's shadow falling on them.
- Message order: a page with messages or listing entries to order gets a
  combo left of the search field (As Served, Newest First, Oldest First,
  Top Score, By Author; those the page has no keys for are disabled). The
  same choice is in View → Message Order and the document's context menu
  ("Order Messages"). It is remembered per service, not per page; see
  docs/dev/CONTENT.md "Message order".
- Layers as for edit strips: centre tiles draw `##edit_bar/svc<view>`
  (EditBar), a focused document window `##find_bar/service_strip`; an
  unfocused window paints a tinted band. A link or search on another view's
  strip focuses that view first (`UiFrameResult::edit_bar_view`).
- Old snapshots taken before the strip still show their in-page rows.

## Page strip

A page document (PDF, DjVu, comic; `docs/FIXED_LAYOUT.md` "Page viewer")
gets a strip of its own under the edit / service strip
(`Pane::head_sheet`, one service row high, part of `head_h`):

- « ‹ [page] / N › » (arrows swapped for Right to Left), the page field
  jumps on Enter;
- Scroll · Single · Spread · Overview (a combo when narrow);
- − [Fit Width / Fit Page / 25 % … 400 %] +;
- Options: First Page Alone, Right to Left;
- the current page's label on the right.

`Ui::sheet_bars` draws it from `UiState::sheet_bars` (`UiSheetBar`, filled
in `app_frame.cpp`) as `##edit_bar/sheet<view>`, in a floating window as
`##find_bar/sheet_strip`. Every control sends `UiCommand::SheetSet` with a
small argument (`mode:spread`, `fit:page`, `zoom:in`, `page:12`, `next`,
`rtl`, …) that `sheet_command` (`app_sheets.cpp`) applies to the focused
view.

## Toolbar states

- The icon row is Back, Forward, Up, Home, Reload, Find, Split, Trail,
  Heading outline, View tools, History and Downloads. The search field sits
  at the right end of that row when the buttons leave room for it.
- The address row starts with the bookmark ribbon, then the location field.
  When the icon row is too narrow, the search field stays at the right of
  the location field.
- Ordinary toolbar actions have no button frame until hover; they rise on
  hover and sink only while pressed. Toggles that retain the same graphic
  stay recessed while on (native view, outline, history, downloads, the
  edit strip's lock and the contextual reader/outline/navigation/site-map
  buttons).
- Location-field buttons: **Heading outline** (`outline` icon) whenever the
  page has headings, **Page Navigation** (`navigation` icon) for `<nav>` /
  sidebar regions, page links, or native service shortcuts. Both buttons
  can appear side by side.
- The document tab's right-click menu restores normal menu item spacing and
  window padding instead of inheriting the tightly packed tab-strip style.
- **Split Panes** becomes **Join Panes** with a different icon while the
  independent two-pane arrangement is active, without remaining recessed.
  That toolbar action keeps the left/top pane when joining. For an explicit
  choice use the divider's **Join Left/Right** (or Top/Bottom) context menu.
- The bookmark button uses an outlined ribbon when the current address is
  unbookmarked, and a filled ribbon when bookmarked. Both states use the
  same flat/hover face. A bookmark on *another passage* of the current page
  does not change the button. Reload uses an opposing-arrows icon, distinct
  from Stop.

## URL bar suggestions

- The suggestion list opens when the location field has text. It shows up
  to eight matches from open tabs, bookmarks and recently visited addresses.
  Selecting a populated address (including with **Ctrl+L**) shows recent
  suggestions. Typing filters addresses and bookmark/tab titles
  case-insensitively. Matching and ranking
  are local; typing does not contact a search engine.
- **Up/Down** chooses a suggestion, **Enter** opens it (or switches to its
  existing tab), and clicking a result does the same. Without a selected
  suggestion, Enter navigates to the text as entered, completed: **Escape** or **Tab**
  dismisses the list without navigating. A new edit or focus reopens it.
- Typed text without a scheme is a web address: `example.com/x` and
  `localhost:8080` open as `https://…`. A path starting with `/`, `./`,
  `../` or `~/` (also `.` / `..`, Windows `C:\`) opens as a `file://` URL,
  relative ones against the working directory; a `#` after it starts the
  selectors as usual. A bare name that names an existing file or a bundled
  example (`notes.md`, `welcome.md`) still opens that file. Keyword
  searches (`w xanadu`, `? query`), `#…` and other text with blanks stay as
  typed (`complete_location`, pure part `complete_typed_address` in
  `file_url.hpp`).
- Visited URLs are added to the existing `minibuf-url.history` ring in the
  state directory. It is bounded to 200 distinct recent addresses and obeys
  `--no-save`; the per-pane Back/Forward history remains separate.

## External URL drops

- Dropping a URL from another application navigates the view directly under
  the pointer. With two centre panes, either side can receive the drop;
  linked Trail navigation does not redirect it to the other pane. A document
  floating window also accepts drops, while utility panels block drops onto
  pages behind them.
- SDL text drops accept plain URLs and the first URL in a `text/uri-list`
  (ignoring blank/comment lines). A `file://` URL to a local path is decoded
  and opened as a document. Regular file drops still open documents in
  windows, and dropping images onto a document still inserts at its caret.
- SDL supplies the drop coordinates.

## Bookmarks

- Bookmarks live in folders: `Bookmark::folder` is a `/`-separated path
  ("Video/YouTube", "" = top level). Folders are listed explicitly too, so
  empty ones survive (`bookmark_folders` table, `#folder<TAB>path` lines
  in the exported text file); a bookmark's folder and its ancestors are
  always in that list (`bookmark_folder_list`, util.hpp). Folders sort
  part by part, case-insensitively.
- Bookmarks menu: folders as submenus, then the loose bookmarks (newest
  40 per level).
- Bookmarks panel: Bookmark Page / New Folder / filter on top, then a
  folder tree with counts. A click on a bookmark opens it (middle-click:
  new tab); a click on a folder makes it the target of Bookmark Page and
  New Folder (click again, or the empty space below the rows, for the top
  level). Drag bookmarks and folders onto a folder (or the empty space)
  to move them. Right-click: Open in New Tab, Rename… (inline field; a
  folder name with `/` nests), Move To ▸, Copy Address, Remove; on
  folders Bookmark Page Here, New Subfolder…, Remove Folder (its contents
  move up one level, nothing is deleted). The filter lists matches flat,
  each with its folder. No rows appear or vanish while dragging, so the
  list never jumps under the pointer.
- The margin-icon menu of a passage bookmark has Move To ▸ as well.
- Commands: `MoveBookmark`, `RetitleBookmark`, `NewBookmarkFolder`,
  `MoveBookmarkFolder`, `RemoveBookmarkFolder` (two-part args joined by
  `\n`); systems `move_bookmark`, `retitle_bookmark`,
  `create_bookmark_folder`, `move_bookmark_folder`, `remove_bookmark_folder`
  (app_nav.cpp), stored in one transaction by `store_bookmark_changes`.
- Next (docs/BRAINSTORM.md): a site button in the URL bar with that
  site's bookmarks and subscriptions, and an "On this site" group in the
  menus.

## Native panels and ImGui

- A panel that can be docked, detached, resized, or maximized is a `FloatWindow`.
  `float_stack` drives both painting and hit-testing; no separate ImGui title
  bar or independent ImGui placement is allowed for that panel.
- Rich forms (Reply, Bookmarks, Annotations, Nostr, Lemmy) use borderless ImGui
  content in the native panel client rect. All title bars, close/maximize
  buttons, docking and resizing remain native.
- Preferences is an application settings **dialog**, not a dockable work panel.
  Main menus, toolbars, context menus, tooltips, and the virtual keyboard are
  also ImGui chrome rather than `FloatWindow`s.
- A main menu can be **torn off** into the Menu panel (`WindowRole::Menu`):
  click the raised handle along the bottom of the menu, or middle-click its title
  in the bar. The panel opens where the popup was (clamped below the
  toolbars) and docks like any other panel. It holds one menu at a time;
  tearing off another menu swaps the contents and keeps a docked panel where
  it is. Format / Insert show a hint while browsing.
- Native mouse/touch routing consults `Ui::captures_point` with the frontmost
  `FloatWindow` at the pointer. A hidden embedded widget cannot intercept a
  frame/title click on a native-only panel or on another embedded panel.
  Popups and dialogs remain above all native frames.

## Help panel

**Shift+F1** (Panels / Help → Help Panel) opens a dockable panel
(`WindowRole::HoverHelp`, docked right by default) that explains the
element under the pointer; F1 stays the keyboard reference. Inside its own
client area the text holds still so it can be read and scrolled.

- Texts: `src/ui_help.cpp`, one table of topics (Markdown body, `|`
  separated lower-case keys). Pure and unit-tested
  (`tests/ui_help_tests.cpp`, which also lists the keys the app derives
  itself — add new `@` keys there).
- ImGui widgets: built with `IMGUI_ENABLE_TEST_ENGINE`; `ui.cpp` defines
  ImGui's item hooks (no test engine is linked). While the panel is open
  (`Ui::set_hover_tracking`) `ImGuiTestEngineHook_ItemInfo` keeps the
  hovered widget's label; `ui_help_keys` turns it into keys: the `##id`
  (trailing digits dropped), the visible text, the text without a trailing
  `(…)` remark. Icon buttons (`tool_button`, `tool_menu_begin`) and tabs
  (their hook fires before `ItemAdd`) note their id with
  `note_hover_help`. A new menu item needs only a topic whose key is its
  label. Without a topic the panel shows the label and the tooltip.
- Canvas chrome: `hover_help_key_at` (`app_hoverhelp.cpp`) gives `@` keys
  from the same hit-tests as the clicks / cursor (title zones, resize
  edges, dock separators, status line, tile divider, scrollbar, gallery and
  page chrome via `gallery_help_key` / `page_help_key`, `App::hover` for
  page content); panel bodies are `@panel:<session name>`.

## Paint order

1. Document panes, including overlays, footnotes, scrollbars and page chrome.
2. Centre tile split chrome, then the find bar of a focused centre view (of a
   document window: right after that window's page).
3. All native floating/docked frames and client content, back to front. Each
   embedded ImGui form is submitted immediately after its owning native frame;
   nested ImGui child windows remain part of that form. Resize grips between
   docked neighbours are drawn after the panels.
4. Fixed status line (on top of a floating frame that extends too far down),
   and transient docking preview / native hover tooltip.
5. ImGui menu bar, toolbars, popups, settings dialog, and other non-panel
   draw lists, rendered in `Ui::end_frame` above the SDL chrome.

`Ui::prepare_render` finalizes ImGui draw lists after `run_chrome`, before
`draw_floats`. The `ui_panel_layer` classifier recognizes the embedded
panel roots (and the find bar) and their child windows. Tooltips and popups remain foreground
ImGui windows. Each render pass receives only its selected
draw lists, preserving their native FloatWindow z-order.

## Pointer ownership and input stacking

- Every UI frame synchronizes the embedded ImGui root windows **and their
  children** with native `float_stack` back-to-front order. Non-panel ImGui
  chrome retains the foreground layer.
- The frontmost native role under the pointer is compared with the ImGui
  window from the previous frame's hit-test. When they disagree, an obscured
  embedded editor cannot receive mouse-down, motion, or wheel events. The
  next ImGui frame masks that mouse position as unavailable to suppress
  hover/tooltips over the hidden form. Mouse-up still reaches ImGui so an
  interrupted widget drag cannot leave its button stuck.
- Touch and native mouse cursor selection use the same ownership check as
  mouse presses. A gamepad-driven pointer is likewise masked while its native
  foreground window hides a form.
- The gamepad's software cursor hides after `kStickCursorIdleMs` (3 s)
  without gamepad input (any button, stick past the deadzone, trigger) and
  reappears on the next input (`note_stick_use`, `stick_cursor_visible`).

The vendored-ImGui regression exercises two overlapping native panel bodies,
each with a child, and swaps their stacking order without focusing them. It
also verifies that standalone chrome windows stay out of the panel layers.
Desktop checks should still cover actual mouse down/up, wheel and cursor
transitions while dragging floating windows over Reply/Bookmarks/Nostr/Lemmy.

## Resize affordances

- Tile split: horizontal resize pointer for side-by-side panes, vertical for
  stacked panes. The Compare overview remains a scroll handle, not a resize
  handle; the divider badge opens the tile menu.
- Dock edge: horizontal or vertical pointer at the border facing the document.
- Two panels sharing a dock: a small dotted grip at the internal separator.
  Dragging changes the two neighbours' relative lengths; other panels and
  the outer dock width/height do not change. The shares are saved in the
  session and scale with the main window.
- Shaded (rolled-up) docked panel: no resize edges and no separator grips
  next to it; a side column gives its height to the open panels, a band
  gives its width (`dock_slices_shaded`). A band of only shaded panels is a
  single title strip high and cannot be resized until one is rolled out.
- Undocked window: its right/bottom edges and lower-right corner show the
  matching resize pointer. Resizing keeps the pointer shape until release.
- ImGui text inputs and other widgets retain their own I-beam/hand pointers;
  native pointers are never forced on top of an ImGui-owned hit area.

The pure `dock_slices_tests` exercise distribution, resizing, minimum lengths
and invalid persisted weight fallback; `ui_panel_layers_tests` verifies exact
embedded-window/child classification and excludes popups and chrome. A second
test, `ui_panel_imgui_tests`, produces actual vendored ImGui draw lists and
checks parent, child and dialog classifications along with overlapping window
input order. Interactive SDL/ImGui overlap testing still needs a desktop build.
