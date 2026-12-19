# Passages: bookmarks, selections, transclusion

Design note. Slices 1 to 3 below are implemented (`locator.hpp`,
`app_passage.cpp`), the rest is the plan. Bookmarks, selections, the
"part of a document as a document" view and image crops are one concept with
different lifetimes and presentations, so they should share one address
format and one data path.

## Terms

- **Passage**: a part of a document: a point, a text range, a node, a section,
  a rectangle of an image.
- **Selector**: how a passage is named, durable and independent of the session
  (`id:intro`, `text:…`, `rect:…`).
- **Locator**: an address: base document + selectors. A plain string, so it
  fits everywhere a URL does (location bar, history, bookmarks, links).
- **Extent**: a selector resolved against one loaded document (`NodeId`,
  `Caret`s, a rect). Session data, rebuilt when the document changes.
- **Cut**: showing a passage *as* the document (what "transclusion" meant in
  the request). **Embed**: the existing `Transclude` node, a cut placed inside
  another document.

| Thing | What it is |
|-------|------------|
| Selection | an Extent held by a pane, live, not stored |
| Bookmark | a stored Locator + a record (title, quote, revision) |
| Link | a Locator in a document |
| Cut | a pane showing a Locator |
| Mark / overlay | a pane showing an Extent on top of the whole document |
| Embed | a Locator in a `Transclude` node or an image `src` |

The verbs convert between them: selection → "Copy address", "Bookmark",
"Show only this"; bookmark → open as cut or as mark.

## Address syntax: pipes *and* fragments

Decision: both, with different meanings and the same selectors.

- `|selector` **cuts**: the result is the passage, as a document of its own.
- `#selector` **points**: the result is the whole thing, scrolled to the
  passage with the passage marked. This is what a fragment means on the web
  anyway.

```text
book.md|id:intro               section as a document
book.md#id:intro               whole book, at the section, marked
hn:item?id=42#id:101           discussion item, pointing to comment 101
book.md#intro                  same; a bare fragment is a label (as today)
book.md|id:ch3|text:the%20best,of%20times  range inside a section, cut
book.md|id:ch3#text:the%20best,of%20times  section cut, range marked
book.md|source-raw             source file bytes, shown as literal text
book.md|source-xml             current semantic tree as restricted XML
map.png|rect:0.2,0.1,0.3,0.3   crop, usable as an image anywhere
map.png#rect:0.2,0.1,0.3,0.3   whole image, region framed
doc.md|id:fig1|rect:0,0,.5,.5  crop of an image inside a document
book.pdf//page:12#rect:…       thumtoo pipes keep working in the chain
```

Rules:

- Pipes apply left to right, each to the result of the one before. Selectors
  are typed by what they apply to (document or image), so an image node
  selected from a document takes `rect:`.
- `source-raw`, `source-xml` are **view transformations**
  without payloads. They currently stand alone (not combined with cuts or
  fragments). Up/back from one returns to the rendered document. They keep
  the underlying semantic document and its edit history unchanged, and the
  source view itself is read-only. `source-xml` serializes the
  current in-memory tree, including edits. `source-raw` reads the local file's
  bytes from disk (which may predate unsaved edits) or the cached decoded text
  of a fetched HTTP/Gemini response. Service adapters that construct a tree
  directly, and other sources without a retained body, show an unavailable
  notice instead. This is not a general binary/hex viewer. When the tree
  holds text the format cannot express (invalid structure, such as text on
  a section), the serialized views start with a warning note naming those
  nodes.
- At most one `#`, and it comes last.
- Payloads are percent-encoded (`/`, `#`, `?`, `|`, `%`, spaces). `text:`
  stays encoded in `Selector::value`, since its grammar splits on `,` and `-`
  first.
- The pipe separator is `|`. URLs may carry it only percent-encoded
  (RFC 3986), so it cannot be mistaken for part of a URL path, as `//`
  could (`https://web.archive.org/web/2020/https://x.org/`). Still, only
  known selector names count as pipes: the parser strips `|<known>:…`
  segments from the right end, and a stray `|` (`?family=A|B`) stays in the
  base. Local paths spell a `|` of a file name `%7C` (`file_url`). Pipes are
  never sent to a server.
