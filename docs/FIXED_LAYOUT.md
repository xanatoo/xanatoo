# Fixed-layout documents (PDF, DjVu, comic archives)

PDF, DjVu, CBZ, CBR, CB7 and CBT files open as ordinary xanatoo documents.
Each page of the file is one `Page` node. Bookmarks, history, sessions,
the outline, passages and paged reading all work as they do on any other
page, so a PDF needs no viewer mode of its own.

thumtoo (`external/thumtoo`, see `docs/dev/CONTENT.md` "Images through thumtoo") does
all the file work: page lists, page sizes, outlines and rendered tiles. Its
cache (`$XDG_CACHE_HOME/thumtoo`) is shared with galapix and biltoo, so a
book opened in one of them is already tiled for the others.

## Document model

```
Document  (meta.title = file name)
  Page              pages before the first outline entry
  Section  level 1
    Header "Chapter 1"
    Page ...
    Section level 2
      Header "1.1"
      Page ...
```

- `NodeKind::Page`: `src` = thumtoo page URI (`file:///a.pdf//page:3`,
  `file:///a.cbz//archive:001.png`), `width` / `height` = the page's
  layout size in thumtoo's pixels (PDF at 144 dpi), `alt` = page label
  (number, or the member file name for archives), `label` = `page-N`.
- The outline (PDF and DjVu) becomes nested Sections. An outline entry
  opens its section in front of its target page. Archives have no outline.
- Archive members are sorted by name in natural order (`natural_less`:
  `p2` before `p10`). Packers store members in any order.
- Page nodes serialize everywhere:
  - Markdown: `:::page src="…" width=W height=H id="page-N" alt="…"`
  - S-expression: `(page :label … :src … :width … :height … :alt …)`
  - XML: `<page … width= height=>`

  A saved copy therefore stays a valid document that points at the file.

### Never guess a size

A page's size has to come from thumtoo. If thumtoo cannot size a page, the
page is replaced by a paragraph saying it could not be read. Nothing ever
lays it out as a square or assumes the size of its neighbours. For the same
reason, `read_fixed_layout` waits until every page is sized before the
document exists. A slow first open is better than a layout that later
jumps. The sizes are stored in thumtoo's Store, so the second open is fast.

Sizing per format:

- **PDF:** `ensure_pdf_page_sizes`, one pass over the file.
- **Archives:** one bulk `prepare_paths` pass, so a solid RAR is extracted
  once.
- **DjVu:** a `request_size` probe per page.
- Any page these passes miss is probed on its own.

## Layout and drawing

- **Layout** (`layout.cpp`, `case NodeKind::Page`): the page takes the
  full column width, and its height follows the aspect ratio. It is pushed
  as a `PositionedImage` with `page_w` / `page_h` set, so it never goes
  through `ImageCache`, has no resize handle and no hover preview.
- **Style role `page`:** `space-after`, `background` (the paper shown
  before tiles arrive) and `border`.
- **Raster** (`render.cpp`): the pane raster holds only the sheet and its
  frame.
- **Tiles** (`app_pagetiles.cpp`): tiles are drawn over the raster every
  frame, so an arriving tile never invalidates the raster.
  - thumtoo's LOD layer does the planning: one `TileLoader` per page URI,
    one `TileSession` per (pane, page) and the global `TileScheduler`.
  - The scheduler's wake hook only records when to pump.
    `pump_page_tiles` pumps it from the frame loop.
  - Coarser tiles are drawn first as stand-ins, then exact tiles over them.
  - Views, textures and loaders that go unused for a while are dropped.
- **Paged mode** (`paginate.cpp`): a `page` atom that has content above
  it on the current page starts a new page, so every sheet begins its own
  screen page. Sheets taller than the screen page are already scaled down
  to fit by the existing image handling. A document the page viewer takes
  (below) never paginates: there, View → Paged switches Scroll ↔ Single.

## Page viewer

A document made only of pages (plus their outline sections and the
notices of unreadable pages; an empty caret paragraph is fine) is shown by
the page viewer instead of the text layout: sheets on a desk, zoomable,
one page or a spread per screen, or an overview of every page.

- **Pure layout** (`sheets.hpp` / `sheets.cpp`): `sheet_pages(doc)` finds
  the pages (empty = not a page document); `layout_sheets` turns pages,
  `SheetSettings` and the view size into a plain `LayoutResult` (page
  images with `page_w`, Section / Header boxes at their first page's slot,
  so the outline and links to sections keep working) plus `slots`, the
  stretches a page turn moves to. Tested in `tests/sheets_tests.cpp`.
- **Modes** (`SheetMode`):
  - *Scroll*: pages below each other, scrolled freely. Default for PDF /
    DjVu, at *Fit Width*.
  - *Single*: one page per screen-high slot, centred. Default for comics
    (archive members), at *Fit Page*.
  - *Spread*: two pages side by side, scaled to the same height and
    touching. The first page stands alone (*First Page Alone*, on by
    default), and so does a wide page (a double-page scan); pairing goes
    on after it. *Right to Left* swaps the pair and the turn direction.
  - *Overview* (`Grid`): every page as a thumbnail with its label, one
    slot per row. A click (or Enter on the framed page) opens that page in
    the mode the overview came from, at that mode's zoom; Esc goes back.
