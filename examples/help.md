# xanatoo help

xanatoo is a **visual hypertext** editor — stretchtext, transclusion, dual-pane
views, and living links. This page is an ordinary markup document shown in an
in-app window.

Jump to: [Files](#Files) · [Edit](#Edit) · [Navigate](#Navigate) · [View](#View-&-layout) · [Concepts](#Concepts)

---

## Files

- **Ctrl+N** — New document (unsaved edits are kept as a draft)
- **Ctrl+O** — Open file… (type a path in the status bar)
- **Ctrl+S** — Save a local copy of an opened source
- **Ctrl+Shift+S** — Export a copy
- **Ctrl+R** / **F5** — Reload; **Ctrl+Shift+R** / **Shift+F5** / Shift+click on the Reload button — Force reload (converted files are converted again, downloaded books downloaded again). Right-click the Reload button for both
- **Shift+F1** — Help panel: explains whatever the mouse pointer is over (menus, buttons, window controls, parts of the page)
- **Ctrl+Q** — Quit (unsaved edits are kept as drafts; File → Drafts)
- **Ctrl+T** — New tab
- **Ctrl+W** — Close the focused window (panel, help, outline, detached document), otherwise the document tab. Works while typing in a text field too
- **Ctrl+Tab** / **Ctrl+Shift+Tab**, **Ctrl+PgDn** / **Ctrl+PgUp** — Next / previous tab
- **Ctrl+Shift+P** — Pop focused document out to a floating window (a full
  view: edit, select, follow links inside it); in a window, move its page
  back into a tab. The window title's **Tab** button does the same
- **Alt+F / E / O / I / V / G / B / H** — File / Edit / Format / Insert / View / Go / Bookmarks / Help menu
- **Middle-click** — On a link: open it in a new tab; elsewhere: paste at caret
- **Drag .md / .xml** — Open in a software window

Local documents autosave. Open **Panels → Document revisions** and click a
revision to switch to it. Editing an older revision adds a branch.

Export via *File → Export as XML…* or *Export as Markdown…*.

## Edit

- **Enter** — Split paragraph or list item
- **Ctrl+Enter** — New paragraph after the current block
- **Ctrl+Shift+-** — Insert horizontal rule
- **Ctrl+Shift+I** — Insert image (type a path in the status bar)
- **Drag image file** — Drop PNG/JPEG/GIF/BMP into a pane
- **Backspace** / **Delete** — Delete (merges at block start)
- **Ctrl+Z** / **Ctrl+Y** — Undo / redo
- **Ctrl+C** / **X** / **V** — Copy / cut / paste
- **Ctrl+B** / **I** / **`** / **K** — Bold / italic / code / link
- **Ctrl+A** — Select the current paragraph or text block. Press again to
  expand through enclosing structures up to the whole document.
- **Ctrl+Shift+A** — Select all
- **Double-click** / **triple-click** — Select word / block
- **Ctrl+D** — Duplicate block
- **Alt+Up** / **Alt+Down** — Move block among siblings
- **Ctrl+E** — Wrap in stretchtext
- **Ctrl+Shift+E** — Edit stretch summary
- **Ctrl+Shift+U** — Unwrap stretchtext
- **Ctrl+0** — Demote to paragraph
- **Ctrl+1** — Heading (no h1–h6 rank)
- **Ctrl+2**…**Ctrl+6** — Heading with soft depth hint
- **Ctrl+Shift+1** — Wrap block(s) in a Section
- **Ctrl+Shift+2** — Wrap block(s) in an Article
- **Ctrl+Shift+Q** — Toggle block quote
- **Ctrl+Shift+8** / **7** — Unordered / ordered list
- **Tab** / **Shift+Tab** — Indent / outdent list item

## Navigate

- **Arrows** / **Home** / **End** — Move caret
- **Ctrl+Home** / **End** — Document start / end
- **Page Up** / **Down** — Scroll by page
- **Ctrl+←** / **→** — Word left / right
- **Ctrl+F** — Find bar at the bottom of the page: matches show as you type;
  **Enter** / **F3** next, **Shift+Enter** / **Shift+F3** previous, **Esc** or
  ✕ closes it (**F3** then continues the search)
- **Ctrl+H** — Find and replace: **Tab** switches the fields, **Enter** in the
  second replaces the match, **Ctrl+Shift+Enter** replaces all
- **Ctrl+Shift+O** — Outline (headings by section depth)
- **Ctrl+K** — Search bar (hidden by default; engine button + field,
  Enter searches, Esc closes). **Ctrl+L** takes `w xanadu` / `ax electron
  spin` too (engine keywords, see the Directory's Search page)
- **Ctrl+Alt+I** — Image gallery of the page (or the cut): all its images as
  cards; click one to view it alone (←/→ step, wheel / pinch zoom, Esc back
  to the grid, again to the page)
- **Ctrl+Alt+P** — Page navigation: the `<nav>` / side bar parts of a web
  page in a dockable panel (↑/↓ select, Enter follows, Esc closes)
- **Ctrl+Alt+M** — Site map of the current web page's site (from its
  sitemap.xml): ↑/↓ move, ←/→ fold, Enter opens; **Page** shows it as a
  `sitemap:host` document. Pages you have seen show their title and a
  dot; directories count seen/total
- **Alt+PgUp / Alt+PgDn** — Previous / next page of the site map
- **Click a link** — Follow `#anchor` or open http(s)

## View & layout

- **Help → Examples** — open sample documents in the current pane
- **File → Open in Window…** — open a path in a floating window
- **Windows** (help, outline, backlinks, documents) all place the same way:
  drag a title to the left / right edge (or onto a column) to dock it as a
  side column, to the top / bottom edge as a band, drag it off again to
  float; the □ button or a double-click on a title maximizes / restores;
  **Ctrl+Alt+O** docks / floats the outline
- **Tabs** — drag a tab to reorder; drag it down out of the strip to make
  it a window (or drop it on a dock edge); **Tab** on the window title, or
  a drag of that title onto the tab strip, turns it back into a tab
- **Examples → Diff demo (v1 | v2)** — dual-pane load of `diff-v1.md` and `diff-v2.md` with diff marks on
- **Ctrl+Shift+D** — toggle diff marks (needs two independent files)

- **Ctrl+\\** — Toggle dual pane
- **Tab** (outside lists and tables) — move the caret to the next view:
  the other pane, then document windows
- **Dual pane browsing** — a link clicked in the left pane opens on the
  right; a link clicked on the right moves that page to the left and opens
  the target on the right (Ctrl+click keeps the old behaviour). Edit →
  Preferences → *Preview links on hover* also shows a hovered left-pane link
  on the right until you click it or move away
- **Esc** / toolbar **✕** — stop loading a page (remote pages load in the
  background; the pane shows a progress bar and timer)
- **Ctrl+Shift+D** — Diff marks (two independent files)
- **Ctrl+Shift+L** — Structure highlight (colour bars + kind tags on the right)
- **Drag left margin** — Reorder or reparent a block
- **Drag column gutter** — Resize column widths
- **Drag image corner** — Resize image
- **Ctrl++** / **Ctrl+-** — Zoom text (also Ctrl+wheel, keeping the text under the pointer in place). By default each site keeps its own size; **View → Zoom Applies To** switches to all pages together or each tab. The Context and Help panels zoom on their own (Ctrl+wheel over them, or right-click)
- **Click ▸/▾** — Expand / collapse stretchtext
- **Click ▸ Full Text / ▴ Summary** — Where a summary stands for a longer text
  (feed entries), show the one or the other; **Ctrl+Shift+F** does it at the
  caret, **View → Summaries** or right-click for the whole page
- **Click ▸/▾** on a list item — Expand / fold the list inside it
  (`- [+] item` starts folded); right-click a list for Fold All / Expand All,
  **Ctrl+Shift+F** folds the item at the caret
- **Click ▾ or the line beside a message** to fold it with its replies.
  Click **▸** or **Show message** to reopen it. Any replies you folded
  separately stay folded. **Ctrl+Shift+F** works at the caret.

:::stretch summary="About stretchtext"
Stretchtext collapses a passage behind a one-line summary. Click the marker to
expand or collapse. Use **Ctrl+E** to wrap the current block.

With a `:::summary` … `:::` block inside `:::stretch`, those blocks are shown
while it is collapsed, and the rest replaces them when expanded.
:::

## Concepts

xanatoo treats structure as data: headings, lists, columns, includes, and
images are nodes in a tree, not only visual decorations.

- **Transclusion** — `:::include #Target` or a path embeds another passage live
- **Dual pane** — a two-page trail: left links open on the right, right links shift left
- **XML format** — `.xml` is the canonical, lossless form of the tree
  (`.sexp` files still open, read only)

Press **F1** or **Esc** to close this window.

## Sectioning (article / section / heading)

Prefer nested **section** / **article** containers over ranked headings.
A **heading** is the title of the enclosing unit. Outline depth follows
nesting. **Enter** on a heading starts a body paragraph (not another title).
See **Examples → Article / section / heading**.

## Editable documents, locking and gamepad

There is no separate edit mode. Your own documents (local files, local
database documents, new documents) are **editable**: their page carries an
**edit strip** with the lock, save, undo / redo, clipboard, formatting,
structure, list and insert tools. Web pages and other foreign content are
read-only and have no strip; save one as a local copy to edit it.

The **padlock** at the left of the strip (or **F2**, or View → **Lock
Document**) locks a document against edits: the tools grey out and typing,
paste and structure changes are blocked, but the page keeps its strip and
does not move. Click the padlock or press F2 again to unlock. The bundled
pages (welcome, this help, the examples) start locked.

**New document** (Ctrl+N, File → New Document, or the page button next to
**+** on the tab strip) opens a blank document in a new tab, stored in the
local database at once (File → Local documents lists it); type its title
over the selected heading. Right-click **+** for New Tab, New Document,
Open File… and Local Documents.

**F11** (gamepad **X**, View → **Fullscreen**) hides the menu bar,
toolbars, tabs and the status line, and switches the window to borderless
fullscreen. Prompts and notices still bring up the status line;
right-click → **Exit Fullscreen** leaves it and restores the window frame
(a launch with `--fullscreen` stays fullscreen).

**F9** (View → **Reader Mode**, the book button) hides the page chrome of a
web page: navigation, sidebars, banners, footers, share and cookie boxes. A
line at the top says what is hidden; **Show all** brings it back. Reader mode
belongs to the view, not to the address: bookmarks and links stay the same,
and a jump or search hit inside hidden chrome leaves reader mode. Edit →
Preferences → **Reader mode by default** sets it for views not switched
themselves.

**F8** (View → **Paged Reading**) shows the page as ebook style pages
instead of scrolling: one to three text columns per spread, a bar at the
bottom with page numbers, a slider and *locations* (a position that does not
change with the font size). Turn the page with **PgDn / PgUp**, the mouse
wheel, a click on the left / right edge of the page, the bar's arrows or a
swipe; in browse mode also with ← / →. View → **Page columns** sets the
number of columns, Edit → Preferences → **Paged reading by default** the
default for views not switched themselves. See `docs/PAGED.md`.

### Keyboard (browse)
- **↑** / **↓** / **Page Up** / **Down** — scroll (no caret is shown;
  Shift+arrows still select)
- **Home** / **End** — top / bottom of the page
- **Space** or **Enter** — expand/collapse stretch or follow link under caret
- **Ctrl+[** / **Ctrl+]** — collapse / expand all stretches and lists (summaries / full texts)
- **F2** — lock / unlock the document (only on editable documents)
- **F8** — paged reading (ebook style pages instead of scrolling)
- **F9** — reader mode (hide navigation, sidebars and footers of web pages)
- **F11** — borderless fullscreen (hide menus, toolbars, tabs, status line)

### Gamepad
| Control | Action |
|---------|--------|
| D-pad | Move by line; Left/Right toggles stretch under caret |
| **A** | Activate (stretch or link) |
| **B** | Collapse stretch (or collapse all) |
| **X** | Fullscreen (hide menus and toolbars) |
| **Y** | Toggle structure highlight |
| **LB / RB** | Previous / next heading |
| **LT / RT** | Page up / page down |
| Left stick | Scroll |
| Stick click L/R | Collapse all / expand all |
| **Back** | Lock / unlock the document (when no navigation history is available) |
| **Start** | Help |

## Navigation (history & bookmarks)

- **Alt+Left** / **Alt+Right** — Back / Forward in this view: each pane
  and document window keeps its own trail (a popped-out window takes the
  tab's trail along); the History panel lists every page of the session
- **Alt+Up** (read-only pages) — Up one level: parent directory, URL path, subreddit
- **Alt+Home** — Home page (`welcome.md`; toolbar house button)
- **F12** / **Ctrl+click** a name (source files) — Go to its definition,
  asked from a language server when one is installed (clangd,
  rust-analyzer, pylsp, gopls, …; choose others in `lsp.conf` in the
  config directory), else from the project's ctags `tags` file
  (run `ctags -R` in the project)
- **Toolbar** — first row: Back, Forward, Up, Home, Reload, Find, Split pane, Trail, Heading outline, View tools (line spacing, text width, style sheet), History, Downloads, and the search field at the right when it fits. Second row: Bookmark, then the location field (Native view and Reader mode sit on the address when the page has them; the search field stays here when the first row is full). The same for every page
- **Edit strip** (on the page of each editable document) — lock, save, undo, redo; clipboard; bold/italic/link; menus for more format, structure, lists, insert
- **Services menu** — front pages of the built-in clients: Wikipedia, Hacker News, Reddit, Lemmy, Nostr, Gemini, Standard Ebooks, books and feeds
- **Ctrl+Shift+H** / **View → History** — session history panel (click to open)
- **Ctrl+Shift+B** — Bookmark or un-bookmark the current page
- **Bookmarks** menu — add/remove, list, open; **Show Bookmarks…** for the manager
- Bookmarks persist in `~/.local/state/xanatoo/bookmarks` (one URL or path per line)
- Local files and `gemini://` pages share the same session history

## Org-mode (`.org`)

Files ending in `.org` parse as an Org-mode subset: outline headings
with optional `TODO`/`DONE` keywords and `:tags:`, lists and checkboxes,
pipe tables, `#+BEGIN_SRC` / `QUOTE` / `EXAMPLE`, `[[link][desc]]`,
and `#+TITLE` / `#+AUTHOR`. Tags live on the node (`Node.tags`);
TODO keywords use the heading node's `src`; `:CUSTOM_ID:` becomes the stable label.

## Gemini (gemtext + gemini://)

- **`.gmi` / `.gemini`** files parse as gemtext (headers, `=>` links, lists, quotes, pre).
- **Ctrl+L** / **File → Open URL…** — focuses the **location field** in the menu bar
  (path or `gemini://`); press **Enter** to open.
- With **XANATOO_GEMINI** (default ON), the client fetches over TLS (port 1965) and
  shows the page in **browse mode**. Relative `=>` links resolve against the
  current capsule URL. Status **10/11** input requests reopen the URL bar with a
  `?` query for you to complete. Build without the client: `-DXANATOO_GEMINI=OFF`.


## Handheld / gamepad

- `--fullscreen` / `-F` — borderless fullscreen (R36S launcher uses this)
- `--ui-scale N` or `XANATOO_UI_SCALE` — enlarge ImGui chrome (auto 1.35 when width ≤720)
- **Right stick** software cursor · **A** click · **B** right-click
- **LB+A** activate under caret · **LB+B** collapse stretch
- **D-pad** move · **Left stick** scroll · **Back** history/browse · **Y** forward · **X** fullscreen · **Start** help

- **F3** — toggle on-screen virtual keyboard

## Website cookies

Open **Panels → Cookies** to see cookies for the current HTTPS site or select
another site. The panel shows the names sent on the most recent cookie-bearing
request to that site during this run. **Reveal values** shows stored values and
previews the Cookie header for the current page. You can suspend cookies for
the whole site, enable or disable individual cookies, or delete them. When
cookies are enabled for a site, it can set a deleted cookie again.

To transfer a cookie from your own browser session, open the signed-in site
and find its cookie table in Developer Tools.

- Chrome or Chromium: **Application → Storage → Cookies → site**.
- Firefox: **Storage → Cookies → site**.

Use the Name and Value fields from one row. From the Xanatoo source checkout,
pipe the helper directly to the importer. Paste the name and value separately
when prompted. Repeat for each cookie.

```sh
bash tools/export-cookie.sh | xanatoo --import-cookie https://old.reddit.com/
```

The helper reads the fields you paste, hides the value at the terminal, and
writes one `NAME=VALUE` line to the pipe.

Import a Netscape-format export such as a `yt-dlp` cookie file with:

```sh
xanatoo --import-cookies https://old.reddit.com < cookies.txt
```

The file import selects cookies for that host, including matching
parent-domain cookies, and preserves their paths and expiration times.
Entries with no expiration persist until removed or replaced.

For a single-cookie import, use the exact destination host and port. The URL
path scopes the cookie (default `/`). Single-cookie imports persist until you
remove them or the site replaces them.

Both imports enable cookies for the specified origin. Reload the page after
importing or changing a cookie. Xanatoo keeps persistent values in an owner-only
database and sends them on foreground requests over verified HTTPS. This
feature requires a native HTTP build with SQLite.