- `//` was the separator before; `parse_locator` still reads it (bookmarks,
  history, links in saved documents), with the old rules: the scheme's
  `//` and a longer run of slashes (`file:///pics///gallery`, a directory)
  stay in the base. `format_locator` writes `|`.
- In a Markdown table cell, a `|` of an address is written `\|` (GFM).
- `#foo:bar` with an unknown name, or matching a label exactly, stays a label.
  HTML ids may contain colons.
- Selector names follow thumtoo's Location model (`//page:12`). xanatoo needs its
  own small always-built parser: `XANATOO_THUMTOO` is optional and thumtoo's
  pipe kinds are a closed set. Thumtoo pipes are no selectors, so they stay in
  the base: `book.pdf//page:12#rect:…` has the base `book.pdf//page:12`.
- HTML compatibility is input and output aliasing. `#heading`, `#:~:text=…`
  and media fragments `#xywh=` are accepted, as thumtoo accepts `#page=` and
  rewrites it. A `#text:` address can be emitted as `#:~:text=` so that a
  copied link works in other browsers.

## Selectors

| Selector | Applies to | Meaning |
|----------|------------|---------|
| `id:LABEL` | document | node by `Node.label` / heading anchor, as `jump_to_href` |
| `path:0.2.1` | document | child-index path, as `section_stable_key`; fallback for unlabelled nodes |
| `text:[prefix-,]start[,end][,-suffix]` | document | text range, grammar of the web's text fragments |
| `text:prefix-,,-suffix` | document | point between two contexts (empty start) |
| `line:N`, `line:N-M` | text / source file | lines as the file is written (1-based, `x.cpp#line:120`); bookmarks in such files use it |
| `rect:x,y,w,h` | image | fractions of the oriented image |
| `at:x,y` | image | point, same units |
| `item:N` | collection | one item (later) |
| `rev:ID` | anything | pin to a revision (later, `docs/REVISIONS.md` phase 5) |
| `page:N`, `archive:…` | thumtoo | part of the base |

Choices behind this:

- **No `NodeId`, no span index in addresses.** NodeIds last a session; span
  boundaries move when formatting changes. Text is addressed by content, which
  also survives re-fetches of foreign pages that we cannot give stable ids.
  This follows the W3C Web Annotation quote selector and text fragments.
- **`selector_for` picks the shortest robust form**: `id:` when the selection
  is exactly a labelled node, otherwise nearest enclosing label + `text:`
  (`|id:ch3|text:…`). This keeps addresses short and makes matches local.
- **Long ranges keep only start and end**, which is the reason for the
  text-fragment grammar over a full quote.
- **`rect` uses fractions, not pixels**, because the image is seen at many
  resolutions (tile scales, thumbnails) and the same content may exist in
  several sizes. Input alias `#xywh=` takes pixels and percent.

## Data

Plain data and free functions, pure parts unit-tested without SDL:

```cpp
enum class SelectorKind : uint8_t { Id, Path, Text, Rect, At };
struct Selector { SelectorKind kind; std::string value; };

struct Locator {
  std::string base;                // what buffers, caches and fetches see
  std::vector<Selector> pipes;
  std::optional<Selector> point;   // the `#` part
};
Locator parse_locator(std::string_view);   // total: no selectors → all base
std::string format_locator(const Locator&);
bool locator_up(Locator&);
Resolve resolve_node(const Document&, NodeId within, const Selector&, NodeId&);
Selector node_selector(const Document&, NodeId);
```

Text (slice 3):

```cpp
struct TextQuote { std::string prefix, start, end, suffix; };
std::optional<TextQuote> parse_text_quote(std::string_view);
std::string format_text_quote(const TextQuote&);
Resolve resolve_text(const Document&, NodeId within, const Selector&, Selection&);
Selector text_selector(const Document&, NodeId within, const Selection&);
```

Matching runs over a flat text of the scope (whitespace collapsed, ASCII
lower case). `text_selector` keeps a short range whole and a long one as its
first and last four words, then adds context words until the match is unique.
An empty selection gives a point (`prefix-,,-suffix`).

Still planned, with images (slice 5), the Extent that a mark or cut holds:

```cpp
struct Extent {
  enum class Kind : uint8_t { Whole, Node, Text, Rect } kind;
  NodeId node;           // Node, Rect (the image), Text (enclosing block)
  Selection text;        // Text
  FRect rect;            // Rect
};
```

**The pipes are view state, not buffer identity.** `Locator::base` is the only
thing buffers, doc keys, drafts, caches and fetches see. All pipe parsing
happens once, at the top of `navigate_pane`. Consequences:

- `book.md` and `book.md|id:intro` share one `DocBuffer`. A cut needs no
  reload, and edits in a cut are ordinary edits of the document.
- `is_*_url` dispatch never sees a pipe.
- `Pane` holds the selectors (`locator`, valid while `locator_buf == buf`),
  the resolved `cut` and the marked ranges (`marks`, `Selection`s).
  `pane_address` gives the address for the location bar, history and
  bookmarks, `pane_cut` is what layout uses.
- Local pages are addressed as `file:///abs/path` (`file_url.hpp`:
  `'%'`, `'#'`, `'?'`, space and control bytes percent-encoded, so a
  filename never reads as a selector). `pane_address` and
  `push_nav_history` spell them that way (`page_address` /
  `canonical_address`); `navigate_pane`, link clicks and command-line
  arguments decode `file:` back to the path before anything touches the
  file system. Buffers keep plain paths. Bookmarks and history saved with
  plain paths still match (`same_page`).

## Presentation

**Cut.** Section Focus filtered layout to one Section / Article
(`layout(..., focus_section)`, the outline stays complete). A node cut is the
same thing, generalised:

- Per `Pane`, for any block. Section Focus is a cut the outline picks
  (`Pane::section_focus`) and shows up in the location bar.
- A section cut still shows the headers of its parent sections, as Section
  Focus always did.
- Text ranges (slice 4): blocks from start to end, clipping the first and last block at
  the carets (layout input: `Extent`, not `NodeId`).
- Images (slice 5): a source rect at draw time, in the pane, on the Image node and in
  the gallery's single-image view. Same decode and tile cache, no new image.

**Opening a block.** The document context menu offers Open Article, Open
Section (the innermost one around the pointer), Open Block ▸ (the whole
chain from the paragraph or the grip's block outwards, "Article · First
Post", so nested articles are told apart), each also "in New Window", and
Copy Block Address ▸. They navigate to `page|id:LABEL` (or `|path:…`,
`node_selector`), a history stop in the same view; hovering an item outlines
its block. Tabs keep no view state of their own (a tab is a buffer), so the
"new" variant is a document window on the same buffer, which keeps the cut.
Select Block ▸ is that same chain: each item selects the block's text,
from its first character to its last (`node_range`). The Edit menu's
Select Block still selects only the text node at the caret. Helpers:
`cut_blocks`, `block_kind_name`, `block_title` (locator.hpp),
`open_context_block` / `select_context_block` / `block_address` (app).

**Gallery.** `|gallery` is a view pipe like `|source-xml`: the pane shows
the images of what the pipes before it select (the whole page without any)
instead of the page, `|gallery|item:N` one of them on its own.

```text
page|gallery            every image of the page, as a grid of cards
page|gallery|item:7     the 7th, filling the view (zoom, pan, step)
page|id:photos|gallery  the images of that section or collection
page|gallery#item:7     the grid, scrolled to the 7th card
```

- The items (`gallery_items`, `gallery.hpp`, pure) are the Image nodes and
  inline image spans (for both, a linked original before the picture in the
  page, so `<li><a href=big.jpg><img src=small.jpg>` is found by its link), links
  to images and bare image URLs in running text, in document order, each
  picture once. A Collection scope steps in its view sort. `item:N` counts
  from 1 in that order; it is a position, so it can name another picture
  once a fetched page changes.
- The grid is a derived document (`gallery_document`: a Collection of cards)
  in `Pane::source_doc`, like a source view, and as read-only. Card size and
  layout are the usual collection view settings. It is laid out and drawn
  with the sheet's `gallery` role as paper and ink (`GalleryStyleScope`;
  black in the default sheet), which also fills behind the single image.