- **Fit** (`SheetFit`): Width, Page (the whole page or spread in the
  view), or a zoom (screen px per page px, 5 %–1600 %). Ctrl+wheel and the
  View zoom commands zoom about the pointer / the view centre; in the
  overview they change the thumbnail size. Zooming past the view widens
  the canvas: `SheetView::scroll_x` pans it (drag, Shift+wheel, a thin
  thumb along the bottom). An anchor (page + relative point) keeps the
  spot under the pointer across a relayout.
- **Turning**: PgUp / PgDn / Space, ← / →, a click in the outer quarter
  of the view, or the wheel. In a slot taller than the view the wheel
  scrolls first and turns at the edge (throttled, so a fling does not
  skip pages). Home / End, `g` toggles the overview.
- **State** (`app.hpp` `SheetView`, per pane; `app_sheets.cpp`): the
  page list is cached per buffer (`doc_gen` and the node count; a loaded
  buffer replaces its document without a new `doc_gen`); settings reset to
  the defaults when another document comes in. `layout_sheet_pane` is
  called first by `layout_one`; `draw_sheet_view` paints the desk (style
  role `gallery` background), the sheets (role `page`) and then the tiles
  with `draw_page_tiles(…, scroll_x)`. Pipes (`source_doc`), the gallery
  and the image view never use it.
- **Remembered** (`state_dir()/pages.conf`, `SheetMemory`): mode, fit /
  zoom, the options, thumbnail size and the current page per document
  (the `pane_address` base), least recently used dropped beyond 500. The
  overview saves the mode it returns to. Read on first use, restored when
  a view first lays out the document; a change is merged into the file
  (re-read first, other processes write it too) two seconds after it
  settles and at shutdown (`flush_sheet_memories`). Nothing is written
  with `--no-save`.
- **Pointer**: a hand over a turn zone / overview page and the move
  cursor while panning, from the same hit-test as the click
  (`sheet_click_at`, `sheet_cursor_at`).
- **Touch** (`app_touch.cpp`, `TouchMode::SheetPinch`): two fingers zoom
  (the overview: thumbnail size) about the page point between them, which
  follows the midpoint (`sheet_pinch_begin` / `sheet_pinch`). One finger
  pans across a wide canvas; in Scroll / Overview it scrolls with fling
  as anywhere. In Single / Spread it pans within the slot instead, and a
  swipe that goes on 48 px past the edge turns the page on the lift
  (sideways: left = next, mirrored with Right to Left; up / down: next /
  previous, entering at the near end; `sheet_touch_pan` / `_end`). Taps
  go through the pointer path (turn zones, opening an overview page).
- **Page strip**: a bar under the edit / service strip
  (`Pane::head_sheet`, part of `head_h`; `docs/UI.md` "Page strip").

## Opening

- `is_fixed_layout_path` covers local files only, by extension. They are
  foreign, so always read-only (`is_foreign_path`).
- Navigation (`open_page`) reads the file on a fetch worker (service
  "Pages", with the usual loading indicator).
- **Web:** an http(s) answer that `fixed_layout_response_name` accepts (a
  PDF / DjVu / comic MIME type, or a generic binary type with such a file
  name; never text or HTML) and `fixed_layout_supported` can show streams
  into `cache_dir()/documents/<fnv>.<ext>` (`web_fetch`, `WebPagesFile`);
  `fetch_page` then opens that copy as pages. The address stays the web URL;
  the title is the server's file name. `Content-Disposition: attachment`
  does not prevent it. Right-click → **Download Link** (`FetchPurpose::
  Download`, `start_download`) saves to Downloads instead. A cancelled view
  stops the transfer (`FetchShared::abandoned`); the size limit is 2 GiB.
- The copy is reused: `<fnv>.name` (written last) records the title, and
  a later fetch of the URL, also after a restart, opens the cached file
  without a request (`cached_pages`, which also refreshes its mtime for
  the 1 GiB pruning). A second fetch of a URL whose copy is still being
  written in this process (the Context panel's preview beside the view)
  aborts its own transfer and waits for that copy (`PagesInFlight`); it
  fetches after all if the first one was cancelled. There is no
  revalidation: a changed file at the same URL shows the old copy until
  the cache is pruned.
- Right-click a displayed web PDF and choose **Save PDF…** to copy the
  cached original to a path of your choice without fetching it again.
  The file dialog suggests the server's filename in Downloads. The save
  action refuses to overwrite an existing file.
- `load_doc` (tabs, session restore) reads synchronously.
- Without thumtoo (minimal ports) the file shows an error page, and
  `app_pagetiles.cpp` is a stub. Android's thumtoo has MuPDF (PDF, EPUB),
  DjVuLibre and libunarr (solid RAR), cross-built per ABI by
  `nix/android-imagelibs.nix`; no Tesseract OCR there.

## Open items

- CBZ double-page spreads split into two pages (a thumtoo matter).
- `#page:N` selector, and `//page:N` cutting the view to a single page.
- Progressive loading: show the sized prefix while the rest is probed.
- The synchronous `load_doc` path (tabs, session restore) blocks the UI
  while a large file is sized for the first time.
- PDF links, text selection and search from thumtoo's text / OCR layers.
- PDF zoom floor from the page profile (`decide_zoom_floor`) instead of
  the fixed `-2`.
- Coarser-tile `src_uv` is truncated to whole pixels.
- Web documents are fetched again on every visit (no conditional request);
  the stable cache name lets thumtoo reuse sizes and tiles when unchanged.
- No byte progress for a web document while it streams (only the loading
  indicator).