- The single image is drawn into the pane's rect (`app_gallery.cpp`). Zoom
  and pan are view state (`Pane::gallery`), never in the address. Mouse,
  wheel, touch (pinch, pan, swipe) and keys act on the view under the pointer
  or with the focus, so split views and document windows each have their own.
- Clicking an image or a collection card in a page opens
  `page|gallery|item:N` (a card: `page|<collection>|gallery|item:N`) in
  the same view, with a history entry; Back returns to the page. Stepping
  (←/→, swipe, edge zones) replaces that entry instead of adding one, so Back
  never walks through the images one by one. Single steps wrap around:
  Next on the last image shows the first, Prev on the first the last
  (Home / End do not wrap).
- The Prev / Next edge zones light up the same way on hover: a radial glow
  from the middle of the left / right edge with ◀ / ▶, or ↺ / ↻ when the
  step wraps around to the other end.
- Up (Esc, the toolbar Up, the top strip — a band in the middle of the
  view's top edge, in the grid as well, lit by a radial glow and ▲ while
  hovered): image → straight back to the
  page, scrolled to the image when the gallery was of the whole page or one
  collection (`gallery_up_address`); otherwise the page at what the gallery
  was of (`page|id:photos|gallery` → `page#photos`). The grid is not a
  level on the way: the image view's top-right button (or `g`) opens it as
  `page|gallery#item:N`, and Up from there goes to the page as well. View → Image Gallery
  (Ctrl+Alt+I) toggles it for what the view shows. When that view has
  pictures, the address bar shows the same action as a gallery icon.
- An http(s) image address on its own (`is_image_address`) is a page of
  just that image (`image_url_document`) and opens as
  `URL|gallery|item:1`: from the address bar, and for image links that are
  not among the page's images. Image addresses never go to the system
  browser.

**Up.** `page_up_url` handles pipes before `up_url`:

```text
book.md|id:ch3|text:x  →  book.md|id:ch3#text:x  →  book.md|id:ch3
                         →  book.md#id:ch3  →  book.md  →  directory
```

So the last pipe turns into `#`: the first Up shows the surrounding context
with the passage still marked and in place, the next drops the mark. The
step from cut to whole document needs no fetch and no reload, as the buffer is
shared. It keeps the passage on its spot on screen with `Pane::view_anchor`.
Back returns to the cut through the normal per-view `nav` history.

**Mark / overlay.** `Pane::marks`: text ranges drawn over the page like the
selection, in the `mark` colour of the page style. A `#text:` point marks its
range. A `#id:` / `#label` / `#path:` point names a block, not text: its box is
framed and lightly washed (`Pane::mark_box`, `mark_box_rect`; a message's card
with its header), as a browser styles `:target`. A `|text:` pipe cuts to the
smallest block holding the range and marks the range in it, until slice 4
clips the cut. A click in the view drops the text wash (`dismiss_text_marks`);
the address keeps its `#…` and a framed block stays framed.

Bookmarks inside the page are drawn the same way, in the style's `bookmark`
colour (`Pane::bookmark_marks`, `update_bookmark_marks`): ranges washed, a
reading position as a ribbon at its caret. They are found again when the
page, its layout or the bookmark list changes, and while typing only after a
pause of 400 ms (hidden until then, as the old offsets would wash the wrong
text). A bookmark that is also the `#` passage gets only the `mark` wash.
Each one also gets a ribbon in the left margin, before the block's drag grip
and level with its first line (`bookmark_icons`; several on one line sit side
by side). The ribbon is what takes the clicks, so the text stays plain text.
Hovering it shows the title and quote, a click selects the passage, and a
right-click opens its menu: Select Passage, Go to Bookmark (the `#` address),
Show Only This (the point turned into a pipe, `cut_address`), Copy Address,
Remove Bookmark, Show Bookmarks…. The scrollbar gets a tick per bookmark,
placed from the layout or, off the materialised band, from the estimated
block position that the section ticks use.
They show by default; View → Bookmarks in the page and Preferences turn them
off (`ViewSettings::bookmark_marks`). The toolbar star is lit when the page
or a passage in it is bookmarked, its tooltip counts the passages.

Later the marks become one list of `{Extent, role}`: one draw path for `#`
targets, bookmarks, search hits, and images (a frame over the image, in the
pane and the gallery's single-image view).

- Generalises the `SplitTrail` wash and the selection wash.
- Bookmark roles come from `DocStyle` as well.
- Scrollbar ticks like the chapter marks; a click on the margin ribbon
  selects the passage (done).
- `#` targets clear on the next click or navigation; bookmark marks follow a
  View toggle (done).
- Remote pages get their `#fragment` when the fetch lands, marked as well.

**Embed.** `Transclude` targets become Locators. Image `src` accepts a
Locator, so `![](map.png|rect:…)` works. Since an embed always cuts, the
existing `:::include path.md#Heading` keeps working and means `|id:Heading`.
The `:excerpt` summary becomes a `text:` selector in the same way. A click on
an embed opens the cut; Up from there is the context.

## Reader mode

Reader mode hides the page chrome of a web page (navigation, sidebars,
banners, footers, share and cookie boxes). It is **view state, not a
selector**, so `//readermode` does not exist:

- Pipes select a passage of the document. Reader mode decides how the whole
  document is shown, like a fold or zoom.
- In the address, a reading preference would get into history, bookmarks and
  copied links, and whoever opens your link gets your preference.
- It needs no answer to the open identity question of foreign pages (a URL
  can return different content on each fetch, `docs/REVISIONS.md` phase 3):
  there is only one document per fetch either way.

The page is parsed **once**, with the chrome kept and marked:

- `html_min` with `drop_chrome` + `chrome_nodes` turns chrome blocks into
  `NodeKind::Chrome` containers (`summary` = what it is: "navigation",
  "sidebar", "footer", …). What lies around `<main>` / the lone `<article>`
  becomes "page header" / "page footer"; a region that only wraps one other
  (`<header><nav>`) takes its role. Chrome inside running text, list items or
  table cells is still dropped, as are hidden and screen-reader-only text,
  `alt=""` images and tracking pixels. A `<form>` that holds `<main>`,
  `<article>` or `<h1>` (ASP.NET pages) is content.
- `Pane::reader` (unset = `ViewSettings::reader_mode`, off by default) is
  passed to layout through `LayoutEngine::set_hide_chrome`. Layout leaves
  the Chrome nodes out and puts a notice at the top: "Reader mode: 3 parts
  of the page hidden (banner, sidebar, footer) · Show all", whose box
  (`LayoutResult::chrome_notice`) takes the click. The outline drops headings
  inside chrome the same way (`collect_outline(…, skip_chrome)`).
- Toggling keeps the top line in place (`view_anchor`) and drops the height
  hints, since the heights around the chrome change.
- Selectors resolve against the whole document in both modes, so `path:` and
  `text:` stay the same. A jump (`expand_ancestors_for_node`) or a find hit
  inside hidden chrome leaves reader mode first (`reveal_chrome`), as a jump
  into a folded section unfolds it.
- Saving a web page as Markdown or XML keeps the regions as native
  blocks (`:::chrome role="navigation"` … `:::`, `(chrome :role "…" …)`,
  `<chrome summary="…">`), so a dump of what is in memory reads back the
  same and reader mode works on the saved file. Org and gemtext have no
  such block and write the chrome as ordinary content.
- "related" is the role of boxes of links to other pages ("Related Links",
  "You May Also Like", Outbrain / Taboola widgets): found by class / id
  parts or by the box's first heading, and only when at least half of its
  text is links (`is_related_block`). Like navigation and sidebars it goes
  to the Page panel when that is open.

Later: a marker where each region was hidden ("▸ navigation") to open just
that one, as for a folded section; a default per host.

## Bookmarks

The `bookmarks` file stays line-based and plain, with no SQLite dependency,
since Locators fit the existing URL-per-line format. Optional tab-separated
`key=value` fields follow the URL, so old files stay valid:

```text
book.md|id:ch3|text:the%20best,of%20times	title=Chapter 3	quote=…	rev=…	at=2026-10-31
```

`App::bookmarks` becomes `std::vector<Bookmark>`
(`loc`, `title`, `quote`, `rev`, `created`). `quote` keeps the passage text
for display and for re-anchoring, and `rev` is the content id of the revision
seen, where a store exists.

- Ctrl+Shift+B (Bookmarks → Bookmark Selection / This Page) bookmarks the
  selection when there is one, else the page (a second press on a bookmarked
  page removes it). Bookmarks → Bookmark Reading Position bookmarks a point at
  the caret (a position in a book). Selection and position bookmarks carry the
  title of the enclosing section and the quote (`‸` at a point).
- `is_bookmarked` stays "this exact address"; the toolbar star also lights up
  when the page has bookmarks inside it (done).
- Bookmarks panel: grouped by document, each row shows title + quote; the
  panel can show a miniature cut, a passage card from `docs/BRAINSTORM.md`.
- Opening picks mark by default (context first), with "Open as cut" beside it.

## When the document changes

Resolving returns:

- **Exact**: one match.
- **Moved** (with `text:`, slice 3): found elsewhere, several matches (the nearest to the old position
  wins), or found only with fuzzy matching.
- **Lost**: not found. Never delete the bookmark: open the whole document,
  flash the status, and show the stored quote. With a `rev` the old text can be
  shown from the revision store, for local documents.

Passages are found again in `refresh_views_of_buf`; slice 3 adds the
`mark_dirty` debounce for Extents, rather than kept up to date through edits. Later, persistent text
units (`docs/REVISIONS.md` phase 4) replace matching for local documents. The
address format does not change: `id:` can then hold a unit id.

## Slices

Each is useful on its own. 1 to 3 are done:

1. `parse_locator` / `format_locator` + unit tests, including the
   web.archive.org and `hn:item?id=1` cases. No behaviour change.
2. `navigate_pane` splits the Locator; `#id:` on local and remote pages;
   `|id:` as per-pane cut (Section Focus moved to `Pane`); `page_up_url`
   steps; location bar and history carry the full address. Sections can then
   be bookmarked through the existing file format.
3. `selector_for` / `resolve_selector` for `text:`; `Pane::marks`; bookmark a
   caret or selection; `Bookmark` record; panel with quotes.
4. Text range cuts (clipped first and last block). "Show only this" on a
   selection; Copy address.
5. Images: `rect:` / `at:` in pane and gallery image, drag-select a region,
   `src` with a Locator.
6. Embeds through Locators; `rev:` pinning with the revision store; link index
   and backlinks over all Locators (`docs/BRAINSTORM.md` §6).

## Open questions

- Should a real cut drop the headers of parent sections? It would read more
  like a document of its own; Section Focus wants them as context.
- Bookmark marks show by default, with a switch to turn them off. Is a
  wash per bookmark too loud on a heavily bookmarked page?
- Editing inside a cut of a *foreign* document stays impossible (`browsing`),
  but should a cut across two sections be editable at all at the seams?
- `Transclude` of a `Transclude`: cuts go through the same depth limit and
  cycle check as today?
- Multiple marks in one address (`#a#b`)? Not planned; a set of passages is a
  collection of bookmarks, not an address.
