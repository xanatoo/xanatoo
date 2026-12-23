# TODO — xanatoo

## Status (2026-12-23) — keyboard focus and scrollbars

- The app and ImGui each kept their own keyboard focus. `App::key_window`
  (`app_focus.cpp`) is now the only record and `sync_focus` keeps ImGui's
  text field in step with it. `KeyFocus` and `panel_focus` are gone.
- Fixed: typing in a focused panel went to the page; pressing a document
  window's title lit it but left the keys with the previous view; the
  annotation note lost the keys at each autosave; typing right after Ctrl+L,
  Ctrl+K or a click could reach the page; Escape in a field or menu also
  acted on the page.
- Any press raises its window. Escape closes a document window only when
  that window has the focus.
- Every scrollbar has the same width, position and look.
- Touch: scrolling the page with a finger no longer takes the keys from an
  active text field, and Back in a gallery goes to the text field, prompt or
  panel that has the keys first. Checked with synthetic SDL finger events
  under Xvfb; not on a device (on-screen keyboard, real Back button).
- The address and search field take the keys from a focused ImGui panel
  again (Ctrl+L, Ctrl+K, new tab); clicking the active tab gives the page
  the keys.
- Shortcuts follow one rule wherever the keys are (`shortcut_scope.hpp`).
  Ctrl+W closes what has the focus, also from its text fields; it no longer
  deletes a word in path prompts (Ctrl+Backspace does). Ctrl+S in the style
  sheet manager saves the sheet.
- Closing the style manager keeps unsaved source; closing Annotations or
  switching tabs saves a note edit still waiting for its autosave.
- Escape in a prompt no longer closes Help or the Outline instead, and
  cancelling a new link or citation removes it again.
- ImGui fields use the typed letter for Ctrl+Z etc., not the US key position.
- Escape leaves a multi-line field (note, reply, style source) and keeps
  its text. A single-line field still reverts (vendored `InputTextEx`).

## Status (2026-12-21) — message folding

- The plan was to fold whole reply branches independently of display
  order. The shared thread layout now resolves parent IDs within each
  thread and counts all loaded descendants.
- Click the triangle or the line beside a message to fold it and its
  replies. The byline keeps its links and gains **Show message** with
  the reply count. Opening it preserves nested folds. Ctrl+Shift+F
  works at the caret. Folding leaves the document unchanged.
- `xanatoo_tests` passed 19902 checks, including an offline HN item.
  In Xvfb, checked nested folds, the comments heading, keyboard toggles,
  finding a hidden reply, typing at a folded caret and folding a long
  read-only message with the byline scrolled off screen.

## Status (2026-12-21) — Hacker News profiles

- Native view selection now respects `rel=external` after import, including
  new tabs and Trail. The HN profile link keeps its HTTPS address.
- Profiles show recent activity. The strip switches between Activity,
  Submissions and Comments, with 20 entries per page. Firebase supplies
  the profile even when Algolia cannot return the activity. The profile
  and favorites links open the web pages.
- `xanatoo_tests` passed 19846 checks. In Xvfb, opened
  `hn:user?id=bpbp-mango`, followed the web profile and went Back,
  opened the web profile in a new tab, switched to Submissions and
  Comments and followed Older to the second page of comments.

## Status (2026-12-20) — Wikipedia language menu

- A Wikipedia service strip has a language combo after the name. It lists
  the usual languages, and the page's own code when that is not in the
  list. Choosing one opens the same title in that language
  (`wikipedia:de:Title`; English stays `wikipedia:Title`). The title is
  not translated. On a web page the combo opens the web address. The
  strip name stays "Wikipedia".
- `xanatoo_tests`: 19798 passed, 0 failed. The combo was not checked in
  the window.

## Status (2026-12-19) — reference directory

- `examples/directory/reference.md` now has reading rooms, curated link
  lists (FMHY and others), manuals and more of the small web. New URLs
  were fetched with the app User-Agent and kept when the response held
  the page text. The FMHY blog feed returned entries. Not opened in the
  window.

## Status (2026-12-19) — document window Tab button

- A document window's title has a **Tab** button, left of the roll-up box.
  It runs Move Window to Tab for that window (`UiCommand::PopIn` with the
  window's buffer id). The title's right-click menu still does the same.
- A finger on the native title is a drag (`TouchMode::Direct`), so the
  long-press menu does not open there. The button is a tap, the same path
  as Close and Maximize.
- `xanatoo_tests`: 19740 passed, 0 failed. The button was not checked
  in the window or on a device.

## Status (2026-12-19) — heise newsticker site hints

- `sites/heise.xsite` for heise.de. The newsticker has no `<main>` and
  one `<article>` per story, so the reader kept the menus, the ad slots
  and the heise+ banner in the page. The title, the day headings and
  the teasers are the content. `HEI_*` / `NewAdModule` and the in-feed
  banner are dropped. A story page still uses its single
  `<article id="meldung">`; "Lesen Sie auch" is related.
- Checked with `xanatoo_tests`: 19739 passed, on a fixture shaped like
  the live newsticker and a story page. Not checked in the window.

## Status (2026-12-19) — Speech keeps playing in the gallery

- Opening an image from the gallery (the grid or one picture) used to
  end Text to Speech. The address pipes change on the same page, and
  that was treated as a passage change.
- The gallery now hides the text the way another tab does
  (`SpeechReader::away`): reading goes on, with no highlight or Follow,
  and coming back adopts the passage on screen. A passage change while
  the text is showing still stops it.

## Status (2026-12-19) — Speech panel spoken-text copy

- The Text to Speech panel's right-click menu has **Show Spoken Text**,
  on by default. It hides or shows the panel's copy of the sentence being
  read: the reading card, or the one-line title when the panel is short.
  The status row and the controls stay. The choice is `speech_text` in
  `view.conf`. The menu opens before anything is read, so the copy can be
  hidden then too.
- **Show the Spoken Text** is now **Jump to Spoken Text**. It still moves
  the page to the sentence. **Show Page and Follow** is unchanged when the
  page is gone.
- `xanatoo_tests`: 19705 passed. The panel was not checked on screen.

## Status (2026-12-19) — Select Block levels

- The document context menu's Select Block is a submenu of the same chain
  as Open Block (innermost block outwards, "Paragraph · …", "Section · …").
  Choosing one selects that block's text. Hovering still outlines the
  block. A block with no text (an image) reports that and leaves the
  selection alone.
- Edit → Select Block still selects only the text node at the caret.
  With no chain (a source view, the footnote strip) the context item
  does that too.

## Status (2026-12-19) — Android page noise after shade or app switch

- Opening the notification shade or switching away left the page as a band
  of GPU noise. Scrolling redrew it. The chrome stayed intact. On the
  Fire HD 10 the shade pauses the activity and resizes the surface
  (1200x1356 ↔ 1200x1812); SDL keeps the EGL context, so no
  `RENDER_DEVICE_RESET` arrives, and the pane raster stays `valid` after
  its render-target contents are gone.
- `DID_ENTER_FOREGROUND` never reaches `SDL_PollEvent`. SDL only calls
  event watchers for it. The old release in the poll loop did not run, and
  a frame drawn while the context was unbound could mark a new raster
  valid. A watcher now records pause and resume. The next foreground frame
  drops the rasters. A resize or render reset does too. Paused frames do
  not draw.
- Confirmed on the Fire HD 10: notification shade and Recents, then a
  screenshot. The welcome page stayed readable, and logcat showed
  "redrawing the page after a surface loss" on resume.

## Status (2026-12-19) — Tab bar touch clicks

- A finger tap on New Tab (and on a tab) was ignored. Those items overlap
  the close button, and ImGui drops a click on the first hover frame.
  A mouse has already hovered; the synthesized touch was tagged as a mouse,
  so the press and the first hover were the same frame.
- `imgui_sdl3.cpp` now tags SDL touch-mouse events as a touchscreen. ImGui
  then hovers for a frame before the button, and the tap lands. An ordinary
  button still clicks either way. `tab_touch_tests` covers both.
- Not tried on a device.

## Status (2026-12-19) — View → Overscroll

- View → Overscroll (also Edit → Preferences; `overscroll=` in view.conf,
  on by default) lets a scrolling view move past the last line until that
  line sits about a third of the way down, two thirds of the way up.
- The space below the page is a desk (the style's margin colour, or the
  paper shifted toward the chrome with faint rules) with a shadow at the
  page's edge. The scrollbar darkens past the page and a mark shows where
  the page ends.
- Paged reading and the page viewer keep a hard end. Speech Follow still
  pads its view when Overscroll is off.

## Status (2026-12-19) — SDL3 only

- SDL3 is the only window, input and renderer backend. The `XANATOO_SDL3`
  option, the SDL2 find/link path, and the compile of the vendored ImGui
  SDL2 backends are gone. `src/imgui_sdl3.cpp` is the ImGui adapter.
- R36S packages are `xanatoo-r36s`, `xanatoo-r36s-portmaster` and
  `xanatoo-r36s-portmaster-zip`. `sdl3-r36s` is still the cross-built
  SDL3 library. The eoan SDL2 packages and the `libSDL2` link stub are
  gone, and the launcher no longer preloads a device SDL2.
- Native `nix develop -c xanatoo-test`: 19656 passed, 0 failed. The R36S
  cross build and `nix flake check` were not run.

## Status (2026-12-19) — DuckDuckGo result links

- `dd {query}` fetches `https://html.duckduckgo.com/html/?q=`. That GET
  wraps every hit as `//duckduckgo.com/l/?uddg=<encoded URL>&rut=…`.
  `/l/` is HTTP 200: a script `location.replace` and a noscript meta
  refresh, so the destination never loads.
- Import now replaces those hrefs with the `uddg` URL (`ddg_direct_url`).
  A POST of the same form returns direct links, but search fetches are GET.
  `kd=-1` (Redirect off) was not applied; the GET page still has to be
  unwrapped when the parameter is absent.

## Status (2026-12-19) — toolbar: bookmark on the address row, search on the right

- The bookmark ribbon moved off the icon row onto the address row, in
  front of the location field.
- The search field sits at the right of the icon row when the navigation
  buttons leave room for it (its usual width, including the gap at its
  left). On a narrower window it stays at the right of the location field.

## Status (2026-12-19) — picture EPUB open speed

- After the memory fix, opening a picture EPUB no longer got the process
  killed, but the first layout froze the UI for seconds. HTML `<div>` is
  not a node, so every page image is one sibling run, and each page
  remeasured that whole run on the UI thread.
- One `layout()` now plans each sibling run once. HTML `width`/`height`
  and markdown `{width= height=}` stay on the image, and layout uses them
  without opening the file. An import cached before that (`native 1`) is
  not rewritten. Unknown sizes come from `stbi_info`; libvips
  (`probe_image_file`) runs only when stb cannot read the file. JPEG axes
  swap for EXIF orientations 5–8.
- The memory fix still stands: header sizes, thumbnails in the view,
  64 MiB texture budget on Android (desktop 256), newest texture kept.
  The native reader writes each image out and drops it before the next.
- Local debug open of the Incal omnibus, native reader, dummy video:
  cold import reached the event loop in about 2.4 s at 155 MB, and the
  cached markdown kept `width`/`height` on all 2281 images. A cached
  reopen was idle in about 1.3 s at 128 MB, including one with the
  sizes stripped back off (the import already on a device). Not tried
  on a device after this change.

## Status (2026-12-17) — Speech Follow in the upper third

- Follow places the spoken line one third of the way down the source
  view (`kSpeechFollowPlace`), and leaves two thirds of a view of space
  past the last line so the end of a passage can sit there too. Other
  uses of `scroll_caret_to_center` stay on the vertical middle.

## Status (2026-12-17) — touch scroll speed

- A touch fling takes its speed from the finger event's own timestamp.
  Samples closer than 4 ms share one estimate, so a relayout that handles
  a queued burst at once no longer divides by a 1 ms processing gap, and
  the 80 ms rest test uses that same clock.
- While the finger or the fling is scrolling a pane, a relayout (images
  arriving, the virtual band moving) keeps the gesture's scroll delta and
  adds only the anchored caret's document-y change.

## Status (2026-12-16) — `|` pipe separator

- Passage pipes are spelled `page|id:x|text:…` instead of `page//id:x`.
  URLs carry `|` only percent-encoded, so a cut no longer looks like part
  of a URL path. `format_locator` writes `|`; `parse_locator` still reads
  `//` (old bookmarks, history, links). `file_url` encodes a `|` in a file
  name as `%7C`; a typed path splits at `|` as at `#`.
- Markdown tables read GFM's `\|` (a `|` in a cell, also in link targets
  and code) and write it for `|` in a cell.
- Thumtoo's own pipes (`book.pdf//page:12`, `//archive:`) are unchanged.
- Later: drop the `//` reading once saved addresses are migrated.

## Status (2026-12-15) — Internet Archive search order

- `search:archive:` now uses archive.org's own relevance order (title
  matches first) instead of the most downloaded. The service strip on a
  search page offers Sort, Type and In; the address keeps them
  (`?sort=&type=&field=`). A new search from that field keeps the
  choices. Collection and uploader member lists stay in download order.
- Existing `search:archive:` bookmarks change from most-downloaded to
  relevance. Still the first 40 hits, no paging.

## Status (2026-12-14) — LessWrong footnotes

- Footnote marks in a LessWrong post (`<a href="#fn1">[1]</a>` into
  `<li id="fn1">`) were resolved against the site root and then rewritten
  to the bare `lesswrong:` address. The post HTML is now parsed against
  the post's own page, and those marks become footnotes.

## Status (2026-12-14) — Android downloads

- A finished download on Android 5.1+ is copied into the public Downloads
  collection. Android 5.1–9 register it with DownloadManager (system
  notification and the Downloads app; storage permission, prompted on 6–9).
  Android 10+ uses MediaStore Downloads and a download notification.
  Progress shows in a low-importance notification while bytes arrive.
- The Downloads panel Open button, and a click on a finished row, reads
  the file in xanatoo (a saved PDF opens as pages). Dir still opens the
  folder. Copy path stays on the right-click menu.
- Not tried on a device. Desktop behavior is unchanged apart from the
  panel click opening the file instead of copying its path.

## Status (2026-12-12) — Wayback captures by date

- `wayback:*/URL` (first capture per month) and `wayback:2015*/URL` (per
  day) list captures from the CDX API; View → Archived Copies by Date.
- The Wayback strip now also shows on loaded snapshots
  (`web.archive.org/web/<ts>id_/…`): « Year / ‹ Month / date / Month › /
  Year », the year's captures, all years, Newest, Live page, and a date
  field in place of the search. Checked under Xvfb with xanadu.com.
- Fixed: typed or strip `wayback:YYYYMM…/URL` addresses were completed to
  `https://wayback:PORT/…` (ports now have at most five digits).
- Open: steps take the nearest capture, so sparse pages may not move; exact
  previous / next capture would need a CDX lookup per snapshot. No
  address-bar button (the strip and View menu cover it).

## Status (2026-12-11) — Remote image loading

- Send the referring page on HTTP(S) image requests with origin-aware
  handling on redirects. View and Preferences expose the Referer and
  failed-image display switches. Failed embedded images are marked by
  default, including compact placeholders for failed block images.
- Verified the Stunt Island page and the three image states under Xvfb.

## Status (2026-12-11) — iCalendar

- Calendar filenames under `/feeds/` use web fetching. Calendar
  responses show HTTP failures or iCalendar parse errors as appropriate.
- `text/calendar` pages, `webcal://` links and local `.ics` files open as
  a calendar document: months of events, upcoming first, earlier months
  after them (`src/icalendar.cpp`, docs/dev/SERVICES.md "Calendars").
  Checked under Xvfb with the FilmCalendar feed
  (`filmcalendar.app/api/calendar?region=DE&type=all`).
- `.ics` paths served as application/octet-stream are read, not offered
  as downloads; `webcal://` always reads the body as a calendar (the type
  override, used for Clusterflick's GitHub asset in the ical directory).
  A general content-type override (`//type:` would break "only the base
  reaches fetches") is not done.
- Open: no time zone conversion (TZID times are shown as written), RRULE
  is not expanded, no VTODO / VJOURNAL. Movie listings: a `movie:` service
  merging FilmCalendar with Simkl's JSON (`data.simkl.in/calendar/
  movie_release.json`), or picking the best available source.

## Status (2026-12-11) — Message order

- Threads and listings can be ordered As Served / Newest / Oldest / Top
  Score / By Author: combo on the service strip, View → Message Order,
  context menu "Order Messages". Remembered per service (view.conf
  `message_order=`), reply trees stay intact, pinned posts stay on top and
  are now marked (Reddit, Lemmy / PieFed, Bluesky, Discourse).
- Open: HN, Mastodon, Matrix and forum backends do not all set ISO
  `datetime` / score fields yet (their orders are disabled where keys are
  missing); a mixed-service thread page would want its own order key.
- Not checked in the GUI against live services (offline tests only).

## Status (2026-12-11) — Tear-off menus

- A main menu becomes a dockable Menu panel: click the raised handle at the
  bottom of the menu or middle-click its title. One torn-off menu at a time;
  several at once would need per-instance panel layers.
- Seen while testing (not from this change): with a panel docked right the
  edit strip row grows an empty second line.

## Status (2026-12-11) — R36S build

- Disable X11 drag-and-drop in ArkOS packages and check that both Xlib
  headers compile before enabling the integration in other builds.

## Status (2026-12-10) — Aside whitespace

- Measure the unused tail beside in-column asides and reflow tall,
  mostly unaccompanied boxes across the text column. Cover trailing
  HTML sidebars and offscreen layout in the offline tests.

## Status (2026-12-10) — Science fiction directory

- Added nine authors with complete short fiction on their own sites.
  Linked reading copies and labeled PDF and plain-text downloads.

## Status (2026-12-10) — Nostr directory

- Expanded the installed guide with native room timelines, curated feeds,
  profiles and individual notes. Checked public group metadata, messages
  and profile events on live relays.

## Status (2026-12-10) — List marker spacing

- Use a body-font-relative default list indent so bullets and their text
  keep proportional spacing as the font size changes.

## Status (2026-12-10) — Bluesky directory

- Expanded the installed guide with public custom feeds, topical hashtags,
  and accounts across more subjects and languages. Checked new feeds and
  profiles through the public AppView.

## Status (2026-12-10) — Restore visible tabs from cache

- Show the saved page snapshot and scroll position on the first frame.
  On a cache miss, show a loading page for the saved address.

## Status (2026-12-10) — Discussion comment headings

- Separate the main message from its replies with a comment count heading
  on Lemmy, PieFed, Reddit, and Hacker News discussion pages.

## Status (2026-12-10) — Federated Lemmy discussions

- Open post and comment links using the serving instance's post ID. Recognize
  PieFed community-scoped post permalinks as discussions.

## Status (2026-12-10) — Lemmy community guide

- Expanded the installed guide with popular and active Lemmy and PieFed
  communities, with broader regional and non-English coverage. Used the
  December 10 Lemmyverse snapshot and public APIs to check community
  handles and find federated copies where needed.

## Status (2026-12-10) — Internet Archive guide

- Services → Internet Archive opens the installed guide. The expanded guide
  keeps Prelinger alongside collections and individual items spanning
  computing, film, broadcasting, print, sound, maps and science. The
  counterculture section covers Mondo 2000, underground papers and zines.

## Status (2026-12-10) — Quote hover without tree walks

- Moving the pointer or dragging the scrollbar over a long HN thread could
  stall for seconds: an HN comment's header line (author · date · parent)
  is laid out from the Message node, which is not a text node, so
  `caret_cmp`'s tree-path shortcut failed and every comparison against
  every quote link walked the whole document. Quote links now keep a
  `TextOrder` (document order by node id, rebuilt with the links); the
  hover test, `quote_span_at`, the Context quotes and `attribution_at`
  (per spoken sentence) look carets up in it. The uncached fallback walks
  once per call instead of twice.

## Status (2026-12-10) — Fragment jumps far into long pages

- `hn:item?id=…#COMMENT` (and any `#label` deep in a virtualized page)
  landed on the wrong place: the scroll came from estimated block heights
  and the relayout kept whatever line topped the estimate.
  `scroll_caret_to_top` now holds the target itself through the relayout
  and lines up the target's box (a comment with its header), not its first
  paragraph. Checked under Xvfb on a 1277-comment thread.
- A `#label` / `#id:` point frames the block's box (the comment card with
  its header) instead of washing its letters. A click no longer drops the
  `#…` from the address; it only clears `#text:` washes.

## Status (2026-12-10) — X11 startup painting

- Keep the window hidden through initialization and first-frame layout.
  Show it immediately before presenting the first frame.

## Status (2026-12-09) — Drag and drop links and pages

- Links drag on a move past ~6 px (a click still follows them). The address
  bar's icon drags the page. Drops land on the view under the pointer, in
  this window or in another xanatoo (which receives the native address via
  `application/x-xanatoo-address`). Other programs get the web URL as
  `text/x-moz-url`, `text/uri-list`, plain text and HTML. Tested under Xvfb
  between two instances and with a selection probe.
- The pointer turns into an arrow carrying a link card while dragging. A
  green plus badge means the place below takes the drop; a red no-entry
  badge means it does not (another program answers through XDND). Checked
  under Xvfb by reading the live cursor through XFixes.
- Next: dragging out of the window works on X11 only. Wayland
  (`wl_data_source`), Windows (`DoDragDrop`) and macOS
  (`NSDraggingSource`) still keep drags inside the window.

## Status (2026-12-08) — Audible structure in text to speech

- Headings, list items, block quotes, code blocks, tables, definition terms
  and notes sound different when read aloud: tones, pauses and tempo are
  spliced into each sentence's WAV, and headings read in a second voice of
  the same language when the engine has one. Voice menu: **Structure cues**
  and **Heading voice** (both on, saved in `view.conf`).
- Next: link and emphasis cues inside a sentence would need the clip split
  at span boundaries (one synthesis per run); not done.

## Status (2026-12-07) — Subscription menu opens from cache

- A subscription check keeps the page it fetched. Opening that source from
  the Subscriptions menu or panel shows the copy (memory, or the newest
  snapshot after a restart) instead of a new fetch. Reload still fetches.
  Signed-in pages are not kept.

## Status (2026-12-07) — Scrollbar text ranges

- Show selected text, saved highlights, ranged notes and find matches as
  vertical lines beside the scrollbar. The selection has its own lane and
  disappears when collapsed. Half-triangle caps mark both selection endpoints.
  Range markers and selection caps support hover and click.
- Leave a gap between the track and the marker strip, enlarge the caps,
  and use distinct symbols for headings, new items, bookmarks, point
  notes and the reply target.

## Status (2026-12-07) — Speech Follow scrollbar

- Speech Follow uses the Speech panel's red on the bold hatched track and
  chevron thumb. Pull the thumb vertically to release Follow. The tooltip
  shows pull progress and the status line confirms release.

## Status (2026-12-07) — Navigation lists in imported HTML

- HTML lists classified as chrome keep their list and item nodes.
  The Reproducible Builds navigation (`navbar-nav`) now imports as a
  list. A standalone `<li>` keeps its fallback bullet and text together.

## Status (2026-12-07) — Continuous release publishing

- Asset lookup reads through the full release asset list to avoid SIGPIPE
  and aborts on API errors before uploading. CI uses Node.js 24 versions
  of checkout and upload-artifact.

## Status (2026-12-06) — Forge project address is About

- `github:owner/repo` and `gitlab:group/project` fetch the About page
  (README). **Files** opens `…/tree` (`…/-/tree`). `?ref=` on the project
  address still opens that revision's tree. `…/about` remains the same page.

## Status (2026-12-06) — Archive file links stay files

- `archive.org/download/ID/NAME` is no longer rewritten to `ia:ID`.
  Clicking an `.mp3`, a video or a PDF on an item page opens that file.
  `download/ID` (no file name) still opens the item.

## Status (2026-12-06) — Forge and Archive homes keep the strip

- `github:`, `gitlab:` and `ia:` are not rewritten. Their fetch shows
  `docs/services/github.md`, `gitlab.md` and `archive.md`
  (`service_guide`) at that address, so the service strip stays.
  Relative links in the guide still open the installed pages.

## Status (2026-12-06) — Service directory lists

- `docs/services/github.md`, `gitlab.md` and `archive.md` now list
  projects and collections by topic. Archive leads with the Ted Nelson
  Archive, Computer Lib, Literary Machines and the Xanadu papers.
  GitLab entries are gitlab.com only.

> **Rename (2026-10-10):** project moved from `glyphtoo` to **xanatoo** (`https://github.com/xanatoo/xanatoo.git`). Namespace, includes, binary, env vars (`XANATOO_FONT`), and docs updated. Historical bundle names below still use the `glyphtoo-NNN` prefix from before the rename.

## Status (2026-12-06) — Android version header

- `version.cpp` includes `xanatoo/build_version.hpp`. The APK build
  writes that header from `APP_VERSION` / `APP_REVISION_DATE`
  (`build-apk.sh`) and includes `generated/`. The old
  `-DXANATOO_VERSION` flags are gone; a changed string still touches
  `version.cpp` because ndk-build does not track the header as a source.

## Status (2026-12-06) — Native views by default

- Web links to pages with a native view (Wikipedia, HN, Reddit, YouTube,
  GitHub, forums, Mastodon, known Lemmy instances, …) open in it: clicks,
  middle-click tabs, split view, typed addresses (`prefer_native_view`).
  The Native view toggle still shows the web page, and links on a site's
  web page stay web. Back / Forward keep the form that was shown.
  Preferences → "Open services in native views" turns it off.
- Lemmy only on directory instances: its path test matches any site.

## Status (2026-12-05) — Browser edition opens `?url=`

- `https://xanatoo.github.io/wasm/?url=ADDRESS` opens ADDRESS (a web
  page, a service ref like `hn:`, `about:`) instead of the welcome page;
  a second `url=` opens beside it (`mk/wasm/shell.html`, `docs/PORTS.md`).
- Startup addresses: `about:`, `drafts:` and `documents:` on the command
  line now open the page instead of a file placeholder, and two remote
  addresses both load (only the first did).
- Not yet: the page address does not follow navigation.

## Status (2026-12-05) — Middle-click menu entries into tabs

- A middle click on a menu entry or tool button that goes to a page opens
  it in a background tab: Services guides (`docs/services/*.md`), Help →
  Examples / Format Reference / About, Go → Home / Up, File → Drafts /
  Local documents, the Home and Up toolbar buttons (`page_of_command`).
- `open_link_in_tab` now builds `about:`, `drafts:` and `documents:`
  itself; before, a middle-clicked `about:` (e.g. in the History menu)
  resolved to a file beside the current page.

## Status (2026-12-05) — Site hints rank classed headings

- New site-hint rule `(heading N SEL…)` reads an element as `<hN>`
  (renamed via `PageTags`), for pages that style `<p class="h1">`.
  `sites/rudyrucker.xsite` uses it for Rudy Rucker's Complete Stories
  (one huge InDesign export page): stories, their notes and the bottom
  table of contents show in the outline; the per-story "Table of
  Contents · Buy the Book!" line is navigation chrome. Linked from
  `examples/books.md` ("Free on the web").
- Anchors: an empty `<a id>` at a block's start now beats a wrapper
  `<div id>` the block inherited, so the page's 90 `#_idTextAnchor098`
  links reach the "Contents" heading.

## Status (2026-12-05) — Version header, not a target define

- `XANATOO_VERSION` and `XANATOO_REVISION_DATE` are written to
  `generated/xanatoo/build_version.hpp` and included only by
  `version.cpp`. A changed string no longer rebuilds every file.
  `XANATOO_BUILD_TYPE` stays a target define; it does not change
  per commit.

## Status (2026-12-05) — Dev-shell version string

- `nix develop` exports the flake's `version`
  (`0.1.0-dev.<revCount>+g<rev>`) as `XANATOO_VERSION`.
  `xanatoo-configure` passes `-DPROJECT_VERSION_FULL`, and
  `xanatoo-build` reconfigures when the cache disagrees, so
  `--version` and `about:` match a package build. The value is fixed
  when the shell starts, like `XANATOO_REVISION_DATE`. A dirty tree
  omits `self.revCount`, so the shell replaces the flake's `.0+` with
  `git rev-list --count HEAD`.

## Status (2026-12-05) — Dailymotion channel guide

- `dailymotion:` opens `docs/services/dailymotion.md` (the Services menu
  does too). The page lists channels; search stays
  `dailymotion:search?search=WORDS`.

## Status (2026-12-05) — Odysee channel guide

- `odysee:` opens `docs/services/odysee.md` (the Services menu does too).
  The page lists channels across topics; search stays `odysee:search?s=WORDS`.

## Status (2026-12-05) — Wheel scrolls three body lines

- A document pane's wheel detent moves three body baselines
  (`Font::line_height` × view line spacing) instead of a fixed 48 px, so
  the step follows zoom and line spacing. Paged mode still turns one
  spread per notch.

## Status (2026-12-05) — Services menu: X and the missing guides

- The Services menu now opens X (`docs/services/twitter.md`), PubMed
  Central, the Wayback Machine, MEGA and sitemaps. FxTwitter stays a
  page linked from the X guide. `headless:` and `git:` stay out of the
  menu: a fetch fallback and a forge file download.

## Status (2026-12-05) — Image look-ahead

- Remote pictures one viewport above and below the clip are queued
  while scrolling (`draw_image_loading`). On-screen downloads stay
  in front. A full thumbnail-decode queue no longer blocks the fetch
  of a picture that is not on disk yet.

## Status (2026-12-05) — Service guides live in docs/services

- The per-service pages moved from `examples/services/` (and `finger.md`,
  `usenet.md`) to `docs/services/`. Each client has its own file, including
  X, FxTwitter, PMC, Wayback, MEGA, Git, sitemaps and the headless browser.
  `docs/services/index.md` is the hub. The directory is installed data
  (build-tree symlink, wasm preload, Android assets, the R36S port).
  `twitter:` opens `docs/services/twitter.md`.

## Status (2026-12-05) — Bare service addresses

- Typing a scheme with nothing after it (`twitter:`, `gemini://`, `news:`)
  opens a live home where the client has one (`wikipedia:Main_Page`,
  `nostr:recent`, `ia:prelinger`, the Matrix.org directory) and otherwise
  that service's page under
  `docs/services/`. `bare_service_address` (`native.cpp`) runs from
  `navigate_pane`. Schemes that already load when empty (`hn:`, `reddit:`,
  `bsky:`, `github:`, `mediaccc:`, …) are unchanged.

## Status (2026-12-05) — Video quality

- PeerTube, media.ccc.de, Odysee HLS renditions and Dailymotion
  progressive files keep every picture file (`VsVideoInfo::streams`).
  The video page links each one. The Media panel's quality button (and
  Go → Sound, and the right-click menu) offers Auto or one file. Auto
  steps to another container, then a smaller picture, when the file fails
  or playback stays stuck for five seconds.

## Status (2026-12-05) — About page revision date

- `about:` shows the version and the UTC date of that revision
  (`revision_date()`, flake `lastModified` as `YYYY-MM-DD` via
  `-DXANATOO_REVISION_DATE`). Builds configured outside the flake leave
  the date off.

## Status (2026-12-05) — Gallery icon in the address bar

- When the focused view has pictures (`document_has_images`, the same
  list as `//gallery`), the address bar shows a gallery icon. It runs
  View → Image Gallery (Ctrl+Alt+I) and stays lit while the gallery is
  open, including an empty gallery so the view can be left.

## Status (2026-12-05) — Outline scroll marker

- The Heading Outline draws the focused view's visible range: a bar along
  the left edge covers the headings on screen, and a triangle tracks the
  top of the view. Both slide within a row in proportion to that section's
  height (`outline_row_at`). When the place is scrolled off the outline
  list, a chevron sits at that edge.

## Status (2026-12-05) — F11 borderless fullscreen

- View → Fullscreen (F11, gamepad X) still hides the menu, toolbars, tabs
  and status line, and now also calls `sdl::set_fullscreen`. Leaving
  restores the frame unless `--fullscreen` or video fullscreen holds the
  window. Android stays windowed (keyboard resize).

## Status (2026-12-05) — Speech tab mark

- The tab of the document text to speech is reading is rose, with a
  thick rose rule along the bottom of the handle and a speaker icon
  (`icons/svg/speech.svg`). It stays marked while paused and while
  another tab is in front, and clears when reading finishes.

## Status (2026-12-05) — Speech Follow on the scrollbar

- While text-to-speech plays with Follow centring this page, the
  scrollbar track shows a diagonal hatch and the thumb shows two
  downward chevrons. Hover help (`@scrollbar-follow`) says playback is
  scrolling the page.

## Status (2026-12-05) — WASM loading screen

- `mk/wasm/shell.html` covers the page until the runtime starts. The bar
  tracks Emscripten's download counts and sweeps during compile.

## Status (2026-12-05) — Quoted posts in X frontend RSS

- A `<blockquote>` in a `twitter:` RSS item is the quoted post: author
  and status link, then its paragraphs. Card images and a frontend
  `/t.co/` rewrite stay out of the quoting post. Live transclusion of
  `twitter:` is not available (includes resolve local files only).

## Status (2026-12-05) — Escape restores the address field

- Escape while the address field is editing puts back the focused page's
  address, closes suggestions, and leaves the field. It no longer also
  stops a load or clears the document selection. Escape from the field's
  context menu still resumes editing.

## Status (2026-12-05) — X timelines from frontend RSS

- `twitter:` still asks xnotme.com which frontend to use, then reads
  that host's `/rss` (profile or post) into the same post thread as
  `fxtwitter:`. A profile with no feed tries `fxtwitter.com/HANDLE/feed.xml`.
  The HTML page remains the fallback, and the only route for `?cursor=`.
- Offline: `x_rss_document` on a cut-down teapawt/FxTwitter item.

## Status (2026-12-05) — X via xnotme.com

- `twitter:` now opens through [xnotme.com](https://xnotme.com/): the
  chooser page names a public frontend (meta refresh first, then the
  other instances, up to six) and that page is read as HTML. Profile and
  post links stay `twitter:`. x.com, twitter.com and xnotme.com addresses
  still map to `twitter:`.
- The previous reader (embed timeline + FxTwitter, falling back to the
  embed card) is unchanged and typed `fxtwitter:`.
- Not checked live in the app this session; the instance list parser is
  covered offline.

## Status (2026-12-05) — Network services and SQLite on Windows

- Windows was offline only because the socket code was POSIX-only. New
  `socket.hpp` / `src/socket.cpp` (BSD / Winsock 2) now carries tcp.cpp,
  https.cpp, both TLS backends, Nostr's WebSocket and the small-net clients.
- `XANATOO_MINIMAL_PORT` on WIN32 now turns off only FontConfig and thumtoo;
  TLS defaults to Mbed TLS there (nixpkgs' OpenSSL does not cross-build for
  MinGW). `nix/windows.nix` adds Mbed TLS (threading off; mcfgthreads has no
  pthread.h), SQLite and libsecp256k1, and ships Mozilla's roots as
  `share/xanatoo/certs/ca-bundle.crt` next to the Windows `ROOT` store.
  Nostr signing uses `BCryptGenRandom`; the cookie jar skips the POSIX
  0600 check on Windows (AppData ACL).
- Verified: both zips build with all services ON; a Winsock + Mbed TLS probe
  under Wine did verified HTTPS, rejected self-signed.badssl.com, fetched
  Gopher and reported "Connection refused". Not yet run on real Windows,
  and the full GUI exe was not exercised under Wine.
- Still off on Windows (platform-bound): thumtoo / libvips page viewer,
  FontConfig, pandoc import, speech-dispatcher TTS (Unix socket),
  `headless:` bot-wall and LSP subprocesses.

## Status (2026-12-05) — README refresh

- README.md brought up to date with the work since mid-November (reading
  trail, text to speech, media panel, page viewer, source code view,
  history graph / snapshots, revision tree, services and small net, JATS /
  PMC, aarch64 and the networked browser build).
- New hero screenshot `docs/screenshot-workspace.png` (1440x900, Outline
  dock + `datadir:examples/tour.md` + `wikipedia:Ted_Nelson`); it has its
  own REUSE annotation (`GPL-3.0-or-later AND CC-BY-SA-3.0`, photo by Dgies)
  and `LICENSES/CC-BY-SA-3.0.txt`. `docs/screenshot.png` stays for the
  PortMaster package (`nix/r36s.nix`).
- Website (`website/index.html`) updated the same way: new screenshot
  `website/images/screenshot-workspace.png` (replaces the old README shot),
  feature lists, Windows "minimal edition" with the small-net clients, the
  browser build's services, and the TLS note (certificates are verified now).
- Follow-up: `docs/PORTS.md` opens with a Windows / browser comparison
  table instead of calling both "offline". Windows really is offline:
  CMake turns the plain-TCP small-net clients off on WIN32 too, so the
  claim in `docs/SERVICE_STATUS.md` (and briefly README / website) that
  Windows keeps Gopher / Finger / Spartan / Nex was wrong and is fixed.
  SDL3 is the default everywhere; `docs/dev/PLATFORM.md`, `AGENTS.md`
  and `GLOSSARY.md` no longer call the transition in progress. The
  website TLS note in PLATFORM.md is updated (certificates are verified).

## Status (2026-12-05) — HTML video in the browser (WASM)

- Feasible without a WASM decoder: one `<video>` element, created from
  `src/html_video.cpp`, sits over the SDL canvas on the Media panel's
  picture (fullscreen clips the control strip so the canvas controls show
  through). Pointer events stay on the canvas. http(s) is the element
  source; a virtual-filesystem file becomes a blob URL. The panel still
  owns play, pause, seek, volume, speed and loop. `media_backend_name()`
  is "HTML video", so video links route there. MP3 / FLAC / Ogg / WAV stay
  on the built-in player. HLS / DASH are not claimed.
- Not tried in a browser this session (no wasm rebuild here). A file the
  browser cannot decode shows as a failure in the panel. Autoplay uses
  `play()` during the opening click and again once metadata arrives.
- media.ccc.de: `cdn.media.ccc.de` redirects to mirrors without CORS
  headers, which COEP rejects as media error 4. The element loads with
  `crossorigin=anonymous`, and those URLs are rewritten to
  `ffmuc.media.ccc.de` (same path, reflects `Origin`).

## Status (2026-12-05) — SQLite, IndexedDB and secp256k1 in the browser (WASM)

- `.#crypto-wasm` (`nix/wasm.nix`): Mbed TLS 3.6.7 + libsecp256k1 0.8.0,
  static with `-pthread`, passed as `-DXANATOO_WASM_CRYPTO_ROOT`. Nostr in
  the browser now checks signatures and can sign and post; `random_bytes`
  uses `getentropy`. Libraries are linked by file because the Emscripten
  toolchain searches only its sysroot; the same applies to FindSQLite3.
- SQLite is on in the WASM build (from the deps prefix). Config, state and
  user data are `/persist/...`, an IDBFS mount loaded before `main()` and
  written back every 5 s and on page hide (`mk/wasm/persist.js`); the cache is
  `/cache` in memory. `--no-save` is no longer forced; `--new-session` still is.
- Verified: `tests/nostr_verify_tests.cpp` built with em++ against the
  crypto prefix passes in Node; in headless Chromium `nostr:recent` creates
  `nostr.sqlite`, `xanatoo.sqlite`, `revisions.sqlite`, `sidestore.sqlite`
  and `session.conf` under `/persist/state`, and all of them come back after
  a reload. Native `xanatoo-test`: 16457 passed.
- Not tried in the browser yet: creating an account, posting, DMs, AUTH.
  Two tabs overwrite each other's store (last write-back wins). Opened
  files stay in `/upload` (memory); file export is still missing. Next
  candidates: a download / export bridge, and MEGA (now that mbedcrypto is
  linked, `aes_mbedtls.cpp` could come along).

## Status (2026-12-05) — More services in the browser (WASM)

- Forums and Nostr are now on in the WASM build. Nostr's `WsConn` /
  `ws_connect` / `ws_send_text` / `ws_read_text` have a browser-WebSocket
  half (`emscripten/websocket.h`, `-lwebsocket.js`). It is read-only: no
  secp256k1 (hash checks only) and no SQLite cache.
- CORS measured per endpoint (`docs/SERVICE_STATUS.md`). Mastodon, GitHub /
  GitLab and the Internet Archive were already built in (they only need
  `https.hpp`) but documented as unavailable; corrected.
- Checked in headless Chromium against the `.#xanatoo-wasm` build
  (address passed as `Module.arguments`). Working: `nostr:recent` (25 events
  from nos.lol), Bluesky feed, Stack Exchange question, `mastodon:` profile,
  `github:` repo, `ia:` collection. Refused as expected: Digg (the MCP
  POST has no CORS), discourse.nixos.org. `nostr:groups` stays empty,
  because the directory reads the cache.
- Still off: Reddit (curl gets 403 here, so CORS could not be measured),
  YouTube (no CORS), Gemini (raw TLS). Possible next steps: SQLite on
  WASM (already linked for thumtoo, but only MEMFS until IndexedDB), a
  wasm secp256k1 for signature checks and posting, and the CORS proxy.

## Status (2026-12-04) — Scrollbar markers beside the track

- Section, bookmark, note, new-item, find, caret and reply marks moved out
  of the scrollbar track into a 7 px strip beside it (layout gutter grew
  by that): small triangles pointing at the track. Hover: tooltip with the
  heading / bookmark / note / match, a line across the track, hand cursor,
  `@scroll-marker` help. Click: goes there (`jump_to_scroll_marker`).
  `src/app_scrollmarks.cpp`; row / hit math in `scrollbar_geometry.hpp`
  (tested). Checked under Xvfb (tour.md: hover, click, find matches).
- Open: the left scrollbar of a column split not checked visually; dense
  pages stack many triangles (no merging yet).

## Status (2026-12-04) — Reading trail, slice 6

- Attention hints: the caret's unit (moved within 30 s) and the unit under
  a moving pointer get 3× the share of attention.
- Outline right-click: Mark Section Read / Unread (`reading_mark_read`,
  `reading_mark_unread` + `forget_reading_units`, which deletes rows).
- Margin bars (off by default, `reading_margin`; style `read-mark`).
- Adaptive rate: `sample_pace` learns text and picture-page pace into the
  side store (`reading_pace`); "Learn from My Reading" (`reading_learn`,
  off by default) applies it when it differs by over 5 %.
- Tests in `tests/reading_tests.cpp`; checked under Xvfb (outline menu,
  mark read / unread with the store rows, margin bars, a pace sample).
- Open: pages with and without a text layer share one page pace; the
  gallery's single picture view does not sample pace; a status-line mark
  while recording is paused; the slice 5 open items below.

## Status (2026-12-04) — Reading trail, slice 5

- Audio / video: `reading_play` credits 10 s buckets (`t:<s>`) for
  playhead steps that are play at 0.5–2.5× (seeks get nothing);
  `credit_media` samples the Media panel every 250 ms (not speech clips).
  The seek bar shows an amber line per played bucket; History "% read"
  covers media. The play position is stored (`reading_docs.media_ms`) and
  a file opened without `#t=` resumes there. Tests in
  `tests/reading_tests.cpp`; checked under Xvfb with the dummy audio
  driver (gap after a seek, resume after restart).
- Open: a "Clear Played Trail" entry in the Media panel menu; the resume
  flash is overwritten when a page's Continue Reading hint shows at the
  same moment.

## Status (2026-12-04) — Reading trail: colour and scrollbar menu

- The after-image is amber now (the blue blended into the thumb).
- Right-click on a scrollbar or page bar opens the reading trail menu:
  show / record toggles, Continue Reading, Reading Speed (words per
  minute) and Time per Picture Page presets (view.conf `reading_wpm`,
  `reading_page_s`), Clear this page / all. A speed change re-costs loaded
  trails (`sync_costs`). Checked under Xvfb.

## Status (2026-12-04) — Reading trail, slice 4

- Text to speech: each finished sentence credits its range as heard
  (`reading_hear`) and moves the reading position; visual crediting of the
  speaking view pauses meanwhile. Not checked end to end (no Piper daemon
  in the test setup); unit tests cover `reading_hear`.
- Paged views are credited (`reading_visible` joins a block's page
  pieces) and show the trail under the page bar slider. Checked under Xvfb.
- Page viewer (CBZ / PDF) pages were already credited per page box;
  checked under Xvfb with a CBZ. Gallery single image credits its picture.
- Next: slice 5 (media buckets) or 6 (adaptive rate, Mark Read / Unread).

## Status (2026-12-04) — Reading trail, slice 3

- Go → Continue Reading (`continue_reading`): the first unread unit from
  the reading position on. The position is the top unit of the focused view
  once it collected 5 s of fresh credit (text not read before) without
  moving fast; without one, the unit read last (`done_time`). Expands
  folds, honours section focus, lands inside long chunked blocks.
- A page with a trail opened at its top flashes "Read before (N %) — Go →
  Continue Reading" once per view.
- Outline rows get a thin read bar (`reading_outline`, rebuilt ≤ 1/s);
  History rows show "N % read" (`reading_progress`, from `reading_docs`).
- Store: `reading_docs` gains `read_ms`, `total_ms`, `position`; `reading`
  gains `done_time`. Tests in `tests/reading_tests.cpp`; checked under
  Xvfb (restart, Continue Reading lands where the last session rested).
- Slice 4 done (above).

## Status (2026-12-04) — Reading trail, slices 1 and 2

- `reading.hpp` / `reading.cpp`: units (text blocks, 2000-byte chunks,
  block images, fixed layout pages), FNV keys with occurrence numbers,
  costs, the credit split with a 16-slice seen mask (credit only for what
  was on screen), fast-movement and idle gates. `app_reading.cpp` samples
  every 250 ms (focused view full, others ¼), keeps trails per page address
  and writes deltas to `sidestore.sqlite` every 15 s and on quit.
- Scrollbar after-image (View → Reading trail on the scrollbar), History →
  Record Reading / Clear Reading Trail of This Page / Clear All Reading
  Trails; `reading_trail` / `track_reading` in view.conf. Tests in
  `tests/reading_tests.cpp`; checked under Xvfb (strip shows, survives a
  restart).
- Not yet: paged views (no scrollbar), speech crediting (slice 4).
- Slice 3 done (above).

## Status (2026-12-04) — Reading trail design

- Design for automatic read tracking in `docs/READING.md`: content-keyed
  reading units (text blocks, fixed layout pages, media buckets) with a
  cost in seconds; dwell credited proportionally to what is on screen,
  gated on focus, scroll speed and idle time; speech credits sentences as
  heard. Scrollbar after-image, Continue Reading, outline percentages;
  stored as deltas in `sidestore.sqlite`. Six slices listed there.
- Slices 1 and 2 done (above).

## Status (2026-12-03) — Sharp rendering on scaled Wayland outputs

- SDL3 windows ask for full pixel density and the app draws in pixels with
  `ui_scale` from the display scale, so sway at `scale 1.5` (iRULU X18)
  gets 800-px-wide buffers instead of 533-px ones it stretched. Checked on
  the tablet with `WAYLAND_DEBUG` (fractional scale 180/120, 800×1188
  buffer, ui scale 1.50). Details: `docs/dev/PLATFORM.md`.
- Open: follow a display-scale change (window moved to another output).

## Status (2026-12-03) — aarch64 cross build without qemu

- `nix build .#xanatoo-aarch64-linux` (x86_64 host) builds the same package
  as `.#packages.aarch64-linux.default` with an x86-hosted cross GCC
  against the native aarch64 libraries from the cache. It took 6.5 min;
  the closure is native aarch64 only, and `--version` runs under binfmt.
  Details: `docs/dev/PLATFORM.md`.

## Status (2026-12-03) — MathML formulas, wider long captions

- `<math>` without TeX (JATS articles, MathML pages) is converted from
  presentation MathML to TeX (`src/mathml.cpp`) and typeset like any
  formula; `−` and `∗` are binary operators in the TeX parser.
- A figure's column widens to about four lines of its caption (within the
  image-width cap), so long scientific captions no longer run tall.
- Checked under Xvfb with `pmc:PMC4221854` (17 MathML formulas, long
  captions in two-up rows).

## Status (2026-12-03) — Speech reads on past reloads

- Text to Speech no longer stops when its page reloads, navigates away or
  its tab closes: the reader detaches (no highlight, Follow unlatched,
  "page not shown") and keeps reading the sentences it has. Follow
  reattaches to a view or tab showing the page (`resume_speech` re-finds
  the current sentence in the reloaded text) or reopens it in a new tab.
  The panel title shows the document title (else the tab label); a
  right-click menu offers Show Page / Copy Address / Copy Title. Checked
  under Xvfb with a fake Piper socket (local file and HTTP page).
- Open: an edit that folds the current sentence or changes the cut still
  stops reading.

## Status (2026-12-03) — `pmc:` PubMed Central articles

- `pmc:PMCID` reads open-access articles from the PMC Open Access bucket
  on S3 (latest version from its listing; Europe PMC's full text as a
  fallback), so figures load next to the XML; PMC / Europe PMC links map
  to it. `download_response` now reads `application/xml`, `*+xml` and
  octet-stream `.xml` instead of offering a download. Checked under Xvfb
  with `pmc:PMC3257301`.
- Search: `pmc co2 sensing` (engine `europepmc`) lists Europe PMC hits;
  those in PMC open as `pmc:`, the rest by DOI / PubMed. Checked under Xvfb.
- `pmc:pmid:N` / `pmc:doi:10.…` look the PMCID up with NCBI's ID
  converter and show as `pmc:PMC…`; not in PMC: a note linking PubMed /
  doi.org. Checked under Xvfb (PMID 22253874, DOI 10.1038/nature12373,
  PMID 1).

## Status (2026-12-03) — JATS journal articles

- JATS (`<!DOCTYPE article PUBLIC "-//NLM//DTD JATS …">`, PMC / Europe
  PMC / MDPI / PLOS / eLife …) reads natively (`src/jats.cpp`,
  `docs/dev/CONTENT.md` "JATS articles"): front matter, sections, linked
  citations, figures, tables, TeX / MathML formulas, formatted references.
  Local `.nxml` / `.jats` / sniffed `.xml` (read-only) and fetched pages,
  including `.xml` addresses that went to the feed reader. Checked under
  Xvfb with Europe PMC PMC3257301.

## Status (2026-12-03) — Subscribe to anything that renders

- `subscribable_source` was a per-service allow-list (and
  `forum_has_post_listing`, now gone, refused `twitter:`, single posts,
  threads, …). Now any address `remote_fetch_supported` accepts can be
  watched, except an immutable `snapshot:`. Documents with items still
  compare item IDs (new replies / posts count), HTML still uses the
  chrome-free fingerprint, and everything else falls back to a `doc:`
  fingerprint of the whole native XML (`docs/SUBSCRIPTIONS.md`).
- Open: volatile text (view counts, "3h ago") in whole-document
  fingerprints reports spurious changes; strip it if it shows up.

## Status (2026-12-03) — X (Twitter) as `twitter:`

- x.com is a JS shell, so a style sheet cannot help; a forum site does
  (`src/forum_x.cpp`, `docs/FORUMS.md` "X"). `twitter:HANDLE` reads X's
  embed timeline (first party, no account: ~100 popular posts, not the
  latest); `twitter:HANDLE/status/ID` reads FxTwitter (thread, whole long
  posts, replies with a "More replies" cursor), falling back to X's embed
  card. x.com / twitter.com links map natively. Bluesky facets and X
  entities share `add_linked_text`. Checked under Xvfb with
  `twitter:ID_AA_Carmack` and one of its posts.
- Open: an account's latest posts (X gives none without login), search,
  quote-post lists.

## Status (2026-12-02) — Page viewer for PDF / DjVu / comics

- Page documents get their own viewer (`sheets.hpp`, `app_sheets.cpp`,
  `docs/FIXED_LAYOUT.md` "Page viewer") and a page strip under the
  edit / service strip (`docs/UI.md` "Page strip"): Scroll / Single /
  Spread (cover alone, wide pages alone, right to left) / Overview grid,
  Fit Width / Fit Page / zoom 5–1600 % with horizontal pan, page field
  and turn buttons. Ctrl+wheel zooms about the pointer, drag pans, a
  click on the outer quarter or PgUp / PgDn / Space / arrows turn,
  `g` toggles the overview. Comics open in Single at Fit Page, PDF /
  DjVu in Scroll at Fit Width. Checked under Xvfb with a CBZ and a PDF.
- Mode, zoom, options and the last page are remembered per document
  (`state_dir()/pages.conf`, merged two seconds after a change and at
  shutdown); checked under Xvfb across a restart. A hand cursor marks
  the turn zones and overview pages, the move cursor a pan.
- Touch: pinch zooms about the fingers' midpoint (thumbnail size in the
  overview), one finger pans a wide canvas, and in Single / Spread a
  swipe past the slot's edge turns the page. Checked under Xvfb with
  synthetic finger events (no touchscreen yet).
- Open: PDF text / links on the sheets.

## Status (2026-12-02) — Web PDF / comic downloads cached

- A PDF / DjVu / comic at a web URL is downloaded once: the copy in
  `cache_dir()/documents/` (with its `<fnv>.name`) opens without a
  request, also after a restart (`cached_pages`). A second fetch while
  the first is still writing (Context panel beside the view) waits for
  it (`PagesInFlight`); each writer has its own `.part` file. Checked
  under Xvfb with an archive.org .cbr (second run: no request).
- Open: no revalidation (ETag / Last-Modified) and no way to force a
  fresh copy; reload shows the cached one.

## Status (2026-12-02) — Context panel: Open in Current / New Tab

- The Context panel's right-click menu has "Open in Current Tab"
  (`OpenInView`, the focused view) and "Open in New Tab" above its
  zoom items. Both take the page it shows (or is loading) or its
  picture (`context_page_address`); a new tab opens through
  `OpenLinkInTab` / `OpenImageInTab`. Not offered when the panel shows
  nothing.

## Status (2026-12-02) — Tabs seated on the strip edge

- The tab strip lost its bottom padding, window border and ImGui separator
  (about five pixel rows); the tabs stand on a hand-drawn baseline that
  is open under the active tab. Checked under Xvfb.

## Status (2026-12-02) — Inline image sizes (CNN)

- Inline images (in list items, quotes, cells) whose declared width /
  height belong to another rendition (CNN: 3000×2143 declared, 480×270
  served) keep the picture's shape and are no longer enlarged
  (`inline_image_box`). Checked on edition.cnn.com under Xvfb.

## Status (2026-12-02) — Independent text zoom

- One setting, **View → Zoom Applies To**: all pages together, each site
  (default; `zoom.conf`, keys as style pins, local files share `local`)
  or each tab (session). Ctrl+± / Ctrl+wheel / pinch change that.
- The Context panel and Help (and hover Help) always keep their own zoom
  (`view.conf` `context_zoom` / `help_zoom`): Ctrl+wheel over them, Ctrl+±
  while they have the keys, or their right-click menu.
- Document context menu → Zoom: In / Out / Reset (N %) + the scope; the
  status line flashes `Zoom 120 % · example.org`.
- Inside: a pool of `FontSet`s per size; every `LayoutResult` carries the
  fonts it was laid out with and is drawn / measured with them
  (`layout_fonts`, `glyph_extents(layout)`). Design: `docs/ZOOM.md`.
- Checked under Xvfb: site zoom written to zoom.conf, scope switch to tab,
  Help zoomed alone. Not yet: the Context panel by hand, touch pinch.
- Ideas: a zoom badge in the status line that opens the Zoom menu; an
  overview of stored site zooms (edit / forget) in a settings page.

## Status (2026-12-02) — Source code highlighting and definitions

- Source files (by extension, `CMakeLists.txt`, `Makefile`, `#!` line) open
  as code documents instead of Markdown and save back byte for byte
  (`code_highlight.hpp`); dropping one on the window opens it too.
- Code blocks naming a language are coloured by a small built-in lexer
  (29 languages) through the new sheet roles `code-keyword` …
  `code-preprocessor`; all shipped sheets set them (typewriter: none).
  Languages also come from HTML `language-x` classes, forge previews and
  raw remote files.
- `line:N` / `line:N-M` selector for text and source files
  (`x.cpp#line:120`): scrolls to the line, even deep inside a long block,
  and marks the range; bookmarks there store lines. Checked under Xvfb.
- Go to Definition from a ctags `tags` file: F12 / Go → Definition /
  Ctrl+click on a name in a source file opens `file#line:N`
  (`tags.hpp`, `app_tags.cpp`). Checked under Xvfb with a hand-written
  tags file (ctags itself is not in the dev shell).
- Language server client, definitions first: F12 / Ctrl+click asks the
  server (started lazily per project; clangd, rust-analyzer, … or
  `lsp.conf`), and falls back to ctags (`lsp.hpp`, `lsp_client.hpp`,
  `app_lsp.cpp`). Checked under Xvfb with clangd.
- Semantic tokens: servers now start when a view shows a source file of
  a project; their tokens overlay the lexer per block (checked against the
  block text hash) with the new roles `code-function`, `code-variable`,
  `code-parameter` (uncoloured by default). Edits keep the server in sync
  also after the file turned into a stored copy. Checked under Xvfb with
  clangd.
- Next (docs/SOURCE_CODE.md order): references / hover,
  diagnostics; one continuous frame for a source file (now one per
  block).
  docs/SOURCE_CODE.md.

## Status (2026-12-04) — Redraw the page after Android resume

- After restoring the app, the visible page showed flickering garbage until
  a scroll. SDL3 keeps the GL context (no reset event), so the cached pane
  raster stayed `valid` although its render-target contents were gone.
  `run_frame` now releases the pane rasters on `DID_ENTER_FOREGROUND`.
  Not yet confirmed on the affected device.

## Status (2026-12-02) — Let Android sleep after playback

- Text to speech and media playback kept the device awake for good: the
  app never blocks SDL on pause, so the AAudio stream stayed open playing
  silence after the end. `sdl::pause_audio_out` now closes the device and
  reopens it on resume. SDL's whole-run screen-on (also the desktop
  screen saver inhibit) is replaced by holding it only while a video plays.
- Tests pass; with SDL's disk audio driver under Xvfb, output now stops at
  the end of a clip (before: silence forever), pause / resume / replay ok.
  Not yet tried on a device.

## Status (2026-12-02) — 403s and bot walls

- Web page User-Agent drops its `+https://…` contact URL: MDPI (and
  similar filters) answered 403 because of it; now 200.
- Challenge answers (Cloudflare, DataDome, PerimeterX, Imperva, AWS WAF,
  Akamai) are recognised (`bot_wall.hpp`); the error banner offers an
  open-access copy (OpenAlex, by DOI in the URL), Wayback, `headless:` and
  the system browser.
- `headless:URL` loads through an installed Chromium (`--dump-dom`),
  optional, Linux/macOS. `--user-agent` is a reduced Chrome 158 agent
  (host platform) so the `HeadlessChrome` token is not sent. Checked under
  Xvfb before that change: Stack Overflow renders, T&F banner finds the
  PhilPapers PDF. docs/BOT_WALLS.md.
- Later: DOI from `citation_doi` meta tags, per-site "load headless" hint.

## Status (2026-12-02) — New since last time

- A fetched page is compared with its previous snapshot: collection items
  (HN, Lemmy, Reddit, feeds, forums, Nostr) it did not have get a thin
  `fresh-mark` bar in the gutter and a scrollbar tick; the status line
  says "3 new since 2 h ago" / "changed since …" / "unchanged since …".
  `fresh_items` (subscriptions.hpp), `note_changes` (app_fetch.cpp),
  `fresh_bars` (app_frame.cpp). docs/HISTORY.md "E".
- Checked under Xvfb with a local RSS feed (two entries added between
  loads → two marked, "2 new since just now").
- Later: Next New Item, marks surviving a quick Reload, "since" by visit.

## Status (2026-12-01) — History panel walks add no visits

- Opening a visit from the History panel that no view's trail holds (one
  from another tab or an earlier session) now resumes that visit
  (`visit_resume`) instead of recording a new `history` visit; before, only
  visits from the current tab were resumed, so walking old Bluesky visits
  with ↑/↓ added a row per step. Shift / Ctrl+Enter still open anew.

## Status (2026-12-01) — Media playback speed

- Media player speed 0.5×–3× without a pitch change: `TimeStretch`
  (WSOLA, `time_stretch.hpp`) in both sound paths (built-in decoder and the
  backend pipe); clocks count represented source frames, video without
  sound runs its wall clock at the tempo. Speed button in the panel, Go →
  Sound → Speed, right-click menu, `]` / `[` / Backspace. Tests:
  `tests/time_stretch_tests.cpp`, speed clock cases in `media_tests.cpp`.
- Later: remember speed per file / per site (podcasts), finer steps,
  tempo for speech (engines' own rate is used now).

## Status (2026-12-01) — Link colours by rel

- Style roles `author`, `mention`, `hashtag`, `date`, `score` colour spans
  by their rel token (`RelRole`, `rel_role_of`, `DocStyle::rel_style`),
  link or plain text, over link / metadata / role-context colours. The
  built-in style and default.xss give each its own colour; night (tokens,
  night-amber redefines two) and blue-hour have dark ones.
- A later `link` colour drops inherited author / mention / hashtag colours,
  a later `metadata` colour drops date / score (like visited-link), so the
  site sheets that recolour links (hackernews, reddit, …) look as before.
- Later: roles by link target (external site, internal page, service ref)
  if wanted; high-contrast and the light site sheets could opt in.

## Status (2026-12-01) — EEVblog forum hints

- `sites/eevblog.xsite`: SMF menu, breadcrumbs, pagination, login/search,
  footer and share icons are chrome; `/images/comm/` banners are dropped.
  A topic's `#quickModForm` becomes messages (author, date, post,
  attachments, signature). Selectors gained `[attr*=substring]`, and a
  thread body selector may name the message element itself.
- The index has `<tr class="…" ">` on one board row. A quote in a start
  tag opens an attribute value only after `=`, so that stray quote no
  longer hides the legend, info center and footer.
- Checked with the offline fixtures and against saved copies of the
  index, a board and a topic.

## Status (2026-12-01) — Authors and bylines (steps 1–8)

- `docs/AUTHORS.md` concept: authors are agents (canonical service ref +
  name) in `<metadata>` bylines as `<author>` / `<published>` /
  `<updated>` fields (spans with a rel token); Article / Message / quote
  are scope boundaries; authors inherit, dates do not; `[deleted]` is no
  agent; attribution is a claim, not proof.
- Done: `attribution.hpp` (`attribution_of`, `own_attribution`,
  `canonical_agent_ref` for HN / Nostr / Reddit / mailto, `agent_key`);
  XML elements, Markdown `[x]{rel=… datetime=…}` and `{…}` after links,
  S-expression `(author …)` forms; record bylines with layout glue
  (`record_glue`, also used by speech and plain / gemtext export); HN lists
  and feed entries write records.
- Per-author speech voices: speaker per sentence from `attribution_of`,
  first-appearance cast (`speech_cast.hpp`), "Per-author voices" toggle
  in the Voice menu. Checked against a live Piper server (logged
  set_voice requests on quotes-demo.xml): with no voice chosen the cast
  now follows the engine's default voice's language (it had picked a
  German voice for an English thread).
- Context menu "Author · name" submenus: Open Profile, Copy Author Ref,
  Copy Name, Next / Previous by Author (`nodes_by_agent`); checked under
  Xvfb. Highlight by Author washes every text node the agent wrote
  (`text_nodes_by_agent`; nested replies and quotes stay plain) in the new
  `author-mark` page colour, per view (`Pane::author_marks`); checked under
  Xvfb (on, tick, off). Later: scrollbar ticks, a filter.
- Quotes: `attribution_at` (quote links → the quoted author) for the
  Author menu and speech; unknown quotes read in the quoting author's
  voice (`speaker_attribution`); same-document includes resolve at their
  target; includes of other files in that file (`IncludeLoader`, Author
  menu). External include mirrors show no byline and are not read aloud.
- Send Message… in the Author menu: `mailto:` and Matrix (matrix.to)
  hand off externally. Nostr authors: NIP-17 DMs from the Reply panel
  (NIP-44 v2 + NIP-59 gift wraps to kind-10050 inbox relays); received
  DMs on `nostr:messages` (Identities → Nostr → Messages, NIP-42 AUTH).
- HTML import: rel=author / p-author links, dt-published / datePublished
  `<time>`s, `<meta name="author">` → `doc.meta.author`; a short block of
  marked fields anywhere becomes a byline record (`map_marked_bylines`).
- `docs/SERVICE_STATUS.md`: per-service support overview (keep rows current).
- Next: Nostr DMs: a live check of AUTH on a
  recipient-only relay and of Publish inbox (kind 10050, never replaces
  an existing list; not pressed against public relays yet).
- Forum listings (Discourse, Flarum, Lobsters, LessWrong, Stack Exchange,
  Digg) write byline records (`add_author` / `add_field`); tests check
  every Metadata node is a record and the first entry's authors.
- `xanatoo_tests`: 15640 passed.

## Status (2026-12-01) — Speech across tabs

- Text to Speech keeps reading when its view switches to another tab
  (`SpeechReader::away`): no highlight or Follow while the text is hidden;
  coming back adopts the tab's passage / reader mode. It still stops when
  the buffer closes or changes, the view closes, or the passage or reader
  mode changes while the text is shown.
- `xanatoo_tests`: 15717 passed.

## Status (2026-12-01) — Speech follow centering

- Follow keeps the spoken line in the vertical centre of the source view
  (half a view of space past the last line, so the end can sit there too).
  The sentence highlight splits: amber for the part still to be read, a
  deeper shade for the prefix the clip has already passed (character
  fraction, not a phoneme map). The reading card uses the same two washes.
- `xanatoo_tests`: 15351 passed. Not yet played against a live Piper server.

## Status (2026-12-01) — MEGA public links

- New read-only `mega:` service: public file and folder links open as pages
  (folder tree with sizes, file details) and download decrypted (AES-CTR,
  chunk MAC checked), offered first like git: files. `mega.nz` links are
  rewritten to `mega:` on navigation because the key is in the fragment.
  AES comes from the TLS backend (`aes_openssl.cpp` / `aes_mbedtls.cpp`);
  off in the browser build. Tested offline (`xanatoo_mega_tests`, both
  backends); not yet tried on a real public link.
- Later: thumbnails (`fa`), Media panel streaming, WebCrypto for WASM.

## Status (2026-12-01) — Speech panel look

- Show the spoken sentence in a reading card, move Follow onto the status
  row, and give Speed and Voice their own row when the panel is tall enough.
  A short panel keeps one line and the selectors beside volume, and the
  transport stays inside the window. Speed and Voice size to their labels.
- `xanatoo_tests`: 15351 passed. Xvfb checked the idle card, a sentence
  with the amber timeline, the minimum height, and the minimum width.

## Status (2026-11-30) — Speech follow toggle

- Add a persistent Follow button that controls automatic scrolling while
  speech advances. Keep sentence highlighting and explicit seeks active.
- All 33 Nix CTest targets passed. Xvfb verified that playback advances
  without scrolling when Follow is off and reveals the sentence when
  re-enabled.

## Status (2026-11-30) — Speech control sizing

- Cap the Speed and Voice widths, grow the volume slider as space allows,
  and keep the scrollable Voice picker inside the screen.
- All 33 Nix CTest targets passed. Xvfb verified slider growth and
  selection at the bottom of an 81-voice list.

## Status (2026-11-30) — Dedicated speech panel

- Separate Text to Speech from the Media window and keep the speech
  cursor and panel open after Stop. Put Speed and Voice on the volume row.
- All 33 Nix CTest targets passed. Xvfb verified the shared control row,
  speech Stop with both panels open, and separate WAV playback. The
  Android APK built for all three ABIs.

## Status (2026-11-30) — Speech speed and voice

- Add persistent Speed and Voice controls to the Text to Speech panel.
  Apply the engine settings when synthesizing and preserve the estimated
  position when regenerating the current sentence.
- All 33 Nix CTest targets passed. Xvfb verified speed and voice
  changes sent to Piper, WAV replies, and settings restored on restart.
  The Android APK built for all three ABIs.

## Status (2026-11-30) — Text to speech

- Open the player from Panels → Text to Speech. Read Aloud from Here
  (document context menu) and Go → Read Aloud from Caret set the speech
  cursor and start reading at once.
  Highlight and follow sentences independently of the editing selection.
- Use a seekable estimated timeline in the Text to Speech panel. Play
  sentence WAVs from the local Piper server on Linux or the installed
  Android speech engine on Android 5.1 and later. The Sound section of
  `about:` lists text-to-speech controls and setup.
- All 33 Nix CTest targets passed. Xvfb with a real Piper server
  verified cursor placement, highlighting, playback, pause and resume,
  seeking, sentence advance, and stopping. The Android APK built for
  all three ABIs. ADB had no connected device for a speech playback test.

## Status (2026-11-30) — Android in-app updates

- Add Help → Check for Updates and share its installer flow with the
  optional daily check. Stream the APK into Android's installer session
  and show the system confirmation.
- All 33 Nix CTest targets passed and the APK built for all three ABIs.
  The tablet was PIN-locked, so on-device installation remains unverified.

## Status (2026-11-30) — Bookmark tab hierarchy

- Open bookmark tabs at the top level from the Bookmarks menu and panel.
- The Nix build and offline test binary passed.

## Status (2026-11-30) — Find highlights

- Highlight every match in the focused view while Find is open. Use a
  stronger amber for the current match and yellow for the other matches.
- Keep highlights in sync with the query and document, including matches
  beyond the count display limit.
- All 33 CTest targets passed in Nix. Xvfb verified both highlight
  colors, stepping to the next match, and closing Find.

## Status (2026-11-30) — Automatic list columns

- Balance long bullet lists of short items in continuous web views based
  on styled text widths and available space. Layout → Automatic list
  columns is on by default and persists in view.conf.
- All 33 CTest targets passed in Nix. The live MathWorld Geometry page
  used four columns at 1600 px in Xvfb, and the menu restored a single
  column and saved the preference.

## Status (2026-11-30) — Image-heavy tabs

- Request thumbnails at draw time, discard queued offscreen downloads,
  and reuse resident originals while thumbnails are being prepared.
- Bound thumbnail work and keep resident image textures within an
  estimated 256 MiB after each frame. Hover a tab for document, retained
  source and image texture estimates.
- A local 240-image feed requested two images at the top and two after
  jumping to the end. The offline regression covers preview cancellation
  and keeping a download alive when the full-size viewer asks for it.
- All 33 CTest targets passed in Nix. Xvfb verified the tab tooltip
  and loaded the reported Nostr profile with a visible preview.

## Status (2026-11-30) — Unvisited tabs

- Highlight new background link and image tabs in amber until selected,
  so a batch of middle-clicked links is easy to find.
- All 33 CTest targets passed in Nix. Xvfb verified that two middle-clicked
  tabs stay highlighted until visited individually by mouse and Ctrl+Tab.

## Status (2026-11-30) — Android background playback

- Keep audio and video progressing through the notification shade and app
  switches. Run a media playback foreground service and defer video texture
  uploads until the app returns.
- All 33 CTest targets passed in Nix and the Android APK built for all
  three ABIs. On a Fire tablet (API 22), WAV and MP4 output advanced in the
  shade and in Settings, video rendered again on return, and the service
  stopped when playback ended in the background.

## Plan — Native service navigation

- Extend the existing Page Navigation panel with directories scoped to
  the focused native service and instance. Keep entries as native links
  and mark the current board, group, or community when present.
- First pass implemented for 4chan boards and Discourse categories.
  Reuse the native directory documents and offer their entries in the
  panel. Click or press Enter to open an entry. User testing pending.
  All 33 CTest targets passed in Nix. Xvfb loaded both live directories
  and verified that Enter opens a category with the panel still visible.
- For NNTP, browse the current server's dotted group hierarchy. Reuse
  the existing hierarchy links and server-side wildmat queries.
- For Lemmy, reuse Explorer's observed catalogue for immediate filtering.
  Default the remote directory to Local, offer Federated for communities
  visible to the selected server, and page the API results. A bottom
  filter narrows loaded rows by name, title, or host. Use the existing
  server search for communities beyond the loaded rows.

## Status (2026-11-29) — YouTube custom channel URLs

- Use `youtube:c/MarcoReps` in the channel directory and explain how to
  enter handle and legacy custom URLs.
- YouTube's live resolver returned a channel ID for the custom URL.
  All 15,302 unit checks passed in the Nix development shell.

## Status (2026-11-29) — Image width

- Add a persistent Layout → Image width preference for centred block
  images and figures, with a 60% default.
- Passed all 33 CTest targets in the Nix development shell.

## Status (2026-11-29) — Stack Exchange user pages

- Add `stackexchange:HOST/users/ID` (profile and posts by votes), so
  `https://serverfault.com/users/…` links offer the native view; question
  authors link there. `www.` and custom-domain `meta.` hosts map too.
- Passed all unit tests in Nix; a live app check loaded a Server Fault
  user page.

## Status (2026-11-29) — Mastodon web links

- Offer the existing Native View action for Mastodon web URLs using known
  hosts and the web app marker in HTML from other instances.
- Passed all 33 CTest targets in the Nix development shell.

## Status (2026-11-29) — Bluesky image galleries

- Recognize extensionless Bluesky CDN feed images so thumbnail clicks
  open the full-size image in the source page's gallery and Up returns
  to the post or feed.
- Passed all 33 CTest targets in the Nix development shell.

## Status (2026-11-29) — Native fediverse discovery

- Read Mastodon hashtag timelines and trends natively, including the
  Mastodon search keyword and bundled hashtag links.
- Add read-only ActivityPub actors, posts and collections and a Threads
  reader using the official API or publicly federated profile posts.
- Passed all 33 CTest targets in Nix. Live app checks loaded a Mastodon
  tag and trends, a BookWyrm outbox, and a federated Threads profile.
  The Threads search view showed its browser fallback without a token.

## Status (2026-11-29) — Threads and ActivityPub directories

- Add bundled Threads and ActivityPub discovery guides to the Services
  menu and index. Open Threads in the browser and use existing readers
  for federated content where available.
- Passed all 33 CTest targets in the Nix development shell.

## Status (2026-11-29) — Mastodon directory

- Add a bundled guide to Mastodon hashtag feeds, creators, projects and
  newsrooms, linked from the Services menu and index.
- Passed all 33 CTest targets in the Nix development shell.

## Status (2026-11-29) — Native Mastodon reader

- Add read-only profile and conversation views through the Mastodon REST API.
- Keep Lemmy's community views on its existing service adapter. A generic
  ActivityPub reader and a Threads API adapter are future work.
- Passed all 33 CTest targets in Nix. Xvfb exercised both entry points
  against a local HTTPS fixture. The public instance handshake timed out.

## Status (2026-11-28) — YouTube channel directory

- Add a bundled directory of YouTube channels by topic and link it
  from the Services menu and index.
- Passed 15,219 unit checks in the Nix development shell.

## Status (2026-11-28) — Man page lint

- Start the second sentence in the Matrix credentials entry on its own
  source line. The man page passes mandoc lint with warnings enabled.

## Status (2026-11-28) — Bundled document addresses

- Open built-in pages through the read-only `datadir:` mount. Keep
  relative document links and navigation history on stable addresses.
- Resolve document and media reads through the installed data directory.
- Passed all 33 CTest targets in Nix. Xvfb verified a custom data
  directory, relative Gemini and home links, Back, and Up.

## Status (2026-11-28) — Snapshot lock in the URL bar

- Move the editable/snapshot switch into the address field and show an
  open or closed lock for the current address type.
- Passed all 33 CTest targets in Nix. Xvfb verified both directions
  through the URL bar lock.

## Status (2026-11-28) — Switch between editable views and snapshots

- Add toolbar and File menu actions to open a read-only current revision
  or return from a snapshot to the editable working document.
- Flush pending changes before opening the snapshot and reuse centre tabs.
- Passed all 33 CTest targets in Nix. Xvfb verified both directions, undo
  history, and snapshot content after edits and undo.

## Status (2026-11-28) — Highlight both Diff revisions

- Mark the other pane’s revision with an outline and keep the focused
  revision’s solid marker. Combine the markers for a shared revision.
- Passed all 33 CTest targets in Nix. Xvfb verified both highlights,
  switching focus, and showing the same revision in both panes.

## Status (2026-11-28) — Switch revisions inside Diff

- Show and highlight the revision tree of the focused snapshot pane.
  Mouse and keyboard selections navigate that pane to another snapshot.
- Passed all 33 CTest targets in Nix. Xvfb verified switching both panes,
  preserving the working revision, and reopening the new comparison.

## Status (2026-11-28) — Compare two revisions

- Right-click a revision to select it as the comparison base. Open
  another revision against it in the existing Diff view.
- Use immutable read-only snapshot tabs and preserve the working tab.
- Passed 15,207 unit checks and all 33 CTest targets in Nix. Xvfb verified
  the context-menu flow, diff marks and reopening the comparison.

## Status (2026-11-28) — Scroll position when switching revisions

- Keep the visible text block in place across revision switches. Fall
  back to the previous scroll offset when the block has changed.
- Passed all 33 CTest targets in Nix. Xvfb verified text added above the
  viewport, replacement of the visible block, and a much shorter revision.

## Status (2026-11-28) — Document size in revision rows

- Show the serialized snapshot size on the right of each revision.
  Read the byte count with the history metadata.
- Passed 15,207 unit checks and all 33 CTest targets in Nix. Xvfb verified
  byte and KiB labels alongside change labels.

## Status (2026-11-28) — Revision labels and day dividers

- Group revision rows by local day. Mouse and keyboard selection skip
  dividers while branch lines continue through them.
- Compare visible snapshots with their parents one row per frame, cache
  the labels for the session, and skip comparisons over 64 KiB.
- Passed 15,207 unit checks and all 33 CTest targets in Nix. Xvfb verified
  labels, the large-snapshot fallback, date dividers and branch navigation.

## Status (2026-11-28) — Revision panel keyboard navigation

- Keep focus on the revision tree during selection. Use arrows to move
  between rows or follow parent and child edges, with Home and End for
  the newest and oldest rows. Escape returns focus to the document.
- Passed 15,205 unit checks and all 33 CTest targets in Nix. Xvfb verified
  repeated keyboard selection across branches and returning to editing.

## Status (2026-11-28) — Branching document revisions

- Show the full revision tree for local database documents. Select a node
  to switch versions and edit it to add a branch automatically.
- Keep selections across reopening and preserve pending edits on a switch.
  Keep naming and publishing selected revisions for later.
- Passed 15,205 unit checks and all 33 CTest targets in Nix. Xvfb verified
  version switching, a branch from the root, pending edits and a new tree.

## Status (2026-11-28) — Code block caret movement

- Map code block line endings to their own rows so arrow keys, Home, End
  and clicks can reach the correct position, including on blank lines.
- Cover hard line endings, CRLF, blank lines and block ends in unit tests.
- Passed 15,197 unit checks and all 33 CTest targets in Nix.

## Status (2026-11-28) — Desktop file dialogs

- Use SDL3 file dialogs for Insert Image / Figure, Open, Open in Window,
  Export, and Save PDF. Keep address entry for Include / Transclude and
  retain path prompts on ports without desktop dialogs.
- Passed 15,182 unit checks in Nix. Xvfb with simulated chooser results
  verified image and figure insertion, cancellation, export, and opening.
  The live SDL3 desktop portal also verified Insert → Image under Xvfb.

## Status (2026-11-28) — URL suggestions on empty input

- Show suggestions once the URL bar contains text. Hide them again when
  the field is cleared.
- Passed 15,182 unit checks in Nix. Xvfb verified opening, clearing,
  and reopening the suggestions by typing.

## Status (2026-11-28) — Blank New Tab

- Give New Tab a blank canvas and focus the empty URL bar. Keep document
  creation under New Document.
- Passed 15,182 unit checks in Nix. Xvfb verified the New Tab icon,
  Ctrl+T from an active URL field, local HTTP navigation, and New Document.

## Status (2026-11-27) — Android Back in Gallery View

- Route Android Back through navigation history in the gallery grid and
  single-image view. Up still goes to the containing page.
- Passed 15,182 unit checks in Nix. SDL browser-back under Xvfb stepped
  from the image to the grid and then to the source page.

## Status (2026-11-27) — Touch swipes for side docks

- Swipe outward from a side dock panel to hide the column, and inward from
  the window edge to restore it. Preserve panel placement and sizes.
- Passed all 33 CTest targets in Nix.

## Status (2026-11-27) — Tab bar overflow

- Shrink longer document tabs before showing scroll arrows. Keep the New
  Tab button visible and leave naturally shorter tabs at their usual size.
- Passed 15,182 unit checks in Nix. An ImGui layout check verified the
  shrink and scroll thresholds and expansion after resizing.

## Status (2026-11-27) — URL bar context menu selection

- Keep the selected address text highlighted while the context menu has
  keyboard focus. Escape resumes editing with the same caret and anchor.
- Cut, Copy and Paste use the selected byte range in either drag direction.
  Cut, Paste and Select All apply through the normal text input state.
- Passed all 33 CTest targets. Xvfb verified the visible highlight, Escape,
  outside dismissal, reverse-range Copy and Cut, and Paste at the caret.

## Status (2026-11-27) — Document fullscreen

- View → Fullscreen hides app chrome. The document context menu offers
  Exit Fullscreen, including when opened by touch long press.
- Passed 15,182 unit checks in Nix.

## Status (2026-11-27) — Style menu previews

- Preview the sheet, colours or fonts under the pointer in Layout and
  View tools. Leaving the choice restores the applied style. Click to save.
- Passed 15,182 unit checks in Nix. Xvfb verified preview and restoration
  for all three Layout submenus and saved a colour choice on click.

## Status (2026-11-27) — Subscription refresh cadence

- Default new subscriptions to a six-hour refresh interval to reduce
  automatic requests. Keep saved intervals and expose six hours in the panel.
- Passed all 33 CTest targets and 15,182 unit checks in Nix.

## Status (2026-11-27) — Website browser link

- Removed the generated hostname and browser link from the top of HTML
  pages. Open in Browser is available in the document context menu.
- Passed all 33 CTest targets in Nix.

## Status (2026-11-27) — Save displayed PDFs

- The document context menu saves a copy of the cached web PDF. The
  path prompt suggests the server's filename in Downloads.
- Passed all 33 CTest targets. Under Xvfb the saved PDF matched the
  original after stopping the server, and an existing file was preserved.

## Status (2026-11-27) — Archive derivative folds

- Start each branch of derived files collapsed using the list item's
  existing markup default. Original files and standalone files stay visible.
- Passed all 33 CTest targets, including nested Archive fold coverage.

## Status (2026-11-27) — Internet Archive infoboxes

- Group the cover and linked item facts in a responsive infobox. Property
  lists also work on their own and round-trip through native XML and Markdown.
- Passed all 33 CTest targets and checked both pane layouts under Xvfb.

## Status (2026-11-27) — Left dock scrollbars

- Put native and embedded panel scrollbars on the left in the left dock.
  The outer window pixel can grab or seek the panel scrollbar.
- Passed all 33 CTest targets, including an ImGui edge-click regression.
  Dragging at x=0 scrolled the native Outline under Xvfb.

## Status (2026-11-27) — Marginalia search wait page

- For `search:marginalia:`, the fetch worker honors the countdown and
  follows the manual continuation link once. Stop cancels the wait.
- Passed 15,178 offline checks in Nix. The live wait page did not appear
  during the search probe.
- A live web search returned results without the wait page. The documented
  API's shared `public` key returned HTTP 429. For native integration,
  consider a dedicated key under Marginalia's API terms.

## Status (2026-11-27) — Network latency audit

- Ordinary web pages now negotiate gzip and buffer the body before
  parsing. The original Wikipedia spot check transferred 1,329,951 bytes
  with identity and 223,696 bytes with gzip.
- The Odysee video page waits for resolve, HLS detection and comments in
  series. The three requests took about 710 ms combined in a desktop spot
  check. Playlist detection and comments can run in parallel after resolve.
- Restore visible panes first, then load the other remote tabs one at a
  time. Selecting a queued tab starts it immediately.
- Passed all 33 CTest targets. A loopback HTTP smoke test verified gzip
  decoding, foreground-first restore, serial background loads, and priority
  for a selected tab. The tab-history smoke test also passed.
- Page and API requests generally open fresh TLS connections, and TCP
  address attempts are serial. Measure their cost separately.

## Status (2026-11-27) — Restored websites

- Android installs its CA bundle before restoring websites. Recover from an
  empty HTTP exchange with one fresh connection for GET, HEAD and read-only
  Odysee requests. Preserve TLS read errors for failures that persist.
- Passed all 33 CTest targets and an ARMv7 Android syntax check. A loopback
  HTTPS test verified first-request recovery, the retry limit, and that
  partial streaming replies and ordinary POSTs are sent only once.

## Status (2026-11-27) — HLS playback stalls

- Buffer HLS audio at startup, after seeks, and after underruns so small
  bursts do not repeatedly restart playback. Skip the media cache download
  when the address is already known as HLS.
- Passed 15,137 Nix unit checks. The desktop Media panel opened the HLS
  fixture over loopback HTTP with one request per playlist and segment.
- On a 32-bit Fire tablet, the reported Odysee video selected 1080p and
  advanced about 10 seconds in a 20-second interval. Prefer an Android
  HLS rendition within a 1 Mbps budget, which selects 360p for that video.
- Installed the updated APK on the same tablet and verified 45 seconds of
  playback in 45 seconds of wall time across four segment boundaries.
  Passed 15,175 offline checks and all 33 CTest targets.

## Status (2026-11-27) — Website cookies

- Import Netscape cookie exports from stdin for a selected HTTPS origin.
  Passed 15,178 Nix unit checks and a CLI smoke test with a synthetic export.

- Add an opt-in HTTPS cookie jar, a single-cookie stdin import, and a Cookies
  panel for the focused site and other stored origins.
- Add a single-cookie transfer helper for fields selected in Chrome or
  Firefox Developer Tools. A pseudoterminal smoke test verified the pipe
  into the real importer and checked that the value stayed hidden.
- Use cookies in foreground page and download fetches, including native
  Reddit's Old Reddit JSON fallback.
- Passed 15,125 Nix unit checks and all 33 CTest targets. A local HTTPS
  smoke test verified CLI import, redirect and path isolation, and
  `--no-save`. The Cookies panel was exercised under Xvfb. The store passed
  an arm64 Android NDK syntax check.

## Status (2026-11-27) — Android keyboard recovery

- Retry explicit keyboard requests on the Android UI thread using SDL's
  editor, even when SDL's cached visibility suppresses its own show call.
- Restore ImGui's pointer position on SDL3 touch presses so a repeated tap
  at the same coordinates reaches the field even without a motion event.
- Built the universal and three standalone APKs. The Nix desktop suite
  passed all 15,096 checks.
- On Android 5.1, reproduced the missed URL field tap and verified three
  consecutive dismissals and same-position reopenings, then typed into the
  field using the Android keyboard.

## Status (2026-11-27) — Android HLS playback

- Play `.m3u8` files and HLS links in the Media panel through the shared
  FFmpeg backend. Keep Content-Type on retries for extensionless streams.
- Cross-build the static HLS libraries per Android ABI and use the existing
  APK CA bundle for HTTPS. Offline coverage decodes audio and video through
  a master playlist and checks independent HLS and DASH routing. The Nix
  suite passed all 15,096 checks.
- Verified the universal and three standalone APKs for signing, alignment,
  and ABI contents. Device playback remains untested.

## Status (2026-11-26) — Android APKs by architecture

- Package the universal APK and standalone arm64-v8a, armeabi-v7a, and
  x86_64 APKs from one native build. CI publishes all four and removes
  superseded assets using the release metadata.
- Verified signing, ZIP alignment, and native library ABIs for all four APKs
  using cached Android build outputs.
- ABI-suffixed Nix package and adb install targets compile the app, SDL,
  and image libraries for the selected architecture only.
- Built the arm64-v8a Nix target and verified the APK signature, alignment,
  and ABI. Checked native dependency graphs for all three targets.

## Status (2026-11-26) — Service page navigation

- Page Navigation gets address-based service links outside the document.
  Native Wikipedia supplies Main page, Random article and Recent changes.
- Updated Help for the menu, location-field button and panel. Offline tests
  cover edition-specific links and native-only dispatch. The Nix suite
  passed all 15,088 checks.

## Status (2026-11-26) — Leaner Wikipedia page top

- `wikipedia:` pages drop the "host · Open in browser · Open as native view"
  line (`parse_html_page(…, host_line = false)`).
- New "Open in Browser" (`UiCommand::OpenInBrowser`) in the URL-bar and
  page context menus, for any page with a web address.
- The URL-bar site-search button hides when the service strip already has
  that search field. The Nix suite passed all checks.

## Status (2026-11-26) — Progressive document selection

- Ctrl+A grows from the current text block through enclosing structures.
  Offline tests cover nested blocks and backward selections. An Xvfb smoke
  test verified block, list, and document selection via the clipboard.
- The Nix suite passed 15,079 checks.

## Status (2026-11-26) — Clickable Nostr profile mentions

- Keep full `nprofile1` destinations and their relay hints when rendering
  profile mentions as links. Preserve surrounding text and punctuation.
- Both reported profiles have offline link-rendering coverage. The Nix suite
  passed 15,063 checks.

## Status (2026-11-26) — Nostr profile links with relay hints

- Raised the NIP-19 decoding limit to 5,000 characters. Both reported
  profile links decode to their public keys and all embedded relay hints.
- Listed `nprofile1` in the invalid-reference error. The Nix suite passed
  15,045 checks.

## Status (2026-11-26) — Long Nostr addresses

- Route NIP-19 `naddr` links to Nostr so unsupported addressable events show
  an error. Report filesystem lookup errors during local navigation instead
  of terminating. Added an offline reference-routing regression.
- Nix suite passed 15,039 checks.

## Status (2026-11-26) — Nostr directory

- Link Services → Nostr and All services to a bundled Markdown directory
  of public groups, profiles, publications, clients and projects.
- Checked 78 link targets for duplicates, local paths and profile checksums.
  The Nix suite passed 15,037 checks.

## Status (2026-11-26) — Document Revisions panel

- Follow the focused document when switching tabs or panes. Clear the previous
  history, selection, and scroll position when the document changes.
- Nix suite passed 15,035 checks. An Xvfb smoke test verified switches between
  two stored documents and a Markdown file without revisions.

## Status (2026-11-26) — Image context menu

- Added Copy image, Copy image address, and Open image in new tab for
  document and gallery images. The image actions use the source independently
  of any enclosing link.
- Nix suite passed 15,035 checks. An Xvfb smoke test verified bitmap
  contents, the copied address, and the new gallery tab.

## Status (2026-11-26) — Standalone image boxes

- Matched standalone remote image boxes to the drawn image or placeholder
  while preserving the centered width limit and trailing spacing.
- Added an offline layout regression for the remote image placeholder.
  The Nix suite passed 15,035 checks.

## Status (2026-11-26) — Image-heavy page stalls

- Traced UI-thread stalls to thumtoo's inline cache-hit callbacks, unbounded
  texture upload batches, and missing URL body restoration during layout.
- Moved native thumbnail submission and URL body restoration to workers and
  limited texture uploads to four per frame.
- An 80-image warm-cache fixture cut thumbnail submission from 3.56 seconds to
  under 1 ms and completed all 80 thumbnails. Nix suite passed 15,028 checks.

## Status (2026-11-26) — Code block spacing

- Moved the stylesheet’s trailing gap below the code block frame. Added a
  layout regression for the frame height and following text position.

## Status (2026-11-26) — Tab strip controls

- Moved New Document to the far left and placed the New Tab button directly
  after the document tabs when they fit.

## Status (2026-11-26) — Icon-only web links

- Fixed empty WordPress footer bullets by retaining screen-reader labels
  when a link has no rendered text or image. Added an offline regression.

## Status (2026-11-26) — Web rendering audit and fixes

- Catalogued 71 candidate URLs in [Web rendering test cases](docs/WEB-RENDERING-CASES.md).
- Fixed missing card headline links, decorative heading permalinks, WordPress
  block metadata and glossary hover text, and two site-specific controls.
- Compared 13 live pages in reader and full-page layout and added offline
  regression coverage for the shared rules and site hints.

## Status (2026-11-26) — Article metadata

- Add a semantic metadata block for bylines, dates, scores and discussion
  links. A metadata row immediately after a heading controls the gap above it.
- Use it in Hacker News stories and in feed, Lobsters, Stack Exchange,
  Flarum and LessWrong listing entries.
- Verified spacing and format round trips. All 33 CTest targets passed.

## Status (2026-11-25) — HTML page subscriptions

- Plain web pages use a fingerprint of reader XML with page chrome dropped.
  A changed fingerprint adds one unread update and a status notification.
- All 33 CTest targets passed, including 14,975 unit checks. A loopback HTTP
  smoke test verified persistence across restarts, ignored chrome and script
  edits, visible content changes, reverts, and HTTP error handling.

## Status (2026-11-25) — Native forum subscriptions

- Enabled subscriptions for Bluesky, Lobsters and the other native forum
  post listings.
- Added offline coverage for listing eligibility and item IDs. The Nix suite
  passed 14,971 checks.

## Status (2026-11-25) — Bluesky native links

- Native view resolves Bluesky post URLs before applying Lemmy's path heuristic.
  The Nix suite passed 14,907 checks.

## Status (2026-11-25) — Restore closed tabs

- Ctrl+Shift+T reopens closed tabs in reverse close order. Ctrl+Alt+T
  cycles the current task item.
- Verified restored order, focus, and Back / Forward under Xvfb. The Nix
  suite passed 14,905 checks.

## Status (2026-11-25) — R36S C++ toolchain

- Build current GCC and its runtimes against the ArkOS glibc 2.30 sysroot
  and link libstdc++ and libgcc statically for both SDL variants.
- Built the SDL3 PortMaster ZIP and SDL2 fallback. Both binaries use glibc
  symbols through 2.30 and have no shared GCC runtime dependency.
- Verified C++20 span, threading, exceptions and SDL3 startup under
  Cortex-A35 QEMU. The Nix suite passed 14,905 checks.

## Status (2026-11-25) — Quote rule spacing

- Block quote rules end at the last text line, leaving the configured gap
  before the next block. The Nix suite passed 14,905 checks.

## Status (2026-11-25) — Vertical Tabs

- Added View → Tab Bar and a dockable Vertical Tabs panel with opener
  indentation and row controls. The session remembers both settings.
- Verified nested link tabs, left docking, row selection, and session
  restore under Xvfb. The Nix suite passed 14,901 checks.

## Status (2026-11-25) — Middle-click in the Subscriptions menu

- Middle-click opens the source in a new tab and clears its unread count.
  The Nix suite passed 14,901 checks.

## Status (2026-11-25) — History branches in new tabs

- Link-opened tabs copy the opener’s trail through the displayed page,
  then append the destination. The This Tab filter includes inherited visits.
- Verified middle-click from a page reached with Back, independent Forward
  trails, and branch restoration under Xvfb. The Nix suite passed 14,901
  checks.

## Status (2026-11-25) — Tab-local browsing history

- Back and Forward follow each tab’s trail, including after session restore.
  The History panel’s This Tab button scopes the visit log to the active tab.
- Verified two independent trails, Forward after restart, and the History
  filter while switching tabs under Xvfb. A delayed HTTP response joined
  the background tab’s trail. The Nix suite passed 14,894 checks.

## Status (2026-11-25) — Tab opener trees

- Link tabs open next to their opener's branch and keep parent links in the
  session. The horizontal strip adds a gap between unrelated trees.
- Verified background middle-click, nested and sibling placement, group
  spacing, session restore, and reparenting on close under Xvfb. The Nix
  suite passed 14,889 checks.

## Status (2026-11-25) — Outline and Page Navigation keys

- Up, Down, Home and End navigate the document as the panel selection moves.
  Clicking an Outline heading gives the panel keyboard focus.
- Verified Outline clicks followed by keyboard jumps and Page Navigation
  anchor jumps under Xvfb. The Nix suite passed 14,889 checks.

## Status (2026-11-25) — Dialog chrome

- Gave Download confirmation, Preferences and Credentials the panel palette,
  tinted title strips, left close controls and raised action buttons.
- Verified title dragging and close controls for settings dialogs under Xvfb.
  The Nix suite passed 14,889 checks.

## Status (2026-11-25) — Git blob downloads

- GitHub and GitLab.com `git:` addresses accept `?blob=SHA` for raw
  content, with the full SHA-1 as the filename.
- Verified downloads from both hosts under Xvfb against their requested
  Git object IDs. The Nix suite passed 14,889 checks.

## Status (2026-11-25) — Git file downloads

- Added `git:` addresses for public GitHub, GitLab.com and Radicle seed
  files at a revision, streamed through the standard download prompt.
- Verified historical downloads from all three hosts under Xvfb against the
  raw response bytes. The Nix suite passed 14,876 checks.
- Generic Git remotes remain a follow-up. A filtered fetch would require
  filter support and access to the requested commit and blob on the server.

## Status (2026-11-25) — Repository About, Releases and Tags

- Added rendered READMEs and license links, paged releases with asset and
  source links, and paged tags linked to tagged file trees on both services.
- Opened all three views on both hosts under Xvfb. The Nix suite passed
  14,863 checks.

## Status (2026-11-25) — Repository project search

- Added public project search to both repository service strips. Results
  show project descriptions and stars and link to native repository trees.
- Verified live searches through both fields under Xvfb. The Nix suite
  passed 14,851 checks.

## Status (2026-11-25) — GitHub and GitLab services

- Added native public repository browsers with directory navigation, file
  previews and downloads, issue discussions, pull request conversations
  and reviews, and GitLab merge request discussions.
- Added service-strip navigation, links in the Services menu and hub, and
  offline coverage for address parsing, web links and parent navigation.
- The Nix suite passed 14,822 checks. Opened live discussion pages under
  Xvfb and verified that downloads from both hosts matched the source bytes.

## Status (2026-11-25) — Document tab contrast

- Extended the raised tab to the shared bottom edge and curved the bevel
  around the top corners.
- Removed the bottom bevel shadow and staggered active and inactive tabs
  by one scaled pixel in each direction. Verified keyboard switching at
  100% and 125% UI scale under Xvfb.
- Darkened inactive tab labels, lightened the selected service-tab fill,
  and added a raised bevel under the active tab's accent stripe.
- Verified the bevel moves with Ctrl+Tab under Xvfb. The Nix suite passed
  14,797 checks.

## Status (2026-11-25) — Service bar alignment

- Centered the service icon, navigation labels, and search field above the
  accent rule. Verified the Hacker News bar under Xvfb at 100% and 125% UI
  scale. The Nix suite passed 14,797 checks.

## Status (2026-11-25) — Glossary

- Added `GLOSSARY.md`, which defines the project's concepts in 11 sections.
  It covers the Xanadu and hypertext ideas, the document model, addresses and
  passages, storage and revisions, and layout. It also covers the GUI
  (tiles, docks, strips, every panel), networking, services, formats,
  platforms and code architecture. Linked from `AGENTS.md`.

## Status (2026-11-25) — URL and search context-menu icons

- Added icons to each action in the URL and search context menus using the
  shared menu renderer. Added a Select All icon for both fields.
- Verified both menus under Xvfb. The Nix suite passed 14,797 checks.

## Status (2026-11-25) — Incremental Android development

- The Linux Android shell runs the NDK and packaging tools directly. It
  stages the live checkout and retains native objects in
  `XANATOO_ANDROID_BUILD_DIR` (default `/tmp/xanatoo-android-build`).
- Added a configure-only command. The build command packages the APK
  locally, and the installer builds and passes that APK to adb.
- Kept the Android toolchain in a dedicated shell, separate from the PC
  toolchain. The packaged Android flake outputs share the build script.
- Built and signed the APK for all three ABIs. A repeat build recompiled
  and relinked no native libraries. Verified the local APK passed to adb
  with a stub. The desktop suite passed 14,797 checks.

## Status (2026-11-25) — Development command startup summaries

- Desktop helpers print their source and build directories. The build helper
  reports the cached build type and the CMake invocation. Android helpers
  print their Nix invocation and indicate that Nix manages the build directory.
- Desktop suite passed (14,797 checks). Verified the Android build summary
  in a dry run and the configure and installer summaries with stubs.

## Status (2026-11-25) — Android development commands

- Grouped the Nix shell help by target. The Linux shell provides
  `xanatoo-android-build` and `xanatoo-android-install`.
- Android uses a Nix-managed build directory and a separate
  `result-android` output link. The installer flake app shares the shell
  command's name.
- Verified the shell banner, APK dry run and installer app resolution.

## Status (2026-11-25) — Press feedback

- Held panel titles darken and take a sunken bevel. Pending touchscreen
  long presses show progress toward the context-menu threshold.
- Nix suite passed (14,797 checks). Touchscreen hardware remains untested.

## Status (2026-11-25) — Two-finger gutter grabs

- Route the second contact to the visible gutter first, including when the
  first finger is on an embedded panel control or opened a touch menu.
  Grab the tile gutter across the badge and diff track. Keep the divider
  under the same grab offset during the drag. Match dock resize presses
  to the full dock edge hit area at every UI scale.
- Resolve equidistant gutters in screen order regardless of finger order.
- Nix suite passed (14,797 checks). Touchscreen hardware remains untested.

## Status (2026-11-25) — Services menu icons

- Added icons to service and directory rows and Open URL using the shared
  menu renderer and existing icon assets.
- Verified menu rendering under Xvfb. The Nix suite passed 14,795 checks.

## Status (2026-11-25) — Tab context-menu actions
- Added seven SVG icons for the tab context menu. All seven rasterized and
  the Nix test suite passed (14,795 checks). GUI appearance was not tested.

- Added Close other tabs, Close tabs to the right / left, and Sort tabs by
  title to each tab's context menu. Close ranges follow the clicked tab's
  position; existing draft protection applies to every close. Sorting is
  stable and case-insensitive, ignores unsaved markers, and keeps the
  selected buffer. ImGui's retained order follows application-side sorting.
- Validation: `nix develop -c xanatoo-test` passed (14,795 checks,
  zero failures); application built successfully. Menu interaction has not
  been checked in a running GUI.

## Status (2026-11-24) — Touch long press: menu on the timer, chrome too

- The context menu now opens once the finger has rested 500 ms, not on the
  lift. On text the word is selected at the same moment; dragging on closes
  the menu (`Ui::close_popups`) and extends the selection, lifting opens it
  again. On no text the menu stays open until the lift (`TouchMode::Hold`
  no longer pans).
- ImGui chrome (URL bar, search bar, tabs, toolbar buttons, panel forms):
  `TouchMode::UiHold` times the touch ImGui gets as a mouse; held still, it
  becomes a right click (`Ui::touch_long_press(true)`), so every chrome
  context menu works. `touch_long_press` first lets go of ImGui's left
  button and clears its active widget until that release is seen, so the
  lifting finger clicks nothing (neither the held button / tab nor a menu
  item that opened under it); page long presses use it too.
- The toolbar search field had no context menu at all: Cut, Copy, Paste,
  Select All, Clear, Paste and Search.
- Not tried on a device yet (no touch input under Xvfb).

## Status (2026-11-24) — Password-less Nostr keys

- New / imported nsec keys can be kept without a password ("No password"
  checkbox): stored as a plain `(nsec …)` entry in the 0600 `nostr-keys`
  file (no fake empty-password ncryptsec), opened on load, never locked.
- `NostrSetKeyPassword`: set, change or remove an open key's password
  (Identities → Nostr, account details).
- Tests: `nostr_keys_tests` (plain round trip, both forms / none rejected,
  encrypted ↔ plain replacement). The panel flows were not driven in a GUI.

## Status (2026-11-24) — Nostr signing on Android (libsecp256k1)

- Second secp256k1 backend `XANATOO_NOSTR_SECP256K1`: libsecp256k1
  (schnorrsig / extrakeys) for BIP-340 sign + verify, Mbed TLS for
  ChaCha20-Poly1305 and PBKDF2-HMAC-SHA256, scrypt ROMix / Salsa20/8 in
  `nostr_sign.cpp`, `/dev/urandom` for keys. NIP-49 framing, HChaCha20 and
  key handling are shared with the OpenSSL backend; `XANATOO_NOSTR_CRYPTO`
  (nostr_verify.hpp) says whether either is present.
- Android: `mk/android/secp256k1/Android.mk` from nixpkgs' `secp256k1.src`;
  the APK now verifies signatures and can create / import accounts and post.
- Desktop `-DXANATOO_TLS=mbedtls` uses it when pkg-config finds
  `libsecp256k1` (in the dev shell now). `xanatoo_nostr_secp256k1_tests`
  runs the BIP-340 / NIP-49 vectors against it.
- Open: not tried on a device yet; scrypt log N 16 needs 64 MiB and takes
  a moment on slow phones.

## Status (2026-11-24) — Reply panel head, Nostr reply links

- Reply panel: "Replying to <author>", an excerpt of the message under an
  amber quote bar, Show (scrolls to it), and on Nostr who is notified.
- Nostr "reply to …" is a link: in-page `#id:` when the parent is shown,
  else `nostr:note1…`; long ids cut in the label (layout.cpp, all
  services); group timelines now thread replies. Checked under Xvfb.

## Status (2026-11-24) — Nostr replies to any kind

- `nostr_reply_plan` (unit-tested): kind 1 → NIP-10 kind 1; kind 9 →
  kind 9 with `q` + group `h`; kind 1111 → comment under the same root;
  other content kinds (11, articles, …) → NIP-22 kind 1111 (`A` for
  addressable); profiles / lists / reactions / reposts / deletions / DMs /
  zaps / ephemeral refused. Group replies go to the group relay only.
- Threads fetch comments (`#E`) and quoting chat (`#q`); kind 1111 shows as
  a message in threads, groups and the explorer list.
- Open: NIP-42 AUTH (closed groups refuse), NIP-29 `previous` tags,
  an optimistic local insert.

## Status (2026-11-24) — Nostr replies

- Reply panel posts for real on Nostr notes: unlocked active account,
  parent from cache or relays (by id, kind 1 only), NIP-10 marked e tags +
  p tags (`nostr_reply_tags`, unit-tested), signed, published on a worker
  (`App::nostr_reply`); success empties the composer and refetches the page.
  The panel names the account or says why it cannot send; Nostr shows only
  Quote. Other services keep the mockup. Xvfb: blocker shown, Send disabled.
  Not sent to live relays (public).
- Open: see "Nostr replies to any kind" above.

## Status (2026-11-24) — Nostr signing accounts and posting

- Identities → Nostr tab: New key / Import key (nsec or ncryptsec) / Watch
  only. Keys live only as NIP-49 ncryptsec in `state_dir()/nostr-keys`
  (0600 S-expression, `nostr_keys.cpp`), locked at start, unlocked by
  password for the session; Lock, Copy backup key, Copy nsec (confirmed),
  Delete key (confirmed; account stays watch-only). Remove refuses while a
  key exists; a key without a label gets one back.
- `nostr_sign.cpp` (OpenSSL): BIP-340 signing (self-verified), key
  generation, nsec, NIP-49 (scrypt + hand-rolled HChaCha20 over
  `EVP_chacha20_poly1305`), `nostr_sign_event`. Bech32 moved to
  `bech32.cpp` (also fixes a shift overflow). mbedTLS builds cannot sign.
- Posting: note box for the unlocked active account → kind-1 with `p` tags
  for mentions → `nostr_publish` to 5 default relays in parallel, OK per
  relay, cached when accepted; View note opens it.
- Tests: BIP-340 vectors 0–3, NIP-19 nsec, NIP-49 spec vector + wrong
  password + tamper, sign→verify (`nostr_verify_tests`); key store
  (`nostr_keys_tests`). Under Xvfb: create, lock, wrong / right password.
  Not tried against live relays (posting is public).
- Open: NIP-46 remote signer, NIP-65 relay
  list, kind 0 profile editing, kind 5 deletion, NFKC passwords.

## Status (2026-11-24) — Social markup: mentions and hashtags

- Links carry `rel="mention"` (href = account ref) or `rel="tag"` (href =
  tag feed); scores stay `role=metadata rel="score"` snapshots. Helpers
  `kRel*` / `rel_has` (types.hpp). Format: `docs/XML.md` "Social markup".
- Sources: Bluesky facets, Nostr mentions, fediverse HTML (`html_min`),
  Reddit `u/NAME` + user links (`reddit_mark_users`). Nothing guessed from
  plain text.
- Style roles `mention` / `hashtag` (colour, font; underline stays the
  link's), commented in `styles/default.xss`. Context menu: Copy Handle /
  Copy Hashtag. Test `test_social_markup` plus Bluesky / Nostr asserts.
- Open: Nostr `#t` hashtags (no tag-feed ref), Reddit `r/sub` links,
  Mastodon API client, per-rel underline.

## Status (2026-11-24) — XML is the canonical format; `.sexp` read only

- The S-expression writer is gone (`serialize_sexpr`, Export as
  S-expression, View Source → S-expression). `parse_sexpr` stays: `.sexp`
  files and old store revisions still open. `//source-sexpr` is an alias of
  `//source-xml`. Saving an opened `.sexp` asks for .xml / .md / .org; its
  drafts are XML (parse_document sniffs `(`).
- The revstore / drafts / annotation ids use `serialize_stored_document`
  (XML, `XmlInvalid::Replace` → U+FFFD, never throws) and
  `parse_stored_document` (sniffs sexp vs XML). A stored document gets one
  new revision on its first save after the switch (the bytes differ).
- XML reader: whitespace-only text beside block children is indentation
  and is dropped (table cells holding `<p>` gained spaces before).
- sexp reader: `(doc :title … :lang …)` meta is read at the top level too.
- `examples/semantic.sexp` → `examples/semantic.xml`; `sample.sexp` stays
  as the read-only legacy sample. Test `test_examples_xml_round_trip`
  round-trips every example through XML via the lossless doc_codec.

## Status (2026-11-24) — Service strips for native services

- The "Hacker News: Top · New · Best · Ask HN · Show HN" rows (and the
  forum / Digg / Usenet equivalents) left the generated documents for a
  per-service toolbar on top of the page (docs/UI.md "Service strips"):
  `service_bar.hpp` (pure, from the address), drawn by `Ui::service_bars`
  in `Pane::head_h` like the edit strip. Favicon + name (front page),
  sections with the current one marked, extra rows (Digg Sort / From,
  Bluesky profile tabs), the service's search engine on the right, accent
  colour for strip and tabs (`UiState::tab_service_color`).
- Digg comment pages got an in-page "← Story" link instead of the nav item;
  the Digg post topic and an NNTP message's group are no longer offered
  (not derivable from the address).
- Tests: forum_tests `test_service_bars` + strip assertions replacing the
  in-page nav checks; nntp_tests; ui_panel_layers. Checked under Xvfb: HN,
  Digg (three rows), strip search → `search:digg:…` keeps the strip,
  `search:hn:…` too, Lobsters tab tint.
- Follow-up: `hn:` refs had no strip (only the https form was parsed);
  strips added for Wikipedia (Main page / Current events, per language),
  Reddit (Popular / All, a subreddit's sorts), Lemmy, YouTube (comment
  order), the video sites, Internet Archive, Wayback ("Live page") and
  small-net hosts. Links keep the page's form (web ↔ native).
- Matrix strip (homeserver room directory, matrix.org, the room of an
  event page) and Nostr strip (Recent, Groups, a group's relay).
- Later: feed strips; a strip search for the Matrix room directory
  (`matrix:directory/SERVER?q=`, needs a search engine entry); live strip in unfocused document
  windows.

## Status (2026-11-24) — Editable documents: edit strip on the page, lock

- No global edit mode any more (`App::edit_mode` removed). Non-foreign
  documents are editable; each view of one gets an **edit strip** on top of
  its page (`Pane::head_h`, `edit_bar.hpp`, `Ui::edit_bars`), so the main
  toolbar and tab strip never change height or contents with the page.
  Tools moved out of the old edit row (find, split, trail, outline, view
  tools) stay on the main toolbar for every page.
- Lock instead of mode: padlock on the strip / F2 / View → Lock Document
  (`UiCommand::ToggleLock`, `pane_locked` / `set_pane_locked`). Per buffer,
  keyed to its path; installed data (`data_dir()`) starts locked. A locked
  page keeps its strip (tools greyed), so it does not move.
- New Document (Ctrl+N, tab-strip page button, "+" right-click menu) opens
  a blank `db:` document in a new tab with the title selected; it no longer
  replaces the page in view. New/Open left the editing toolbar.
- Layers: centre strips are `UiPanelLayer::EditBar`; a focused document
  window's strip draws in its FindBar layer, unfocused ones paint a band.
- Tab strip: a document that takes edits (editable, unlocked;
  `buffer_takes_edits`) has a green tab and green overline
  (`Palette::doc_tab_edit*`, `UiState::tab_editable`).
- Tests: `tests/edit_bar_tests.cpp` (row wrapping / height),
  ui_panel_layers_tests (strip window names). Checked under Xvfb: lock,
  new document, split with wrapped strips, "+" menu.
- Later: a strip for unfocused document windows with live tools (needs its
  own layer per window), maybe hide Save while a `db:` document autosaves,
  default-lock rules beyond `data_dir()` (e.g. per-path memory).

## Status (2026-11-24) — History as seen: page snapshots

- History is now immutable snapshots of what was shown, not URLs to load
  again (docs/HISTORY.md "E" Done). New: `object_store` (content-addressed
  `cache_dir()/objects/`, URL cache bodies hard-linked in), `doc_codec`
  (lossless binary Document), `snapshot` (`snapshots.sqlite`,
  `snap:<id>/<address>` refs, pictures per snapshot).
- Every page shown is kept; Back / Forward / History panel show the
  snapshot the entry / visit saw (status "As seen DATE"), Reload loads the
  live page. Evicted snapshot → live page with a note. History → Copy
  Snapshot Address. Pictures: the snapshot's copy, else the URL cache,
  which is also restored from snapshot copies instead of re-downloading.
- Tests: `tests/snapshot_tests.cpp` (codec round trip / fuzz, refs, store,
  late pictures, restore, eviction) + observation reuse by snapshot.
- Bookmarks pin the snapshot they were made on (`snapshot_pins`, kept by
  `object_prune` whatever the cache size); Bookmarks panel → "Open as
  Bookmarked".
- Later: full-text search over snapshots (FTS5 plan in docs/HISTORY.md),
  Wayback fallback for evicted snapshots, a "snapshots of this page" list
  (`snapshots_of`) in the History panel, compression, pages' stylesheets /
  fonts as resources.

## Status (2026-11-24) — Bluesky feeds, hashtags, start page

- New refs `bsky:HANDLE/feed/RKEY` (custom feeds, getFeed +
  getFeedGenerator) and `bsky:hashtag/TAG` (searchPosts on `api.bsky.app`;
  the public AppView refuses it). bsky.app feed / hashtag addresses and
  hashtag facets open natively; author feeds show the profile (bio, counts).
- `examples/services/bluesky.md`: working public feeds, hashtags and
  accounts by topic (all checked live 2026-11-24); Services → Bluesky opens
  it instead of `@bsky.app`.
- Fixed: "No posts." never showed (the thread title counted as a post).
- `bsky:search?query=Q` (searchPosts, newest first): the `bluesky` search
  engine (`bs`) now renders natively instead of its Markdown result list
  (`map_bluesky` removed); bsky.app/search?q= opens natively.
- Every listed post ends in a "N comments" / "discuss" link to its thread
  (before, only the date led there).
- Profile tabs Posts · Replies · Media · Feeds (`bsky:HANDLE/replies`,
  `/media`, `/feeds`; Posts leaves other people's threads out now),
  counts as 35.8M / 1.2K.
- Next: lists (`/lists/RKEY`, getListFeed), starter packs, Top / Latest
  switch for search and hashtags, avatar in the profile head.

## Status (2026-11-24) — Digg reader checked against the live server

- The Digg commits were written without access; most field names were
  guessed. Checked against live replies of digg.com/mcp and rewritten
  `src/forum_digg.cpp` to the real schema: comments come from
  `digg_get_post_comments` / `digg_get_comment_replies` (replies indented,
  "N replies →"), sources from `digg_get_post` (X posts with handle, web
  pages with host), newer / earlier stories of the same event.
- Pictures and the article are not in the tools: read from Digg's web pages
  (feed thumbnails cropped by the CDN, story picture with credit, article
  with its subheadings in order).
- New refs: `digg:TOPIC/ID` (web short id, resolved through the page),
  `digg:TOPIC/top/RANGE`, `digg:search/SORT`, `digg:post/UUID?page=N`
  (source pages), `…/comments[/UUID]`. Story web addresses now open
  natively. Search keyword `digg` (was `dg`).
- Removed: guessed fields that the strict schema never returns (media,
  tags, engagement, sections, …), the separate `xanatoo_digg_tests`
  (now `test_digg` in `forum_tests.cpp`). Fixed the 2 failing Digg tests.
- Checked under Xvfb: feeds, More stories (long cursor), search, story by
  UUID and by web id, source page 2. Docs: `docs/FORUMS.md`,
  `docs/dev/SERVICES.md`.

## Status (2026-11-22) — Digg comment section (bundle 297)

- Native `digg:post/UUID` pages now always distinguish Comments from Sources.
  The documented public MCP server has no separate comment-fetch tool; an
  embedded `comments` array, if present, becomes Message nodes/replies.
  Without comment records, the page explicitly says they were not returned
  and offers a direct Digg discussion link when the canonical URL is known.
- Aggregated X/source comment counts never masquerade as native Digg
  comments. Pure mapper tests cover embedded threads, nested replies, and
  absent data; no live Digg comment payload was available for validation.
- No pagination work, and favicon behavior unchanged.

## Status (2026-11-22) — Find bar at the page, find bugs

- Ctrl+F / Ctrl+H open a bar at the bottom of the focused view (tile or
  document window) instead of a status-bar prompt: field, previous / next,
  "3 of 17", ✕; Replace has a second row. It follows the focused view and
  stays open until Esc / ✕; F3 then continues the search.
- Fixed: Enter replaced the match with a line break, also on read-only pages
  (now next / previous match); typing on could skip the match being typed;
  matches across formatting were selected one character short; F3 did
  nothing in browse mode; Replace and Replace All changed read-only pages
  from the prompt, and Replace All also hidden parts (`find_skips`).
- Unit tests for the search; the bar checked under Xvfb (one pane, split,
  document window, mouse, replace, undo, hackaday feed).
- Open: the bar covers the lower end of the TILES tab between tiles; the
  on-screen keyboard (gamepad) types into the document, not into the bar;
  Ctrl+Shift+P does nothing in browse mode; the View menu names F3 for the
  virtual keyboard, which has no such key. Details: `docs/dev/APP.md`.

## Status (2026-11-22) — Two-body stretchtext, feeds open as summaries

- A `Stretch` may have a `Summary` child (`:::summary`, `(summary …)`,
  `<summary>`): its blocks are shown while collapsed and the rest replaces
  them. Cues "▸ Full Text" / "▴ Summary"; Ctrl+Shift+F at the caret, View →
  Summaries and the context menu for the page. Classic one-label stretches
  look as before.
- Stretches share the per-buffer fold state of lists (`list_fold.*` is now
  `fold.*`). While reading, toggling one no longer dirties the page; in edit
  mode it still changes `expanded`. Jumps and search open what hides their
  target.
- Feed entries with both a summary and a clearly longer full text open as
  the summary, with the picture floated. Unit tests; hackaday.com/blog/feed/
  checked under Xvfb.
- Open: no Edit command makes a summary from a block yet (write the markup);
  fold states are not kept across reloads; Org / Gemtext exports write both
  bodies one after the other; the page's word count has both. Details:
  `docs/dev/CONTENT.md`.

## Status (2026-11-22) — Feeds: no second copy of the lead image

- Report: hackaday.com/blog/feed/ shows each image twice. Not description +
  content:encoded (only the full text was shown): the `media:thumbnail` was
  floated above a body that starts with the same file (`?w=800`). It is now
  left out when the body shows that image in another size (`image_identity`
  in `feed.cpp`). Unit test; checked under Xvfb.

## Status (2026-11-22) — `ia:` descriptions keep their formatting

- The description of an `ia:ID` page is imported as HTML (bold, links, line
  breaks, lists, images) instead of flattened to text; its links to
  archive.org searches open as `search:archive:…`. Checked under Xvfb.
- Open: Rights and Notes are still plain text. Details: `docs/ARCHIVE.md`.

## Status (2026-11-22) — Copy Web Page URL

- Page context menu and Edit menu: "Copy Web Page URL" copies the http(s)
  address of a page shown under another one (hn:, reddit:, wikipedia:, ia:,
  feed:, wayback:, sitemap:, search:, …); not offered otherwise.
- Open: addresses without a canonical web site (nostr:, gemini:, media:,
  JSON search engines) have none; the point in the page (`#…`) is not part
  of it. Details: `docs/dev/SERVICES.md`.

## Status (2026-11-22) — `ia:` details link to searches

- Creator, Contributor, Date and Language on `ia:ID` pages link to
  `search:archive:creator:"…"` etc. (`search_link` / `date_link` in
  `archive.cpp`); a date that is not YYYY[-MM[-DD]] stays text.
- Open: Publisher / Subjects / Sponsor are still text; `archive` searches
  show 40 results without paging. Details: `docs/ARCHIVE.md`.

## Status (2026-11-22) — Foldable lists

- Every list item with a list inside it folds (no markup or style sheet
  property needed): ▾ / ▸ in the link colour instead of the bullet (beside
  the number or task box), and a folded item ends in "… N items". Click
  either; right-click has Fold / Expand List Item, Fold All, Expand All
  (the whole outermost list); Ctrl+Shift+F folds the item at the caret,
  Ctrl+[ / Ctrl+] include lists. Works on read-only pages, never dirties.
- Folded by default: `- [+] text` (only above a nested list, plain text
  otherwise), `(li :expanded #f …)`, XML `expanded="false"`. Jumps and
  search unfold what hides their target.
- Open: folds are not kept across reloads / sessions; `ia:` file lists
  start expanded. Checked under Xvfb. Details: `docs/dev/CONTENT.md`.

## Status (2026-11-21) — Visited links in their own colour

- Links whose page was visited (visit log, or this session's pages also
  with `--no-save`) are drawn in the new `visited-link` style role:
  `#80408c` in the built-in / default sheet, the sites' own shades in
  wikipedia and hackernews. Sheets that set their own `link` colour (night,
  blue-hour, …) and no `visited-link` fade the link colour 40 % towards
  the paper. Done at draw time (`update_visited_links`, per-glyph flags),
  so no relayout when a visit is recorded. Checked under Xvfb.
- Open: links in hover help, the footnote strip and the context window
  are not marked; links handed to another program are not visits, so
  they never turn visited.

## Status (2026-11-21) — Panels menu icons

- Every Panels menu item (and the panel items repeated in Go) now shows an
  icon. 14 new SVGs in `icons/svg/` in the toolbar style: keyboard,
  backlinks, related, media, subscriptions, certificates, identities,
  style-manager, annotations, context, revisions, plus lemmy / matrix /
  nostr-accounts tiles matching `site-nostr`.
- `menu_icon_for` maps the panel toggle commands to them (Keyboard Reference
  now uses `keyboard`, Certificates `certificates`); `menu_item_with_icon`
  takes an `enabled` flag. Checked under Xvfb.

## Status (2026-11-21) — Lemmy client reads PieFed

- Question: `lemmy:piefed.diffrint.org` loaded but `lemmy:piefed.social`
  did not. The first is a Lemmy 0.19 server (nodeinfo); real PieFed has no
  `/api/v3` (404) but a Lemmy-shaped `/api/alpha/`.
- `lemmy_fetch` retries a 404 under `/api/alpha/`; post/comment/person
  parsing accepts PieFed's `title` / `user_name` / `body` spellings.
  Unit tests for both; checked under Xvfb (piefed.social front page).
- `examples/services/lemmy.md` gained a PieFed section (six instances,
  verified via `/nodeinfo/2.1` and `/api/alpha/post/list`).
- Open: Lemmy Explorer's own instance probes still start at `/api/v3`
  (they fall back too); PieFed peers are not tagged as PieFed in the list.

## Status (2026-11-21) — Android: keyboard for an already focused URL bar

- Report: the soft keyboard sometimes did not appear when tapping the URL
  bar. Likely cause: the keyboard was requested only when the ImGui field
  *gained* focus; after the user hid it (Back / IME hide / swipe) with the
  URL bar still focused, tapping the bar again gave no new focus edge.
- Fix: `Ui::prepare_render` also requests it on a click while an InputText
  is active (a click outside clears the field during the widget pass).
- Not checked on a device (desktop build only). If it still happens, note
  the steps: e.g. after rotation, after returning from another app.

## Status (2026-11-21) — Touch: two-finger window resize

- While one finger drags a free floating window by its title, a second
  finger anywhere turns it into a span: each window edge follows the finger
  on its side, so spreading grows, pinching shrinks and moving both moves
  the window (`TouchMode::FloatSpan`; `span_axis` in `touch_span.hpp`,
  unit-tested, keeps the minimum size and the screen bounds). Lifting the
  second finger hands the drag back to the title finger; lifting the title
  finger snaps the window. No docking / tab drop while spanning; docked
  windows tear off first (drag) before a span applies.
- Open: not yet tried on a real touchscreen.

## Status (2026-11-21) — Docks and tile divider: no size cap

- Docked columns / bands were capped at 2/5 of the window (and the tile
  divider at 15–85 %). Now they grow until the panes keep a small strip
  (`64 * ui_scale` px) so the far gutter stays grabbable; opposite docks
  that do not fit together shrink in proportion. `dock_resize_side` does
  the docked-edge drag; session load and `TileTree` accept 1–99 %.

## Status (2026-11-21) — Touch: two-finger gutter grab

- Gutters are hard to hit with one finger: place one finger on each side
  of a tile divider, dock split or docked panel edge and move them — the
  gutter follows their midpoint (`TouchMode::GutterDrag`, app_touch.cpp).
  Without a gutter between the fingers the second finger still starts a
  pinch. The gutter nearest the midpoint wins (`segment_hit_near_middle`,
  `touch_gutter.hpp`, unit-tested); the tile-mode badge is left out.
- A single finger on a dock split / edge now drags it too (was tile
  divider only).
- Fixed "works only sometimes": the grab was tried only when the first
  finger had started a pan / pending tap. A first finger on the left
  pane's scrollbar (right beside the tile divider) or on a docked panel's
  frame / scrollbar strip started a Direct press, and one resting 500 ms
  on text a selection — the second finger then did nothing. Now the
  gutter test runs for those too (after a FloatSpan check for a held free
  window title); `cancel_press` drops the first press without release
  side effects (no click, no docking / snapping).
- Open: retest on a real touchscreen.

## Status (2026-11-21) — Identity panel (Gemini client certificates)

- New Identities panel (Panels → Identities, `app_identity.cpp`): create
  client certificates (EC P-256, both TLS backends), use one on this page
  or this whole server, switch (one identity per scope), stop using here,
  drop a scope, rename, delete (asks again). Server certificates stay in
  the Certificates panel.
- Store `state_dir()/gemini-identities` (0600, S-expression with PEMs);
  `--no-save` keeps identities in memory. The fetch picks the identity per
  request (also after redirects); a peer guard keeps it from a server whose
  pin changed.
- Status 60/61/62 get an explaining page and open the panel on it; the
  address-bar tooltip names the identity in use.
- Tests: `gemini_identity_tests` (ctest), client-cert handshakes in
  `tls_peer_tests`; Mbed TLS checked by a scratch run; panel and 60 flow
  checked under Xvfb against station.martinrue.com (no account created).
- Open: import / export of identities (other clients' PEM pairs; the
  `tls_identity_matches` check exists), passwords / logins of other
  protocols in the same panel, an optional passphrase for the store.

## Status (2026-11-21) — Nostr accounts in the Identities panel

- Identities panel has one tab per protocol (Gemini · Nostr); the data
  stays separate (keys do not transfer). The tab follows the focused page;
  clicks switch it. The separate Nostr Accounts panel is gone; its menu
  entry and an old `nostr-accounts.open=1` session open the Nostr tab.
- Nostr tab: watch-only accounts (label + npub/hex), "Save this author" on
  an npub page, rename, make active, view profile, copy npub, remove
  (`nostr_remove_local_identity`, clears the active key too).
- Tests: store remove in `unit_tests`, panel layers, help keys; checked
  under Xvfb (tabs both ways, row detail, session migration).
- Open: signing accounts (NIP-46 remote signer, NIP-49 `ncryptsec`), then
  per-account follows / relays. (NIP-49 keys and posting: 2026-11-24.)

## Status (2026-11-21) — Colour emoji and missing-glyph boxes

- Font fallback now takes colour faces: 💬 and other emoji the body face
  lacks come from Noto Color Emoji (CBDT strike scaled to the text size,
  drawn untinted); SVG-only Twemoji is a monochrome last resort.
- Codepoints no installed face has draw a hex box (`01F/4AC` style)
  instead of the primary face's .notdef; default-ignorables take no space.
- Unit test `test_font_missing_glyphs`; checked under Xvfb. Open: emoji
  sequences (ZWJ, skin tones, VS16) need shaping (HarfBuzz); ImGui chrome
  still has no emoji.

## Status (2026-11-21) — Services menu overhaul

- Services menu regrouped by protocol (Reference · News and forums ·
  Social and chat · Video · Small net · Directories, `SeparatorText`
  headings); "Wikipedia (Deutsch)" dropped (it is `wikipedia:de:…`).
  Multi-host protocols open directory pages under `examples/services/`:
  PeerTube (1,219 instances by language), Lemmy (~170), Discourse (105),
  Stack Exchange (183), Flarum, Matrix room directories, Gemini, Gopher,
  Spartan, Nex. `examples/services.md` is the hypertext hub of everything,
  also in the Examples menu and linked from the Directory.
- New media.ccc.de client (`mediaccc:` recent / `conferences` / `c/ACR` /
  `v/SLUG` / `search?q=`, web URLs map both ways, search keyword `ccc`),
  part of the video-site framework; recordings pick original-language
  MP4 ≥ 720p. Offline test `test_mediaccc`.
- `stackexchange:` also accepts the local-language `*.stackoverflow.com`.
- Host lists are a 2026-11-21 snapshot; sources in `docs/dev/SERVICES.md`.

## Status (2026-11-21) — Open Article / Section / Block

- HTML pages: `<article>` → Article, `<section>` with an id or a heading →
  Section, the first heading titles the box (nested articles stay nested;
  untitled id-less sections are transparent). Unit test
  `test_html_article_boxes`.
- Context menu: Open Article, Open Section, Open Block ▸ (chain innermost →
  outermost, labelled kind · title), each also "in New Window", and Copy
  Block Address ▸; hovered items outline their block. They cut the view via
  `page//id:…` / `//path:…` (no new selector syntax needed). Checked live
  under Xvfb on a local blog page.
- Open: "in New Tab" became "in New Window" because tabs are buffers without
  view state; real per-tab cuts need per-tab view state (`SelectTab` only
  sets `Pane::buf`).

## Status (2026-11-21) — Site bars are page navigation

- The "LessWrong: Frontpage · New · Top · Curated · Quick takes" line of
  every forum client (shared `start_document`) and the Hacker News
  "Top · New · Best · Ask · Show" line are now `<nav>` regions (Chrome
  "navigation"): still shown above the text, but taken into View → Page
  Navigation while it is open (and hidden in reader mode). The panel shows
  the site name as a group and the current list as a plain row.
- Unit test on the LessWrong listing; not checked live (needs the network).

## Status (2026-11-21) — Media panel: hide the controls

- Right-click → Hide Controls, Go → Sound → Hide Player Controls, or H in
  the focused panel: the video alone fills the panel (click play / pause,
  double click fullscreen, right-click / H shows them again). Sound-only
  files and fullscreen keep their controls; the setting stays for the next
  video (not saved across sessions).
- Checked under Xvfb (WebM): menu entry, H both ways, F / Esc round trip
  back to the bare panel.

## Status (2026-11-20) — Media panel: keys, frame steps

- The focused Media panel (not fullscreen) now takes the player keys:
  before, any key moved the focus to the document and did nothing. Space /
  K / P, Left / Right (Shift), Home / End, Up / Down / M, F fullscreen.
- ',' / '.' step one picture back / on (pausing), in the panel and
  fullscreen.
- Fullscreen controls hide 1 s (was 2.5 s) after the pointer stops.
- Checked under Xvfb (VP9 with frame numbers): window keys keep the focus,
  '.' ×3 / ',' step exactly, F in / Esc out, steps in fullscreen.

## Status (2026-11-20) — Media panel: fullscreen video

- Fullscreen button at the right end of the panel's buttons (while a video
  plays), double click on the picture, Go → Sound → Fullscreen Video, or the
  right-click menu: the window goes fullscreen with the picture filling it;
  the panel's controls lie over its bottom and hide (with the pointer)
  2.5 s after the pointer stops while playing. Keys: Esc / F leave, Space /
  K pause, Left / Right 10 s (Shift 60 s), Home / End, Up / Down / M volume,
  wheel volume. Leaves by itself when the player stops or plays sound only.
- Checked under Xvfb (WebM): button, double click, Esc, keys, right-click
  menu over the picture, auto-hiding controls. Not checked: Android (SDL
  fullscreen there), touch-only use, multi-monitor.

## Status (2026-11-20) — Style sheets: visible selection, distinct colours

- Selection was hidden under opaque role fills (comment cards, asides,
  tables, code, inline code) in Editorial, Blue Hour, Forum, High Contrast,
  Linen, Reddit, Wikipedia…: `Renderer::draw` now paints a `SelectionWash`
  after the fills and before the glyphs (pane layer and Context panel).
- Colour audit of all shipped sheets (contrast ≥ 4.5:1, ΔE between roles
  that must differ): dark sheets got footnote / footnote-ref / strike
  colours; Night Amber's thread starter is teal (new `starter` token in
  Night) instead of a second amber; HN selection is blue, not the title-bar
  orange, links underlined, author darker than meta; Linen / Sepia
  selection cool (was the mark's amber, lost on Sepia's code / tables);
  Wikipedia cite purple, visible zebra and quote bars; Reddit zebra and
  code background; Typewriter red-ribbon thread starter and code tint;
  metadata / meta greys darkened (also the built-in default).

## Status (2026-11-20) — Media panel: A–B section, loop

- A-B button: two markers on the seek bar (10 s from the position),
  dragged by their tabs under the bar; playing stops at B. Loop button:
  loops the section, or the whole file without markers (kept across files).
  Both also in Go → Sound and the panel's right-click menu.
- Right-click: Set A / Set B at the pointer; Bookmark / Remove Section,
  Copy Section Address (`file#t=5,25.1`, Media Fragments start,end),
  "Set A-B to" a bookmarked section. Section bookmarks show as a green
  strip; opening a `#t=a,b` address plays that section.
- Checked under Xvfb (WAV): `#t=5,8` stops at 0:08, dragging B, Loop wraps
  B → A, section bookmark stored. Not checked: video / backend files (same
  seek path), Android.

## Status (2026-11-20) — Slashdot: story out of the navigation, site hints

- Slashdot stories were empty in reader mode: the whole page after the
  login bar became one "navigation" Chrome node. Cause: `html_element_end`
  read `<!-- //…/index2.pl" -->` as a tag, its stray quote made `tag_end`
  run on to the next quote past `</nav>`. It now skips comments,
  `<script>` / `<style>` bodies and `<` that starts no tag (unit test).
- Site hints prototype (docs/SITEHINTS.md): `sites/*.xsite` S-expression
  sheets (shipped in data_dir()/sites, own ones in user_data_dir()/sites)
  with `main` / `chrome` / `content` / `drop` / `thread` rules over a small
  CSS selector subset. `sites/slashdot.xsite`: reader mode shows the story
  and the comments as a Thread of Messages (author, date, score, reply
  tree). Checked under Xvfb on the Mailchimp story (20 of 21 comments; the
  21st is an empty placeholder the site fills by script).
- Related content: boxes of links to other pages ("Related Links", "You
  May Also Like", Outbrain / Taboola) are Chrome with the role "related"
  (class / id parts or first heading, plus at least half the text in
  links): hidden in reader mode, listed in the Page panel. Checked on
  Slashdot (via its sheet), Ars, BBC, WordPress, Wikipedia: no false
  positives ("See also" stays content); BBC's unlabelled
  `[data-component=links-block]` would need a sheet.
- Chrome is now a native block: `:::chrome role="…"` in Markdown,
  `(chrome :role "…")` in `.sexp` (XML had `<chrome>`), so a saved web
  page keeps its regions and reads back the same.
- Next: more sheets (sites that need them), maybe `(title …)` /
  `(byline …)` rules, a menu entry to open the user sites folder, and
  `>` child selectors if a sheet needs them.

## Status (2026-11-20) — Odysee: newer videos play as HLS

- Newer (transcoded) Odysee uploads failed with "401 Unauthorized": the
  CDN serves them only as HLS. The video page now probes
  `…/v6/streams/{claim_id}/{sd_hash}/master.m3u8` (`od_hls_url`) and links
  "▶ Play (HLS)" when it exists; older uploads keep the `.mp4`.
- Checked under Xvfb: @Odysee channel-roundup-may-2026 plays (1080p HLS),
  @Odysee missinfo (2022) still gets the `.mp4` "▶ Play".

## Status (2026-11-20) — Media panel for PeerTube, Odysee and more

- PeerTube and Odysee video pages get "▶ Play (720p)" / "♪ Sound only"
  links that stream in the Media panel; Internet Archive movies / audio get
  "▶ Play"; playable feed enclosures read "▶ Play: …"; Reddit video posts
  get "▶ Play video" (HLS). HLS / DASH playlists count as playable with
  the FFmpeg backend (`media_backend_plays_playlists`).
- Checked under Xvfb: PeerTube (skeptikon.fr, 720p), Odysee and archive.org
  play in the Media panel. Not checked live: Reddit (blocks anonymous
  fetches), Android.
- Open: YouTube (signature cipher) and Dailymotion (403 on the stream
  metadata) stay on mpv; the player title is the file name, not the video
  title (a link cannot carry a title to `play_audio` yet).

## Status (2026-11-20) — Bookmark folders

- Bookmarks have a folder path (`Bookmark::folder`, "Video/YouTube");
  folders are stored explicitly too (empty ones survive): schema step 3,
  `#folder` lines and `folder=` fields in the exported text file.
- Bookmarks menu: folders as submenus. The Subscribe items left that menu
  (the Subscriptions menu has them).
- Bookmarks panel redesigned: toolbar (Bookmark Page into the picked
  folder, New Folder, filter), folder tree with counts, single click
  opens, drag onto folders moves, inline rename, Move To ▸ menus (also
  on the margin-icon menu), Remove Folder moves contents up. Details:
  docs/UI.md "Bookmarks".
- Checked under Xvfb (import of a foldered file, nested menu, drag move,
  rename to a nested path, bookmark into a picked folder, filter).
- Next: site button in the URL bar / "On this site" menu group
  (docs/BRAINSTORM.md "Site-specific bookmarks and subscriptions").

## Status (2026-11-20) — Heading ticks on the scrollbar can be turned off

- View → Headings on the scrollbar (and Preferences → Reading) toggles the
  per-heading ticks on the pane scrollbar (`ViewSettings::heading_ticks`,
  `heading_ticks=` in view.conf, on by default). Long pages paint the whole
  track blue; open: a sparser presentation (top levels only, merge ticks
  that fall on the same pixel, or a density cap) before turning it back on
  by default.

## Status (2026-11-20) — Tables: content-fit width, alignment, head / foot

- Tables in the flow are as wide as their content (simplified CSS auto
  table layout, `distribute_table_widths`); `width=N%` / `full` stretches,
  table `align` or style `(role table (align center))` places a narrower one.
  Column drags seed weights from the shown widths first.
- Cell alignment: `align` (left/center/right/decimal) and `valign`
  (top/middle/bottom/baseline) on cell → row → table, plus a LaTeX-style
  `cols` spec; header cells default to bottom. Decimal columns line up at
  the point; right-aligned columns of numbers become decimal by themselves.
- Head / foot rows (`part=head|foot`, HTML thead / tfoot) get a heavier
  rule. GFM colons, fenced attributes, S-expression keys and XML attributes
  round-trip; HTML import maps align / valign / char / CSS / `<col>` /
  thead / tfoot / percent width / centring. Docs: `docs/TABLES.md`.
- Line breaker no longer force-splits words that fit the line only
  without the ↩ mark; table rows are trimmed to their ink.
- Checked under Xvfb (GFM, fenced and HTML tables).

## Status (2026-11-20) — Context panel: text selection and live links

- A laid-out page in the Context panel takes a press: links open in the
  focused view (current tab; middle-click a new tab; outside links in the
  system browser) and hand keys back to the document; elsewhere the press
  starts a text selection (drag, Shift+click extends, dragging past the edge
  scrolls), drawn like page selections. Ctrl+C / Edit → Copy copy it,
  Ctrl+A selects all, Esc clears it first. Hand cursor over its links
  (`context_link_at`, same hit-test as the click).
- Links resolve against the page the panel's document came from
  (`App::context_address`, set wherever `context_doc` is loaded;
  `context_link_target`): `#anchor` → that page at the anchor, relative
  paths beside the file / against the remote or small-net URL.
- Checked under Xvfb (hover-preview of a local page, drag-select + copy,
  click on its link opened the target in the tab, Back enabled).

## Status (2026-11-20) — Panel title strips tinted per family

- Each panel family has its own title hue (`theme::Tint`, `title_tint`,
  role → hue in `window_tint`): documents yellow, Outline / Page blue,
  Backlinks / Context teal, Site map / Related Sites green, Annotations
  lime, Subscriptions / Downloads orange, History / Revisions amber, Media
  red, Bookmarks rose, Reply / Nostr / Lemmy / Matrix plum, style sheets
  violet, Help mint, Certificates steel. Active: saturated gradient with a
  darkened rule and hue-dark ink; idle: grey strip with ~20% of the hue.
- Checked under Xvfb (Outline idle, Site map active, Help idle and active).

## Status (2026-11-20) — Footnote strip leaves out notes of covered marks

- The strip no longer lists notes whose marks it covers. Marks are sorted
  top to bottom and the strip shows the first n notes; `fit_footnote_strip`
  (editor.cpp, pure, tested) picks the most n for which one height keeps
  every shown mark above the strip and every left-out mark under it, then
  the smallest such height (the sheet may extend a little below the notes
  to cover the next mark). It reads only the scroll position and the note
  heights per n (`FootnoteOverlay::strip_h`, from the one layout of all
  visible notes), never the previous strip, so shrinking cannot uncover a
  mark and re-grow it: no feedback, no flicker.
- When the notes overflow the 40% cap: the notes of marks above a full
  strip; when no mark is above it, all notes as before.

## Status (2026-11-20) — Footnote strip: divider and links

- The footnote overlay sits on a sheet a shade darker than the paper under
  a 3px rule (footnote border colour, else a paper/ink mix) with a deeper
  shadow, so it no longer reads as part of the page.
- Links in the strip's notes are live: hover shows the target and an
  underline, a press follows the link exactly as on the page (link-follow
  code factored into `follow_link_hit`); unresolved anchors fall back to
  jumping to the note.
- Middle-click opens a strip link in a new tab, right-click gives the link
  menu (Copy Link Address, …). The page under the strip no longer reacts
  there (quote / task / grip / image / bookmark hovers, caret move, reply
  card, middle-click paste). Fixed a stale `link_in_footnotes` that hid
  page link highlights after hovering a strip link.

## Status (2026-11-20) — Hovered footnote mark highlights its note

- Hovering a footnote mark washes its note in the style's `mark` colour, in
  the footnote overlay strip and in the Context panel (which already scrolls
  to it); the wash goes when the pointer leaves the mark
  (`hovered_footnote`, `App::context_footnote`).
- Checked under Xvfb (overlay with two columns, Context panel open).

## Status (2026-11-20) — Footnote strip in columns

- The footnote overlay lays its notes out once at one column's width and
  shows them in columns side by side: as many as the pane's text column
  (`LayoutEngine::text_column`, same margins / measure as the page) fits at
  18em + 2em gap, at most 6 and never more than notes. Whole notes per
  column, balanced by height (`balance_columns`, min–max DP); clicks pick the
  column first. Fade-out per overflowing column.
- Checked under Xvfb (1 / 2 / 3 columns by window width, click in column 2).
- Notes sit at the bare text margin, 8px left of section-indented body text
  (as before).

## Status (2026-11-20) — Outline panel: articles bold, no 1–9 column

- Outline rows of an `Article` (and the preamble title row) are bold;
  sections are regular, whatever their depth (`OutlineEntry::article`).
- The 1–9 shortcut column and the panel's 1–9 jump keys are gone (few
  pages fit in nine rows); rows indent from the left edge.
- Checked under Xvfb (examples/tour.md).

## Status (2026-11-20) — Thread titles are real headings

- A Thread's title is a `Header` as its first child (`thread_title` /
  `set_thread_title` in `types.hpp`) instead of `summary`, for every
  importer (forums, HN, Reddit, Lemmy, Nostr, YouTube, video sites, feeds).
  Layout draws it in the thread band (editable glyphs, `#label` as
  decoration); the outline lists a titled thread like a section, messages'
  headings one level below; no preamble row before a titled thread.
  Headers that are not a section's title now sit one level below their
  section in the outline (were on its level).
- Markdown `subject=` / S-expression `:subject` read as the title and save as
  `:::heading` / `(heading …)`; `examples/tour.md` uses the canonical form.
- Micro-blog feeds: the feed title (linked) is the thread title; no more
  separate head line repeating it.
- Checked under Xvfb (tour-style thread outline, lemmy.world/c/technology).
- Later: RFC 4685 `thr:in-reply-to` threading for feeds; smarter overlap
  detection between Heading outline and Page Navigation.

## Status (2026-11-20) — Feeds are articles with headings; outline in the URL bar

- RSS / Atom feeds with titled entries render as a section of articles
  (`Article` + `Header` + `Caption`), not a message thread, so the Heading
  Outline lists feed › entries › the entries' own (demoted) headings.
  Untitled-only feeds (micro-blogs) keep the thread of message cards.
- `collect_outline` skipped every heading directly inside a Section /
  Article as its title; now only the first one.
- Location field: a Heading outline button for pages with headings; Page
  Navigation got its own `navigation` icon (it borrowed `outline`). Both
  show side by side for now.
- Thread `summary=` → real title: done (see above).
- Checked under Xvfb (planet.debian.org/rss20.xml outline, debian.org URL bar).

## Status (2026-11-20) — Gutters and scrollbars show hover and press

- Tile divider (and its mode badge), dock gutters and pane / panel
  scrollbars light up under the mouse; the divider and dock gutters turn
  accent blue and sunken while dragged, a held scrollbar thumb turns
  accent blue. On touch screens this shows where a press landed.
  Checked under Xvfb (divider hover / press, scrollbar hover / press).

## Status (2026-11-20) — Sound and video play while they download

- Remote MP3 / FLAC / WAV no longer download in full first: a thread
  fills a `ByteFeed` (audio.hpp) and the media pipe plays it through
  `open_audio_stream` (`src/audio_stream.cpp`; dr_libs callback APIs, reads
  wait on the worker). On completion the in-memory decoder (MP3 seek table,
  exact length) takes over at the same frame. Ogg goes to FFmpeg when there
  is one, else waits for all of it (stb_vorbis reads memory only).
- Responses typed `audio/*` / `video/*` (addresses without an extension)
  play instead of offering a download (`DownloadProgress::playable`,
  `play_audio(app, url, mime)`).
- Panel: "Buffering… N% loaded", arrived part shaded on the seek bar;
  sound alone decodes 5 s ahead. A newer seek interrupts a read waiting
  for bytes (`MediaPlayback::seeks`).
- Video by `.mp4` URL already streamed through FFmpeg (checked: a moov-at-end
  MP4 at 1 MB/s starts at once, one range request for the index).
- Checked under Xvfb against a throttled local server: 14 MB MP3 at
  100 KB/s plays after ~1 s; at 400 KB/s a seek to 7:39 shows Buffering,
  after completion a seek back is instant; extensionless MP3 and MP4,
  FLAC, WAV, Ogg (→ FFmpeg). Unit tests: feed decoding = whole-file
  decoding, cancel, seek interrupt, pipe with a trickling feed, failure.
- Then: FFmpeg streams read ahead on a thread of their own (30 s / 96 MiB
  of packets; seeks through it, range requests by FFmpeg). Checked: 720p
  MP4 at 1 MB/s with a 4 s stall every 6 MB plays on steadily (0:03 /
  0:08 / 0:14 / 0:19 at 5 s steps), the seek bar shades the read-ahead,
  seeks to 2:06 and back to 0:12 work. Fixtures also run through the
  reader in `test_media`.
- Then: the built-in path asks for byte ranges (`feed_download`): a seek
  into what has not arrived fetches from there, gaps fill after, broken
  connections resume. Checked at 100 KB/s: 14 MB MP3 seek to 7:30 plays
  within 1.5 s (was ~100 s), back to 1:03 jumps again; FLAC without a seek
  table 4 requests (binary search); WAV one.
- Then: a media cache (byte_feed.hpp, `cache_dir()/media/`, 2 GiB LRU):
  remote files the player opens go to a file with a map of what arrived,
  FFmpeg reads single http(s) files through it (own AVIOContext), and
  large files download at most 64 MiB ahead of playback. Checked at
  1 MB/s: 720p MP4 seek to 2:06 fetches from 33 MB, back to 0:04 plays at
  once without a request; after a restart only the first gap is fetched
  and 2:06 plays from disk; a complete MP3 replays with no request.
- Then: a complete cached file is checked against the server after it
  starts playing (one request, stopped at the head; length / ETag /
  Last-Modified). Changed, the play goes on from the cache and the next
  one fetches the new file; offline the cache stays. Checked with a WAV
  shortened on the server: next play 2:00 from the cache, the one after
  downloads the new 0:56 file.
- Not yet: a streaming VBR MP3 seeks by average frame size (approximate
  place; the in-memory takeover then corrects it); a jump waits for the
  download's next piece (no abort of a stalled read); there is no "clear
  media cache" command yet; HLS / DASH and servers without ranges are not cached; an extensionless
  address without Content-Disposition or tags is still titled by its last
  path part.
- Then: a Content-Disposition file name titles the player; a startup
  address that turns out to be media replaces its "Loading…" page with a
  page about it.

## Status (2026-11-20) — Image and figure layout

- Block images and figures: centred, up to ~60% of the page, never scaled
  up (small images keep their size, still resizable); figure columns follow
  the image width (caption ≥ 14 em). The alt text is no longer laid out
  under images.
- Consecutive figures share a row when they fit at ≥ 75% of their size,
  with one common image height (`figure_row`, unit test
  `test_layout_figure_rows`).
- Web images: `srcset` is preferred over `src` (largest ≤ 1600w / ≤ 2x),
  block remote images draw from 1024 px thumbnails (was 512; inline ones
  stay 512), height cap 480 instead of 360.
- Checked under Xvfb: local Markdown figures (row of two, single small
  figure), an HTML page with remote images (Wikimedia rejects non-standard
  thumb widths with 400; failed images leave a caption-width column).
- Hovering a block image shows its alt text as the tooltip (plus the link
  of a linked image). Consecutive plain block images share rows like
  figures.
- Style property `align` (`start` / `center`); `(role figure (align
  center))` by default centres a block figure's image and caption lines.
  Only figure columns use it so far.
- Markdown list items now take their continuation lines (indented or
  lazy), so inline markup can span the break (examples/welcome.md
  "the **Native view** button"); `test_markup_list_continuation`.

## Status (2026-11-19) — LessWrong client (`lesswrong:`)

- New forum site in `forums.hpp` / `forum_lesswrong.cpp`: frontpage, new,
  top, curated, quick takes, posts with the whole comment tree, user and
  tag pages, search (`lesswrong:search?query=…`, engine `lw`). GraphQL
  `POST /graphql`, search over `/api/search`. lesswrong.com web URLs map to
  refs (Native view, links inside posts). Services menu entry. Unit tests
  in `forum_tests.cpp` (refs, tree order, listing, search).
- Checked under Xvfb: frontpage, a post with nested comments, `lw rss
  feed`, `users/brendan-long`, `quicktakes`, `w/ai?page=2`.
- Known: no sequences, no subscriptions / RSS mapping, no karma threshold;
  search words are OR-ed by the site; MathJax in posts not checked.

## Status (2026-11-19) — What a page says about itself (<link rel>)

- `page_links.hpp`: icons, relations, OpenSearch, canonical, hreflang from
  the page head (body `<a rel=next|prev…>` for pagination); unit tests.
- Favicons: declared `rel=icon` / touch icons before `/favicon.ico`,
  remembered per host for tabs and bookmarks (session only).
- Page panel: "Page links" group (Previous / Next page, Contents, Index,
  Search, Author, License …, Canonical address).
- OpenSearch: green plus on the engine tile, "Add …" in the engine menu,
  saved to search.sexp and selected.
- Canonical: page bookmarks store / match the page's canonical address when
  it is the same page (tracking parameters dropped; `safe_canonical`).
- Languages: flag icon in the URL bar for pages with hreflang versions;
  the menu (and Preferences) set the preferred languages, sent as
  Accept-Language. The menu font now covers Latin Extended, Greek and
  Cyrillic; other scripts show English language names.
- Checked under Xvfb (isolated state): docs.python.org (py.svg icon, panel
  links, Next page, added "Python" engine in search.sexp, bookmark of
  `?utm_source=test` stored without it, star / Remove Bookmark match),
  mozilla.org (58 languages, switch to /de/), httpbin.org/headers shows
  `de,en;q=0.9`.
- Known: site icons are not persisted across sessions; visits / history
  keep the URL as visited (no canonical); the declared Up relation does not
  drive the Up button; Python's search page is JavaScript-only, so its
  engine finds nothing in xanatoo.

## Status (2026-11-19) — Feed button in the URL bar

- A web page that announces RSS / Atom feeds (`<link rel="alternate"
  type="application/rss+xml|atom+xml">` in its head) shows the orange
  feed icon among the URL-bar buttons; the tooltip names the feed. One
  feed opens on click, several are offered in a small menu (titles from
  the links). `feed_links` unit-tested next to `feed_autodiscover`.
- Checked under Xvfb: jvns.ca (one Atom feed, opens atom.xml; the feed
  page has no icon), wordpress.org/news/ (three feeds in the menu, the
  comments feed opens).
- Known: no probing of /feed.xml etc. on pages without the link (would
  cost a request per site); JSON Feed links are ignored (no parser).

## Status (2026-11-19) — URL bar completes typed addresses

- Typed text without a scheme gets `https://` (`example.com`,
  `localhost:8080/x`); `/`, `./`, `../`, `~/` (and `.` / `..`, drive
  paths) become `file://` URLs, relative ones against the cwd. Bare names
  of an existing file or bundled example still open it; keyword searches
  and text with blanks are untouched. Both the toolbar field and the
  Ctrl+L minibuffer prompt (`complete_location`); pure part
  `complete_typed_address` unit-tested in `file_url_tests`.
- Not checked in the GUI. Known: `localhost` gets https too; text with
  blanks is not sent to the default search engine.

## Status (2026-11-19) — Media bookmarks on the timeline

- Right-click in the Media panel: Bookmark Position m:ss (the seek bar
  point under the pointer, else the current position) / Remove Bookmark
  at m:ss, Go to, Copy Address at, Bookmark File / Remove File Bookmark.
  Positions are Media Fragments addresses (`…/a.mp3#t=12.5`); they show
  as green lines on the seek bar, a bookmarked file as a green ribbon
  right of the title. Opening a `#t=` address starts there; for the file
  already playing it only seeks. Unit tests for the fragment parsing.
- Checked under Xvfb (isolated state, 60 s WAV): start from `#t=20`,
  menu, bookmark position + file (stored addresses checked in sqlite),
  line + ribbon drawn, hover names the mark, right-click on the line
  offers removal, both removed, `#t=15` from the address bar seeks
  without reloading; `red.mp4#t=0.3` opens through FFmpeg.
- Known: the end of a `t=10,20` range is ignored (start only).

## Status (2026-11-19) — Played media is in the history

- Sound / video that goes to the Media panel is a visit
  (`record_media_visit`): link (source = the page, href), typed /
  bookmark / History panel / command line kinds as for pages; leave time
  when stopped, replaced or on quit. Also listed in the History menu and
  the URL ring. The view keeps its page and its visit.
- Checked under Xvfb (isolated state): command-line file, two link
  clicks, replay from the History menu (`address`) and the History panel
  (`history`, source = picked visit), leave times.
- Known: the visit title is the file name; tag titles arrive later and
  are not written back.
- 2026-11-24: replaying from the History panel no longer adds a row: the
  player takes the picked visit (`visit_resume`, as pages do), also for
  streams found playable by the fetch; Shift / new tab still record a
  `history` visit.

## Status (2026-11-19) — .txt keeps its lines

- `.txt` files read as plain text, not Markdown: blank-line separated
  chunks become monospace blocks (the web `text/plain` reader), so logs,
  ASCII art and hard-wrapped notes look as written; `# x` or a leading
  `(` stay text. Written back (drafts, export to `.txt`) as plain text by
  `serialize_plain_text`; round trip tested. Gopher / Spartan / Nex text
  items, which already parsed as "remote.txt", now keep their lines too.
- Checked under Xvfb: a sample with indentation / ASCII box, and the
  37 MB log (one 400k-line block): opens in ~6 s, ~376 MB, Ctrl+End < 2 s.
- Known: blank-line runs and whitespace-only lines collapse to one blank
  line when an edited `.txt` is saved.

## Status (2026-11-19) — Binary files no longer load as text

- The 2.5 GB "folder listing" was not the listing: the earlier test had
  opened `big.mp4` as text (before the startup fix), SIGTERM did not end
  that process, and the later RSS checks picked it by `head -1` of the PID
  list. A listing of 40 PNGs + MP4 stays at ~205 MB, flat.
- Real bug, fixed: any binary file opened as a document (startup argument,
  listing link, tab, session restore) was read and laid out as text; a
  35 MB file went past 1.4 GB, kept growing and ignored SIGTERM.
  `load_doc` now sniffs 8 KiB (`looks_like_binary`) and shows a read-only
  "binary data (size)" page with a link to the folder (`App::binary_paths`).
- Checked under Xvfb: 35 MB random `.bin` from the command line and from a
  listing click (~200 MB, flat; F2 says read-only). Unit test for the sniff.
- Large text is fine, no cap needed: a 37 MB / 400k-line log opens in
  ~10 s, peaks at 1.46 GB while parsing, settles at ~355 MB; Ctrl+End in
  ~2 s, and SIGTERM ends it. (The binary case was pathological.)
- `.txt` now keeps its lines (asked for): see the next status above.

## Status (2026-11-19) — Video plays in the Media panel

- `media.hpp`: backend interface (`MediaSource`) and a decode-ahead pipe
  (`MediaPlayback`: worker thread, sound for the callback, I420 pictures
  for the main thread, sound as the clock, wall clock without sound).
  Backends: FFmpeg (`XANATOO_FFMPEG`, desktop, `ffmpeg-headless` in the
  flake; streams http(s)) and Android AMediaExtractor + AMediaCodec
  (`media_android.cpp`, `-lmediandk`). Windows / WASM: none (links go to
  the system as before).
- Player: backend formats (video, `.opus`, `.m4a`, `.aac`, …) go through
  the pipe; the picture is an IYUV texture above the controls (click =
  pause), the floating panel fits the video. A playable file given on the
  command line plays (the tab lists its folder) instead of loading as text.
  Page-link tooltips no longer hang over panels.
- Fixed while testing: a 12-picture cap dropped the oldest pictures to
  read sound ahead, which in MP4 (pictures decode ~0.5 s behind their
  sound) were always the due ones: the picture froze. A full queue now
  stops decoding (regression test with a lagging fake source).
- Checked under Xvfb: `examples/video.md` (H.264 + AAC MP4, VP9 + Opus
  WebM), pause by click, seek while paused, rapid seeks and skips on a
  60 s 720p clip (picture in sync), panel fit. Tests: `test_media` (pipe
  with fake sources; FFmpeg on `tests/data/video`).
- Not checked: Android at run time (only compiled), real sound by ear,
  remote streams.
- The "listing took 2.5 GB" note was a misreading: see the next status.
- Next: fullscreen / keys; play YouTube / PeerTube stream URLs here instead
  of mpv; `<video>` / `<audio>` in web pages; subtitles; podcast enclosures.

## Status (2026-11-19) — Sound: MP3 / FLAC / Ogg Vorbis / WAV links play

- Plan (from the media question): audio first with small vendored decoders
  on SDL's own audio output; video / AAC later behind a decoder interface
  (FFmpeg on desktop, Android `AMediaExtractor` + `AMediaCodec`, browser
  on WASM), mpv links stay the fallback.
- Done: `audio.hpp` (dr_mp3 / dr_flac / dr_wav / stb_vorbis in `external/`,
  sniffing by content, titles from ID3v2 / Vorbis / FLAC tags, MP3 seek
  table), `sdl::AudioOut` (SDL2 callback device / SDL3 device stream),
  player `app_audio.cpp`: an audio link (local, `file:`, http(s)) plays in a
  well at the left of the status line (play / pause, click-to-seek bar,
  title + time, stop); Go → Sound; `examples/sound.md` with three
  synthesised clips; About → Sound; report line "audio decoders".
  Details: `docs/dev/CONTENT.md` "Audio".
- Then: the controls moved out of the status line into a dockable Media
  panel (Panels → Media; opens on play, closing it stops): title, format,
  seek bar (click / drag), times, back 10 s / play-pause / forward 30 s /
  stop, volume slider. Checked under Xvfb: play, drag volume, seek, pause,
  close, reopen idle.
- Checked under Xvfb (SDL_AUDIODRIVER=dummy): all three example formats,
  end of file, seek by click, replay, stop, menu. Test: `test_audio`
  (fixtures in `tests/data/audio`); `checks.sdl3-api` builds the bridge.
- Not checked: WASM, Windows (the user confirmed sound on PC and Android).
- Next: Opus (libopusfile, optional); start remote files while they
  download; keyboard shortcuts for the player; an inline player for
  audio links / `<audio>` in pages; podcast enclosures in feeds; then the
  video / AAC decoder interface.

## Status (2026-11-19) — URL cache: Content-Type, not the name, decides

- Bug: `https://en.wikipedia.org/wiki/File:X.jpg` went to the image
  viewer by its ".jpg" and failed (and with only `is_image_url` patched,
  to the system browser, as `is_web_url` also refused image names).
- New persistent URL cache (`url_cache.hpp`): bodies in
  `cache_dir()/urls/`, metadata (status, Content-Type, ETag,
  Last-Modified, final URL, time, size) in `cache_dir()/urls.sqlite`.
  Every web fetch and remote image download records there; remote images
  now live in `urls/` (old `images/` emptied by pruning).
- Image-named http(s) addresses are fetched unless known to be images;
  `image/*` answers open in the gallery, HTML as a page. Gallery clicks
  stay optimistic and switch to the page when the download is HTML.
  Details: `docs/dev/CONTENT.md` (images).
- Checked under Xvfb: direct File: URL → page; gallery link → page, Back
  → source page, second click → page without image download; Example.jpg
  → one fetch, gallery. Test: `test_url_cache`.
- Possible follow-ups: conditional requests (If-None-Match /
  If-Modified-Since) and offline reading from the cached bodies; reuse the
  body the image worker already got when switching to the page; small-net
  answers into the metadata too; ImageCache could skip decoding bodies the
  cache knows are not images.

## Status (2026-11-19) — Wikipedia / Grokipedia citations as footnotes

- `html_link_footnotes` (`src/html_footnotes.cpp`, run at the end of
  `parse_html_page`): bracketed same-page reference links ("[1]", "[a]")
  into an ordered notes list become `FootnoteRef` spans, the list items
  `Footnote` nodes in the list's place (back links dropped). Works for
  `wikipedia:` (Parsoid), en.wikipedia.org web pages and grokipedia.com
  pages (there is no `grokipedia:` scheme; its pages open as web pages).
  Footnote overlay, `#fn:` jumps and Markdown `[^key]` export now apply.
- Checked on saved Ada Lovelace (193 notes) and Alan Turing Grokipedia
  (131 notes) pages, and under Xvfb (superscript marks + overlay).
  Test: `test_html_link_footnotes`.
- Possible follow-ups: Wikipedia's short-footnote → bibliography links
  (`#CITEREF…`) could become `Cite` spans; a native `grokipedia:` ref.

## Status (2026-11-19) — Colours and fonts from another style sheet

- Layout → Colours / Fonts (and the toolbar style button, and Sheet /
  Colours / Fonts tabs in the Style Sheets panel) take that property group
  from a second sheet; spacing stays with the applied sheet. Any existing
  sheet works as colour or font source — no files were split.
- `StyleChoice` + `load_style(choice)` / `copy_style_group` in style.cpp;
  variants carry a group mask so the theme's variant keeps its spacing and
  the lender's variant supplies the colours. Saved as `style_colors` /
  `style_fonts` in view.conf, applied on top of pinned sheets.
- Colour tab rows show paper / text / link swatches, Font rows the body
  family (`StyleEntry` now carries a preview, filled by `list_styles`).
- Tests: `test_style_choice_mix` (incl. member-count tripwire for
  BlockStyle / InlineStyle), `test_style_choice_variants`. Checked under
  Xvfb: menus, panel tabs, status line, view.conf.
- Possible follow-ups: per-pin colour / font overrides; the manager
  could show the active mix; a spacing group (Compact) as a third layer.

## Status (2026-11-19) — Android: bundled CA roots, verify diagnostics

- Android 5 tablet: "TLS handshake failed: X509 - Certificate verification
  failed". Its frozen store lacks ISRG Root X1 (Let's Encrypt, Android
  7.1.1+); the DST Root CA X3 cross-sign expired 2021 and Mbed TLS checks it
  strictly. The APK now ships nixpkgs' `cacert` as `certs/ca-bundle.crt`,
  which `tls_mbedtls.cpp` adds to the system store.
- Mbed TLS errors now name the verify flags (untrusted CA / expired / not
  yet valid / CN mismatch) and, for an untrusted chain, the issuer it ends
  at. Checked on desktop with a store minus ISRG roots (fails naming ISRG
  Root X1, passes with the bundle) and badssl.com expired / wrong-host.
- Open: confirm on the Android 5 tablet and Fire OS 5; the bundle follows
  nixpkgs, so refresh the flake lock for releases.

## Status (2026-11-19) — Touch ends hover

- Lifting the last finger now calls `pointer_leave`: `app.hover` is reset,
  `mouse_x/y` move off-window (`kPointerAway`) and ImGui gets no mouse
  position (`UiState::pointer_away`, overriding the SDL backend's
  global-mouse fallback, which still reports where the finger was). Link
  highlights / tooltips, title-bar buttons, History rows, gallery edge
  hints and ImGui menu items no longer stay lit after a tap or drag.
  The next mouse motion or touch ends it.
- Gallery hover hints read `app.mouse_x/y` instead of SDL's mouse state.
- Builds, unit tests pass; not yet tried on a real touchscreen.
- Possible follow-up: also call `pointer_leave` when the mouse leaves the
  window (SDL window-leave event), which leaves hover stuck the same way.

## Status (2026-11-19) — History panel row menu and Delete

- Right-click on a History row: Open, Open in New Tab, Open as New Visit
  (or "Go Back to This Visit" with rewinding off), Copy Address, Remove
  from History. Delete removes the selected row; the selection moves to
  the row taking its place.
- `remove_visits` (visits.hpp): deletes visits, re-links their children
  to the removed visit's source, decrements `pages.visit_count`.
  `store_visit` turns a removed source into NULL instead of failing the
  foreign key. Test in `sqlite_db_tests.cpp`.
- No row tooltip while a popup (the menu) is open.
- Checked under Xvfb: menu, remove via menu and via Delete (tree re-linked).
- Not done: removing several rows at once, undo, "remove all visits of
  this page / site".

## Status (2026-11-19) — History visits continue the picked branch

- Opening an old visit from the History panel (one no view's Back /
  Forward trail holds any more) recorded a `history` visit without
  source, so browsing on from it drew a new trail. Now its source is the
  picked visit (`App::visit_from` → `NavHistory::pending_from`; new tabs
  via `origin_visit`), so the new visits grow that visit's branch.
- Follow-up: a plain click (rewind mode) no longer records a `history`
  visit at all, also for visits no view's trail holds: the view's entry
  takes the picked visit's id (`App::visit_resume` →
  `NavHistory::pending_resume`). New tab / Shift still record one.
- Builds, unit tests pass; not yet tried interactively.

## Status (2026-11-18) — History clicks go back instead of revisiting

- Clicking (or Enter on) a History panel visit that is still in a view's
  Back / Forward trail now steps that trail to it (focusing the view)
  instead of opening the page as a new `history` visit, which flooded the
  log. Visits no view holds still open anew, as do middle-click and Ctrl+Enter.
- Kept the old behaviour as a preference until more user testing:
  "History clicks go back in the view" (`ViewSettings::history_rewinds`,
  on by default); Shift+click / Shift+Enter does the other mode.
- Builds, unit tests pass; not yet tried interactively.

## Status (2026-11-18) — History panel as a trail tree (history plan step 4)

- The History panel draws the persistent visit log newest first with a
  `git log --graph` lane graph: followed links continue a lane, tabs
  opened from a page fork, typed / bookmark / external starts are hollow
  dots; day headers; anchor jumps and reloads within a page share a row
  (`×n`); session restores stay separate rows linked to the previous run.
- `history_trail.hpp` (pure lane / run functions, `tests/history_trail_
  tests.cpp`), `visit_page` (keyset paging by time + id, `LIKE` filter;
  test in `sqlite_db_tests.cpp`), panel in `src/app_history.cpp`.
- 200 visits per page, more on scroll / End; refreshed after each visit
  and when another process writes. `/` or Ctrl+F filter (live), arrows /
  Home / End / Enter / Ctrl+Enter, Esc clears filter then closes. Hover
  tooltip with time, dwell, source, href and the observation.
- Checked under Xvfb with an isolated state dir and seeded visits: forks,
  merges, lanes crossing day headers, restore across days, filter,
  tooltip, Esc, paging through 465 visits.
- Not done: "this tab only" toggle, Context panel on hover, FTS.
- Next: step 5, page thumbnails (docs/HISTORY.md order of work).

## Status (2026-11-18) — Visit graph and observations (history plan step 3)

- Every page shown in a view is a visit in `xanatoo.sqlite` (`visits`,
  `pages`), linked to the visit it came from, with its kind (link,
  address, bookmark, history, new-tab, restore, external, reload, nav),
  href / node of the followed link, leave time and view id. Session
  restore links to the previous run's visit. Back / Forward add nothing.
- Every fetch records an observation (status, content type, ETag,
  Last-Modified, raw-body hash, document text hash, size), computed on the
  worker; identical ones are reused. Local files: text hash + mtime.
- `visits.hpp` / `visits.cpp`; recording in `app_nav.cpp`
  (`record_visit`, `record_reload_visit`); details `docs/HISTORY.md`.
- Tests (`tests/sqlite_db_tests.cpp`: text hash, kinds, observation reuse,
  visits / pages, --no-save); checked end to end under Xvfb.
- Next: step 4 (done, see above).

## Status (2026-11-18) — Bookmarks and input histories in SQLite (history plan step 2)

- `statedb.hpp`: `state_dir()/xanatoo.sqlite` holds bookmarks and the
  url / path input rings as single-row writes, so two running xanatoo no
  longer overwrite each other's bookmarks / history (the text files were
  rewritten whole). Old files imported once, then kept; `bookmarks` stays
  as an export rewritten after each change. `poll_shared_state` picks up
  other processes' changes (`data_version`, once a second).
- Dropped `load_bookmarks` / `save_bookmarks` / `bookmarks_path` (util)
  and `load_` / `save_minibuffer_history` (minibuffer); callers use
  `stored_bookmarks`, `store_bookmark_add` / `_remove`,
  `stored_input_history`, `record_input_history`.
- Tests in `tests/sqlite_db_tests.cpp`; checked with a copy of the real
  state dir and two instances started together under Xvfb (34 bookmarks,
  200 + 3 ring entries imported once; all stores at schema 1, WAL).
  Not checked by hand: a bookmark added in one window appearing in the
  other's menu (covered by the data_version unit test only).
- Next: step 3 (done, see above).

## Status (2026-11-18) — Shared SQLite layer (history plan step 1)

- `sqlite_db.hpp`: `open` (WAL, synchronous=NORMAL, busy timeout,
  foreign keys; Create / ReadWrite / ReadOnly), `migrate` / `open_store`
  (`user_version` steps in BEGIN IMMEDIATE; a newer file opens read-only
  with a warning), `data_version`, RAII `Db` / `Stmt` / `Tx`.
- revstore and sidestore ported (old schema = step 0), nostr_store opens
  through it but keeps its own column migration.
- `tests/sqlite_db_tests.cpp`; all 29 ctest targets pass.
- Next: step 2 (done, see above).

## Plan (2026-11-18) — Browsing history graph, snapshots, shared SQLite

- Plan only, nothing implemented: `docs/HISTORY.md`. Untangled into
  A shared SQLite layer (WAL, busy timeout, `user_version` migrations,
  `data_version` refresh across processes), B visit graph (visits as nodes,
  `source` visit + link kind as edge), C History panel as a time-ordered
  `git log --graph` trail tree, D observations (etag / last-modified /
  raw hash / canonical text hash per fetch), E snapshots in revstore's
  content-addressed objects (bookmarks first, `address@observation`,
  Wayback fallback), F `history:graph` view with page thumbnails.
- Next: step 1 (`sqlite_db.hpp`, port the three stores), step 2 (URL ring
  + bookmarks into SQLite: today two processes clobber each other's text
  files), then B+D recording, then C.

## Status (2026-11-18) — Help panel

- Shift+F1 / Panels → Help Panel: a dockable panel (docked right) explaining
  the GUI element under the pointer — menus and items, toolbar buttons,
  address / search fields, tabs, window title controls, resize edges, dock
  separators, status line, tile divider, scrollbar, links, images,
  stretchtext, gallery and paged-reading chrome, every panel body.
- ImGui widgets found through ImGui's item hooks (`IMGUI_ENABLE_TEST_ENGINE`,
  hooks in `ui.cpp`); canvas chrome through the clicks' own hit-tests
  (`app_hoverhelp.cpp`). ~240 topics in `src/ui_help.cpp`; unlisted widgets
  show their label + tooltip. `docs/UI.md` "Help panel".
- Checked under Xvfb: toolbar, menu item, address field, tab, link, close
  box, dock edge, status line. Not done: texts for dynamic menu entries
  (Services list, history / bookmark entries) and the explorer panels'
  individual widgets (they fall back to label + tooltip).

## Status (2026-11-18) — Usenet / NNTP reader

- Read-only, anonymous NNTP client (`XANATOO_NNTP`, plain TCP; `nntps:`
  over TLS): `news://host/` hierarchies (folded above 300 groups),
  `news://host/comp.lang.*` wildmats, `news://host/GROUP` recent threads
  (OVER, 150 per page), `nntp://host/GROUP/N` the thread around N,
  `news://host/MSGID`, hostless `news:GROUP` on nntp.csiph.com (gmane.* on
  news.gmane.io). RFC 2047 headers, MIME / QP / base64 bodies, flowed text,
  quotes as BlockQuotes, git patches as code. `docs/NNTP.md`,
  `tests/nntp_tests.cpp`.
- Server list `examples/usenet.md` (Help → Examples, Services menu, the
  directory): every listed server probed; marked by what works without an
  account. Services menu: Usenet servers page and Gmane.
- Checked live (scratch driver + Xvfb): group lists on csiph (45k groups),
  gmane.*, tilde.club; comp.lang.c threads; gmane git patch thread;
  Message-ID page; nntps on csiph / mixmin / paganini; login-only servers
  report "needs a login to read". Not done: AUTHINFO, posting, read marks.

## Status (2026-11-18) — Ctrl+wheel zooms the text

- Ctrl+wheel over a pane zooms the text one point per notch like a pinch:
  `view_anchor_at` the pointer, then `zoom_by` (`on_mousewheel`,
  `app_events.cpp`). Works in paged mode too; gallery and floats keep their
  own wheel handling.

## Status (2026-11-18) — Context panel: hovered images

- Hovering an image that is no link shows its original in the Context
  panel, fitted (never enlarged) on the gallery background with name,
  size and scale below, like `//gallery//item:N` (`draw_context_image`).
  Image-link targets use the same view now instead of a laid-out
  thumbnail. Checked under Xvfb with a local image; remote ones load
  through the image cache with the gallery's progress note.

## Status (2026-11-18) — Source views: image links, invalid-structure warning

- `//source-xml` failed ("inline text on a container node") on HTML pages
  with a linked block image (`<figure><a><img></a></figure>`): the importer
  keeps the link as one empty Link span on the Image node, which neither
  native format could hold (sexpr dropped it silently). Both now write it
  (`<image href>`, `(img … :href)`) and read it back (`image_link_href`).
- Other spans a format cannot hold are left out *and reported*
  (`serialize_xml` / `serialize_sexpr` `unwritten`); the source views show
  an "Invalid document structure" warning note naming the nodes.
- Markdown too: a lone `[![alt](src)](href){attrs}` line is a linked block
  image, and the writer emits it. (A lone badge line used to be a paragraph
  with an inline image; it is now a block image, like a lone `![…](…)`.)
- Org and gemtext lost block images altogether. Org now writes
  `#+ATTR_HTML: :alt …` + `[[file:a.png]]` / `[[href][file:a.png]]` and
  reads a paragraph that is only such a link back as an image (also fixed
  the inline image writer's invalid `[[href][[[src]]]]`); gemtext writes
  `=> src alt`, then `=> href` for a linked one (one-way: gemtext has no
  images).

## Status (2026-11-18) — Gallery Up strip and background

- `//gallery` (the grid) has the Up strip too; in both views it is a thin
  band (44 px × ui scale, doubled from 22 to be easier to hit) in the middle of the top edge, lit by a radial
  glow texture and ▲ on hover. New sheet role `gallery` (background, color;
  black in default.xss) styles the grid and the single image's backdrop.
- The single image's Prev / Next zones are lit the same way on hover: a
  radial glow from the middle of the left / right edge (the Up glow's size:
  as deep, as long as the Up strip is wide, capped at the view height) with ◀ / ▶, replacing the full-height tint and box.
  Checked under Xvfb: hover glow, click goes to the page.

## Status (2026-11-18) — Image loading order and keep-alive

- Remote images on screen jump the download queue (`want_image_now` from
  the placeholders and the gallery viewer); before, the queue was plain
  document order, so the end of a 300-image 4chan thread waited ~16 s and
  then filled all at once. Now ~0.5 s (Xvfb, cold cache).
- Image downloads reuse HTTP(S) connections (`https_get_follow_pooled`,
  `HttpResponseFraming`): the whole thread loads in ~4 s instead of ~15 s.
  Checked against a local server sending chunked / Content-Length bodies
  and dropping reused connections (retried fresh, files byte-identical).
- Relayouts after image arrivals are batched (≤ one per 150 ms).
- Not done: thumtoo's thumbnail queue has no on-screen priority (it kept
  up with the downloads in tests); other HTTP clients still use one
  connection per request; downloads of a page left behind keep running.

## Status (2026-11-18) — Forum clients

- Read-only native views for Discourse (`discourse:HOST`), Lobsters
  (`lobsters:`), 4chan (`fourchan:` — a scheme cannot start with a digit),
  Stack Exchange (`stackexchange:HOST`), Bluesky feeds / threads
  (`bsky:HANDLE`) and Flarum (`flarum:HOST`); Services menu entries, Native
  view toggle and Up for the fixed-host sites. `XANATOO_FORUMS`,
  `docs/FORUMS.md`, offline tests in `tests/forum_tests.cpp`.
- Checked live (scratch driver + Xvfb): every listing and thread kind.
  9gag skipped (no API). Not done: subscriptions for forum listings, the
  `bluesky` search engine still links web pages. Next: public-inbox
  (NNTP itself is done, see above).

## Status (2026-11-18) — Pictures for image addresses in text

- Bare image URLs in text (Lemmy `pictrs` links and the like) and links
  written as their address show the picture under their paragraph
  (display-time, `LayoutOptions::auto_images`); View → "Show images of
  image addresses" (also in Preferences) turns it off, saved in view.conf.
  A click on the picture opens the image viewer. Checked in Xvfb against a
  local HTTP image (shown, toggle off/on, click → viewer). Not covered:
  real Lemmy threads with many pictures (thumbnails queue like any remote
  image), per-page instead of global switch.

## Status (2026-11-18) — Gallery: Up goes straight back to the page

- Up from `page//gallery//item:N` (Esc, toolbar Up, the top strip) now
  returns to the page, at the image (`gallery_up_address`) when the gallery
  was of the whole page or one collection; `locator_up` drops
  `//gallery//item:N` in one step. The grid is a button in the image view's
  top-right corner (or `g`) → `page//gallery#item:N`.

## Status (2026-11-18) — Image loading progress

- Image placeholders in documents show "Loading image…" with bytes and a
  progress bar (sweep when the size is unknown, dimmed while queued;
  "Preparing image…" while thumtoo builds a thumbnail, "Cannot load image"
  on failure); the `//gallery` viewer shows the bar and byte count under
  its "Loading" line. Per-worker `TransferMeter` in `ImageFetchShared`.
- Checked in Xvfb against a slow local HTTP server (with and without
  Content-Length, document and gallery). Not covered: small-net image
  sources (same meter hooks), image downloads are still not cancellable.

## Status (2026-11-17) — X11 / Wayland primary selection

- Selecting text in a document view sets the primary selection (drag on
  release, double / shift clicks, Shift+arrows, Select All); selections the
  program sets (history, passages, undo, find, tab / view switches) do not.
  Middle-click in edit mode pastes the primary selection on Linux
  (clipboard elsewhere, as before). Uses `SDL_{Set,Get}PrimarySelectionText`
  (SDL3; SDL2 >= 2.26).
- ImGui text fields take part: a selection in the URL bar, search field,
  prompts… becomes the primary selection, and a middle-click on a field
  inserts it at the click point (URL bar included, no select-all).
- Checked in Xvfb with xclip: document and URL-bar selections out,
  middle-click into URL bar and document in, tab switch keeps an external
  selection. Not covered: password / read-only ImGui fields (deliberately
  not published), Wayland (SDL's contract only), multi-line text into
  single-line fields (ImGui drops the newlines, as with Ctrl+V).

## Status (2026-11-17) — Stop ends every service's transfer

- `TransferMeter::cancel` points at the job's `abandoned` flag; the read
  loops of HTTP(S) (so all web services), Gemini, Gopher, Spartan, Nex and
  Finger check `transfer_cancelled()` per block. Before, Stop only dropped
  the job and the worker kept reading to the end. Checked in Xvfb with Esc
  on slow local Nex and plain-HTTP transfers; Gemini / Spartan / Finger
  only by code (same one-line check). Not covered: worker threads a service
  spawns itself (no meter), connect / TLS handshake waits (bounded by the
  15 s socket timeouts), the Emscripten fetch transport.

## Status (2026-11-17) — Gopher transfers can be stopped

- Stop / Esc and the Downloads panel Cancel now end Gopher transfers (the
  read loop ignored both before; a confirmed download also stayed Pending,
  so the panel offered no Cancel and showed no progress). Downloads stream
  to the file; Navigate offers a non-image binary after the first 512 bytes
  instead of reading the whole item twice. Checked in Xvfb against a slow
  local Gopher server (offer after 64 KiB; Esc closed a text transfer).
  Downloads-panel Cancel itself not clicked through in Xvfb.

## Status (2026-11-17) — Gamepad cursor auto-hides

- The stick cursor is drawn only within 3 s of the last gamepad input
  (buttons, right/left stick, triggers); it keeps its position and shows
  again on the next input. Built + unit tests; not tried with a real pad.

## Status (2026-11-17) — Matrix: read-only rooms, directories, Matrix Explorer

- `matrix:` refs in the spec's URI form (`matrix:r/room:server`,
  `matrix:u/user:server`, `matrix:roomid/…[/e/…]`) plus
  `matrix:directory/server` for public room directories; matrix.to links
  map both ways. Details: docs/dev/SERVICES.md "Matrix".
- Anonymous: directories, room summaries, profiles (verified live against
  matrix.org and zirco.dev in Xvfb). Room messages / space contents need
  an access token (Credentials → Matrix); that path is unit tested with
  fixture JSON only, never run against a real server here (no token).
- Matrix Explorer panel (servers / rooms / spaces / people seen so far,
  Room directory, Open field). Checked in Xvfb.
- Later: sending messages / joining (needs login + sync, deliberately not
  started); media (mxc:// needs authenticated media downloads); paging
  space hierarchies beyond 50; Subscriptions for rooms; style sheet.

## Status (2026-11-17) — Real toolbar icons in Nix builds; `dir///gallery`

- WASM (and the Nix native / Windows / R36S packages) showed the crude
  drawn fallback icons: `rasterize_icons.py` found neither ImageMagick nor
  `rsvg-convert` in the build sandbox. `librsvg` added to their
  nativeBuildInputs (Android already had it). Verified: `.#xanatoo-wasm`
  log shows 67 × convert, 0 × fallback; not looked at in a browser.
- A directory's address keeps its trailing '/', so its gallery is
  `file:///pics///gallery`; `parse_locator` refused a `//` preceded by '/'
  and the path collapsed to `/pics/gallery` (reload, Back, re-entering the
  shown address). Now a slash run counts as base-'/' + `//`, unless it
  follows the scheme. Unit tests; checked in Xvfb (before / after).

## Status (2026-11-17) — Nested inline styles (marks); Nelson bibliography example

- `examples/ted-nelson-bibliography.md` (was an untracked `DOC.md`).
- Markdown italic inside bold, `***both***`, links inside bold / italic and
  styled link text now parse: flat spans gain `InlineSpan::marks`
  (docs/dev/CONTENT.md "Inline marks"). Round-trips through Markdown,
  S-expressions and XML (`marks` attribute); HTML import sets them too.
  The heading code path is unchanged; the document's link "headings" are
  `**1. [Title](url)**` lines, whose link used to stay literal text.
- Checked in Xvfb with the bibliography. Not done: org-mode export drops
  marks; the editor's Bold / Italic toggles replace the kind and leave
  marks alone.

## Status (2026-11-17) — Versioned download names; honest WASM network text

- Release assets / site downloads are `xanatoo-<version>-<platform>.<ext>`
  (`android-universal.apk`, `windows-x86_64.zip`, `windows-i686.zip`,
  `wasm32.tar.gz`; `+` → `-`); R36S keeps `xanatoo.zip` for PortMaster.
  `<target>.json` gains `file`; `assemble.sh` links `@file-<target>@`;
  `publish-build.sh` deletes the previous file after the new json;
  `fetch-builds.sh` still reads the old fixed names.
- Verified: `site-from-release` against today's (old-format) release and
  site; a fake new-format release served locally, then a second fetch from
  the resulting site alone (identical output). `publish-build.sh` stale
  asset removal not yet run on GitHub.
- Page: Windows stays "offline edition" (still true: MINIMAL_PORT, no
  sockets/TLS on WIN32); WASM text now says which services pass CORS.
- The live `wasm/` (no COOP/COEP on Pages) did not start at all: headless
  Chromium shows "SharedArrayBuffer transfer requires
  self.crossOriginIsolated". Fixed with `mk/wasm/coi-sw.js` + a gate in
  `shell.html` (docs/PORTS.md). Verified in headless Chromium on a plain
  `http.server`: registers, reloads, `crossOriginIsolated`, welcome.md
  opens; Wikipedia / HN XHRs still 200 under COEP. Not yet seen on the
  real Pages site or in Firefox / Safari.
- Headless browser does work here: the "never run in a browser" note
  (2026-11-13) was a leaked `LD_LIBRARY_PATH` (alsa-lib) breaking
  chromium's glibc; `env -u LD_LIBRARY_PATH`.
- `website/404.html`: old fixed download URLs → `/#download`.

## Status (2026-11-17) — Website in this repo; CI builds go straight to it

- Website sources moved here from xanatoo.github.io into `website/`;
  `nix/site.nix` adds `.#release-<target>` (android / r36s / win64 /
  win32 / wasm assets + `<target>.json`), `.#site`, `.#site-builds` and
  the apps `site-from-release`, `site-serve`, `publish-build`. The site
  repo is now just `pages.yml` running `site-from-release`. Details:
  `docs/dev/PLATFORM.md` → Website and downloads.
- `artifacts.yml`: one matrix job per target (wasm / win moved out of
  `check.yml`, which now only runs `nix flake check`); master successes
  replace their own assets on the `continuous` prerelease and trigger the
  site deploy. `website/**`-only pushes skip check / artifacts
  (`website.yml` only redeploys).
- Verified locally: `site-from-release` against the live site (no release
  yet → fallback keeps every download and its version); `.#site` glue
  with stub packages; actionlint, shellcheck. Not yet run on GitHub;
  needs the `SITE_DISPATCH_TOKEN` secret.

## Status (2026-11-17) — Related Sites panel (renamed, Follow toggle)

- "Recommendations" → "Related Sites" (the list is similar sites, not
  recommendations): UI, `WindowRole::RelatedSites`, `app_related.cpp`,
  `related_sites.{hpp,cpp}`, session `related-sites.*` (old
  `recommendations.open` still read; old geometry is dropped).
- "Follow page" checkbox (`UiCommand::RelatedFollow`, saved in the
  session): off holds the list on the shown site, so clicking its rows no
  longer reshuffles it; "held" shows when the focused page is elsewhere.
  Verified under Xvfb (lwn.net held → kernel.org; Follow on → kernel.org's list).

## Status (2026-11-17) — Recommendations panel (similar websites)

- Panels / Go → Recommendations (`WindowRole::Recommendations`,
  `app_recommend.cpp`, pure parsers in `recommendations.cpp`, tested in
  `test_recommendations`): sites similar to the focused page's site,
  asked once per host while the panel is open, kept for the session.
  Click opens, middle-click / context menu opens a new tab, Refresh asks
  again. Verified under Xvfb (lwn.net, kernel.org via a row click,
  en.wikipedia.org falling back to wikipedia.org).
- None of the requested services has a key-less API. similarsites.com's
  public pages embed their list as JSON and need no key (primary source).
  webXtrend (free token, 100/day) and similars.net (free key, 1000/month,
  link-back credit) are optional, configured under Credentials; both
  parsers are written from the docs only (no key to test with).
  similarsitesearch.com's API is gone (404); RapidAPI needs a key.
- Possible next steps: on-disk cache per domain (helps the keyed
  services' quotas); Curlie category siblings as another key-less source
  (Curlie search by domain is noisy: it matches pages mentioning it).

## Status (2026-11-17) — Font collection members

- Font lookups return `FontFace` (file + face index); `Font::load` opens
  that member and `Font::face()` reopens it (FontSet variants, small
  faces, chrome fonts, fallbacks). FontConfig passes `FC_INDEX` (also the
  named instance of variable fonts); the FontConfig-less scan returns the
  scanned member, so a `.ttc` no longer loads face 0 of another family.
  ImGui menus get `FontNo`. `fallback_font_paths` → `fallback_font_faces`,
  `ui_font_path` → `ui_font_face`; `fontconfig_find` stays for path-only
  callers (math font).
- Scan (no FontConfig): each file opened once per member (face 0 also
  gives the count; no extra counting open); bold / italic from the style
  name before file-name hints, which now apply to single-face files only.
  Still one full scan at first lookup, cached — startup cost only; leave
  it unless Android startup is measured to suffer.
- Not checked on a device; the `-DXANATOO_FONTCONFIG=OFF` build compiles
  and its tests pass on Linux.

## Status (2026-11-17) — Review fixes for the Grok commits since c342f54

- DOCX native import: run text was never extracted (the `<w:t>` check
  compared the prefix), so bold / italic / links were lost and paragraphs
  with a hyperlink kept only the link text. Runs are now walked tag by tag
  (`<w:b>` / `<w:i>` with `w:val`, not `bCs` / `br`); `test_office_import`
  is registered and checks emphasis and text around links.
- Context panel: local link targets (file read, buffer copy, fixed-layout
  pages) load once per target, not every frame; buffer keys include
  `doc_gen`. Verified under Xvfb (one load while hovering).
- Quoted text: a press places the caret / selects again; only a plain click
  (no drag, no selection, no link) opens Context on release
  (`App::quote_click`). Margin arrow unchanged. Verified under Xvfb.
- Previews no longer transfer whole PDFs / DjVu / comics:
  `FetchShared::allow_pages` is set for Navigate / Tab and for Context
  previews only (`start_fetch(..., preview_pages)`); split previews and
  subscriptions refuse them again.
- Spartan: `=:` prompt links ask for input (they used to load the bare
  path), the query is sent percent-decoded, `text/plain` is plain text.
  Verified under Xvfb against a local test server.
- "Download to…": the SDL3 folder dialog callback (may be another thread)
  only queues the answer; `poll_download_folder_picks` starts the download
  on the main loop.
- Layout → Style sheet → "Manage / edit style sheets…" opens the manager;
  Panels has "Manage Style Sheets" (as `docs/STYLESHEETS.md` says).
- Gopher: RFC 4266 URLs (selectors percent-coded, `?` only queries type
  7, `%09` search), info-line runs as preformatted blocks, `h` `URL:`
  items link to the web, relative refs resolve against the selector's
  directory. Finger replies can contain fences. Shared helpers in
  `text_escape.hpp`. Verified under Xvfb against a local Gopher server.
- Context panel: the generic "no preview" note no longer retitles a page
  that stays on screen; pandoc / ebook notes replace the page; titles are
  fitted by the frame (no byte cut), the download dialog cuts URLs on
  UTF-8 boundaries.
- CI `artifacts.yml`: no `continue-on-error` (a failed target turns the
  run red), only Android / R36S (wasm / win32 / win64 come from
  `check.yml`).
- Curlie `stime=92452189`: checked 2026-11-17, still required (search is
  empty without it) and still accepted. If Curlie search breaks again,
  read the current value from their search form.

## Status (2026-11-15) — Small-net input prompts and binary downloads

- Gopher type 7: navigating without `?query` sets `input_status` (URL-bar
  prompt) before any TCP connect; with `?query` the wire request is
  `selector\tquery`. Search results still parse as menus.
- Gopher binary types (9/g/I/s/d/…): body saved through `DownloadFile` into
  the user's Downloads folder; Downloads panel opens on completion.
- Spartan `=:` prompt lines rewritten to `=> spartan://host/path? label`
  gemtext links so the existing input flow collects the upload data.
- Parser tests cover type-7 query extraction and `gopher_type_is_binary`.

## Status (2026-11-15) — Small-net integration (Services, links, remote)

- Services menu: Gopher (Floodgap), Spartan (mozz.us), Nex (nightfall.city),
  Finger (localhost example), next to Gemini.
- `is_in_app_remote_url` and `remote_fetch_supported` recognise the four
  schemes so they open in-pane and grey correctly when built out.
- Relative link resolution shared across Gemini / Gopher / Spartan / Nex
  (`resolve_smallnet_url` in app_nav; app_events updated).
- Pseudo-favicon: gopher/spartan/nex/finger → site-web globe.
- `examples/directory.md` lists starter capsules.
- Still open: type-7 / `=:` input prompts, binary download routing, dedicated
  icons, live Xvfb verification against public servers.

## Status (2026-11-17) — Nex images

- nex:// images were shown as raw bytes. Now nex:// counts as a remote
  image source (`is_remote_image`, `is_image_url`, `is_image_address`):
  image links open in the one-image gallery and the image fetcher downloads
  them with `nex_fetch`. Answers without an image extension are sniffed
  (`looks_like_image`) and shown as an image page. Verified under Xvfb
  against a local Nex server (both cases).
- Done: Gemini / Spartan image answers and Gopher `I` / `g` items open in
  the image viewer too (`has_image_fetch_scheme`, `fetch_smallnet_image`,
  `show_fetched_image`). Verified under Xvfb against local Gopher, Spartan
  and Gemini servers, with and without an image extension.

## Status (2026-11-15) — Small-net protocols: Gopher, Spartan, Nex, Finger

- Initial clients for `gopher://` (port 70), `spartan://` (port 300),
  `nex://` (port 1900) and `finger://` (port 79).
- URL parsers, relative link resolution, menu/directory → Markdown conversion,
  and plain-TCP fetch wired into `app_fetch.cpp` (same worker path as Gemini).
- CMake options `XANATOO_GOPHER`, `XANATOO_SPARTAN`, `XANATOO_NEX`,
  `XANATOO_FINGER` (default ON; off under `XANATOO_MINIMAL_PORT`).
- Unit tests for parsers/menu conversion: `tests/smallnet_url_tests.cpp`.
- Open: Services menu entries, pseudo-favicons, search integration, Gopher
  type-7 search prompts, Spartan `=:` input prompts, binary download routing,
  and live verification against floodgap / mozz.us / nightfall.city.

## Current tip

Base commit of this work line: `568a91b` (Initial checkin of PROPOSAL.md)

Next bundle number: **348** (this delivery is **347**)

## Status (2026-11-15) — Performance: search ticks, quote matcher

- Scrollbar search ticks called `find_next` up to 48 times per frame (each
  rebuilding character maps over the document). Now one `find_all` pass,
  cached in `Pane::search_ticks` by query / document / `doc_gen`.
- Quote matcher: inverted word / trigram postings, compact positions built
  only for matches. 3000 messages 1.7 s → ~70 ms (-O2). Open: defer the
  rebuild while editing a thread document locally (every key bumps
  `doc_gen`).

## Status (2026-11-15) — Quote links in the app (jump, arrows, underline)

- `app_quotes.cpp`: per-buffer quote links (`DocBuffer::quotes`, rebuilt on
  `DocBuffer::doc_gen`, new, bumped by `note_edit` / `refresh_views_of_buf`).
  Linked quotes get an up arrow at their right edge (outline = approximate),
  click → the original with a `#text:` mark (Back returns), the quote stays
  washed too. Quoted originals have a dotted underline; the context menu
  jumps both ways. Demo: `examples/quotes-demo.xml`. Verified under Xvfb
  (arrow click, both menu directions, Back). Not checked against live
  Reddit / Lemmy / HN threads yet.
- Next (docs/QUOTES.md): original sentence in the arrow's tooltip, "quoted
  by N" in Backlinks, split-view curves, stretchtext quotes.

## Status (2026-11-15) — Quote links in threads (slice 1: matcher)

- `find_quote_links` (`quote_links.hpp`) finds quoted text of discussion
  messages (`BlockQuote`, Markdown `>` lines) in the thread: reply chain
  and head first, normalized exact match with `...` pieces, quotes of quotes
  go to the origin, fuzzy word-trigram fallback with a score. Tests:
  `xanatoo_quote_links_tests`. Plan for the UI slices (jump, reverse marks,
  linked highlight, split-view curves, stretchtext quotes): `docs/QUOTES.md`.
- Reddit / Lemmy bodies were raw Markdown in one `Paragraph`; they now go
  through `append_foreign_markdown` (`markdown_body.hpp`): parse_markup,
  reduced to plain Markdown so foreign text cannot `:::include` local files,
  open pages or turn `$` into math. Quotes become `BlockQuote`s, lists,
  code, links (resolved against the site) render. Not yet: Reddit's
  `>!spoiler!<` and `^superscript`, Lemmy links mapped to `lemmy:` refs.

## Status (2026-11-15) — Services menu: Lemmy "All", video and archive

- `lemmy:HOST/` opens the instance's post listing; `?listingType=All`
  (Lemmy UI's spelling) maps to the API's `type_=All`. The Services entry
  is now `lemmy:lemmy.world/?listingType=All` (federated, Lemmy's /r/all)
  instead of `/c/technology`.
- Services menu gains YouTube (`youtube:@GoogleDevelopers`), PeerTube
  (`peertube:video.blender.org`) and the Internet Archive (`ia:prelinger`),
  in their own group before Gemini / Standard Ebooks.
- Open: "up" from a Lemmy community still leaves for the instance's web
  page; it could now go to the native `lemmy:HOST/` listing.

## Status (2026-11-15) — XML titles are `<h>` (XHTML 2 style)

- The XML title tag is now `<h>` instead of `<heading>`; `<heading>` and
  `<header>` stay import aliases. The legacy ranked heading moved from
  `<h level="N">` to `<h1>`…`<h6>` (a level outside 1–6 keeps a `level`
  attribute on `<h1>`). Old XML files with `<h level=N>` now read it as a
  title with a depth hint. S-expression, Markdown and stylesheet spellings
  (`heading`) are unchanged.

## Status (2026-11-15) — Lemmy posts get semantic markup

- A Lemmy post is no longer a bare `<message>` with "date · N pts" in its
  summary: the title is a `<h>`, community / comments links a
  `<caption>`, the date slot carries `datetime`, and the score is a
  `role=metadata rel="score"` header span. Message layout generally shows
  metadata spans with text as extra header fields after the date (any
  service can use it; Reddit still crams score/comments into `summary`).
  Verified under Xvfb on a community listing and a post page.

## Status (2026-11-14) — Search engines can be switched off

- Per-engine on / off (`engine_on` / `engines_on`, `ViewSettings::
  search_on` / `search_off` in view.conf as differences from the default).
  Off by default after probing every endpoint anonymously: IGDB, RAWG, TMDB
  ×2 (401 / key), Discogs (our client needs a token), Google Books (429,
  shared quota), Library of Congress ×4 and Reddit search RSS (403): 32 of
  43 remain in the menu. Toggle via the engine menu's "Choose engines"
  submenu or Edit → Preferences. Off engines keep resolving `search:`
  addresses. Verified under Xvfb. Possible next step: switch a credentialed
  engine on automatically once its key is saved.

## Status (2026-11-14) — Link marks: loading click, open in another tab

- A clicked link whose page is still being fetched gets a pulsing accent
  wash (`pending_nav_link`: the view's Navigate fetch + `NavHistory::
  pending_link` from the shown page) until the new page replaces it, or the
  fetch fails / is stopped. Trail mode already marks its link at once.
- Links whose target page another tab shows get a dotted underline
  (`update_open_tab_links`, cached per pane on layout generation + the set
  of tab pages in `Pane::open_tab_links`). The forward-history wash (Back
  shows where you came from) already existed. Verified under Xvfb with a
  slow local HTTP server.

## Status (2026-11-14) — Touch long press opens the context menu

- The document context menu was unreachable on Android / touchscreens. A long
  press still selects the word under the finger (drag extends it); lifting
  now opens the context menu at the pressed spot, keeping the selection for
  Copy etc. A long press on no text (or a panel client) opens the menu on
  lift; moving first pans instead. The right-click handler is now the shared
  `pointer_right_down` (`app_events.cpp`), called by `app_touch.cpp`
  (`TouchMode::Hold`). Not yet: long press on a single gallery image.

## Status (2026-11-14) — Image links never leave the app

- Android showed "Open with…" for gallery-page thumbnails: `<li><a
  href=big.jpg><img src=small.jpg>` is an inline image span with `href`, and
  `gallery_items` listed only the thumbnail, so `open_link_image` missed and
  the click fell through to `open_external_url`. Inline spans now use a linked
  original as the item's `src`.
- Any http(s) image address not among the page's images (address bar, links,
  sessions, Reload) is a one-image page (`image_url_document`) shown as
  `URL//gallery//item:1`. Verified under Xvfb (thumb click, address bar,
  Back); not yet on the device.

## Status (2026-11-14) — Gallery as a `//gallery` view pipe

- The full-window Lightbox overlay is gone. `page//gallery` shows every image
  of the page (or of the cut before the pipe: `page//id:photos//gallery`) as a
  grid of cards in the pane (derived Collection in `Pane::source_doc`);
  `page//gallery//item:N` shows one image filling the pane with view-local
  zoom / pan (`Pane::gallery`). Pure item extraction / grid / item index in
  `gallery.hpp` (Image nodes with linked originals, Figure captions, inline
  image spans, image links, bare image URLs), unit-tested; `SelectorKind::
  Gallery` / `Item` in `locator.hpp`, with `locator_up` going image → grid at
  `#item:N` → page at the scope.
- Clicks on cards, images and image links open the gallery item in the same
  view with a history entry; stepping replaces it (Back leaves the gallery).
  Esc goes up; View → Image Gallery (Ctrl+Alt+I) toggles it. Split views and
  document windows each have their own. Touch: one-finger pan, swipe steps,
  pinch zoom (untested on a touchscreen). Generic `apply_locator` now scrolls
  to textless targets (collections) too.
- Verified under Xvfb: grid, card → item, step / zoom, Esc chain, scoped
  gallery, Back / Forward, toggle, split.

## Status (2026-11-14) — Image viewer pinch zoom actually reaches the viewer

- `lightbox_event` consumed FingerDown/Motion/Up, so `handle_event` returned
  before `touch_finger_*` and `TouchMode::LightboxPinch` (3cf8e99) could never
  start. Finger events now pass through; touch-synthesised mouse events still
  drive single-finger pan and edge taps. Built; not tested on a touchscreen.
- Planned: replace the Lightbox overlay with a `//gallery` view pipe
  (pane-local, in history and the location bar, like `//source-*`).

## Status (2026-11-14) — Loading indicator: bytes, size, ETA

- The loading pill and status line show bytes received, the total with
  percentage when the response has a Content-Length, and the time left
  (average rate since the first byte). With a known size the top bar fills
  instead of sweeping. `transfer_meter.hpp`: the fetch worker installs a
  thread-local `TransferMeter` (`FetchShared::meter`); `https.cpp`
  (`https_request`, `stream_once`) and `gemini.cpp` feed it, so service
  clients need no parameter. Multi-request services count all bytes; the
  total is that of the response in flight. Checked under Xvfb with a
  throttled local server.
- Fixed on the way: `header_value` in `https.cpp` missed the last header
  of a block (no trailing CRLF), e.g. a final Content-Length.
- Open: the browser (WASM) fetch reads whole bodies, so no progress there.

## Status (2026-11-14) — Converted pages keep their origin as address

- Pandoc / native imports (`book.epub` → cache `…/content.md`) and
  downloaded ebooks now keep the original as the buffer's address
  (`DocBuffer::path`: `file:///…/book.epub`, the book URL); the derived
  Markdown is `DocBuffer::content_path`, used only to resolve images, media
  and the cover icon (`content_file` / `base_of`). Reload re-imports from
  the source, the tab shows `book.epub`, history / bookmarks / sessions
  store the origin, and reopening the same file reuses its buffer.
  Relative links resolve beside the original, falling back to the import
  dir when only the derived target exists. Checked under Xvfb.
- Reload vs Force Reload: Reload (Ctrl+R, F5, click) reuses a current
  import; Force Reload (Ctrl+Shift+R, Shift+F5, Shift+click, Reload
  button right-click menu, File menu) converts again (`invalidate_import`)
  and re-downloads ebooks (`ebook_forget_download`). Ctrl+R / F5 now also
  work in browse mode (the browse key filter used to drop Ctrl+R).
  Checked under Xvfb.
- Old history / sessions that stored a cache `content.md` path still open
  that file as before (fine as is).

## Status (2026-11-14) — `file:` URLs for local pages

- Local pages show and are stored as `file:///abs/path` (location bar,
  Copy Address, history, bookmarks, session, annotations). `file:` URLs
  (`file:///`, `file://localhost/`, `file:/`) work in the location bar, in
  document links and as command-line arguments; `navigate_pane` decodes
  them to paths. Pure helpers in `file_url.hpp` (`tests/file_url_tests.cpp`),
  shared with text drops. Old plain-path bookmarks/history still match.
- Open: `file://otherhost/…` is refused; revstore doc keys (`file:/path`)
  remain unencoded keys, not URLs.

## Status (2026-11-14) — Engine tiles, Go triangles, pseudo-favicons

- The search bar's engine button became a favicon-style tile inside the
  field frame: a rounded square in the engine's colour (`engine_color`:
  built-in table near each service's own favicon, `(color "#rrggbb")` in
  search.sexp, else hashed from the id) with the badge letters. A click
  opens the engine menu, which lists the same tiles; the menu hangs left
  from the field's right edge.
- Location and search fields end in a green Go triangle (`go_button`),
  Enter for the mouse / touch.
- Location pseudo-favicons when there is no real favicon, cover or PDF
  thumbnail: `pseudo_favicon.hpp` (pure, `pseudo_favicon_tests`) maps
  local files / folders, `about:`, the revision store (`db:` / drafts),
  feeds, Nostr, `sitemap:`, Gemini and any other network address (globe,
  also while a favicon loads) to `icons/svg/site-*.svg`; a `search:`
  address shows its engine's tile.
- The tile is registered before the search InputText (no AllowOverlap), so
  a tap / instant click focuses the field without a frame of hover first.
  The location field's Gemini site button still uses AllowOverlap.
  Checked under Xvfb.

## Status (2026-11-14) — Location and search share the second toolbar row

- The location field always has its own (second) toolbar row; the search
  bar sits at its right instead of in a separate row: engine badge, a field
  sized for an average query (≤ ~40 % of the row), Go. The location takes
  the rest. The search bar is now shown by default (`SearchBar::open`);
  Ctrl+K / View → Search Bar / Esc still hide it for the session.
  Checked under Xvfb.

## Status (2026-11-14) — Active panel: one lit title bar

- Embedded ImGui panels (Subscriptions, Bookmarks, Styles, Nostr / Lemmy,
  Certificates, Reply, Annotations), Help and Revisions drew their title
  lit unconditionally. Now `float_active` decides for every role:
  `KeyFocus::Panel` + `App::panel_focus` for panels without native keys,
  `panel_has_keys` for the native ones, focused view for document windows.
- Clicks on embedded ImGui widgets focus their panel (`Ui::panel_at`);
  opening a panel focuses it; a pane click returns focus to the document
  even when a still-active ImGui field swallows that click. Checked under
  Xvfb.

## Status (2026-11-14) — Panel title controls: close left, shade for docks

- Close box moved to the title's left edge, maximize / restore stays at the
  right; title zones are shared helpers (`title_close_zone` /
  `title_max_zone` / `title_shade_zone`) for paint, hover and clicks.
- New shade box left of maximize: rolls a *docked* panel up to its title
  strip; column / band neighbours take the room, an all-shaded band shrinks
  to one strip and gives the panes the height. Greyed out while free or
  maximized (undocked shading was judged not useful); cleared on leaving
  the dock; saved in the session. Checked under Xvfb.
- Open: an all-shaded side column still keeps its full width (title strips
  are horizontal); a partly shaded band leaves blank face under the strip.

## Status (2026-11-14) — Gemini certificates: TOFU without prompts, Certificates panel

- First visit pins the server certificate silently (`gemini_fetch` →
  `GeminiPeer::first_contact`); the Enter/Esc `PromptKind::GeminiTrust`
  is gone (unusable on touch, pointless on first contact).
- A changed certificate still stops the request before the URL is sent: an
  explanation page, a warning variant of the Gemini icon in the address bar
  (favicon place, `icons/svg/gemini*.svg`) and the dockable Certificates
  panel (`app_certs.cpp`, `WindowRole::Certificates`) with Trust new / Keep
  old. The panel lists pins (`gemini_tofu_list`) with subject / issuer /
  validity for servers met this session; Forget (`gemini_tofu_forget`).
- Checked under Xvfb against geminiprotocol.net: first visit, tampered pin →
  warning → Trust new → reload; icon toggles the panel. Unit tests for
  list / forget.
- Open: certificate details are only known for servers connected this
  session (the store keeps fingerprints only); no first-seen dates; HTTPS
  pages have no site-identity icon yet.

## Status (2026-11-13) — PDF / DjVu / CBR in the browser (WASM)

- thumtoo is back in the Emscripten build: `nix/wasm.nix` builds libvips +
  glib, libarchive, SQLite, libunarr, DjVuLibre
  (`mk/wasm/scripts/build-imagelibs.sh`) and MuPDF 1.28.5
  (`build-mupdf.sh`) as static wasm32 libraries with **pthreads**; the
  CMake option `XANATOO_WASM_DEPS_ROOT` (set by the flake) turns thumtoo on in
  the minimal port. SDL3 and FreeType are now built with `-pthread` too.
- glib needed Emscripten patches (size_t probe, stubs for
  `pthread_getname_np`, `pthread_getaffinity_np`, `posix_spawnp`, `res_query`).
- Browser bridge: "Open file…" button / drop on the canvas →
  `/upload/<name>` in MEMFS → `xanatoo_web_open` → `open_browse`
  (`main.cpp`, `mk/wasm/shell.html`); `on_dropfile` also accepts fixed-layout
  paths. `mk/wasm/scripts/serve.py` (used by `nix run .#xanatoo-wasm`) sends
  the COOP/COEP headers pthreads need; hosts that cannot (GitHub Pages) need a
  service-worker shim.
- `nix build .#xanatoo-wasm` succeeds (wasm ≈ 9.5 MB). **Never run in a
  browser**: no working headless browser here (chromium / glibc mismatch).
  To check: serve, open `hello.pdf` / `pages.djvu` from
  `external/thumtoo/tests/fixtures/`, watch the console for pthread / MuPDF
  errors and whether the unchanged non-pthread preview still starts.
- Not done: Windows and R36S thumtoo; no OCR; persistent storage.

## Status (2026-11-13) — PDF / DjVu / CBR on Android

- `nix/android-imagelibs.nix` cross-builds MuPDF 1.28.5 (system libjpeg-turbo,
  `-DTOFU -DTOFU_CJK`, armv7 `fseeko` shim), DjVuLibre (libdjvu only) and
  libunarr per ABI and merges them into `libimagedeps.a`; `Android.mk` for
  thumtoo uses the real MuPDF / unarr backends and defines the `HAVE_*` macros.
- `nix build .#xanatoo-android` succeeds (APK ≈ 54 MB). **Not tested on a
  device** (`adb logcat -s xanatoo`): open a PDF, DjVu and CBR.
- Next: Windows / WASM / R36S still lack thumtoo (minimal port).

## Status (2026-11-11) — Search button in the location bar

- Magnifier beside the address when an engine searches the focused page's
  service (`engine_for_address`, `SearchEngine::sites`; `(site …)` in
  search.sexp). Click → search bar with that engine (`UiCommand::SearchSite`),
  latched while it shows that engine; a second click hides it. Unit-tested;
  checked under Xvfb on `hn:news`.
- Open: the icon is the same `find` magnifier as Find in page on the right of
  the toolbar; a distinct "search service" icon would help.

## Status (2026-11-11) — PDF, DjVu, CBZ / CBR pages

- `docs/FIXED_LAYOUT.md`: fixed-layout files open as ordinary documents of
  `NodeKind::Page` nodes (thumtoo page URI + real size), grouped into Sections
  from the PDF / DjVu outline; archive members in natural name order. Pages
  serialize in Markdown (`:::page`), S-expressions and XML; style role `page`.
- Sizes only from thumtoo (never guessed): opening waits until every page is
  sized; unreadable pages become a notice paragraph.
- Tiles via thumtoo's LOD layer (`app_pagetiles.cpp`), drawn over the raster
  each frame; paged mode starts every sheet on a new screen page.
- Checked under Xvfb with thumtoo's hello.pdf / pages.djvu fixtures and a
  3-page CBZ (scrolling and F8 paged reading). Unit tests for the pure parts.
- Web PDF / DjVu / comics open as pages too (streamed to
  `cache_dir()/documents/`, attachment or not); right-click on a link has
  Open Link in New Tab / Copy Link Address / Download Link (forces Downloads).
  Checked under Xvfb with arxiv.org/pdf/1706.03762 (15 pages, 22 outline
  headings) and Download Link into a scratch XDG_DOWNLOAD_DIR. CopyText was
  missing from the browse-mode command list (bookmark / HN copy items).
- Open: see "Open items" in `docs/FIXED_LAYOUT.md` (CBZ spread splitting,
  `#page:N`, zoom modes, progressive loading, text layers / links).

## Status (2026-11-11) — Internet Archive (`ia:`)

- `src/archive.cpp` (`docs/ARCHIVE.md`): `ia:ID` items (details, description,
  files, mpv link for movies / audio) and collections (members, paged) from
  the `/metadata` and `advancedsearch` JSON APIs, via Markdown (`ia_markdown`).
  The `ia` search engine and `archive.org/details|download|stream|embed/ID`
  (native toggle) map to it. Live-checked mapper output against a Gutenberg
  item and the Prelinger collection; the in-app GUI path was not run.
- 2026-11-21: all files listed (no 100 cap); "Original files" with their
  derivatives nested by the per-file `original` field, then other derived /
  metadata files; per-file duration, size, track titles; book / film details
  (pages, ISBN, OCLC, Open Library, scan, OCR, runtime …), size / file count /
  dates; reviews (line breaks kept); the uploader, linking to
  `ia:uploader:ADDRESS` (all their items, paged). Checked against live `alicesadventures00carr` and a
  Grateful Dead etree item (mapper output only).
- Open: full-text viewer; lending-only items show metadata but their files
  will not download.

## Status (2026-11-11) — Clickable web addresses

- `ViewSettings::auto_links` (`auto_links=` in view.conf, default on; View menu
  and Edit → Preferences "Make web addresses clickable", `UiCommand::ToggleAutoLinks`).
  Display-time only: `layout_paragraph` runs `find_urls` (`autolink.hpp`, pure,
  `tests/autolink_tests.cpp`) over Text/Emphasis/Strong/Strike runs (not code)
  and lays the characters out as Link. The span stays Text, so carets and
  editing are untouched; the target lives in `LayoutResult::auto_links`,
  referenced by `PositionedGlyph::auto_link` (also `LinkHit`, `Hover::link_auto`).
- Not covered: URLs split over several spans (e.g. bold half), `www.` without
  scheme, link-aware features reading `span.href` (Page panel, backlinks).
- Not run: GUI check (this shell was outside `nix develop`, link step failed).

## Status (2026-11-11) — video sites (`peertube:` / `odysee:` / `dailymotion:`)

- `src/video_sites.cpp`, `XANATOO_VIDEO` (default ON, TLS). Listings,
  channels, search, video pages with comments and replies, Watch / mpv
  links; see `docs/VIDEO_SITES.md`. Live-checked against video.blender.org,
  framatube.org, sepiasearch.org, Odysee, Dailymotion.
- Open: Dailymotion comments unverified on a commented video; Odysee
  comment sort; Piped / Rumble / Vimeo / Bilibili not done.

## Status (2026-11-11) — YouTube via InnerTube (`youtube:` refs)

- `src/youtube.cpp`, `XANATOO_YOUTUBE` (default ON, needs TLS): read-only
  client of the unofficial InnerTube JSON API (no key, no account).
  `youtube:@handle[?page=N]`, `channel/UC…`, `c/x`, `user/x`,
  `playlist?list=ID`, `watch?v=ID[&comments=N][&sort=new]`. Plain
  youtube.com URLs stay web pages; "Native view" maps them (`native.hpp`).
  Full docs: `docs/YOUTUBE.md`. Tests: `xanatoo_youtube_tests` (recorded
  shapes, pure parsers) + `json_dom.hpp`.
- Fixed on the way: `https_request` could not read the last response header,
  so a chunked body (YouTube POSTs) stayed chunk-encoded.
- Live-checked: channel pages 1-3, playlist, video + comments.
- Limits: comment replies are not fetched (counts only); tokens are
  re-walked per page (page N = N requests); Shorts / Live tabs, search and
  the video owner / description block are unverified or unsupported;
  InnerTube changes without notice.

## Status (2026-11-11) — Media RSS in feeds (YouTube)

- `feed.cpp` reads `media:thumbnail`, `media:community` (`media:starRating`,
  `media:statistics views`) from `<media:group>` or directly on an entry
  (Atom and RSS), plus `yt:videoId` / `yt:channelId`. Entries show the
  thumbnail as a left-floating remote Image (no alt, so no duplicate caption) and a muted "N views · ★ x/5 (n ratings)" line
  before the description. Unit test added in `test_parse_feeds`.
- Comments / channel lists: done below (InnerTube, 2026-11-11).

## Status (2026-11-10) — Android private UI header staging (bundle 347)

- Stage `src/*.hpp` alongside `src/*.cpp` in the Android NDK source tree.
  This includes `ui_panel_imgui_order.hpp`, which `ui.cpp` includes locally.
- Shell syntax and staged-header presence verified; Android compilation itself
  remains untested locally (Nix/NDK unavailable).

## Status (2026-11-10) — SDL2 R36S drop-position build fix (bundle 346)

- The SDL2 drop-position fallback called `mouse_position()` before its inline
  declaration in `sdl.hpp`, failing all R36S translation units that included
  `app.hpp`. Use SDL2's `SDL_GetMouseState(int*, int*)` directly in that branch;
  its returned coordinates are identical to the later compatibility wrapper.
  SDL3 continues to use the event's actual drop x/y coordinates.
- The existing `tests/sdl_api_compile.cpp` exercises `drop_position` on both
  SDL variants when their respective headers are available. Full R36S/Nix
  cross-compilation still requires the toolchain from the user's build host.

## Status (2026-11-10) — semantic heading tag vocabulary (bundle 345)

- The canonical title tag is now `<heading>` in XML, `(heading ...)` in
  S-expressions and `:::heading` in Markdown; stylesheets use `(role heading
  ...)`. Exported documents, supplied styles, examples, editor menu items,
  and documentation use the new spelling.
- Old `<header>`, `(header ...)`, `:::header`, and `(role header ...)` still
  parse as titles/roles for compatibility, but are never the canonical output.
  `header` and `footer` are reserved as layout concepts; HTML `<header>` stays
  page chrome, distinct from the semantic title node. Internal `Header` type
  names were left stable, since the legacy ranked `Heading` node also exists.
- Added XML and main-unit regression coverage for new and old spellings,
  unranked titles and numeric depth, and canonical round trips. XML tests
  and a standalone S-expression/Markdown smoke run pass; `parse.cpp` syntax
  check passes. Full unit/build tests require the desktop FreeType toolchain.

## Status (2026-11-10) — R36S OpenSSL compatibility (bundle 344)

- Use `SSL_get_peer_certificate` with the pre-3.0 OpenSSL headers in the R36S
  ArkOS sysroot, and `SSL_get1_peer_certificate` with OpenSSL 3.x; both return
  an owned X509 reference that must be released with `X509_free`. This fixes
  the two missing-symbol compile errors in `tls_openssl.cpp`.
- Avoid `const char* + std::string` temporary concatenations in
  `format_locator` and `up_url`, which triggered GCC 9 array-bounds warnings
  in the R36S build. Resulting URL/locator text is unchanged.
- OpenSSL 3 host TLS peer-certificate regression passed, and the affected
  URL/locator translation units passed syntax checks. R36S's old OpenSSL
  cross-build still needs verification with the Nix toolchain.

## Status (2026-11-10) — tab context menu spacing, edit-mode opt-in (bundle 343)

- Restored ordinary popup window padding, menu item spacing and frame padding
  inside the document tab's right-click menu. The tab strip itself remains
  compact; the context menu now matches the proportions of other popups.
- Inverted the global mode state: `App::edit_mode = false` means browsing is
  the default, and F2 / the toolbar's pencil / View → Edit Mode enables
  editing. The Edit Mode button is visibly pressed while on and disabled for
  foreign read-only pages. All document edit gates still use `browsing(app)`.
- Converted gamepad/F2 handlers to share the same mode command. Saving a
  foreign document as an editable local working copy enables editing, while
  Gemini navigation restores browsing. Updated help and toolbar icon fallback.
- Vendored headless ImGui panel regression, local URL suggestion test, and
  the complete SVG-to-PNG fallback rasterization passed. Full SDL/Nix build
  and visual inspection still require a desktop toolchain.

## Status (2026-11-10) — URL bar history and toolbar toggle polish (bundle 342)

- Location bar completion offers up to eight locally ranked results from open
  tabs, bookmarks and the persistent recent-URL history, with case-insensitive
  address/title matching, deduplication, Up/Down/Enter, mouse selection and
  Escape dismissal. Selecting a tab suggestion switches to that tab.
- Normal navigation is now recorded in the existing bounded URL minibuffer
  history, including persistence across restarts and `--no-save` handling.
  Suggestions do not send remote queries while typing.
- Split/Join and outlined/filled Bookmark toolbar controls now show their
  different icons **without** a permanently depressed button face. Browse Mode
  stays visibly pressed when active; toggles without alternate artwork retain
  their existing recessed states.
- Pure C++ suggestion unit tests cover matching, ranking, duplicate URLs and
  limits. Complete SDL/ImGui visual testing still requires a full desktop
  build environment.

## Status (2026-11-10) — latched toolbar toggles, icon states (bundle 341)

- Give `tool_button` an explicit latched state so active toolbar toggles draw
  a persistent depressed face instead of losing their colours to the common
  flat-toolbar style stack. Native view, reader/sidebar extras, split, trail,
  outline, history, downloads and browse all use the same treatment.
- Independent Split changes to a Join icon and tooltip while active; the
  current URL's Bookmark icon switches between an empty and filled ribbon.
  Reload has a clearer green opposing-arrows icon. SVG build-time rasterization
  and the no-SVG-renderer fallback both include the new graphics.

## Status (2026-11-10) — external URL drag-and-drop (bundle 340)

- Recognize SDL2/SDL3 **text drops** in addition to file drops, including
  browser URLs and `text/uri-list` values (comment lines and multiple links).
  Local `file://` paths are percent-decoded; non-navigation text and unsafe
  schemes are ignored. URL-looking file drops also use this navigation path.
- Route dropped URLs to the centre pane under the actual drop coordinates,
  or to a document FloatWindow, even in linked Trail mode. Dropping onto a
  utility panel does not navigate through it. SDL2 uses current mouse
  position because its drop event lacks coordinates; SDL3 uses event x/y.
- Existing ordinary file-window opening and image-at-caret insertion remain
  unchanged. Added a standalone C++ parser test to CTest and SDL API compile
  surface checks. Full desktop SDL/Nix end-to-end testing remains pending.

## Status (2026-11-10) — source/layout menus, window conversion, split joining (bundle 339)

- Added **View → View Source** to switch between rendered, raw,
  S-expression and XML representations of the loaded document. The current
  source mode is checked in the menu. Projection switches stay local to the
  view and avoid refetching draft/database/remote content.
- Moved page columns, collection view, tile arrangement, line spacing,
  margins, measure, justification and stylesheet selection into an always
  available **Layout** menu (`Alt+L`). The edit-only **Format** menu stays.
- Added per-tab context menus (**Select**, **Move to Window**, **Close**) and
  per-document-window title context menus (**Move Window to Tab**). Targeted
  move-back selects the clicked document window and excludes utility panels.
  Tab/window moves preserve source projections, navigation, selection,
  reader/paged settings and scroll state.
- Added **Swap Panes** and **Join Left/Right** to the tile divider menu
  (Top/Bottom labels when stacked). Joins retain the chosen view and cancel
  updates for the discarded pane. Active Trail previews are reverted first.
- Vendored ImGui panel regression and whitespace checks passed. Full desktop
  SDL/Nix build and pointer-interaction verification remain pending here.

## Status (2026-11-10) — active document tab emphasis

- Document tabs now have a distinct raised active state: pale white selected
  face, a 1px rounded outline, stronger dark text and a thin 2px amber
  overline echoing BeOS title tabs. Inactive tabs are darker with muted text;
  hover uses white rather than blue. Only the document strip opts into the
  outlined/overline tab style, keeping other ImGui panels unchanged.
- Preserved existing tab reordering, close buttons, icon clipping, tear-off,
  selection synchronization and the flat new-tab toolbar action. Visual
  verification still needs a host with the complete SDL/Nix toolchain.

## Status (2026-11-10) — white button hover highlights

- Standard ImGui panel buttons, flat toolbar buttons, and native raised buttons
  now use white hover highlights instead of pale blue. This includes native
  window controls and page-navigation buttons through the shared
  `draw_button_face` painter. The gradient retains the raised bevel; pressed
  feedback and non-button selection accents remain unchanged.
- Replaced the remaining blue/green `ImGuiCol_ButtonHovered` overrides in
  toggled toolbar calls with white. Selection and scrollbar-accent colours are
  unchanged. Full Nix/SDL visual verification remains pending.

## Status (2026-11-10) — raised toolbar hover correction

- Removed the blue hover background that made toolbar controls look selected
  or sunken. At rest they remain transparent; hovering gives a neutral light
  face, rounded frame, and the same inset top-left highlight / bottom-right
  shadow as raised panel buttons. Press reverses the inset bevel and darkens
  the face, making its state visually distinct from hover.
- The inset bevel helper is shared between ordinary always-raised buttons and
  hover-only toolbar controls, retaining the corner-safe geometry introduced
  in bundle 335. Full SDL/Nix visual verification is still pending.

## Status (2026-11-10) — Clearlooks toolbar/scrollbar follow-up

- Split toolbar and regular button drawing: toolbar icon/text buttons are
  borderless and transparent at rest, showing a rounded raised outline only
  on hover/press; selected URL actions retain a flat tinted indicator. Regular
  dialog/panel buttons stay raised with corner-safe inset bevel highlights,
  eliminating the square-edge overlays on ImGui's rounded button frames.
- The native full-height scrollbars use a dedicated cool blue-grey gradient
  thumb with a darker outline against a lighter trough, retaining their
  existing metadata markers and drag behavior. ImGui scrollbars use matching
  higher-contrast thumb colours for idle, hovered and active states.
- Vendored ImGui panel tests, pure scrollbar geometry tests and native theme
  syntax check passed. Full Nix/SDL build and visual inspection remain pending
  on a host with the complete dependencies.

## Status (2026-11-09) — Subscriptions panel

- Native dockable Subscriptions panel shares the Bookmarks window geometry,
  ImGui stacking, session restoration and Clearlooks-style controls. The
  Bookmarks menu can add/remove the current changing source. The panel accepts
  manually entered Lemmy communities/users, Nostr accounts/groups, RSS/Atom,
  Reddit and Hacker News lists, with Open, refresh one/all, mark read, remove
  confirmation and per-source refresh intervals.
- Reused the existing read-only background fetch path with a dedicated
  `FetchPurpose::Subscription`, so checks never navigate a pane or trigger a
  download. Checks are bounded to two concurrent jobs; automatic starts are
  throttled to one every five seconds. First successful check sets baseline;
  subsequent checks compare up to 256 stable post/event/permalink keys and
  retain unread counts until opened or marked read. Network errors preserve
  the previous baseline and show in the panel.
- Atomic persistence in `subscriptions.txt` tracks watched addresses, titles,
  intervals, checked timestamps, unread counts and latest item IDs. Separate
  pure C++ tests cover change counting, reordering, refresh scheduling,
  persistence and `--no-save` semantics. Full SDL/Nix builds and native panel
  visual tests remain pending on a NixOS host.

## Status (2026-11-09) — Clearlooks-style GUI polish

- Kept the BeOS yellow active title tabs, with a more coherent GNOME 2
  Clearlooks-inspired control palette: cool light grey, white highlights,
  blue hover/selection, thin dark outlines, and gently rounded raised native
  button surfaces. Native close and maximize/restore buttons are now matching
  20px squares centered in their unchanged 28px click zones, with hover
  feedback and clearer glyphs. Page bar and title actions share that face.
- The ImGui theme now has consistent button frames, standard-height actions
  (no zero-vertical-padding SmallButton variants), and 36px toolbar buttons
  whether an icon is available or the text fallback is used. URL-field icon
  buttons also have visible faces. Narrow style-manager action rows wrap.
- Removed pane scrollbar up/down arrows completely, including their mouse
  hit zones and hover state. The scrollbar track now occupies the full pane
  height. A shared pure geometry helper keeps thumb drawing, dragging and
  Shift+click targeting consistent, including short documents with a bottom
  reading pad. Section/search/bookmark/reply position ticks remain.
- Pure C++ scrollbar geometry and panel-layer tests passed. Full SDL/ImGui
  build and visual checks still require the NixOS development toolchain.

## Status (2026-11-09) — immediate theme selection and font picker layout

- Clicking a theme in the Style Sheets panel now applies it immediately;
  removed the redundant **Use this theme** button. Unsaved source edits
  still protect against switching away until saved or discarded, with an
  explicit message explaining why the list is locked.
- The body, heading, and code font fields now have separate labels above
  full-width inputs and font dropdowns, with shorter prompts and full-name
  tooltips. When docked too narrowly for the two-column manager layout,
  the theme list moves above the editor instead of clipping its controls.
- The pure `ui_panel_layers_tests` test passed. Full application/ImGui visual
  verification remains pending on a host with the SDL/FreeType toolchain.

## Status (2026-11-09) — style sheet manager and reading themes

- Added Editorial, Linen, Blue Hour and Forum styles, each with multiple
  installed-font fallbacks and more deliberate spacing, page backgrounds,
  text/link colours and comment-card hierarchy. The default, Reddit and
  Hacker News styles also separate comment cards more generously; Compact
  intentionally stays dense. Every shipped `.xss` parses as one document.
- Replaced the native Style Sheets panel's simple click list with an embedded,
  dockable ImGui manager. It selects themes, duplicates bundled templates into
  `$XDG_DATA_HOME/xanatoo/styles`, edits personal `.xss` source, inserts font
  rules from a searchable FontConfig family listing or typed family names, validates and
  atomically saves, and offers confirmed deletion. Unsaved source prevents
  accidental selection changes. Source edits remain fully user-owned.
- Exact-host/domain pins (including Lemmy instances) and service pins are
  stored in `style-pins.conf`. A domain pin wins over service-wide pins, then
  `view.conf` supplies the fallback. The active view's effective style follows
  navigation without rewriting the saved global default. The manager can pin
  the selected sheet for the current page and remove saved pins.
- Pure panel-layer compilation/run and a standalone `style.cpp` smoke test
  passed: all 16 shipped sheets loaded without warnings, and the personal
  sheet create/save/delete and persistent pin lifecycles worked. The main
  offline unit suite has matching regression tests. Full SDL/Nix/FontConfig
  compilation and visual checking remain pending because their development
  dependencies are absent here.

## Status (2026-11-09) — Nix TLS trust regression

- `tls_peer_tests` was already fully offline: it handshakes over a local Unix
  socketpair. Nix reported OpenSSL verification result 18 for the test's
  self-signed leaf, showing that the ephemeral PEM CA was not loaded into the
  client store. The OpenSSL backend now explicitly loads `SSL_CERT_FILE` (or
  `NIX_SSL_CERT_FILE` if unset), in addition to its default verification paths.
- Host `tls_peer_tests` passes with verified hostname, rejected hostname and
  untrusted certificate, and explicit unverified Gemini exceptions. A full
  network-disabled Nix build remains to be checked on NixOS.

## Status (2026-11-09) — Lemmy Explorer build fix

- Corrected `build_ui_state` to pass an explicit null diagnostic pointer to
  `remote_fetch_supported`, which requires two arguments. Previously this
  prevented `src/app_frame.cpp` from compiling in Lemmy-enabled builds.

## Status (2026-11-09) — Lemmy Explorer and instance discovery

- Panels → **Lemmy Explorer** is a native dockable/floating panel. Its embedded
  ImGui content participates in native draw-list and pointer z-order. Four
  tabs show observed servers, communities, people and posts. Local filtering,
  server-only view, feed sorting and opening discovered entries are supported;
  selected server, sort, tab and scope survive session restoration.
- A 16-instance starter directory, Add instance, and the official Lemmy
  directory link offer manual discovery; fetching a server's federated peer
  list records linked and allowed servers (not blocked ones). Successful
  community lists, post feeds, searches and user pages automatically populate
  the locally persistent directory without requiring an account. Public
  API-v3 read-only endpoints are reused and native person links open profiles.
- Pure Lemmy JSON discovery tests, `lemmy.cpp` and catalogue C++ compilations,
  native panel-layer tests and vendored ImGui child draw-list tests pass.
  A full SDL/Nix build and visual interaction testing remain pending here.
  Lemmy v4-only instances are not yet supported by this API-v3 client.

## Status (2026-11-09) — native/ImGui pointer stacking cleanup

- Embedded Reply/Bookmarks/Annotations/Nostr ImGui roots and nested children
  now follow `float_stack` for hit-testing as well as paint order. Native-only
  panels mask covered editors, while global popups and dialogs keep priority.
- Mouse-down, motion and wheel events are filtered before ImGui receives them
  if they land on a native foreground panel covering an embedded editor;
  mouse-up remains forwarded. Touch and cursor selection share the same test,
  and the gamepad pointer respects native occlusion.
- Pure C++ ownership tests and a live vendored-ImGui overlap/child stacking
  test pass. No SDL/Nix development tools are available here to build the
  complete app; desktop interaction testing is still required.

## Status (2026-11-09) — Gemini certificate type include fix

- `app.hpp` owns an `std::optional<TlsPeerCertificate>` in the background
  fetch state, so it now directly includes `tls.hpp`. Previously translation
  units such as `app_nav.cpp` that included `app.hpp` before `gemini.hpp`
  failed because the complete certificate type was not declared yet.
- TLS's public header has no OpenSSL or Mbed TLS includes; this change is
  independent of the configured network backend. Full Nix/SDL compilation
  is still pending on the native development environment.

## Status (2026-11-09) — embedded panel paint ordering

- Prepared ImGui's display lists before native window painting; five rich
  embedded panel bodies (Reply, Bookmarks, Annotations, Nostr Explorer and
  Nostr Accounts) now render immediately after their own FloatWindow frames
  in the shared back-to-front stack. Menus, popups, tooltips, toolbars and the
  settings dialog remain on top. Child ImGui windows are classified with their
  parent panel; pure and live vendored-ImGui draw-list tests pass.
- Old SDL2/R36S per-triangle caching still uses the historical single render
  pass until its cache is reworked. Interactive hit-testing above obscured
  widgets and desktop UI testing remain pending; no full SDL/Nix build tools
  are available in this environment.

## Status (2026-11-09) — UI panel / resize cleanup

- Bookmarks is now a dockable native `FloatWindow`, with ImGui only in its
  client area. It shares the native close/maximize controls, docking, resizing
  and session persistence with the other panels. Preferences remains a
  standalone settings dialog by design.
- Docked neighbours have movable internal dividers and persisted relative
  sizes; tile and native frame edges show directional resize pointers, and
  docked neighbours display subtle separator grips. The SDL2 ImGui cursor
  backend now notices and restores cursors changed by the native chrome.
- A click on an ImGui popup or embedded widget cannot also drag the native
  panel behind it. Fixed the fixed-status-line paint order when a tall free
  panel extends into its strip; recorded the layering rules in `docs/UI.md`.
- Pure C++ dock geometry tests pass. The full SDL/Nix application build and
  hands-on UI testing remain unavailable in this container. Compositing rich
  ImGui panel bodies in native `float_stack` order is still an open issue.

## Status (2026-11-09) — Gemini certificate metadata in trust review

- Gemini first-use and changed-pin reviews now display the leaf certificate
  subject, issuer, validity start/end (UTC), and self-signature status beside
  full SHA-256 hashes. Hashes are grouped for wrapping, and peer-controlled
  names are added as literal document spans, not interpreted as Markdown.
- OpenSSL verifies an alleged self-signature using the certificate's own key;
  Mbed TLS exposes self-issued name equality but marks actual self-signature
  verification as unknown. Details remain informational, not CA trust.
- Offline OpenSSL tests cover date/name extraction and deliberately misleading
  self-issued certificates signed with a different key. Full SDL/Nix UI and
  Mbed TLS builds still need testing on the target machines.

## Status (2026-11-09) — Gemini first-contact certificate review

- The Gemini network client no longer silently pins the first certificate.
  After its TLS handshake, an unknown host:port presents its full leaf SHA-256
  fingerprint in an error/review document, with Enter to trust it and Esc to
  cancel. No Gemini URL is sent and no stored or session pin is created until
  approval; acceptance forces a fresh network fetch and pin recheck.
- First-use approval refuses to overwrite a pin established by another fetch,
  while duplicate approval of the same fingerprint is safe. In `--no-save`,
  first-use trust is session-only. Invalid or unreadable trust state never
  offers a bypass. Background tabs require selecting and reloading to review.
- Offline Gemini TOFU tests cover first-use review, saved/session-only
  approvals and conflicting pins; the Gemini network code passes C++20 syntax
  checks. A full SDL/Nix build and hands-on prompt testing remain pending.

## Status (2026-11-09) — Gemini certificate replacement confirmation

- Gemini TOFU failures now include structured host/port and previous/presented
  SHA-256 fingerprints. On a foreground mismatch, Xanatoo shows both hashes in
  the error document and asks Enter to approve the replacement or Esc to keep
  the original pin. Approval updates that host:port only and retries with a
  fresh TLS handshake; other TLS failures cannot trigger the approval UI.
- Replacement rejects invalid or stale approvals. In `--no-save` mode,
  approved replacements remain in session memory even when a saved pin exists,
  and a changed saved pin invalidates the temporary override. No automatic
  certificate rollover is performed.
- Pure C++20 Gemini trust-store tests cover replacement, stale approvals,
  third fingerprints, and session-only overrides; Gemini network code passes
  C++20 syntax checks. Full SDL/Nix builds and manual UI testing still needed.

## Status (2026-11-09) — Gemini certificate trust on first use

- Added SHA-256 peer-leaf fingerprint extraction to both TLS backends. Gemini
  now records the first certificate by hostname and port and checks it after
  each handshake *before* writing the Gemini URL. Unexpected replacements
  stop the fetch with previous/received fingerprints; no automatic rollover.
- Pins live in `state_dir()/gemini-known-hosts` with atomic replacement and
  owner-only permissions; malformed/unreadable state fails closed. With
  `--no-save`, existing saved pins are still checked and new pins only persist
  in memory for the running session. First connections remain susceptible to
  interception; first-use confirmation now provides a review opportunity but
  cannot verify the fingerprint independently.
- Offline OpenSSL fingerprint and pure trust-store tests pass on Linux, and
  changed Gemini/TLS translation units pass C++20 syntax checks. Full Nix/SDL
  and Mbed TLS Android builds remain to be verified on the target machines.

## Status (2026-11-09) — Nostr group-store test SDL3 build fix

- Fixed the new `xanatoo_nostr_group_store_tests` target to use the selected
  SDL2/SDL3 backend and link its imported target. The target previously
  compiled `src/paths.cpp` without `XANATOO_SDL3=1` or an SDL include path,
  so the default SDL3 configuration incorrectly included `<SDL.h>` and failed.
- This container lacks the full SDL/Nix development tools; the fix is
  checked against CMake target wiring and awaits an actual `nix build` or
  `nix develop` build on NixOS.

## Status (2026-11-09) — verified HTTPS and Nostr WSS by default

- Made the shared TLS transport validate server certificate chains and
  hostnames by default, including ordinary HTTPS pages, service requests,
  streamed downloads/images and Nostr WSS. Gemini deliberately opts out
  pending TOFU for self-signed certificates. Plain HTTP is still available
  by explicit URL, but HTTPS-to-HTTP redirects are rejected.
- Separated the NIP-11 HTTPS/public-only/256 KiB guard from the general
  12 MiB buffered response limit, so ordinary verified browsing does not
  inherit the metadata size restriction. Reddit OAuth requests refuse to
  send bearer tokens outside `https://oauth.reddit.com`.
- Mbed TLS now caches parsed system CA roots for repeated HTTPS requests;
  supports common Linux/NixCA and Android Conscrypt paths, and fails closed
  if none are usable. Added offline OpenSSL socket-pair TLS identity tests,
  redirect-downgrade tests and `docs/TLS.md`.
- Changed network units pass desktop C++20 syntax checks; local TLS and URL
  regressions pass. Full SDL/Nix build, Android Mbed TLS compilation and
  physical device trust-store testing remain outstanding.

## Status (2026-11-09) — verified relay identity for NIP-29 metadata

- NIP-29 group discovery now attempts a certificate-verified NIP-11 HTTPS GET
  (`Accept: application/nostr+json`) for each scanned relay. It reports NIP-29
  support hints, the presence of a valid `self` master key and any failed
  verification; automatically discovered HTTPS targets use the same public-IP
  restrictions as their WSS connections.
- Metadata from a NIP-11 relay receives `[relay]` only when the BIP-340
  signature checks and the event signer equals the relay's authenticated
  `self` key. `[sig]` and `[hash]` remain weaker provenance levels. SQLite
  migration preserves old groups as unbound, and event-ID-aware updates avoid
  downgrading the verification on a later offline refetch.
- Opt-in certificate and hostname validation is now available on OpenSSL and
  Mbed TLS backends. The default TLS behavior is unchanged outside NIP-11;
  these other network clients still need certificate-verification hardening.
  No system CA store means no relay-master assertion.
- Added pure NIP-11 parsing/capability fixtures and signed kind-39000 BIP-340
  fixtures. OpenSSL and hash-only tests pass, and the SQLite-backed trust,
  priority, `--no-save`, and migration tests pass against the host SQLite
  runtime using a temporary compile shim (development headers unavailable).
  Full CMake/SDL integration and live relay checks still need NixOS validation.

## Status (2026-11-09) — NIP-29 discovery without manual relay setup

- The Groups tab now accepts a bare relay hostname, `http(s)://` or `ws(s)://`
  address, normalizes to a secure `wss://` connection, and gives a useful error
  for malformed entries instead of demanding users know the URL scheme.
- Empty-input discovery prioritizes locally observed group hosts, seeds with
  two NIP-29-specific public relays and learns additional hosts from NIP-51
  public `kind:10009` group lists (both cached and a bounded live sample).
  It scans at most five group relays per request and reports relay-by-relay
  results in the returned document. Autodiscovered targets must resolve to
  public IP addresses; manually selected local test relays remain supported.
- Relay candidates and public group lists are suggestions, not a global index
  or proof of group membership; NIP-11 master-key binding is still pending.
- Added a standalone pure-C++20 URL/hint regression target, which compiles and
  passes without the native dependencies. `src/nostr.cpp` passes Nostr-enabled
  syntax checking and `src/nostr_store.cpp` passes non-SQLite syntax checking.
  The full SDL/SQLite build and live network discovery still need validation
  in the NixOS development shell.

## Status (2026-11-09) — recursive tile geometry foundation

- Added a pure C++20 `TileTree` model with stable external view IDs, nested
  horizontal/vertical splits, per-node ratios, recursive geometry and
  divider enumeration. Splitting an existing leaf preserves its view ID;
  closing any leaf except the last collapses its parent without replacing
  the surviving document view.
- The existing centre-pane layout now calculates its rectangles through
  this tree, with a two-leaf adapter for the current `App::split` state.
  Normal two-pane column and row layouts, page bars, docked columns, and
  the left scrollbar remain supported.
- New standalone portable `tile_tree_tests` cover columns, rows, four
  nested tiles, close/collapse, view identities and invalid operations.
  The g++ C++20 test compiles and passes. SDL3 GUI regression compilation
  still needs the NixOS development environment.
- The geometry model can represent arbitrarily many nested tiles, but the
  application **still presents only two centre views**. The next integration
  must bind live `Pane` slots to tree leaves, update focus/tab/nav/hit-test,
  and offer Split/Close Tile commands with per-divider controls. Avoid
  treating extra centre leaves as floating windows.

## Status (2026-11-09) — Compare divider overview

- The widened Compare divider now shows an overview of both documents:
  orange tick marks indicate diff blocks in each document's sequence, and
  blue outlines indicate each pane's current viewport. It works with
  side-by-side and stacked tile arrangements.
- Clicking/dragging the overview scrolls both panes to corresponding
  normalized positions, including paged views. The standard document
  scrollbars remain independent. The overview's document-order markers are
  approximate, not exact pixel-aligned diff hunks; source mapping and
  next/previous-hunk navigation remain future work.
- `diff_overview_positions` traverses the document tree, avoiding missing
  offscreen blocks when Xanatoo virtualizes large documents. A standalone
  C++20 test of tree-order mapping, invalid IDs and empty inputs compiles
  with g++ and passes. The SDL3 GUI still cannot be compiled in this
  workspace without the NixOS development toolchain.

## Status (2026-11-09) — tiled browsing, mode-controlled dividers

- Independent tiles no longer implicitly use the linked split navigation
  history: links and Back/Forward stay within their own pane. The new Trail
  toolbar button explicitly opts into linked navigation. Switching away
  retains matching Trail history for later resumption.
- Both centre views can now be arranged in columns or stacked in rows, with
  a draggable divider in either direction. The divider is colour-coded by
  mode, has an always-visible `TILES` / `TRAIL` / `DIFF` badge and a
  right-click menu for changing mode and orientation. Compare uses a wider
  divider as the starting point for future diff navigation.
- Session persistence records tile orientation and mode (older split sessions
  restore as Trail); Ctrl+Backslash and Ctrl+Shift+D route through the same
  commands as the menus, avoiding divergent keyboard behaviour.
- Current centre tiling still supports exactly two views. The follow-up
  arbitrary recursive layout, stable view relationships, divider minimaps
  and workspace snapshots are designed in `docs/TILING.md`.
- Native SDL3 GUI compilation/interaction still requires the project's
  NixOS toolchain; the checkout environment lacks Nix/CMake/SDL3.

## Status (2026-11-09) — Nostr Explorer build corrections

- Corrected the Events-tab label expression in `ui.cpp`: start the label
  with a `std::string` before appending the literal `"kind "`.
- Corrected `app_fetch.cpp`'s Nostr completion check: compare the service
  name as text (`std::string_view`) rather than comparing two pointers.
- Both changes address diagnostics from the user's native SDL3 Debug build;
  a full GUI rebuild still needs to be confirmed on that NixOS setup.

## Status (2026-11-09) — NIP-29 relay-group catalogue and discovery

- Group indexing now retains `relay + group ID` identities for signed/hash-
  checked `kind:39000` metadata and group `h`-tagged events; individual relays
  can host distinct groups sharing an ID. The cache tracks claimed names,
  about, parent, access flags, and deduplicated group message counts.
- Nostr Explorer adds a Groups tab and explicit `wss://` relay discovery.
  `nostr:groups` samples public relays; `nostr:groups@wss://...` targets one
  relay. Opening a group fetches its `kind:1/9/11` public timeline and falls
  back to locally cached group messages when offline.
- Fixed a general SQLite search bug: empty `std::string_view{}` was binding
  SQL NULL instead of an empty string, hiding all rows in unfiltered searches.
- Group signatures still do not establish that metadata came from the relay's
  NIP-11 master key; group discovery never claims authoritative membership.
- Linked SQLite integration covers relay-scoped group identity, deduplication,
  metadata, cached group-event retrieval and the previous schema migration. Native
  GUI compilation/interaction still requires the NixOS development setup.
- Next: authenticate relay metadata via NIP-11, add NIP-29 membership/admin
  event views and NIP-19 `naddr` sharing, then NIP-05 lookup, mbedTLS Schnorr
  verification and local cache retention/export/clear controls.

## Status (2026-11-09) — Nostr event integrity and cache migration

- Added NIP-01 canonical serialization and SHA-256 event ID checking before
  accepting downloaded events. On OpenSSL-backed Nostr builds, BIP-340
  secp256k1 Schnorr signatures are also checked; other TLS builds currently
  retain hash-only status rather than claiming authenticated identities.
- Cache rows record hash-only vs signature-verified status. New event/profile
  queries exclude 309-era unverified rows. Schema migration keeps those
  observations (no destructive rewrite) and reports their count separately;
  a later valid re-fetch can upgrade an old row. `--no-save` never migrates.
- Explorer shows signed, hash-only, and legacy-unverified counts. Incoming
  invalid event hashes/signatures are rejected before presentation/caching.
- Added an independent verifier test target and official BIP-340 positive and
  negative vectors, plus NIP-01 serialization and a fully signed event fixture
  (checked against an independent signer). OpenSSL and non-OpenSSL
  verifier tests, no-SQLite syntax checks, and a linked SQLite smoke test
  (including older-schema migration) pass in this container. Full SDL GUI
  compilation still needs the user's development environment.
- Next: equivalent BIP-340 verification when using mbedTLS, stronger strict
  JSON/UTF-8 validation and NIP-05 lookup, and cache retention/export/clear
  controls; NIP-29 discovery and actual signing identities remain open.

## Status (2026-11-09) — Persistent Nostr catalogue and native panels

- Wrote a transport-independent publication plan (`docs/PUBLISHING.md`):
  immutable local revisions, WebDAV/static hosting, Nostr announcements and
  discussion, IPFS archival/pinning, receipts, and exportable manifests.
- Documented Nostr feature development, identities, relay trust limitations,
  and current groups/communities/channels in `docs/NOSTR.md`. NIP-29
  relay-based groups are the preferred future group discovery target;
  NIP-72/NIP-28 remain legacy reading/interoperability possibilities.
- Relay fetches now persist their original event JSON, individual relay
  observations, replies and encountered author/mention public keys to
  `state_dir()/nostr.sqlite`. Unique events are counted only once; kind-0
  metadata is kept by latest event timestamp and distinguished from verified
  identity. Cache can recover viewed notes/profiles after relay failure.
- Panels → **Nostr Explorer** and **Nostr Accounts** are native float/dock
  panels with ImGui only for embedded controls. Explorer searches and pages
  through cached people/events and shows local note/event/key/relay stats. Accounts
  saves multiple named **watch-only** public identities and their selection;
  it deliberately cannot generate signing keys or publish yet.
- Cache and accounts are optional with SQLite, and `--no-save` suppresses
  writes. A linked SQLite runtime smoke test passes; no-SQLite source syntax
  checks pass. Full GUI build/interaction requires SDL development packages.
- Next: verify event IDs and Schnorr signatures before trusting stored
  events; implement cache retention/export/clear, relay-based discovery,
  richer event-kind views, NIP-29 groups, and secure NIP-46 or NIP-49-backed
  signing identities. UI docking/clipping needs hands-on verification.

## Status (2026-11-09) — Native revision and annotation panels

- Document revisions now have a native dockable/resizable `FloatWindow`
  panel, persisted with the session. It lists working/published ancestry,
  previews snapshots, shows bounded line diffs and restores a selected
  snapshot as a new working child without altering the publication or
  immutable imported original.
- Migrated Annotations from a standalone ImGui window into the same native
  panel system. ImGui only draws note editing and layer controls *inside*
  the panel's native client area, as with Reply. Both default to the right
  dock and appear under Panels.
- SQLite integration passes imported-original restore, separate publication
  ancestry, stale-head rejection and cross-document identity checks. Native
  GUI compilation still requires the user's NixOS development environment.
- Next: interactive GUI verification of panel scroll/stacking/clipping,
  graphical document diffs, better converter provenance, per-layer colours
  and orphan reattachment.

## Status (2026-11-09) — Imported-source provenance and file-free Save

- Added a `document_origins` table linking a file/URL alias to a native key,
  its immutable original parsed tree and a content-addressed copy of its exact
  source bytes. Reimporting cannot overwrite either original or working head.
- The first edit to a local file detaches it into native SQLite revisions;
  Ctrl+S likewise imports source documents instead of writing over the file.
  File → Edit local copy enables editing a fetched read-only page after
  preserving its response and source snapshot.
- Opening a known file/URL again resolves to its local working copy; the
  alias also works via startup file arguments and the Open File dialog.
  File → View original and `db-original:doc:<id>` display the immutable parsed
  snapshot without modifying the working document. The documents index links
  to both versions.
- Save As is now explicitly **Export a copy**. Export does not retarget the
  document and rejects existing output files, avoiding accidental overwrites.
- Focused SQLite integration passes for first-import preservation, replay of
  source aliases, idempotence and original ancestry, alongside annotation
  history and native published revisions. No-SQLite syntax checks pass.
  Full SDL GUI compilation still requires a development environment.
- Next: GUI revision browser (including restoring the original as a *new*
  working revision), per-source import improvements for converter formats,
  robust remote aliases and explicit publishing destinations.

## Status (2026-11-09) — Database-native documents, autosave and local Publish

- Added `document_heads` to the existing SQLite revision store. Native
  `doc:<64 hex>` keys have independent append-only working and published
  ancestry. Save and publish validate expected heads, and every old revision
  can be loaded by ID. Existing file/draft heads and annotation layers are
  unaffected.
- File → New immediately creates a stored document; edits autosave working
  revisions, Ctrl+S saves the working head, and File → Publish locally
  creates an explicit publication snapshot without contacting any network.
- File → Local documents (`documents:`) lists persisted native documents;
  `db:doc:<64 hex>` opens/reopens one across sessions. Export and Save As
  write a file but keep a native document's database identity unchanged.
- SQLite integration passed for saving, publication ancestry, stale heads,
  distinct owners and reopening; no-SQLite source checks pass. Full native
  SDL/CMake build remains to be checked on the user's NixOS development host.
- Next: migrate edits of imported files/remote documents into native working
  revisions while keeping the untouched original; add a revision browser with
  restore/diff, and configure explicit publication destinations. Annotation
  layers stay independent of all source/document revisions.

## Status (2026-11-09) — Fix native unit-test linker

- The supplied NixOS build log showed `xanatoo_tests` missing the
  `load_hidden_annotation_layers` and `save_annotation_layer_visibility`
  definitions. `sidestore.cpp` already belonged to the app target but was
  absent from the separate test executable's source list.
- Added `src/sidestore.cpp` to `xanatoo_tests` in CMake. This is the exact
  implementation of the missing functions and uses dependencies already
  linked into the target (SQLite, document, paths and utilities).
- Focused standalone SQLite integration still passes for layer revisions,
  history restoration and stored visibility. Full native CMake/Nix verification
  awaits the user's development environment.

## Status (2026-11-09) — Annotation history restore and clickable tabs

- The active personal annotation layer now has a bounded (24 entries) history
  browser with timestamps, item counts and a Restore button. Restoring an old
  snapshot commits it as a new child of the current head instead of deleting
  later revisions. Wrong-layer restores and stale-head conflicts fail safely.
- Note tabs share their layout and hit-test geometry. Clicking or
  right-clicking a tab focuses its passage and opens the independent note
  editor. Multiple notes near the same anchor offset their tabs.
- SQLite integration tests verify ancestry, restoring deleted notes,
  rejection of foreign revisions and stale restore attempts. Source syntax
  checks pass without SQLite. GUI SDL build and interactive click tests still
  need a development machine with SDL/FreeType/SQLite headers.
- Next: per-layer colours and orphan reattachment, broader version history
  navigation, then native local-database document working/published heads.

## Status (2026-11-09) — Editable note overlays and revisioned removal

- Annotations now attach Markdown/text notes to a selected passage in an
  independently versioned local layer. The page gets a distinct note tab;
  sources remain untouched. Other people's layers remain read-only.
- The Annotations panel lists entries on the current page, including lost
  anchors; selecting an entry jumps to its resolved passage. Notes have
  a multiline editor with save-on-idle (0.8s), save-on-blur and manual Save;
  Remove advances the layer head but retains the previous revision.
- Shared mutation helpers for add/edit/remove save a copy first, so conflict
  or SQLite failure cannot change the caller's layer or revision cursor.
  Note drafts clear only after confirmed creation; un-hiding a layer on
  creation also persists its visibility setting.
- Focused SQLite integration passes for history, edits, deletes, stale edits,
  and reopen, plus no-SQLite source syntax checks and whitespace validation.
  Full SDL GUI compilation and hands-on UI verification need a development host.
- Next: clickable annotation margin tabs, history browser / restore command,
  layer-specific styling and anchor reattachment; then native local-database
  document working/published heads and publishing destinations.

## Status (2026-11-09) — Annotation highlights and layer controls

- The Annotations panel lists stored independent layers, creates local
  layers, picks the active local layer, and toggles which layers are shown.
  Visibility is per-user state in `sidestore.sqlite`, not published layer data.
- Highlight Selection from the panel or document context menu commits an
  annotation targeting a durable passage. This also works on read-only web
  documents and never dirties or writes their source content.
- Visible annotations re-resolve against the current document, draw selection
  washes and scrollbar ticks, and keep unresolved anchors in storage.
- Focused SQLite integration exercises old-schema migration, independent
  revisions, conflicts, reopen, and saved visibility. Source syntax checks
  pass; the full SDL/CMake GUI test suite still needs a development host.
- Next: annotation text-box UI and editing/deleting notes, annotation
  indicators with distinct per-layer styling, orphaned-anchor UI, and native
  database-backed document working/published heads.

## Status (2026-11-09) — Versioned annotation layer foundation

- Add immutable typed-object revisions and independent `object_heads` in the
  existing SQLite revision store, preserving legacy drafts and file heads.
- Add annotation layers as versioned collections (owner, name, stable
  annotation IDs, kinds, bodies, styles and multi-document passage targets).
  A layer stores only references/annotations, never a copy of source content.
- Layer saves use optimistic revision checks; historical layers can be loaded
  by revision id, and corrupt/truncated snapshots are rejected.
- Focused SQLite integration test passed against the runtime library, including
  a pre-existing database schema, reopen, independent heads, and legacy drafts.
  Changed sources also compile without SQLite. Full CMake/SDL test suites
  need a development host with their headers and tools installed.
- Next: render enabled layers, persist per-user visibility, edit annotations
  from the UI, and eventually generalize document save/publish heads. The
  current file-based editing behavior is unchanged in this increment.

## Status (2026-11-08) — Reply panel edge positioning

- Position floating/docked panels before reading their absolute ImGui child
  positions for the frame. Previously a panel could snap at draw time after
  the Reply editor had already used its unsnapped position, separating the
  editor from its frame when dragged/resized against a window border.
- Make Reply labels and the mock status wrap in narrow docks, reserve footer
  space using the actual ImGui available height, and allow small panels to
  scroll to the Send button. Native Debug build and all three CTest suites
  pass; interactive dragging on a device still needs a manual check.

## Status (2026-11-08) — Reply panel mockup

- `git pull --ff-only` succeeded; remote master was already at the current
  local tip. New changes follow that same history.
- Right-click any semantic Message card (HN, Reddit, Lemmy, Nostr, or local
  Thread/Message documents) → **Reply…** opens a regular floating/dockable
  panel with multiline Markdown editing, selection-aware Bold/Italic/Code/
  Link/Quote controls, and a Send button that reports "not sent" (mockup).
- The target comment is washed and outlined in amber in the document, with
  an amber tick drawn over the scrollbar thumb. The last known document
  position is retained while virtualisation removes the message card from
  the active layout; stable comment labels rebind after reparses.
- Added a completely offline exercise page (`examples/reply-demo.xml`) and
  `docs/REPLIES.md` explaining the mock workflow and lack of network posting.
- Native SDL2 Debug build and all three CTest suites pass; the offline demo
  loads under Xvfb. Handheld/R36S and Android builds were not exercised here.

## Status (2026-11-07) — R36S GCC 9 and man-page build fixes

- The supplied `nix flake check` log showed two independent failures:
  floating-point `std::to_chars` / `std::from_chars` in `src/xml.cpp` are not
  provided by ArkOS's GCC 9 libstdc++, and `mandoc` warned about two
  man-page sentences on the same line.
- XML scale import/export now uses classic-locale C++ streams with
  `max_digits10` precision, while keeping integral `charconv` unchanged.
  Added exact round-trip checks for extreme finite floats, comma-decimal
  locale independence, and malformed/nonfinite scale rejection.
- Fixed the man-page sentence break. Native SDL2 Debug build, all three
  CTest suites, and local `groff -mdoc` validation pass. An R36S Nix
  cross-build and `mandoc` lint remain to be checked on a Nix host.

## Status (2026-11-07) — Reddit OAuth configuration

- Added masked Client ID / secret fields, save and clear buttons, and
  links to Reddit's Data API access request and legacy app preferences in
  Edit → Preferences. Environment credentials override saved values.
- Persist approved app-only credentials in `config_dir()/reddit.conf`,
  separate from visual settings. On Unix, write atomically with mode 0600;
  reject control characters, incomplete pairs, and writes under `--no-save`.
  Read them on each request, so restarts are unnecessary.
- `docs/REDDIT.md` explains the approval workflow, obtaining credentials
  when legacy app creation is permitted, security, and Reddit's announced
  March 2027 public Data API shutdown. Automatic credential creation is not
  offered: approval and account registration require Reddit-side user action.
- Added offline round-trip, replacement, permissions, environment override,
  invalid input and no-save tests; native SDL2 Debug build and CTest passed.
- Updated the native Ubuntu build recipe in `docs/ENVIRONMENT.md` to select
  SDL2 explicitly; current CMake defaults to SDL3.

## Status (2026-11-07) — Fix errors from user's Debug build

- Added `<cstring>` for the URL context menu's `std::strlen` use.
- Compare `FetchShared::service` to `"Reddit"` by contents with
  `std::string_view`, avoiding the unspecified pointer comparison.
- Confirmed no other `service ==` string-literal checks and checked the
  diff for whitespace errors. Native CMake Debug with SDL2, OpenSSL and all
  network clients enabled built successfully; all three CTest suites passed.
- Headless Xvfb startup opened `examples/tour.md`, initialized the OpenGL
  renderer and loaded 55/55 icons. Nix/thumtoo builds were not exercised.

## Status (2026-11-07) — Context menus

- Added a right-click location field menu for Cut/Copy/Paste/Select All,
  Copy/Open Address, Paste and Go, and add/remove page bookmark. It preserves
  an edited URL and its selection while the popup owns keyboard focus.
- Right-click Back/Forward now lists up to 20 reachable URLs, nearest first.
  Selecting an entry jumps by the corresponding history offset, including
  direct multi-step jumps in the split-browser trail without fetching every
  intermediate page. The target-index helper has offline unit tests.
- Removed panel/view toggles from the document context menu. Added explicit
  bookmark selection, page, and reading-position actions; page bookmarking
  ignores a text selection. Existing bookmark-margin-icon menus remain.
- The standalone history-target regression passes. GUI compilation/runtime
  still requires SDL headers, which are absent from this container.

## Status (2026-11-07) — Reddit RSS fallback review

- Audited the 403 error document, native Reddit URL conversion, and RSS/Atom
  dispatch: the fallback link is a normal inline link, is only offered for
  HTTP 403 from the Reddit client, and feeds route to the existing reader.
- Fixed an edge case shared by `is_reddit_url` and `reddit_json_url`: a Reddit
  homepage address with `?query` or `#fragment` but no slash previously
  treated the suffix as part of the host. Added regression checks for both
  JSON and RSS conversion and a lookalike-domain rejection.
- Offline standalone URL/dispatch checks and Reddit-client syntax checks pass.
  A live Reddit request and the full SDL/FreeType GUI build remain untested.

## Status (2026-11-07) — Reddit HTTP 403 RSS fallback

- Native `reddit:` error documents now offer a clickable Reddit `.rss` link
  on HTTP 403, using the existing feed reader rather than retrying behind
  the user's back. Other Reddit errors remain unchanged.
- `reddit_rss_url` covers homepage, subreddit listings/sorts, comment-thread
  paths, `.json` variants and query strings; the offline URL checks pass.
- Important limitation: Reddit's official October 8 changelog announces the
  end of RSS feed support on 2026-11-13. This is a temporary fallback, and
  RSS may also return 403 from blocked networks.

## Status (2026-11-07) — Plain HTTP and scheme-preserving redirects

- The existing `https_*` network helpers now accept `http://` over raw TCP
  (port 80), keeping TLS and port 443 for `https://`. Both buffered service
  requests and streaming web/download requests use the same transport.
- Redirects retain the scheme in `Location`; relative paths, query-only
  redirects, custom ports, fragments and bracketed IPv6 addresses are handled
  by a shared parser with standalone regression tests.
- Inline images, RSS/Atom feed URLs and sitemap references no longer silently
  upgrade explicit HTTP addresses. Default URLs generated by services remain
  HTTPS. Syntax checks and URL tests pass; this container blocks loopback TCP
  smoke tests and lacks the full SDL/FreeType build environment.

## Status (2026-11-07) — MIME-based web downloads

- Send non-renderable HTTPS responses and `Content-Disposition: attachment`
  into a streaming download rather than an error page or external browser.
  Page navigation stays where it was. Hover previews never write files.
- Added a dockable Downloads panel with bytes/progress, cancel, completion,
  failed transfer status, saved file path and containing-folder action; a
  toolbar button opens it without navigating away.
- Downloads rows have a right-click menu: Open / Open in New Tab (in
  xanatoo, e.g. downloaded PDFs and comics), Open with System Application,
  Open Containing Folder, Copy Path / Download Link, Cancel (active) and
  Remove from List (keeps the file). The Dir button and these go through
  `xdg-open` (SDL_OpenURL); failures now show SDL's error in the status bar.
- Save temporary partial files in the user's Downloads directory, atomically
  avoiding existing filenames. Filename/MIME rules and non-overwrite handling
  have standalone checks. Completed files are remembered in the state dir;
  full GUI build still needs SDL/FreeType headers.
- Open questions: resumable transfers, TLS certificate verification,
  broader direct image/viewable-media support.

## Status (2026-11-07) — Forced-wrap overflow after ordinary text

- Before laying out a word, check whether it fits beside the already placed
  words. Move it to a fresh line if not; otherwise the forced-break path used
  the word's width alone but emitted the earlier text too, overflowing the
  column and clipping the ↩ continuation marker.
- Reserve continuation-mark space with the same font role used to draw it;
  omit the decoration if an unusually narrow float band cannot hold it.
- Added a metrics-only layout regression with long unspaced text after ordinary
  words, including a linked inline span, at several column widths and with
  justification both on and off.

## Status (2026-11-07) — Flake checks

- Fixed man-page lint, provided the SDL3 API check with a compiler, and
  added REUSE metadata for bundled fonts and the PDF research corpus.
- Explicitly selected SDL2 for its R36S package; the full `nix flake check
  -L --keep-going` passed. No CLI bundle.

## Status (2026-11-07) — Opt-in Android updates

- Added an Android Preferences switch for automatic update checks, off by
  default, and linked to it from the welcome page. Disabling it suppresses
  pending results and removes the update notification.
- Java and changed desktop units compiled; 3897 offline checks passed. The
  full desktop build still lacks SQLite headers in this shell. Device testing
  remains outstanding. No CLI bundle.

## Status (2026-11-07) — Android update notice

- Android checks the website for a newer APK at startup and offers a system
  notification linking to the download page. The site publishes the APK's
  version code and name in a generated manifest. Installation remains user-led.
- Android 13+ requires notification permission; Android 5.1+ is supported.
- Java compilation and DEX conversion passed. APK build was still running;
  verify on a device, including download and installation. Fixed an SDL3 icon
  size API build error encountered during the first APK build.

## Status (2026-11-07) — Search and location shortcuts

- Ctrl+K focuses search, Ctrl+L focuses location, and link creation moved to
  Ctrl+Shift+K. Bar shortcuts now work across ImGui and prompt focus.
- Offline unit tests passed. Full application build is blocked in this shell
  by missing SQLite headers. No CLI bundle.

## Status (2026-11-07) — Tab strip refresh

- Reserved space for the new-tab button beside the scrolling tab strip,
  refreshed the tab spacing and button, and reused cached site icons on tabs.
- Changed UI units compiled and 3895 offline checks passed. No CLI bundle.

## Follow-up (2026-11-07) — Location icon borders

- Hide contextual button borders until toggled and inset the icon group from
  the right edge of the location field. No CLI bundle.

## Follow-up (2026-11-07) — Icons inside the location field

- Embedded the contextual controls in the location field, reserving text space,
  and added icon artwork and rasterizer fallbacks for reader and site map.
- Compiled the changed UI unit and rasterized the icon set. No CLI bundle.

## Status (2026-11-07) — Context controls in the location bar

- Added reader, page navigation and site-map controls beside the address when
  applicable; site-map discovery starts when its control is opened. Controls
  track the focused view and fit on the separate location row on narrow windows.
- Changed application units compiled and 3895 offline checks passed. No CLI bundle.

## Status (2026-11-07) — Location and bookmark icons

- Show cached site icons in the location field and bookmark lists, with PDF
  thumbnails when supported and the first image of an open imported EPUB.
  The bundled decoder handles PNG entries in ICO files. Sites declaring only
  a nonstandard icon URL and bitmap-only ICOs need further support.
- Changed application files compiled; 3895 offline checks passed. Full app
  build in this shell is missing the SQLite headers. No CLI bundle.

## Status (2026-11-06) — Narrow URL bar

- Move the location field to a full-width second row when toolbar controls
  leave less than 200 scaled pixels for it. The changed source compiled and
  the existing unit suite passed (3895 checks); application linking in this
  shell lacks Fontconfig, FreeType and SQLite linker aliases. No CLI bundle.

## Status (2026-11-06) — Table cell spans

- Added column and row spans to table cells, HTML import (including
  `rowspan=0` and row groups), Markdown/S-expression round trips, and row
  insertion through spans. A derived occupancy grid drives spanning table
  layout, cell sizing, header fills and segmented borders.
- Added an example and `docs/TABLES.md`. Application and unit suite built;
  3895 checks passed. No CLI bundle.

## Status (2026-11-06) — Floats on both sides

- Recognize Parsoid thumbnails and framed files as right floats by default,
  retaining explicit left, right and no-float alignment. Header rules stop at
  active floats; text waits for room when floats leave an unusable gap.
- Built the app and unit suite; 3850 checks passed, including opposite-side
  floats, same-side stacking and narrow gaps. Live Wikipedia fetch could not
  be checked from this sandbox (DNS unavailable). No CLI bundle.

## Status (2026-11-06) — Floating infobox tables

- Preserve HTML infobox tables, including captions and nested table content;
  recognize infobox and explicit HTML float/alignment hints. Floated tables
  share the existing exclusion bands and fall back to flow in narrow panes.
- Added table-role width and round-trip support for figure and table floats.
  Application and unit suite built; 3785 checks passed. No CLI bundle.

## Status (2026-11-06) — Figure size and image links

- Size floating figures to their loaded image, and preserve block image links;
  Wikipedia thumbnail links open the original Wikimedia upload in the viewer.
- Built the application and unit tests with the configured library paths;
  3768 checks passed. No CLI bundle.

## Status (2026-11-06) — Figure floats

- Float figures as a unit with their captions, with a narrow-column flow
  fallback. HTML figure frames now close correctly and retain linked images
  and semantic captions.
- Changed source files compiled; linking in this shell lacks the Fontconfig,
  FreeType and SQLite linker aliases. No CLI bundle.

## Status (2026-11-06) — Image floats

- Added `float=left|right` to Markdown block images and `:float` to
  S-expression images, with text wrapping and a narrow-column flow fallback.
- Added serialization and layout coverage; the unit suite passed (3760 checks).
  No CLI bundle; number 290 remains unchanged.

## Follow-up (2026-11-06) — Focus the History panel

- Added History to shared panel keyboard-focus state. Opening it by menu or
  shortcut, or clicking its frame, now highlights its title; closing it returns
  focus to the document.
- SDL2 syntax-only compilation and `git diff --check` passed. No bundle;
  number 290 remains unchanged.

## Follow-up (2026-11-06) — Preserve long-word prefixes

- Fixed the forced-wrap state so a word is moved as a whole only before its
  first character; prefixes already accumulated are now emitted intact. The
  line also reserves room for the ↩ mark to avoid clipping its final text.
- SDL2 syntax-only compilation and `git diff --check` passed. The unit-test
  target compiled but could not link because this shell lacks Fontconfig and
  FreeType linker aliases. No bundle; number 290 remains unchanged.

## Status (2026-11-06) — Break long unspaced text runs

- Long words now wrap at character boundaries to stay within the text measure.
  A muted ↩ marker identifies each forced break without adding content to the
  document or changing caret/selection positions.
- SDL2 syntax-only compilation and `git diff --check` passed. This CLI change
  has no bundle; number 290 remains for the next Web chat.

## Status (2026-11-06) — Pinch zoom in the image viewer

- Added a Lightbox two-finger gesture that zooms around the fingers' midpoint
  and bypasses SDL's synthesized primary-finger drag while pinching.
- Completed Style Sheets keyboard focus: Up/Down/Home/End select, Enter applies,
  and Escape closes. SDL3 syntax-only compilation passed across the touch,
  gallery, event, frame and panel integration paths; `git diff --check` passed.
  This CLI change has no bundle; number 290 remains for the next Web chat.

## Status (2026-11-06) — Focus the Style Sheets panel

- Added Style Sheets to the shared `KeyFocus` state. Clicking the panel or
  opening it from Panels now activates its title and active-sheet highlight;
  closing it returns focus to the document. SDL3 syntax-only compilation and
  `git diff --check` passed. This CLI change has no bundle; number 290 remains
  for the next Web chat.

## Status (2026-11-06) — Add a Style Sheets panel

- Added a dockable Style Sheets panel listing discovered sheets, highlighting
  the active one, and applying a selection immediately. Added it to the Panels
  menu and session geometry/open-state persistence. SDL3 syntax-only
  compilation passed for all six changed C++ units; `git diff --check` passed.
  This CLI change has no bundle; number 290 remains for the next Web chat.

## Status (2026-11-06) — Anchor toolbar menus to their buttons

- Toolbar popups now open below the lower-left corner of their triggering
  button instead of at the pointer click location. SDL3 syntax-only
  compilation and `git diff --check` passed. Follow-up: set the popup position
  after its hover tooltip, which otherwise consumed ImGui's pending window
  position. This CLI change has no bundle; number 290 remains for the next Web
  chat handover.

## Status (2026-11-06) — Refine gallery edge zones

- Narrowed the previous/next hit and hover strips to the outer eighths of the
  viewer, aligned them to the edges, and extended them through the full height.
  The top close strip now occupies the center between those side zones. SDL3
  syntax-only compilation and `git diff --check` passed. No CLI bundle created.

## Status (2026-11-06) — Keep ImGui above the image gallery

- Moved Lightbox drawing into the scene pass before ImGui rendering. The
  gallery remains above document panels while menus and ImGui windows now
  render over it. SDL3 syntax-only compilation and `git diff --check` passed.
  This CLI change has no bundle; number 290 remains for the next Web chat.

## Status (2026-11-06) — Add a Panels menu

- Added a dedicated Panels menu for the dockable panels: Keyboard Reference,
  Heading Outline, Backlinks, Site Map, Page Navigation, History and Style
  Sheets. Menu checkmarks reflect the panels' open states, and existing
  shortcuts remain. SDL3 syntax-only compilation and `git diff --check`
  passed. This CLI change has no bundle; number 290 remains for the next Web
  chat handover.

## Status (2026-11-06) — Enlarge the ImGui menu font

- Kept the GNOME 2-era Sans family and raised the default ImGui UI font from
  14 px to 16 px so menus read better beside the 32 px toolbar icons; UI scale
  still scales it. SDL3 syntax-only compilation and `git diff --check` passed.
  This CLI change has no bundle; number 290 remains for the next Web chat.

## Status (2026-11-06) — Allow UI scale changes in Browse mode

- Preferences already opened in Browse mode, but the command filter rejected
  the selected UI scale as a document edit. Added the interface setting to
  the allowed view/UI commands. SDL3 syntax-only compilation and
  `git diff --check` passed. This CLI change has no bundle; number 290 remains
  for the next Web chat handover.

## Status (2026-11-06) — Align URL controls with toolbar icons

- Enlarged and vertically centered the URL field, centered its dirty marker,
  and extended group dividers to match the padded icon-button row. SDL3
  syntax-only compilation and `git diff --check` passed. This CLI change has
  no bundle; number 290 remains for the next Web chat handover.

## Status (2026-11-06) — Make History a regular panel

- Replaced the separate ImGui History window with a shared `FloatWindow`
  panel. It now uses the common frame, docking, move/resize, maximize,
  scrollbar and session geometry paths while preserving newest-first entries,
  current-page highlighting and click-to-open navigation.
- SDL3 syntax-only compilation passed for all six changed translation units;
  `git diff --check` passed. This CLI change has no bundle; number 290 remains
  for the next Web chat handover.

## Status (2026-11-06) — Mark toolbar menu buttons

- Added a small muted dropdown triangle at the lower-right of icon-backed
  toolbar buttons that open menus. SDL3 syntax-only compilation and
  `git diff --check` passed. This CLI change has no bundle; number 290 remains
  for the next Web chat handover.

## Status (2026-11-06) — Match toolbar height and separators

- Sized the URL toolbar for its 32 px icons and padding, and replaced text
  pipes with vertical dividers that scale to the icon row. Updated edit-row
  wrap estimates for the divider width. SDL3 syntax-only compilation and
  `git diff --check` passed. This CLI change has no bundle; number 290 remains
  for the next Web chat handover.

## Status (2026-11-06) — Wrap the edit toolbar

- Removed the horizontal scrolling toolbar row. Edit actions now wrap into
  additional rows, preferring separator-delimited groups; oversized groups
  can split across rows on very narrow windows.
- Toolbar height is calculated from the wrapped row count. SDL3 syntax-only
  compilation and `git diff --check` passed. This CLI change has no bundle;
  number 290 remains for the next Web chat handover.

## Status (2026-11-06) — Add configurable UI scale

- Added a saved Edit → Preferences UI scale with presets from 75% to 200%.
  Changing it updates toolbar icons, ImGui menus, canvas chrome and default
  document text immediately; `view.conf` preserves the choice.
- Toolbar glyphs now rasterize at 64 px and display at 32 px at the platform
  default scale. The R36S package defaults to 75% for its 640×480 screen.
- SDL3 syntax-only compile passed for the changed UI, app, platform and
  settings translation units. This CLI change has no bundle; number 290
  remains for the next Web chat handover.

## Status (2026-11-06) — Add icons to command menus

- Added the matching toolbar icons to common File, Edit, Format, Insert and
  navigation commands in ImGui menus. ImGui retains the full menu hit target,
  keyboard navigation, shortcut and checkmark columns.
- The SDL3 `ui.cpp` translation unit passes a syntax-only compile.
- This CLI change has no bundle; number 290 remains for the next Web chat
  handover.

## Status (2026-11-06) — SDL3 ImGui enum arithmetic warning

- Converted ImGui key and SDL scancode enums to integers before calculating
  alphabetic, numeric and function-key offsets, removing Clang's deprecated
  cross-enum arithmetic warnings without changing the key mapping.
- This CLI change has no bundle; number 290 remains for the next Web chat
  handover.

## Status (2026-11-06) — Export SDL3 Android entry point

- Included SDL3's `SDL_main.h` in the translation unit that defines `main`,
  allowing SDL's platform mapping to export the `SDL_main` symbol required by
  Android's `SDLActivity::nativeRunMain`.
- Confirmed the Android header mapping exports an unmangled `SDL_main`
  symbol with a local compile check; device/APK verification remains pending.
- This CLI change has no bundle; number 290 remains for the next Web chat
  handover.

## Status (2026-11-06) — Refresh app and Android launcher icon

- Added a warmer gradient, subtle symbol shadow and small highlights to the
  existing X mark. Regenerated Linux and legacy Android PNG icons.
- Added Android adaptive foreground/background layers for Android 8+, sized
  the mark to Android's safe zone, and supplied a monochrome layer for themed
  launchers on Android 13+.
- Kept density-specific legacy icons for Android 5–7. Reviewed the square
  logo and an adaptive circular-mask preview; validated all icon XML files.
- This CLI change has no bundle; number 290 remains for the next Web chat
  handover.

## Status (2026-11-06) — Toolbar button interaction states

- Removed the idle toolbar frame and added a raised bevel on hover with a
  darker sunken face while pressed. The styling is scoped to toolbar buttons.
- Build verification is pending: the existing build cache points to a removed
  Nix compiler, the Nix shell cannot update its read-only fetcher cache, and a
  direct configure cannot find SDL3 development files. This CLI change has no
  bundle; number 290 remains for the next Web chat handover.

## Status (2026-11-06) — Restrict bundle creation to Web chat

- Clarified in `AGENTS.md` that cumulative Git bundles are only for Web chat
  handovers. CLI sessions commit changes directly and leave the next bundle
  number reserved for the next Web chat handover.

## Status (2026-11-06) — Refresh toolbar icon set (bundle 289)

- Redrew all 53 toolbar SVGs with a consistent GNOME 2-inspired style:
  compact beveled forms, muted colors, paper and metal surfaces, and small
  highlight details while keeping each icon's existing action and filename.
- Rendered the complete icon set at 20 px and reviewed the contact sheet.

## Status (2026-11-06) — Complete WebAssembly data preload (bundle 288)

- Expanded the WASM virtual filesystem preload from only `welcome.md` to all
  of `examples/`, including relative images and collection assets. Also preload
  `FORMAT.md`, which the format-reference menu opens from the data root.
- Rebuilt `.#xanatoo-wasm` successfully and verified the generated loader
  contains paths for `examples/tour.md`, example images, `FORMAT.md`, styles
  and bundled fonts.

## Status (2026-11-06) — SDL3 on all default targets (bundle 287)

- Made SDL3 the CMake default and switched the native Linux package, Win32/
  Win64 cross builds, WebAssembly build, Android APK and default R36S /
  PortMaster output to SDL3. The SDL2 backend remains as an explicit CMake
  fallback and a separately named R36S rollback package.
- Replaced Windows sdl2-compat packaging with direct SDL3 linking. The
  WebAssembly build now builds static SDL3 offline from nixpkgs and links the
  first-party ImGui SDL3 backend. The default R36S package ships SDL3.
- Kept the SDL2 R36S package available under explicit rollback names and
  updated its launcher and handheld documentation to describe SDL3 as the
  standard package.
- Removed the SDL2 flake input and updated platform documentation. SDL3 key
  name and platform API differences are covered by the shared SDL boundary.
- Verified `nix build .#xanatoo-unwrapped`, both Windows ZIPs,
  `nix build .#xanatoo-wasm .#sdl3-wasm`, and
  `nix build .#xanatoo-r36s-portmaster-zip`. Device/browser runtime checks
  remain outstanding.

## Status (2026-11-06) — Android SDL3 migration (bundle 286)

- Switched the Android APK pipeline from SDL 2.30.3 to nixpkgs SDL3, matching
  Kurvenrausch's NDK/SDLActivity build and APK packaging. The app now compiles
  through its SDL3 API bridge and first-party ImGui SDL3 backend, and links
  against `libSDL3.so`.
- Raised Android's minimum API from 21 to 22, matching the SDL3 Android port.
  SDL3's Android orientation policy respects the system rotation lock.
- Updated the shared SDL bridge for SDL3 keycodes and CPU reporting, and the
  Android platform code for SDL3 I/O streams, JNI access, storage paths and
  display scaling.
- `nix build .#xanatoo-android` passes for armeabi-v7a, arm64-v8a and x86_64.
  Device orientation behavior still needs runtime verification.

## Status (2026-11-05) — Fix named variant test compilation (bundle 285)

- `test_named_style_scopes` now inspects `Document::children` directly instead
  of calling `kids_of` before its definition. The other identifier errors
  (`aside`, `normal`) were consequences of that failed declaration.
- Corrected a missing closing parenthesis in the test's `warning` variant,
  which would otherwise nest `compact` under `warning` instead of testing
  two separate scopes.

## Status (2026-11-05) — Explicit block style variants (bundle 284)

- Added named `(variant name (role …) …)` groups to `.xss` sheets. Role
  property overrides apply to explicitly named `style=name` fenced blocks,
  including descendants, without selectors or CSS specificity. Nested named
  variants compose; siblings return to their enclosing style.
- The Markdown parser and serializer preserve style names on article,
  section, header, aside, note and figure fences. Layout resolves scoped
  role properties; rendering looks up the corresponding node's style for
  borders, fills, inline-code backgrounds and underlining; pagination keeps
  those scopes. Margin prepass respects variant width/placement.
- New example `styles/annotated.xss` and tests for overrides, roundtrips,
  inherited/nested scopes and scoped rendering. Per-document base sheets are
  deferred: split panes currently share a single font set and renderer style.
- `src/parse.cpp` passes standalone C++ syntax checking; CMake cannot
  configure runtime tests in this workspace without SDL2 development headers.

## Status (2026-11-05) — Rebased cumulative bundle 283

- Rebasing the aside layout fix onto the current upstream `master` also
  incorporates the newer floating-window changes. Bundle 283 supersedes
  the pre-rebase bundle 282 and remains cumulative from `568a91b`.

## Status (2026-11-05) — Asides use only existing margins

- `LayoutEngine::setup_margins` no longer steals text-column width to
  manufacture extra side margin for `placement margin` asides. It uses an
  existing >= 8 em margin (possibly narrower than the preferred aside
  width), or leaves the margin empty.
- If the existing margin cannot fit the aside, `placement margin` now uses
  the same in-column floating path as `placement float` while the aside can
  fit beside at least 10 em of text. On a narrow pane the aside remains a
  full-width flow block. Explicit `placement float` / `placement flow`
  behaviours remain unchanged.
- Updated stylesheet documentation/comments and regression tests for:
  unchanged body geometry with a partially fitting existing margin,
  no-margin float fallback (left and right), narrow full-width fallback,
  and explicit flow placement. C++ runtime tests still need to be run in
  a Nix/native build environment (this workspace has no CMake or SDL2).

## Status (2026-11-05) — Load failures are pages, not status messages

- A failed navigation (network error, unsupported, missing local file) now
  shows an error page in the pane at the failed address (history entry,
  URL bar keeps the typed URL); before only a placeholder pane did.
- HTTP 4xx/5xx with a readable body: the site's own page is shown under a
  banner with the official status line (`http_status_line`); not cached.
  `web_fetch` returns the doc and sets `err` / `http_status`.

## Status (2026-11-05) — Screenplays, shooting scripts and stage-play layout research

- Extended the PDF layout inventory with **12** primary-source script/play
  references (now 30 corpus items): Academy screenplay sample and produced
  scripts, BBC screenplay/shooting and stage examples, a 1914 Library of
  Congress photoplay deposit, Wilde/Shaw/Capek historical stage-play scans,
  and Dramatists Guild play/musical templates.
- Catalogued scenes and production scene numbers (including `OMITTED`),
  character-linked speeches, dialogue continuations, interleaved actions,
  simultaneous speech, stage/lighting/sound directions, cast lists, lyrics,
  acts, and verse lines. Added a synthetic, **not yet parsed** Markdown-role
  sketch and benchmark criteria in `docs/PDF_LAYOUT_RESEARCH.md`.
- Identified [Fountain](https://fountain.io/syntax/) (screenplay plaintext)
  and [TEI P5 Performance Texts](https://www.tei-c.org/release/doc/tei-p5-doc/en/html/DR.html)
  (semantic drama) as interoperability/reference targets. Distinguish writer
  drafts from numbered production scripts; printed indentation and Courier
  pagination are style/output conventions, not semantic nodes.
- **Research only:** no runtime parser, layout engine, PDF importer or source
  downloads. Modern samples are reference-only; historical translations
  need individual local copyright review before automated AI processing.

## Status (2026-11-05) — Magazine layout research: Mondo 2000 and avant-garde periodicals

- Expanded `docs/PDF_LAYOUT_RESEARCH.md` with a magazine-specific semantic
  reading-order problem and a two-output approach: a reflowable article
  edition plus facsimile/graphic edition with region links.
- Added Mondo 2000 issues 1 and 4, Emigre 11, and historical Dada, 391 and
  The Popular Magazine to the machine-readable corpus (18 items in total).
  Modern magazine scans remain reference-only pending explicit reuse/AI
  permission; the historical titles are preliminary public-domain candidates.
- Extended evaluation ideas for sidebars, separate advertisements, article
  continuation, pull-quote duplication, image/text overlays and composed
  art. No content downloaded or importer code changed.

## Status (2026-11-05) — PDF layout feature research and import corpus

- Curated candidate historical books, magazines, maps, poetry and two paired
  scientific PDF/JATS XML article samples in `docs/PDF_LAYOUT_RESEARCH.md` and
  `research/pdf-layout-corpus.json` (catalog links only; no PDFs redistributed).
- Distinguished semantic structure from reflow/layout hints and facsimile
  provenance, and inventoried existing Xanatoo markup versus proposed roles
  (equation numbering, theorem/proof, tables with spans, lexical entries,
  verse, marginal notes and article reading order).
- Outlined an offline PDF-to-structured-tree pipeline with OCR/layout-model
  baselines, uncertainty and page-region traceability, plus a validation
  benchmark using JATS XML as structural reference where licensed.
- **Research only:** no new importer or markup syntax implemented. Before
  bulk processing, verify exact editions and their AI/redistribution rights.

## Status (2026-11-05) — Android SDL2 build and R36S experimental SDL3

- Excluded `src/imgui_sdl3.cpp` from Android's wildcard SDL2 source list;
  the module continues using the vendored SDL2 ImGui backends. This resolves
  the reported `SDL3/SDL.h` missing-header failure.
- Split EPUB HTML/YAML string appends to avoid false-positive GCC 9
  `-Warray-bounds` warnings from string-literal + rvalue-string chains.
- Added a separate native SDL3 R36S cross target using the KMS/DRM build
  recipe in `Grumbel/sdl-jstest` and packaging `libSDL3.so.0` in its own
  PortMaster ZIP; legacy SDL2 packages are unchanged. Exposed the variants
  in `flake.nix`, with the same checks as other platform outputs.
- Local native build and CTest verify the shared source changes, but Nix,
  Android NDK and R36S device testing are unavailable here. SDL3 cross
  build/runtime compatibility remains experimental.

## Status (2026-11-05) — SDL URL API compatibility on R36S

- Explicitly include SDL3's `SDL_misc.h` for `SDL_OpenURL` and SDL2's
  equivalent where available. The R36S sysroot has SDL2 2.0.10, which
  predates `SDL_OpenURL` (added in 2.0.14); gracefully report unsupported
  instead of failing compilation. The native build and tests pass; the
  older SDL2 cross-compilation still needs verification on a Nix host.

## Status (2026-11-05) — Paragraph character initializer cleanup

- Explicitly default-initialize `CharInfo::math` in the paragraph layout
  aggregate. This preserves the null pointer for ordinary text and image
  spans and eliminates three `-Wmissing-field-initializers` warnings.

## Status (2026-11-05) — Experimental native SDL3 application target

- Added a small first-party Dear ImGui SDL3 backend for Xanatoo's single
  window: SDL3 mouse/keyboard/text/focus events and clipboard, cursor updates,
  font atlas texture, and ImGui draw lists through SDL3 geometry rendering.
  SDL2 continues to use the existing vendored backends. The experimental
  SDL3 backend has no secondary viewport or ImGui gamepad navigation support.
- `-DXANATOO_SDL3=ON` now selects SDL3::SDL3, the native backend and the
  first-party SDL3 adapter. `.#xanatoo-sdl3-native` is a separate minimal
  package in `flake.nix`, included in `nix flake check`/GitHub's normal checks;
  it does **not** replace the released SDL2/sdl2-compat packages.
- Native SDL2 CMake build and CTest were rerun. SDL3 headers, the Nix toolchain
  and a cross-platform SDL3 runtime are unavailable in this container, so
  SDL3 compilation, startup, fonts, input, clipping and DPI still need
  verification on a Nix host. Treat the package as experimental until then.

## Status (2026-11-05) — SDL3 input and diagnostics bridge

- Moved gamepad enumeration/open/close, axes, button mappings, joystick instance
  IDs, synthetic mouse clicks and motion, keyboard fields, touch IDs and
  cursor names behind the SDL2/SDL3 adapter. The common event dispatcher now
  maps SDL2 and SDL3 event constants to one set of document handlers.
- SDL3 drop-file data is borrowed from the event; SDL2's allocated filename
  is copied and freed exactly once. Executable base-path ownership and
  external URL results also use version-aware wrappers.
- The About page and startup report now use version-appropriate SDL library,
  renderer, display, controller and touch-device APIs. The SDL3 compile-only
  check in `flake.nix` exercises the expanded public adapter.
- Native SDL2 app build and CTest were run locally. Native SDL3 application
  builds are now available as a separate experimental target (above), with
  a Nix host and SDL3 headers still required for validation. Win32/Win64
  continue through sdl2-compat; WASM/Android/R36S still use SDL2.

## Status (2026-11-05) — Shared SDL2/SDL3 API bridge

- Added `include/xanatoo/sdl.hpp`, a narrow backend boundary for window and
  renderer creation, text input, gamepad startup, integer-pixel drawing,
  render targets/clipping, surfaces, mouse coordinates, fullscreen, and SDL2's
  wrap-safe 32-bit deadline semantics. First-party render call sites now use
  this boundary; existing SDL2 and portable builds retain their ABI.
- SDL3 accepts floating-point rectangles and mouse positions; the bridge keeps
  document geometry integer based. Startup text input now occurs after the
  window exists, which also supplies SDL3's required window argument.
- `checks.sdl3-api` compiles a dedicated translation unit against real `sdl3`
  headers through `flake.nix`. Native SDL2 minimal app build and CTest pass;
  this environment does not have Nix/SDL3 available to run the new flake check.
- **Still pending before `XANATOO_SDL3=1` can build the full application:**
  vendored ImGui SDL3 platform and renderer backends, a whole-app SDL3 compile
  and runtime smoke test, and target-by-target validation. Win32/Win64 remain
  on SDL2 compatibility backed by SDL3 until that work is verified.

## Status (2026-11-04) — Start staged SDL3 migration; cross-build fix

- Force relative CMake install directories for the Win32/Win64 SDL2
  derivations. SDL2's generated `sdl2.pc` combines `${prefix}` with these
  values; the Nix CMake hook's absolute directories gave malformed paths
  such as `${exec_prefix}//nix/store/...`, rejected during fixup.
- Apply the same relative-directory configuration to the manually built WASM
  SDL2 and FreeType dependencies. This needs confirmation by a real Nix build.
- Windows now defaults to nixpkgs' SDL2 compatibility package, backed by
  SDL3, instead of our pinned SDL2 2.30.3 build. Package SDL3.dll explicitly
  (sdl2-compat can load it dynamically), and recursively collect its PE
  dependencies. Retain the classic builder as a fallback in the Nix code.
- This is a runtime transition, **not** a completed SDL3 source-API migration:
  SDL2 application calls, vendored ImGui SDL2 backends, R36S, Android, and
  the current WASM build still use SDL2 interfaces. The remaining migration
  requires SDL3-capable ImGui backends, event/renderer/surface/gamepad API
  changes, and target-by-target validation on a Nix host.

## Status (2026-11-04) — Canonical Nix cross-platform packages

- Added `nix/windows.nix` and `nix/wasm.nix` to the flake: Win32/Win64
  folders and ZIPs, WASM static site and serving app, and intermediate
  SDL2/FreeType wasm libraries. WASM sources build offline under Nix.
- GitHub Actions now uses `nix flake check` and uploads those exact flake
  outputs; removed the independently configured portable CI workflow.
- `docs/PORTS.md` and the README now put Nix first. Local Linux CMake builds
  still work. No Nix executable is available in this ChatGPT container, so
  real cross-target evaluation/builds must be confirmed on a Nix host or CI.

## Status (2026-11-04) — Initial Win32/Win64 and WebAssembly builds

- Added a dependency-light offline CMake profile, enabled by default on
  Windows and Emscripten, with bundled DejaVu fonts and stb_image fallback.
  Linux retains its full-featured configuration by default.
- Added Windows SDL-pref paths, executable-relative asset lookup, native
  external-URL handling, and a MinGW DLL-collection helper. Windows CI builds
  32-bit and 64-bit packages.
- Added an Emscripten-driven frame loop, preloaded assets and standalone HTML
  shell. Web CI produces a static WASM artifact. Persistence, file import,
  TLS/network services, and subprocess imports remain deferred.
- Detailed build commands and current limitations: `docs/PORTS.md`.
  Minimal native build/CTest/Xvfb smoke test passed; cross-compiler/runtime
  validation on Windows and in a browser is still required.

## Status (2026-11-04) — Reading-position history and forward link cue

- Per-view Back/Forward entries now retain scroll position and caret, including
  around asynchronous page loads and same-document `#` jumps; new navigations
  start at the top, while history restores the saved offset. The session
  format retains the old URL lines for compatibility and adds position and
  source-link metadata.
- The link leading to the Forward stop gets a subtle navigation overlay after
  Back, matching its exact document span where possible. The split-browsing
  trail exposes its next link for the same cue; split-view scroll restoration
  was already present.
- Added pure history tests for position capture, forward identity, branching,
  and bounded trails. Native CMake build and unit tests passed.

## Status (2026-11-04) — HN comment separators and reply navigation

- Message headers now synthesize the ` · ` separators as independent,
  non-interactive text, preserving distinct author/date/parent link spans
  and the date's semantic timestamp annotation. Link hit regions stop at
  the final glyph rather than extending into adjacent punctuation.
- Fixed `#id:COMMENT` anchor resolution: typed ID fragments now find the
  stable `Message::label`, so `reply to` navigates to its parent comment.
- Added layout and navigation regression assertions for both separators,
  link targets, timestamp hit areas, and the parent comment's scrollable
  caret. Lean and full CMake builds and CTests passed.

## Status (2026-11-04) — Semantic markup design note

- Captured the brainstorming in `docs/SEMANTIC_MARKUP.md`: composable
  semantic primitives (temporal, entity, identifier, value, metric,
  reference, place, state), typed hypertext relations, expected reader
  capabilities, examples, prior art, design constraints, and an incremental
  implementation order. Syntax examples are proposals, not implemented.
- Linked the note from `docs/BRAINSTORM.md`; documentation-only change.

## Status (2026-11-04) — Hacker News comment links and semantic time

- Usernames in lists and comment headers now link to a native
  `hn:user?id=NAME` view backed by the official HN user API (karma, join
  instant, profile description, optional web profile link).
- Comment dates link to their own `hn:item?id=N` views. `reply to NAME`
  links point to the parent message's `#id:PARENT` anchor. Right-click on
  an item-page comment exposes **Copy Link to Comment** (a native passage
  address retaining surrounding discussion) and **Copy Web Permalink**.
- Added `InlineSpan.datetime` annotations, HTML `<time datetime="…">`
  retention, and three-line hover text showing UTC time, local time, and
  two-unit relative age/future distance. These are generic document
  semantics and independent of clickable link/style roles.
- Offline tests cover HN user URL handling, linkable message-header slots,
  timestamp hit testing, HTML `<time>`, ISO offsets, leap days, and relative
  age. Lean and full thumtoo-enabled CMake builds and CTests passed.

## Status (2026-11-04) — Hacker News semantic story hierarchy

- HN lists now use `Article` entries rather than comment-style `Message`
  cards. Each contains a linked `Header` title with its source hostname on
  the same line, followed by a `Caption` for rank, points, author, timestamp,
  and the discussion link. Item pages retain proper `Message` comment threads
  but give the story its own heading and metadata caption.
- Introduced the semantic `InlineSpan::role=Metadata`: independently of a
  span's link/text kind, `(role metadata (font small) (color ...))` can set
  quiet inline typography (including within a larger heading). General
  inline style roles can now set `font` too. Kept sizes and colours in the
  `.xss` style sheets and documented the new styling behaviour.
- Offline unit test checks mixed-size title/hostname placement and metadata
  discussion link hit-testing. Lean and full native builds/CTests verified.

## Status (2026-11-04) — ChatGPT native CMake environment

- Provisioned the Ubuntu 24.04 ChatGPT container with CMake, Ninja, SDL2,
  FreeType, Fontconfig, SQLite, OpenSSL, and Xvfb; the default thumtoo build
  additionally uses libvips and libarchive. Nix is not required for either
  native build.
- Recorded the tested install commands, APT sandbox/cache workaround, build
  and test commands, and headless GUI smoke test in `docs/ENVIRONMENT.md`.
- Both the lean and full thumtoo native Debug builds passed CTest (1/1 each)
  and started under Xvfb with Mesa llvmpipe, the tour example opened, and
  53/53 toolbar icons loaded. No application code changes.

## Status (2026-11-04) — README and website refresh

- Rewrote `README.md` around the present document, hypertext, reader,
  search, workspace, platform and revision features; corrected the old
  local-only description, quick-start and dependencies, and added a clear
  caveat about TLS peer certificate verification.
- The separate `xanatoo.github.io` source tree now presents passage
  addresses, current formats and workflow features in its existing
  editorial style, with its own git bundle and no source-history fork.
- Documentation-only change; no application behaviour changed.

## Status (2026-11-03) — TeX math

- Own renderer (`docs/MATH.md`): `math_parse.cpp` (TeX subset →
  `MathNode`), `math_layout.cpp` (TeXbook App. G on the OpenType MATH
  constants / variants / assemblies), `math_font.cpp` (FreeType `MathFont`,
  `draw_math`), `InlineKind::Math` spans (`src` = TeX, `display`), layout as
  an inline atom with depth (`PositionedMath`), pagination, Markdown `$…$`
  `$$…$$`, Org `\(…\)` / `\[…\]`, S-expression `(math …)`, HTML (`<math>`
  annotations, Wikipedia `mwe-math-element`, KaTeX, MathJax scripts),
  clipboard `$…$`, `examples/math.md`, About entry. Unit test `test_math`.
- Checked under Xvfb: examples/math.md and `wikipedia:Quadratic_formula`.
- Done (2026-11-14): Latin Modern Math 1.959 (GUST Font License) ships in
  `data/fonts/`; installed by every build, bundled into the Android APK,
  R36S, Windows and WebAssembly packages (checked: APK assets, win64 share,
  wasm preload; desktop logs `math font: …/share/xanatoo/fonts/…`).
- Open: MathKernInfo
  for script corners (integral limits), `\middle`, `\cancel`, wide display
  formulas (overflow instead of scale / scroll), selection rectangles and
  caret height around tall formulas, editing a formula in place (the span is
  one caret position), optional MicroTeX backend on desktop.

## Status (2026-11-03) — lightbox zoom

- Lightbox (`app_collection.cpp`): caption shows `W×H · zoom%`; wheel zooms
  around the pointer, `+` / `-` zoom, `0` fit, `1` 100%, drag pans
  (`Lightbox::scale` 0 = fit, `pan_x/y`; reset on stepping). Wheel no longer
  steps (arrows / edge clicks do). Built and unit tests pass; not yet checked
  under Xvfb.

## Status (2026-11-03) — search bar and `search:` addresses

- `search.cpp` / `search.hpp`: 15 engines (Wikipedia en / de, Hacker News,
  arXiv, Internet Archive, Standard Ebooks, Gutenberg, Reddit, Lemmy,
  Bluesky, Mastodon hashtag, Flickr tags, Marginalia, Wiby, DuckDuckGo),
  `kind` page / feed / JSON mapper; user engines in `search.sexp`, the
  `search:<engine>:<query>` address, Ctrl+L keywords (`w xanadu`).
  `app_search.cpp` + the `##toolbar_search` row in `ui.cpp`: hidden by
  default, Ctrl+Alt+K / View → Search Bar, engine button + dropdown, Esc
  closes; engine saved as `search_engine` in view.conf. Design and the
  engine check: `docs/SEARCH.md`. Unit test `test_search`.
- Checked under Xvfb: bar, dropdown, Enter, `ax electron spin` in the
  location bar (feed cards), Wikipedia / DuckDuckGo / Standard Ebooks /
  Gutenberg / Wiby results.
- JSON engines (`search_results.cpp`, pure `search_results_markdown` + unit
  test on canned answers): Wikipedia, HN, Internet Archive, Gutendex, Lemmy,
  Bluesky → result documents with native links (`wikipedia:`, `hn:item?id=`,
  `lemmy:host/post/N`). Checked under Xvfb, and a click on
  "Xanadu (film)" opens `wikipedia:Xanadu_(film)`. Parser findings: link
  text is literal (no escapes / emphasis), `\<` is not unescaped.
- Open: paging ("more results"), Mastodon accounts / hashtags, engine icons
  (letter badges), toolbar button, suggestions, "search this site".

## Status (2026-11-03) — Directory (mini Yahoo!)

- `examples/directory.md` + `examples/directory/*.md` (social, sci-fi, tech,
  science, culture, games, news, media, reference): ~265 links, mostly feeds.
  In Help → Examples and the Services menu. Every external URL was fetched
  with curl when the list was written (feeds returned entries); dead ones
  were left out, not guessed. Feed URLs `is_feed_url` cannot recognise carry
  a `feed:` prefix.
- Findings: Twitter / X (later: `twitter:` service, 2026-12-03), Instagram and TikTok have no usable public feeds
  (Nitter gone, login walls, JS-only). Open per-user / per-tag RSS: Mastodon,
  Bluesky (`/profile/h/rss`), Tumblr, Pixelfed, Flickr, Pinterest, YouTube
  (`channel_id`), Medium, Substack, DeviantArt, Stack Exchange, GitHub.
  Telegram: `t.me/s/<channel>` as a web page. Reddit rate-limits (429) on
  bursts. `[**bold**](url)` renders literal asterisks in link text (parser
  gap, not fixed). YouTube watch links open as web pages in-app.
- Next (step 2): interactive search. Candidate APIs, all keyless: Wikipedia
  (`/w/api.php?action=opensearch`), Internet Archive
  (`advancedsearch.php?output=json`), arXiv (`export.arxiv.org/api/query`,
  Atom), Bluesky (`public.api.bsky.app/xrpc/app.bsky.feed.searchPosts`),
  Mastodon (`/api/v2/search`, `/api/v1/timelines/tag/<t>`), Lemmy
  (`/api/v3/search`), HN (Algolia), Reddit (`/search.json`), Gutenberg
  (Gutendex), Standard Ebooks (`?query=`, already works). Needs a search
  prompt kind (`PromptKind`) + `search:` result pages.

## Status (2026-11-03) — session restore

- `app_session.cpp`: `state_dir()/session.conf` holds each centre view's
  address (absolute for local files), scroll, reader / paged override and
  Back / Forward trail, the tabs in order, `App::visited` (History panel),
  split + ratio, focus, dock widths and every panel (open, dock, geometry).
  Window size is left to the window manager.
- `autosave_session` (per frame, checked once a second) rewrites the file
  whenever its text changed, so every opened page / tab / scroll lands in it
  within a second. It waits while page loads or a restored scroll are still
  pending, so a half-restored state never overwrites the saved one.
- `restore_session` (app_init) runs unless a document is named on the command
  line or `--new-session` is given; scroll waits for the page
  (`apply_pending_scroll`). `--no-save` writes nothing.
- Open: floating document windows are not restored; unsaved-draft tabs
  without a path are not listed.

## Status (2026-11-03) — paged reading (ebook style pages)

- F8 / View → Paged Reading (`Pane::paged`, default `ViewSettings::paged`,
  `page_columns` 0 = fit / 1–3): the view shows spreads of pages instead of
  scrolling. `paginate` (`paginate.hpp`) cuts the one-column layout into
  pages at line boundaries and stacks them as spreads of a plain
  `LayoutResult`, so hit-testing / carets / selection / overlays are
  untouched; `scroll_y` is a multiple of the spread height. Design and
  open points: `docs/PAGED.md`.
- Bar below the page (`app_pages.cpp`): `Pages 7–8 of 78`, seek slider,
  `Loc 42 of 539 · 10%` (locations = glyphs / 128, font independent), ‹ ›.
  Turn: PgDn / PgUp, wheel, click on the page edges (arrow on hover), swipe,
  ← / → in browse mode; caret moves, outline / search / link jumps turn to
  the page of their target. Zoom / resize / column change keep the reading
  position (view anchor).
- Checked under Xvfb (1024×768 book of 12 chapters): two columns, turn by
  key / edge / wheel / slider, zoom to one column, F8 back to scrolling at
  the same spot, Ctrl+End / Ctrl+Home. Unit test `test_paginate`.
- Open: whole page re-laid out per change (no virtualization while paged);
  no chapter ticks on the slider; no page sheet / margin background; pop-out
  / tear-off copy `scroll_y` between paged and scrolling views; the footnote
  strip overlays the page foot; touch swipe not tried on a device.

## Status (2026-11-03) — page margins, article gaps (style sheets)

- `(page (margin-background …) (margin-image "f.png") (image "p.png"))`:
  the paper is the text column's sheet (`LayoutResult::page_x/page_w`), the
  margin colour / tiled pattern shows around it and behind margin boxes.
  `Renderer::draw_backdrop` paints it (pane raster, help window); without a
  margin the old full-pane paper fill.
- `(role article (space-before …) (space-after …))` → `page_gaps`: bands where
  the margin shows between articles (leading / trailing gap extends to the
  page edge). Default spacing 0, so nothing changes without a sheet.
  `styles/desk.xss` shows it; unit tests in `test_layout_article_gaps`.
- Open: web pages only get gaps where `<article>` becomes an Article node
  (not checked on real pages); floating windows / footnote strip still fill
  plain paper; no sheet border / shadow yet.

## Status (2026-11-03) — top / bottom docks, tabs ↔ windows

- `Dock::Top` / `Dock::Bottom`: bands between the side columns (windows
  side by side, height `App::dock_w[2|3]`, resize at the edge facing the
  panes); drop zones at the top / bottom edge (the middle of the top edge
  still maximizes unless a top band exists); `place_centre_rows` leaves the
  bands out of the panes.
- Maximize / restore box on every window frame (left of ×); title buttons
  moved one box left.
- Tabs: drag to reorder (ImGui Reorderable, ids = buffer ids); drag a tab
  down out of the strip → window (docks at a zone, preview while
  dragging); drag a document window onto the strip → tab again.
- Checked under Xvfb (dock bottom, maximize / restore, reorder, tear off,
  window → tab). Open: dropping a window on the strip appends the tab
  (no insertion point); the strip highlight is hidden under ImGui; only
  Document windows turn into tabs (panels stay panels).

## Status (2026-11-03) — side boxes in the margin, feature tour

- Asides no longer float inside the column by default: the style roles
  `aside` and new `sidebar` have `placement margin` (`(side …)` and
  `(placement margin|float|flow)` replace the one-commit-old `(float …)`).
  A margin box sits beside its flow position, does not move the text and
  stacks with the other boxes on its side. `setup_margins` takes width
  from the text column when the margin is too narrow (column ≥ 28 em, box
  ≥ 8 em), else the box goes into the flow at full width. `float` stays as
  the HTML compatibility placement.
- Web page chrome: navigation / sidebar Chrome (`margin_chrome`: not with
  tables, code, columns or collections inside) is not margin text but a
  separate dockable, resizable "Page" panel (View → Page Navigation,
  Ctrl+Alt+P; `app_page.cpp`, `WindowRole::Page`, docked left by default,
  like frames): link rows grouped by region, Enter / click follows the
  link. While it is open the panes leave those regions out; headers,
  footers, forms stay in the flow. (An earlier margin `sidebar` role was
  dropped for this.)
- Distinct look: `FontRole::Small` … `SmallCode` (body faces at 0.85 ×,
  `(font small)` …), the box role's colour for the text inside
  (`ctx_role_`), fill + frame for asides; Night and High contrast sheets
  set both roles.
- Includes of a container (`:::include #section-id`) show its first text
  block (`transclude_text_node`), was "[missing transclusion]".
- Examples: `examples/tour.md` is the one long feature tour (sections,
  inline markup and images, lists / tasks, deflist, note, code, tables,
  side boxes, stretchtext, columns, figure, collections, include, thread,
  footnotes, citations); boxes / sectioning / footnotes / collection /
  thread-rfc are merged into it (Help → Examples, welcome.md).
  `test_tour_example` keeps it showing every block kind.
- Checked under Xvfb: tour at 1280 px (right and left margin asides,
  include, collections, thread, footnote overlay), a local page with
  `<nav>` + `<aside>` (aside in the right margin; nav in the Page panel).
- Footnotes are set in the small face (`footnote` role: `(font small)`,
  muted colour; the key in the margin column too), so notes and the
  overlay strip read as secondary text.
- Every page under `examples/` is installed (the whole directory) and is
  listed in Help → Examples (`include/xanatoo/examples.hpp`, used by
  `ui.cpp`); `test_examples_in_menu` fails when a page is missing there
  or a menu entry has no file. Biblio entries must stay on one line.
- Open:
  - Page panel: hides the regions in every pane (not only the focused
    one); only link and text rows, no nested folding; no hover preview.
  - Margin boxes inside a skipped (off-screen) section are not laid out,
    so a tall box from above the viewport can be missing and stacking
    may differ from the full layout.
  - List bullets inside margin boxes keep the body size.

## Status (2026-11-03) — inline images and asides (layout, HTML 3.0 flavour)

- Inline images: `InlineKind::Image` span (`text` = U+FFFC, one caret
  position; `src` / `alt` / `width` / `height`, `href` = optional link),
  made by `inline_image()`. Layout treats it as an atom on the baseline
  (taller images lower their line), `PositionedImage::in_text` (no resize
  handle). Click: its link, else the viewer (which now steps through inline
  images too). Typing next to one makes a text span.
- Markdown `![alt](src){width=W height=H}` inside text, `[![alt](src)](href)`
  linked; a line holding only an image is still a block Image. sexp
  `(img "src" :alt … :width … :href …)` inside text; org writes `[[src]]`,
  gemtext `[alt]`. HTML: icons (declared edge ≤ 48) and images in list
  items / cells / quotes are inline spans now (was `[image: alt]` links);
  percent `width` / `height` are ignored.
- Asides: `NodeKind::Aside` (container of blocks; `src` = side hint).
  `:::aside [side=left]` / pandoc `::: aside`, sexp `(aside :side … (p …))`
  (a text-only `(aside "…")` stays a Note). HTML `<aside>` inside `<main>` /
  the lone article is an Aside (`HtmlOptions::asides`), outside it or with
  chrome classes still Chrome.
- Style role `aside`: `width` (16em), `float` (right / left / none),
  `indent` = padding, `background` / `border` (new `role_frames`). Floats
  only while the box is ≤ 45 % of the column and ≥ 10 em of text stay
  beside it, else it sits in the flow at full width.
- Floats in layout: `LayoutEngine::floats_` per layout() call;
  `layout_paragraph` places every line in the band the floats leave free
  (`float_band`), blocks with a box of their own (tables, code, images,
  figures, columns, threads, rules, transclusions) start below
  (`clear_floats`). Asides are never skipped by virtualization.
- Fixed on the way: a space that overflowed a line started the next one.
- Merges of column / cell layouts go through `append_result` (cells now
  keep message bars / cards and nested column gaps too).
- Checked under Xvfb with `examples/boxes.md` (now part of `tour.md`): right and left floats, wrap
  beside and below, fallback at a narrow width, images in table cells,
  click → viewer (1 / 3).
- Open / next (HTML 3.0 as the yardstick, not a clone):
  - `align=left|right` on `<img>` / `<figure>` / `<table>` (and Wikipedia's
    `infobox` tables) as floats; `<br clear=…>` / a `clear` for blocks.
  - `align=top|middle` for inline images (only baseline now).
  - List markers and quote / note bars beside a *left* float stay at x;
    header bands and message cards run under floats.
  - A failed inline image shows an empty box, not its alt text.
  - Copying text copies U+FFFC for an image (plain_text keeps it so char
    offsets hold); a paragraph of only an inline image saves as a block
    image line.
  - Floats inside a skipped (off-screen) section are not registered, so the
    first lines after it may wrap differently from the hint.

## Status (2026-11-03) — reader mode for web pages

- HTML pages keep their chrome (nav / aside / footer / form / dialog,
  landmark roles, navbox / share / cookie classes, what lies around `<main>`)
  as `NodeKind::Chrome` nodes instead of dropping it; whole pages are the
  default now. Hidden / screen-reader-only text, `alt=""` images and
  tracking pixels are still dropped; EPUB chapters still drop the chrome.
- Reader mode is per-view state (`Pane::reader`, default
  `ViewSettings::reader_mode` = `reader_mode` in view.conf, Preferences):
  F9, View → Reader Mode, toolbar book button. Layout hides the Chrome
  nodes and puts "Reader mode: N parts of the page hidden (…) · Show all"
  at the top; the outline follows. Not part of the address
  (docs/PASSAGES.md "Reader mode"). Jumps and find hits into hidden chrome
  leave reader mode.
- Checked under Xvfb on a local page: full page, F9, Show all, tooltip.
- Open: per-region markers ("▸ navigation") to open one region; default
  per host; Wikipedia native view could default to reader mode.

## Status (2026-11-03) — passages: text selectors, bookmarks of a passage (slice 3)

- `text:` selectors resolve (`resolve_text`, web text-fragment grammar,
  whitespace / ASCII case folded) and are made by `text_selector` (short
  range whole, long range first + last four words, context until unique;
  empty selection = a point `prefix-,,-suffix`). `#:~:text=` is an alias.
- `Pane::marks` is a list of ranges drawn like the selection: `#text:` marks
  the range, `#id:` the node's text. A `//text:` pipe cuts to the smallest
  block holding the range (clipping it is slice 4).
- `Bookmark` record (address, title, quote, date); the `bookmarks` file keeps
  one address per line with tab-separated `title=` / `quote=` / `at=`, so
  old files still load. Ctrl+Shift+B bookmarks the selection, else the page
  (menu label said Ctrl+Alt+B before); Bookmarks → Bookmark Reading Position
  stores a point at the caret. Panel and menu show title + quote.
- Checked under Xvfb: selection and reading-position bookmarks land in the
  file with title and quote, the panel lists them, reopening a selection
  bookmark marks exactly that range.
- Bookmarks inside the page shown are marked: green wash (`bookmark` page
  colour of the style) over ranges, a ribbon at reading positions; found
  again after edits once typing pauses (400 ms, hidden meanwhile). View →
  Bookmarks in the page / Preferences (`bookmark_marks` in view.conf). The
  star is lit for bookmarked passages too, its tooltip counts them.
- Margin ribbon per bookmark (left of the drag grip): tooltip with title +
  quote, click selects the passage, right-click menu (Select Passage, Go to
  Bookmark, Show Only This, Copy Address, Remove, Show Bookmarks…).
  Scrollbar ticks per bookmark, estimated off the materialised band.
  Checked under Xvfb, including ticks on a 120-paragraph page.
- Open: the ribbon needs a margin; with a narrow `margin_pct` it lands
  on the grip. "Moved" resolution (nearest of several matches); bookmarks
  panel grouped by document; Open as cut.
- Next: slice 4, clipped text cuts, "Show only this", Copy address.

## Status (2026-10-31) — passages: cuts, marks, addresses (slices 1 + 2)

- Design and the remaining slices in `docs/PASSAGES.md`. Bookmark, selection,
  transclusion and image crop share one address: `//selector` cuts (the
  passage as a document of its own), `#selector` points (whole document,
  passage marked).
- `locator.hpp` (`parse_locator`, `format_locator`, `locator_up`,
  `resolve_node`, `node_selector`), unit-tested. `text:` / `rect:` / `at:`
  parse; `id:` and `path:` resolve here (`text:` in slice 3), the others
  report "Passage not found".
- `app_passage.cpp`: selectors are view state on `Pane`, only the base gets
  opened or fetched. `navigate_pane` splits the address, same page = no load.
  Location bar, history, bookmarks, Copy URL use `pane_address`. Up steps
  `a//id:b` → `a#b` → `a`, holding the text on its spot. Section Focus moved
  from `App` to `Pane` and is a cut now, so it shows in the location bar.
- `#` marks whole nodes in the page style's `mark` colour; a click dismisses
  it. Remote `#fragment`s are marked as well. Cuts of non-section blocks work
  in layout. `xanatoo 'a.md//id:b'` works on the command line.
- Checked under Xvfb with a local file: cuts, chains, `#`, Up, Back, Section
  Focus, bookmarking a cut, lost selectors. Not checked: remote pages, split
  browsing, a passage across Reload.
- Open: a link opened in a new tab shows the whole document (pipes dropped);
  a cut still shows the headers of parent sections; the caret can leave a cut
  with the keyboard (as in Section Focus); Forward/Up from a hover preview's
  cached page refetches when the URL had a fragment.

## Status (2026-10-31) — view anchors (zoom keeps the text in place)

- `ViewAnchor` (document position + spot in the pane), `view_anchor_at`,
  `keep_views`; `layout_panes` scrolls a held anchor back to its spot,
  relaying out while that leaves the materialised band. Pinch holds the
  text between the fingers from the first to the last step; zoom keys, view
  settings, style change, collection view, arriving images and pane width
  changes hold each view's top line.
- `zoom_by` scales the height hints instead of dropping them (no full layout
  per pinch step on a whole book); `ensure_virtual_layout` holds the view
  while the estimates become measured heights on scrolling.
- Checked under Xvfb with an injected pinch on a 3000-section document
  (LD_PRELOAD shim for fake touches), not yet on a real touchscreen. The
  anchor is one character, so a rewrap can still shift the lines around it
  by one line per zoom step. Folding does not use the anchor yet.

## Status (2026-10-31) — built-in EPUB reader

- `src/epub_native.cpp` (`epub_to_markdown`): zip + OPF spine → chapters
  through `parse_html_page` → cached Markdown. `import_via_pandoc` uses it
  for `.epub` only when pandoc is missing, so Android reads books; desktop
  stays on pandoc. Other formats still need pandoc.
- Open: run it on a device; footnotes are plain jumps (no `[^n]`), ids are
  not made unique across chapters, Zip64 is not read. A truncated download
  stays in `cache_dir()/downloads` (seen with one Standard Ebooks file).

## Status (2026-10-29) — startup report (gamepkgstd LOGGING.md)

- `print_startup_report` (`app_report.cpp`) runs first in `app_init`:
  `topic: details` lines on stderr with runtime vs built-against library
  versions and the mapped `.so` (from `/proc/self/maps`), video, renderer,
  GL vendor / renderer / version, controllers with the mapping SDL applies
  and where its bindings come from, directories. Font / icon / style /
  gamepad lines moved to stderr in the same format; stdout is line
  buffered so a piped log keeps its order.
- First R36S report: Mali-G31, OpenGL ES 3.2 (`libmali-bifrost-g31-rxp0-gbm`),
  KMSDRM 640x480 @ 61 Hz; with the preloaded SDL 2.30.10 the pad's GUID
  gains a CRC, but SDL still applies PortMaster's SDL_GAMECONTROLLERCONFIG
  bindings (same layout as on 2.0.10).
- `nix build .#xanatoo-android` builds (new code: `SDL_GetAndroidSDKVersion`,
  `ro.product.model`); the report has not been looked at in logcat yet.

## Status (2026-10-29) — R36S: ImGui via runtime SDL_RenderGeometryRaw

- Scrolling on the R36S was much smoother with the chrome hidden: built
  against eoan's SDL 2.0.10 headers, the ImGui backend drew every triangle
  with its own SDL_RenderCopy / FillRect (+ colour-mod changes), thousands
  of GLES draw calls per frame for menu bar + toolbars.
- The backend now looks up `SDL_RenderGeometryRaw` in the SDL loaded at
  runtime (2.0.18+, ArkOS ships its own build) and only falls back to the
  per-triangle path without it; it logs `imgui: SDL x.y.z at runtime, …`.
- The device (ArkOS on the R36S) has SDL 2.0.10, so the fallback runs.
  Made cheap: no anti-aliasing / rounding while it is active
  (`ImGui_ImplSDLRenderer2_UsesTriangleFallback`), a quad's two triangles
  in one call, colour mods only on change, and the whole UI drawn into a
  target texture only when the draw data hash changes, blended in with one
  copy otherwise. Desktop measurement at 640x480 (fallback forced with
  `-DIMGUI_SDL_RENDERER_LEGACY=1 -DIMGUI_SDL_RENDERER_FORCE_FALLBACK`):
  ~2420 SDL draw calls per frame before, 320 per UI redraw now, 1 copy
  while only the page scrolls. Not yet measured on the device.
- On the device (help.md, left stick held via evdev injection): previous
  fallback ~20 FPS idle and scrolling; cached chrome 61 FPS (vsync);
  ArkOS' SDL 2.30.10 61 FPS too.
- `Xanatoo.sh` preloads the newest `libSDL2-2.0.so.0.*` in the multiarch
  dir when it is newer than the default link (ArkOS: 2.30.10 over eoan's
  2.0.10), so the R36S gets real RenderGeometry (rounding, AA, arrows).
  The cached fallback stays for firmwares without a newer SDL.
- Open: non-rectangular triangles (menu arrows, check marks) still draw as
  their bounding boxes on the fallback.
- Open: stick scrolling is per frame (18 px), so it slows with the frame
  rate; scale by frame time.
- Open: `pm_finish` / `pm_platform_helper` are missing in this device's
  PortMaster, so gptokeyb outlives a quit started outside gptokeyb.
- Later: SDL3 (desktop already runs on it via sdl2-compat; R36S would have
  to bundle libSDL3 for KMSDRM / Mali; Android 5 = API 21 is SDL3's floor).

## Status (2026-10-29) — browse-mode chrome, content only

- Browse mode hides the edit toolbar row, the Format / Insert menus and
  the editing entries of the context menu; Find, Split, Outline and View
  tools (now also holding line spacing / text width / style sheet) sit on
  the browse row, so it stays one row no wider than before.
- Content only (`App::chrome_hidden`, `UiCommand::ToggleChrome`, F11,
  gamepad X — which used to toggle the outline): no menu bar, toolbars,
  tabs; the status line (`status_bar_h` 0) returns while a prompt or
  notice is up. Right-click menu / View menu leave it.
- Open: touch-only Android has no F11 / X — needs a gesture (e.g. tap on
  the top edge) to bring the chrome back; maybe remember the switch in
  view.conf.

## Status (2026-10-29) — versioning (gamepkgstd VERSIONING.md)

- `VERSION` (`0.1.0-dev`) is the only place the version is written
  (VER-1); `flake.nix` derives `0.1.0-dev.<revCount>+g<shortRev>` (VER-5)
  and passes it as `-DPROJECT_VERSION_FULL` to the native and R36S builds
  and as `versionName` / `XANATOO_VERSION` to Android; CMake falls back to
  the bare `VERSION` contents (VER-6). `xanatoo --version` prints it,
  `--help` goes to stdout with exit 0 (OPT-2); `checks.version` /
  `checks.help` verify both (FLAKE-11).
- gamepkgstd audit (2026-10-29), fixed: one directory module
  (`paths.hpp`: config / state / user data / cache, XDG only when
  absolute, `--*-dir` options, `--portable` / `portable.txt`, `--no-save`,
  `--show-paths`); state (revisions, sidestore, bookmarks, minibuffer
  history) moved from the config dir to `XDG_STATE_HOME`, user style
  sheets to `XDG_DATA_HOME` (existing files moved by hand, no migration
  code); installed data via `--data-dir` / `<exe>/../share/xanatoo` /
  install prefix, never the cwd (the build tree mirrors that layout;
  `XANATOO_DATA_DIR` / `XANATOO_ICON_DIR` are gone); atomic writes
  (`write_file_atomic`); options per OPTIONS.md (`-f` fullscreen,
  `--windowed`, `--geometry`, `--`; `--font` has no short form); man page
  `docs/xanatoo.1`; User-Agents carry the version (`user_agent()`); REUSE
  (`REUSE.toml`, `LICENSES/`, `checks.reuse`); flake `checks` = packages +
  apps + version / help / man / reuse / layout / integration, `doCheck`,
  wrapped default package, `imagedeps-android` naming; metainfo has no
  unreleased `<release>`; GitHub CI runs `nix flake check`; PortMaster
  launcher keeps config / state / data / cache apart under `conf/`.
- Deliberate deviations (README "Packaging standard"): Android
  `versionCode` stays `self.lastModified` (VER-7); man page section 1.
- Open: `nix flake check` builds the Android APK
  and R36S cross packages — heavy for GitHub runners (disk / time), may
  need a split CI job; the R36S build now passes again (it had broken:
  no SQLite in the sysroot, thumtoo needs libvips, code is C++20 but the
  build forced C++17): eoan SQLite debs + `libs/libsqlite3.so.0` in the
  port, `XANATOO_THUMTOO=OFF`, `-DCMAKE_CXX_STANDARD=20` against
  libstdc++ 9 (language features only, see gamepkgstd `R36S.md`); works
  on the device, as does Android with the new paths; both may want UI
  polish for small screens.

## Status (2026-10-29) — about: page

- Help → About xanatoo opens `about:` (`app_about.cpp`, read-only,
  regenerated on Reload): version, every service (also the always-built
  ones, with an example link while enabled, the CMake switch while not),
  document formats (pandoc found on PATH + its extensions), images
  (thumtoo version, libvips version + loader suffixes, MuPDF / DjVuLibre,
  remote images), platform (SDL / video driver / renderer, FreeType,
  FontConfig, SQLite, ImGui, TLS backend, cache / settings dirs).
- Open: services as a registry (one table instead of the per-service
  code in `is_in_app_remote_url` / dispatch) would let this page and
  later plugins list them from data.

## Status (2026-10-29) — Nostr links / media, remote images, thumtoo on Android

- Nostr: author names link to `nostr:npub1…` (author feed: profile +
  recent notes), dates to `nostr:note1…`; note text linkifies URLs,
  NIP-27 refs and NIP-08 `#[n]`, labels media from NIP-92 `imeta`.
- Remote images (`app_images.cpp`): `ImageCache` queues http(s) URLs,
  workers download into `cache_dir()/images/` + 512px thumbnail, pruned
  at startup. stb_image only (no WebP / AVIF). Not yet used by web pages.
- Plan: replace the stb path with vendored thumtoo
  (`~/projects/thumtoo/thumtoo.git`, git subtree in `external/thumtoo`
  like galapix / biltoo) behind the same `ImageCache` seam, and adopt its
  Location model (`//` pipes, e.g. `book.epub//markdown` for pandoc).
- Android probe (aarch64, API 21, NDK 27): nixpkgs cross set
  (`crossSystem.useAndroidPrebuilt`) + `makeStaticLibraries` stdenv (not
  `pkgsStatic`: that is musl). Builds statically: zlib, libffi, pcre2,
  GNU libiconv (bionic has none before API 28), expat, libjpeg-turbo,
  libpng, libwebp (library only), glib 2.88 (meson, proxy-libintl in
  `subprojects/`, no libmount / selinux / xattr), libvips 8.18 (JPEG / PNG
  / WebP / GIF only, `prefer_static`), libarchive 3.8 (zlib + iconv,
  `-I contrib/android/include`), SQLite amalgamation, **libthumtoo**
  (no MuPDF / DjVu / curl / tesseract / dbus / unarr); `thumtoo-prepare`
  links (13 MB unstripped). ~20 MB of `.a` files.
  nixpkgs' own glib / libarchive / sqlite / libjxl / libwebp derivations
  fail (attr, elfutils, bash, tools) — minimal derivations needed.
- thumtoo `3cb19f1`: ladder levels are JPEG (WebP with alpha) instead of
  JXL, so libvips without libjxl suffices; the Android probe rebuilds.
- thumtoo `f29ec55`: tiles of images with alpha are WebP (`CodecId::Webp`),
  `get_pixels_from_tiles` keeps alpha. Vendored as subtree `external/thumtoo`.
- Device run (Kindle Fire KFAUWI, armeabi-v7a only, API 22): static
  `thumtoo-prepare` (armv7a probe; libjpeg-turbo needs `ENABLE_SHARED=0`
  and `-DHWCAP_ARM_NEON=4096`) sizes, ladders and tiles files and CBZ
  members into SQLite.
- Desktop integration (`XANATOO_THUMTOO`, `images_thumtoo.cpp`): libvips
  decode (WebP / TIFF / … inline), async thumbnails from coarse tiles in
  the shared `$XDG_CACHE_HOME/thumtoo` cache; warm start shows them at once.
- Android: `nix/android-imagelibs.nix` (C libs per ABI → one
  `libimagedeps.a`; x86_64 needs the cc-wrapper's `-mtls-dialect=gnu2`
  removed) + `mk/android/thumtoo/Android.mk` (thumtoo's C++ under
  ndk-build, xanatoo's sqlite3); APK 34 MB (libmain.so 13 MB armv7).
  Kindle Fire: welcome / collection images through libvips, thumbnails
  from tiles. Found and fixed upstream (thumtoo `fe678e4`): concurrent
  probes got each other's row ids (`last_insert_rowid` on the shared
  connection) → one image's tiles under another file.
- Open: R36S (eoan sysroot, `std::span` shim for GCC 9); remote images
  could go to thumtoo directly (it has a curl fetcher) instead of
  `cache_dir()/images/`.

## Status (2026-10-29) — desktop integration (gamepkgstd INTEGRATION.md)

- App ID `xanatoo` everywhere: `data/xanatoo.desktop` (opens files: `%F`,
  Markdown / Org / Gemini MIME types), `data/xanatoo.metainfo.xml`,
  hicolor icons 16–256 + scalable, installed by CMake. One icon source
  `data/icons/xanatoo.svg` (was `mk/android/app/ic_launcher.svg`);
  `tools/make_icons.py` regenerates the committed hicolor and Android
  mipmap PNGs. `main()` sets the WM class / app ID hints by name (SDL2 has
  no macros for them; sdl2-compat reads `SDL_APP_ID`) and the 64×64 window
  icon. Flake `checks.layout` / `checks.integration` (desktop-file-validate,
  appstreamcli). PortMaster gets `xanatoo/cover.png` and `screenshot.png`.
- Android `package` is now `org.grumbel.xanatoo` (was
  `io.github.grumbel.xanatoo`: no hosting provider in IDs); it installs
  as a new app beside the old one, which keeps its data.
- Open: no adaptive icon (INT-14); PortMaster launcher `Xanatoo.sh` vs display name
  `xanatoo` (INT-15); no `--version` / `version` check; no Windows build.

## Status (2026-10-29) — middle-click opens links in a new tab

- Middle-click on a link (`open_link_in_tab`, `app_nav.cpp`) adds a tab
  right after the pane's current one and keeps the view, like a browser
  background tab. Local docs load at once (an open buffer is reused);
  remote pages get a "Loading …" stand-in buffer filled by a
  `FetchPurpose::Tab` job (`FetchJob::buf`, `finish_tab`; an error page
  on failure, nothing if the tab was closed or navigated meanwhile).
  Anchors into the page itself just jump; external links open outside.
  Off links middle-click still pastes. `resolve_link` / `LinkTarget`
  moved from `app_split.cpp` to `app_nav.cpp` (shared).
- Open: several middle-clicks stack each new tab right after the current
  one (reverse order); a `file#frag` fragment is not applied in the new
  tab; no loading indicator on a pane that shows a stand-in tab.

## Status (2026-10-29) — split history

- Split browsing Back / Forward walk one shared trail (`SplitHistory`):
  each level is a left page plus the pages opened from it on the right.
  Back steps through those, then slides back a level (left page moves
  right, `move_page` keeps its buffer); Forward retraces. A new click
  drops the Forward part. Entries keep caret / scroll (restored once a
  remote page lands) and the link that opened them (trail mark restored).
  Status "n/m" counts trail stops. Applies whichever centre pane has
  focus; windows keep `Pane::nav`.
- Reset when split browsing ends; per-pane `Pane::nav` is still kept up to
  date, so the single pane's Back works afterwards.
- Open: tab switches are still not navigation (not recorded in the trail).

## Status (2026-10-29) — split trail mark

- Split view marks the left-pane link whose target the right pane shows
  (`App::split_trail`, `SplitTrail`): orange wash + underline and a ▸ at
  the pane edge. Set by left clicks and by right clicks (the page moves
  left with its clicked link); dropped once either pane shows another
  page (`check_trail` in `update_split_preview`; remote targets are taken
  once the fetch lands). Hidden while a hover preview shows.
- Its target is marked on the right too (`SplitTrail::target`, the caret
  node of an anchor / `file#frag` jump): same wash, ◂ at the pane edge.
  Remote `#fragment` targets are not marked (no jump there yet); the
  passage mark of `docs/PASSAGES.md` does that now.
- Open: a failed remote fetch leaves the mark on the old right page.

## Status (2026-10-29) — scrollbar chapter marks per view

- Marks blinked: they came from `App::outline` (built from the focused
  pane, refreshed only while the Outline panel is open), so other views
  and freshly loaded pages showed node ids of a different document.
  `section_marks` (`app_frame.cpp`) now walks each pane's own document:
  layout box Y where a box exists, height-hint estimates only inside a
  stub box, nothing for blocks the layout left out (section focus).
  The preamble row no longer gets a mark.

## Status (2026-10-29) — pandoc raw HTML residue

- EPUB imports showed `<hgroup>` / `<footer>` / `<svg>` tag lines
  (Standard Ebooks, Gutenberg). Pandoc's EPUB reader keeps them as raw
  HTML and the gfm writer prints them despite `-raw_html`. Every pandoc
  import now runs `-L strip-raw-html.lua` (`kStripRawHtmlLua`), `kFormat`
  bumped to re-import caches. Pandoc quirks are collected in
  `docs/PANDOC.md`. Open: escaped HTML in the front-matter description;
  check whether `sanitize_epub_markdown` is still needed; report the two
  pandoc issues upstream.

## Status (2026-10-29) — document windows are full views

- `Pane` is the one document view: `App::panes[kMaxViews]`, slots 0 / 1
  centre, the rest owned by document windows (`FloatWindow::view`; the
  window's own buf / sel / layout / needs_layout are gone). Each view has
  its own rect (`Pane::y` / `h` next to `x` / `w`), so virtualized layout,
  raster cache, caret, editing, selection drag, links (navigate inside
  the window), hover, footnote overlay, scrollbar and load indicator all
  work in windows, docked or maximized.
- `app.focus` can be a window view; `centre_focus` is what tabs, "Move
  Window to Tab" and closing a window fall back to. Tab (outside lists /
  tables) cycles live views. Split preview, diff and the shared-doc
  caret mirror stay centre-only.
- Pages opened inside a window still join the tab strip (tabs = buffer
  list). Open: per-slot tab strips, `ViewId` relations (BRAINSTORM §11);
  per-view history done (below).
- Ctrl+Shift+P toggles: pop out, or (caret in a window) back to a tab
  (Ctrl+Shift+I stays Insert Image).

## Status (2026-10-29) — per-view Back / Forward

- `Pane::nav` (`NavHistory`): every view (centre panes, document
  windows) has its own trail; `push_nav_history(app, pi, url)` records,
  `nav_step` / `can_nav_step` walk the focused view. The global list is
  now `App::visited`, a session log for the History panel only.
- New window: trail starts at its page; pop out copies the tab's trail;
  Move Window to Tab pushes the page onto the centre slot's trail; split
  "shift left" pushes the moved page onto the left pane's trail.
- Status line "3/7" counts the focused view's trail.
- Open: tab switches are not navigation (no trail entry); a tab strip per
  centre slot would make the trail and the tab list one thing.

## Status (2026-10-29) — preferences, hover previews off

- Split-view hover previews are now opt-in (`ViewSettings::hover_preview`,
  `hover_preview=` in view.conf, default off): the right pane changing
  without a click confused.
- Edit → Preferences…: ImGui window with checkboxes (hover preview,
  footnote overlay, justify); each issues the existing toggle command.
- ImGui UI font now loads General Punctuation, Arrows and Geometric
  Shapes, so "…", "→", "▸" in menus no longer draw as "?".

## Status (2026-11-15) — Site map button only where there is one

- The URL-bar Site map button shows only when the host is known to have a
  sitemap: background `sitemap_probe` (robots.txt, first 4 KiB of the
  sitemap), cached per host in `cache_dir()/sitemap-probes` (yes 30 days,
  no 7 days). Not yet tested live against many sites; soft-404 pages that
  serve XML other than urlset / sitemapindex read as "no".

## Status (2026-10-29) — site maps

- `sitemap.hpp` / `src/sitemap.cpp`: robots.txt `Sitemap:` lines (else
  /sitemap.xml, /sitemap_index.xml, /wp-sitemap.xml), indexes followed
  (≤ 25 files, ≤ 50k URLs), URL list → path tree; `sitemap:host` page
  with "Recently changed" (by `lastmod`) and one Section per directory.
- Go → Site Map (Ctrl+Alt+M): `WindowRole::Sitemap` panel, docked right
  by default; follows the focused page (reveals and bolds it), ↑↓ ←→
  Enter, click twisty folds, "Page" opens the document form.
- `.xml.gz` sitemaps through the built-in `inflate.hpp` (gzip / zlib /
  raw DEFLATE, no zlib dependency).
- Pages shown this session are recorded (`note_page_seen`, from
  `show_doc_in_pane` + the requested URL of a redirect): the panel labels
  them by title (site suffix "Post | Site" cut when a heading matches),
  marks them with a dot and counts "seen/total" per directory.
- Alt+PgUp / Alt+PgDn (Go menu): previous / next page of the site in
  tree order, panel open or not (starts reading the map on first use).
- Open: seen pages are per session (persist with history?); sitemap
  files are fetched one after another (nytimes.com ~40 s) — parallel
  fetches or a progress count; hover previews count as seen.

## Status (2026-10-29) — one docking model for all windows

- `FloatWindow::dock` (`Dock::None / Left / Right / Max`) for every role
  replaces `SoftDock` (doc windows only, overlay tiling) and
  `outline_docked` / `outline_dock_w` (outline only, reserved column).
- Left / Right docks are real side columns: `layout_panes` leaves out
  `dock_column_w`; windows on one side stack (`dock_seq`, drop position
  picks the slot), the inner edge resizes the shared column
  (`App::dock_w`, panes keep ≥ 320 px). Drag a title to an edge or onto a
  column to dock; drag a docked title > 8 px to tear it off at its free
  geometry; double-click a title → Max ↔ previous placement.
- Dropped: Top / Bottom half-screen tiles of doc windows (panes have no
  vertical extent yet). "Dock Window to Tab" → "Move Window to Tab".
- Design direction (views vs. arrangement vs. documents):
  `docs/BRAINSTORM.md` §11.

## Status (2026-10-28) — drafts instead of "discard?" prompts

- Unsaved edits go to a local revision store
  (`~/.config/xanatoo/revisions.sqlite`, `revstore.hpp`): content-addressed
  objects (SHA-256), immutable revision records with parents, per-document
  heads. Autosave 2 s after an edit and whenever a buffer is left (navigate,
  close, New, Open, Quit, window close); no more "save first, or repeat to
  discard" (kept only for builds without SQLite).
- Reopening a file restores its draft (`*` tab + notice; warns when the
  file changed on disk since). Ctrl+S records a save revision; File →
  Revert to Saved drops the draft; File → Drafts (`drafts:`) lists all,
  untitled ones as `draft:doc:<hex>` (random 256-bit doc keys).
- Roadmap (revision browser, doc ids in files, overlays for remote pages,
  persistent text units, transclusion by revision, signatures, exchange):
  `docs/REVISIONS.md`.

## Status (2026-10-27) — margins in percent, text width in characters

- View → Margins: 2 / 5 / 10 / 15 / 20 / 25 / 30 % of the pane width per
  side (`ViewSettings::margin_pct`, floor `kMinMarginPx`), replacing the
  12…80 px steps that were barely visible on wide windows.
- View → Text width (was Measure): Full / 60 / 72 / 90 / 120 / 160 / 200 /
  300 characters
  (`measure_chars`), measured with the body font's average lowercase
  advance, so it follows zoom and the style sheet (the old 720 / 960 px cap
  shrank to ~45 chars at 150 % zoom). Column = min(pane × (1 − 2p), N ch).
- `UiCommand::ViewMargins` / `ViewMeasure` take the value as arg; old
  `margin_x` / `max_content_width` lines in view.conf migrate to the
  nearest step.

## Status (2026-10-27) — outline title row, Markdown front matter

- Outline: content before the first heading (cover image, byline, web
  page source line) gets a leading row labelled with the page title
  (`doc.meta.title`, else the tab label); it jumps to the very top.
  `OutlineEntry::preamble`, `collect_outline(…, fallback_title)`.
- Markdown YAML front matter (`---` … `---`): title / author / lang into
  `DocumentMeta`, block kept verbatim (`front_matter`) for round-trip; a
  leading `---` rule is not mistaken for it (line 2 must be `key:`).
- Pandoc imports run with `-s` + `yaml_metadata_block`, so EPUBs keep
  their title; `.format` stamp in the import dir forces a re-import of
  older caches. Web pages set `meta.title` from `<title>`.
- Menus: Open in Window under File; Examples only under Help (grouped,
  incl. Collections).

## Status (2026-10-27) — Services menu, split / outline buttons

- Services menu (between Bookmarks and Help): front pages of the in-app
  clients (wikipedia:Main_Page, de Hauptseite, HN, r/popular,
  lemmy.world/c/technology, nostr:recent, geminiprotocol.net, Standard
  Ebooks, books.md, feeds.md) + Open URL. List built in
  `build_ui_state` (`UiState::services`); entries whose client is not
  compiled in are greyed out with the reason as tooltip.
- Split pane and Heading outline moved from the "View tools" dropdown to
  toggle buttons next to Find (highlighted while on); View menu unchanged.

## Status (2026-10-27) — collections (prototype, phase 1 + 2)

- `Collection` node (docs/BRAINSTORM.md §4): `:::collection` /
  `::: collection` with Image / Figure items, `view=` default hint; md /
  sexp / org round-trip. Grid (centred captions), List, Full layouts;
  card size S / M / L; sort document / name / name reversed — all
  view-local (`App::collection_views`) via right-click → Collection or
  View → Collection. Click a card → fullscreen viewer (←/→, wheel,
  click halves, F window fullscreen, Esc). Thumbnails generated and
  cached under `cache_dir()/thumbs/` (BMP, box filter).
- Parser fix: heading sections are restored after a `:::` fence closes,
  so "## B" after a fenced block nests under "# Top" again.
- Example: `examples/collection.md` (+ generated images).
- Open: thumbnails are built synchronously on first layout (slow for big
  folders — move to a worker); view state is keyed by NodeId across
  documents like folded_sections; derived sources (directory / glob →
  directory browsing), document / passage cards, remote images, card
  frames / selection highlight via the style sheet.

## Status (2026-10-27) — web pages as reader views, wikipedia:, pandoc formats

- `html_page.cpp` (`XANATOO_WEB`): any other http(s) link opens in-app.
  Main content only (`<main>` / role=main, a lone `<article>`, else
  `<body>`); og:title / `<title>` as the top Section unless the content
  has an `<h1>`; headings → nested Section + Header (outline, folding);
  element ids → labels so `#fragment` / footnote links jump; first line
  "host · Open in browser" (`external:` prefix → system browser).
  Content-Type dispatch: HTML, feeds, text/plain (blank-line chunks as
  code blocks), text/markdown, text/gemini; other types error out with an
  "Open in browser" link. Obvious downloads (.pdf, .zip, images, media)
  still go straight to the system browser (`is_web_url`).
- `html_min` page mode (`sections` / `anchors` / `drop_chrome`): drops
  nav / aside / form / footer / dialog, hidden + aria-hidden + sr-only,
  ARIA nav roles, dropdown / toolbar / navbar / breadcrumb / cookie
  classes, alt="" and 1×1 images; layout tables (nested or single-row,
  role=presentation) unwrap; `<br><br>` splits paragraphs. Script bodies
  are skipped raw; unquoted `href=x/` is no longer self-closing.
- Local `.html` / `.htm` files open through the same mapper; Save on an
  HTML file or URL asks for a `.md` name instead of overwriting.
- Charsets: `detect_charset` + `to_utf8` (Latin-1 / Windows-1252 →
  UTF-8, valid UTF-8 kept whatever the label), used for pages and feeds;
  `&#150;`-style references decode as Windows-1252.
- Checked: Wikipedia (sections, infobox table, cite_note jumps, link
  navigation), jvns.ca, paulgraham.com (layout tables), gnu.org, lwn.net,
  danluu.com, blog.rust-lang.org, an RFC .txt.
- Foreign content is read-only (`is_foreign_path` / `browsing(app)`):
  remote URLs, `.html` / `.epub` paths and everything under `cache_dir()`
  are always browsed; F2 refuses with a notice; Ctrl+S / Ctrl+C / Ctrl+A
  work in browse mode; Ctrl+S saves an editable `.md` copy. Prompts keep
  their keys in browse mode (Enter used to activate the caret link).
  Long-term: automatic versioned saving into the database, clone /
  overlay for foreign content (docs/BRAINSTORM.md §8).
- `wikipedia:Title` / `wikipedia:de:Title` (`wikipedia.cpp`,
  `XANATOO_WIKIPEDIA`): REST `/api/rest_v1/page/html/<Title>` (Parsoid,
  templates expanded, references intact) through `parse_html_page`;
  article links rewritten to `wikipedia:` refs, other namespaces (File:,
  Category:, Talk, …) stay web links; redirects canonicalised from
  `dc:isVersionOf`. Raw wikitext + `pandoc -f mediawiki` was rejected: it
  drops every template ({{cite}}, infoboxes).
- Native view (toolbar button next to Reload, View → Native View,
  `UiCommand::OpenNative`): explicit jump from a web page to its native
  form (`native_url_for`; only Wikipedia articles so far). Plain
  https://*.wikipedia.org links are never rerouted automatically.
- Pandoc import generalised (`import_via_pandoc`, `pandoc_input_format`):
  epub, docx, odt, rtf, rst, LaTeX, typst, textile, MediaWiki, DokuWiki,
  DocBook, FB2, ipynb, OPML, man, POD, t2t, Muse, Creole, Djot, CSV/TSV,
  BibTeX, RIS, Jira → cached Markdown (`pandoc-import/`; EPUB keeps
  `epub-import/`), read-only like EPUB.
- Open: native view drops the `#fragment` of the web page (web pages
  store the URL without it).
- Service refs `hn:`, `reddit:`, `lemmy:` (`native.hpp`): HN, Reddit and
  Lemmy no longer hijack their https URLs — those open as web pages, the
  refs open the native Thread + Message views. Native view became a toggle
  (`UiCommand::ToggleNative`, `alternate_view_url`; pressed while native,
  View → Native View / Web Page View). Links in native views stay native.
  Services menu, welcome / books pages use the refs.
- Open: scheme-less `reddit.com/r/x` typed into Ctrl+L no longer opens
  (was the Reddit client); HN comment links to other sites' threads stay
  web links.
- Open: remote images; JavaScript-only pages show "No readable content";
  tab label is the URL, not the page title;
  other code pages (Shift_JIS, KOI8-R) are not converted.

## Status (2026-10-27) — RSS / Atom feeds, shared HTML mapper

- `html_min` (new): forgiving HTML fragment → document blocks (headings,
  nested lists, quotes, pre, tables, hr; links / em / strong / code / del;
  br as line break). Hacker News comments now use it.
- `feed.cpp` (`XANATOO_FEEDS`): RSS 2.0 / 1.0 / Atom → Thread + Message
  per entry (author, date normalised to "YYYY-MM-DD HH:MM UTC", linked
  title, content:encoded > description / content > summary, YouTube
  media:description, enclosures, "Permalink" for untitled entries).
  `feed:` prefix + HTML autodiscovery. `examples/feeds.md` lists ~30 feeds
  (all checked to parse: no leftover markup / entities).
- `html_decode_entities` knows Latin-1, Greek and common punctuation names.
- Open: remote images (would need fetching into the image cache — the
  main gap for comics / photo feeds); http-only feeds fail (https_request is TLS only); feed
  headings count in the outline / heading total; no read/unread state or
  subscriptions list yet (feeds.md is the subscription list for now).

## Status (2026-10-27) — Hacker News, ebooks

- Hacker News client (`hackernews.cpp`, `XANATOO_HN`): Top / New / Best /
  Ask / Show lists (Firebase ranked ids + one Algolia search, 30 per page,
  "More →") and item pages (whole tree from Algolia `/items/N`, top level
  in HN rank order via Firebase `kids`). Comment HTML → Paragraph,
  BlockQuote for `> …` lines, CodeBlock for `<pre>`, links / italics.
- Ebooks (`ebooks.cpp`, `XANATOO_EBOOKS`): Standard Ebooks catalogue,
  search, author and subject pages scraped into a list; book pages,
  Gutenberg `/ebooks/N` and any `.epub` URL download to
  `~/.cache/xanatoo/downloads/` and import through pandoc on the fetch
  thread. `examples/books.md` is a curated list (linked from welcome).
- EPUB import now runs pandoc with `-t gfm-raw_html`: div / section /
  attribute residue is unwrapped instead of showing as text. Existing
  import caches are reused until the EPUB is newer.
- Shared fixes: `https_request` decodes chunked bodies (was passing the
  chunk headers through), `https_get_follow`; `json_unescape` decodes
  `\uXXXX` (+ surrogate pairs) to UTF-8 instead of `?`; `json_top_level`;
  `html_decode_entities` in util.
- Open: book panes show the cache `content.md` path in the URL bar, not
  the remote URL; no download progress (large EPUBs just show the loading
  pill); HN user pages / deep comment pagination ("more" links) are not
  handled; Archive.org not done (its public-domain items mostly lack EPUBs
  or are lending-only — Gutenberg covers the same texts); SE OPDS / full
  Atom feeds need a Patrons Circle login, so the catalogue is scraped HTML.

## Status (2026-10-27) — comment thread look

- Message headers are coloured by new style roles: `message-author` (blue,
  bold), `message-op` (orange, replies by the thread's first poster),
  `message-meta` (grey date / score / reply-to). "reply to #t1_abc" now
  names the parent's author when the parent is in the document.
- Each message is a card (`LayoutResult::message_cards`): `message`
  background at even reply depth, `message-alt` at odd depth (old.reddit
  zebra nesting), drawn under images / text. Box height still includes the
  trailing gap (virtualization hint).
- Sheets: default / night / sepia-book / high-contrast / typewriter set the
  new roles; docs/STYLESHEETS.md lists them.
- Open: relative times ("3 h ago") would need layout to depend on the clock;
  score is still part of the meta string rather than its own span.

## Status (2026-10-27) — site style sheets

- `styles/hackernews.xss`, `reddit.xss` (old.reddit), `wikipedia.xss`.
- Sheet extensions: `(fonts (body-scale x))`; `header` / `thread`
  `background` = band behind the title, `border` = rule under it
  (`LayoutResult::role_fills` / `role_rules`, `add_role_band`).
- Open: pick the sheet per site automatically (selection is global; split
  panes would need per-pane fonts); HN's grey title-row text and
  non-bold authors are not expressible yet.

## Status (2026-10-27) — Home button, directory listings

- Home (toolbar house, Go → Home, Alt+Home, `UiCommand::GoHome`) opens
  `home_page(app)` = welcome.md; the hook for a user-chosen home page later.
- Opening a directory no longer aborts (ifstream on a dir threw): `load_doc`
  renders a read-only Markdown index (dirs first, absolute links, dot files
  hidden); `navigate_pane` normalises to a trailing '/'.
- Open: non-document files in a listing (images, …) still open as text.
- Up (toolbar ↑, Go → Up, Alt+Up on read-only pages, `UiCommand::GoUp`):
  `up_url` (native.hpp, pure + unit-tested) — local dirs, URL path levels
  (http / gemini), reddit post → subreddit → front page, hn: → hn:,
  lemmy: → instance web page; wikipedia: / nostr: / feed: have no parent.
- `examples/footnotes.md` demos marks, notes and the overlay.

## Status (2026-10-27) — footnotes

- New `Footnote` block (label = key, Paragraph children) and `FootnoteRef`
  inline (href = key). Markdown `[^key]` / `[^key]: …` (multi-paragraph via
  4-space indent, pandoc GFM style) — a bare `[^key]:` line used to become a
  bibliography entry; it now only does inside `:::biblio` (which the writer
  always emits). Org `[fn:key]`, sexp `(fnref …)` / `(footnote :key …)`.
- Marks render as superscript digits (raised glyph when the face lacks
  them); `#fn:key` resolves to the note, so click / hover preview work.
- Footnote overlay (`app_footnotes.cpp`): notes of the marks on screen are
  laid out in a strip at the pane bottom (≤ 40 % height, fade when cut),
  skipped when the note itself is on screen or the caret is under the strip.
  Click jumps to the note. View → Footnote overlay (`footnotes=` in
  view.conf). Style roles `footnote` / `footnote-ref`.
- EPUB footnotes come through pandoc's GFM output. HTML from arbitrary sites
  is not covered (pandoc only recognises its own / EPUB note markup).
- Open: org inline definitions `[fn::…]`;
  overlay is not scrollable when notes exceed 40 %.

## Status (2026-10-27) — split browsing, background page loads

- Remote pages (Gemini / Nostr / Reddit / Lemmy) now fetch + parse on a
  detached worker thread (`app_fetch.cpp`: `FetchJob` / `FetchShared`,
  `poll_fetches` per frame). The UI stays live: indeterminate progress bar +
  "Loading host… 1.2 s" pill on the target pane, status line with timer,
  toolbar Reload turns into Stop; Esc / Stop cancels. Failures show in the
  status line (and as an error page when the pane only had a stand-in).
- Split view (not diff mode) is a two-page trail (`app_split.cpp`): left
  links open on the right; right links move the right page left and open the
  target on the right (the dropped left buffer is recycled, so tabs do not
  pile up). Hovering a left link previews it on the right after a short
  dwell (250 ms local / 450 ms remote), framed + labelled "Preview"; click
  keeps it, moving back into the left pane drops it, the pointer may rest
  over the right pane to read / scroll it. Ctrl+click keeps the old
  "anchor in other pane" behaviour.
- Small page cache (16 entries, 5 min) so a previewed remote page opens
  instantly on click.
- `link_base_url`: relative gemini links resolve against the pane's own
  page instead of the global `gemini_current_url`.
- Remote tabs are labelled host/.../last-segment instead of blank.
- Open: history is still one global list (Back in the left pane after a
  split navigation walks the shared list); per-pane history would fit the
  trail model better. Local loads (incl. EPUB import via pandoc) still run
  on the UI thread.

## Status (2026-10-27) — Android: data, keyboard, SQLite, TLS, density

- Tested on a Fire 7 (Fire OS 5 / Android 5.1.1) over adb.
- APK assets (examples, FORMAT.md, styles, icons, DejaVu fonts) unpacked to
  internal storage (`src/platform.cpp`); logcat for std::cout/cerr; Back =
  Esc; on-screen keyboard on caret tap / URL field, window resizes above it
  and the caret is revealed.
- SQLite amalgamation module; `TlsStream` (tls.hpp) with OpenSSL (desktop)
  and Mbed TLS (Android, `-DXANATOO_TLS=mbedtls`) backends — Gemini, Nostr,
  Reddit, Lemmy work on the device. mbedTLS entropy from /dev/urandom
  (getrandom blocked ~60 s on Fire OS 5).
- `--ui-scale` / Android density scales chrome, default text and px
  lengths.
- Open: certificate verification (all backends, pre-existing), rare
  SIGSEGV in SDL 2.30.3 RenderPresent during keyboard resize (seen once).

## Status (2026-10-27) — Android port (bare bones)

- `nix build .#xanatoo-android` builds a signed debug APK (API 21+,
  armeabi-v7a / arm64-v8a / x86_64) with the Kurvenrausch ndk-build
  pipeline; FreeType is built from nixpkgs' source as a static module.
- Off on Android: OpenSSL clients, FontConfig (`XANATOO_FONTCONFIG=0`,
  generic families → /system/fonts), SQLite (`XANATOO_SQLITE=0`), all data
  files. `HOME`/`TMPDIR` → app internal storage; links via `SDL_OpenURL`.
- Not yet run on a device or emulator. Next: package examples / styles /
  icons as assets, density-scaled chrome, soft keyboard handling, then
  SQLite and OpenSSL back in. See docs/ANDROID.md.

## Status (2026-10-26) — style sheets

- `styles/*.xss`: S-expression document style sheets (docs/STYLESHEETS.md),
  separate from markup. Roles (paragraph, header, note, code-block, link, …)
  set spacing (px/em), indent, font face, text/background/border colours;
  page paper/ink/selection; font families + heading scale/weight.
  `(inherit …)` with late-bound `(define …)` tokens.
- Shipped: Default (mirrors the built-in look), Compact, High Contrast,
  Night, Night Amber (token-only variant of Night), Sepia Book, Typewriter.
- Toolbar style dropdown + View → Style sheet; choice persisted as
  `style=` in view.conf; "Reload style sheets" re-reads files.
- Behaviour changes: block font faces now combine with span emphasis, so
  code blocks render monospaced (they passed FontRole::Code but got the body
  face) and captions italic. `XANATOO_FONT` now yields to a sheet's body
  family (`--font` still wins).
- SExpr reader moved from parse.cpp into header-only `sexpr.hpp`.
- Next: per-document sheets, note kinds as roles, "why did this value win"
  explanation, hot reload, glyph fallback for faces missing ☐/☑.

## Status (2026-10-26) — scroll blitting

- Each pane caches its document layer (paper, selection, text) in a
  `PaneRaster` (two render-target textures, ping-pong). A pure scroll shifts
  the old pixels and draws only the exposed strip; layout generation
  (`LayoutResult::generation`), selection, search tint or size changes redraw
  the whole raster. Overlays + scrollbar are still drawn every frame on top.
- Panes draw at a whole-pixel scroll (fraction kept in `scroll_y`);
  `render.cpp` floors y positions so a 1px scroll shifts everything by 1px.
- Verified pixel-identical against full redraws (software + GPU renderer).
- Falls back to direct drawing when render targets are unsupported; rasters
  are dropped on `SDL_RENDER_TARGETS_RESET` / `DEVICE_RESET`.
- Not yet: soft-window / help documents, skipping the frame entirely when
  nothing changed.

## Status (2026-10-22) — touchscreen

- `app_touch.cpp`: SDL finger events on the document surface (direct
  touchscreens only). Tap = left click (links, caret, stretch, tasks); drag
  scrolls the pane / float client with fling momentum; long press (500 ms)
  selects a word and the drag extends it; two-finger pinch zooms
  (`zoom_by`, shared with View → Zoom). Scrollbars, float title/frame and
  the split gutter take touch as a plain pointer drag.
- Touch-synthesised mouse events (`SDL_TOUCH_MOUSEID`) now only feed ImGui;
  `Ui::captures_point` decides ImGui ownership by hit-testing last frame's
  windows/popups (WantCaptureMouse lags a frame behind a jumping touch).
- Left-button mouse paths are `pointer_left_down/motion/left_up(x, y)`.
- Not tested on real touch hardware yet. Possible follow-ups: keep the
  pinch centre anchored while zooming; autoscroll when a selection drag
  reaches the pane edge; selection handles.

## Status (2026-10-14) — ECS-lite refactor (docs/PLAN-ecs-lite.md)

- Phase A done: stable `BufferId`s (`buf`/`find_buf`/`add_buffer`/`remove_buffer`/`close_tab`).
  Behaviour notes: closing a tab now frees its buffer (unless a floating window still
  shows it); diff marks are indexed by pane, not by buffer.
- Phase B done: `FloatWindow` + `app_windows.cpp` (`float_press/motion/release/wheel`,
  `draw_floats`). Behaviour changes: hit-test order now matches paint order
  (docs → help → backlinks → outline); backlinks gained wheel + scrollbar drag;
  Ctrl+W closes docs → help → backlinks → outline. Panels stay persistent
  members (`help/ol/bl` + mode bools), not entries of a `floats` vector.
- Phase C done: single `Prompt` (`open_prompt`/`close_prompt`/`commit_prompt`);
  the ten `*_mode` flags and their buffers are gone. Pre-check: flags could
  coexist only through odd transitions (e.g. URL bar then Ctrl+K); the last
  opened prompt now simply wins. Behaviour changes: Gemini input prompt seeds
  the minibuffer with the final URL (was stale); Ctrl+V into path prompts goes
  through the minibuffer (was desynced); stats panel hidden for every prompt.
- Phase D partial: `draw_pane` split into `draw_pane_overlays` + `draw_pane_scrollbar`.
  Outline + backlinks keys extracted to `handle_outline_key` / `handle_backlinks_key`;
  Arrow/Home/End/Page keys extracted to `handle_nav_key`. Phase D complete
  (Node payload split intentionally left for a design note).

## Status (2026-10-13)

Architecture + look pass:
- `main()` (8.6k lines of lambdas) split into `App` data + `src/app_*.cpp`
  systems; events dispatched per SDL event type; `execute_command` shared by
  menus/toolbar; status line computed as data (`compute_status`).
- New `theme.hpp/.cpp`: classic BeOS/GNOME2 palette + bevel/gradient/window
  primitives. Floating windows (help, outline, backlinks, document windows)
  share one yellow-tab frame; status bar = sunken panels (no more overlapping
  hint/stats, readable notices); scrollbar uses bevelled buttons + grip.
- Ctrl+Tab no longer opens ImGui's window-switcher popup.
- Follow-ups: key handling (`on_keydown`, ~1800 lines) still inline — move to
  a key→UiCommand table; unify the nine `*_mode` prompt flags into one
  `Prompt` component; `draw_pane` (~750 lines) and `on_mousebuttondown` /
  `on_mousemotion` could be split into hit-test + action systems.

## Status (2026-10-12)

Right-click context menu no longer clears the selection when the click is
inside the selected range (Cut/Copy/style keep their target).

## Status (2026-10-12)

Rewrite `layout_paragraph` word-wrap from scratch (word/space machine instead
of pen-break). Fixes systematic overflow past the measure that the unit test
caught. Justify still on soft-wrapped body lines with 3em gap cap.

## Status (2026-10-12)

Scrollbar was clipped away (drawn under content clip of pane.w-kSbW) — clear
clip before drawing it. Wrap no longer lets spaces past the measure (root of
overflow test failures). Justify always applies on soft-wrapped body lines
with a soft gap cap (3em), not only ≥88% full lines.

## Status (2026-10-12)

Silence unused `glyph_right` in layout wrap unit test.

## Status (2026-10-12)

xanatoo_tests: add `external/` include path for stb_image.h (images.cpp).

## Status (2026-10-12)

Build fix: link `images.cpp` into xanatoo_tests (LayoutEngine ImageCache);
wire `reload_folds_for_focused` to clear unused-lambda warning.

## Status (2026-10-12)

Wrap overflow regression: unit test `test_layout_wrap_respects_max_width`
(Storm of Steel style paragraph); layout gutter kSbW+4; clip excludes
scrollbar; wrap uses max_width-1 safety; Font metrics-only (null renderer).

## Status (2026-10-12)

Justify quality: only stretch lines ≥88% full; cap gap to ~1.25em; trim
trailing spaces for right edge. Layout gutter pane.w-(kSbW+2). Hint to use
Measure when justifying full-width.

## Status (2026-10-12)

Layout width reserves scrollbar gutter (`pane.w - kSbW`). View **Justify**
option (persisted): distributes extra space across word gaps on wrapped body
lines (not last/hard breaks, headings, code, captions).

## Status (2026-10-12)

Scrollbar chapter marks stable under virtualization: prefer Section boxes,
fill missing Y from height_cache tree walk (nested under stubs too).

## Status (2026-10-12)

Scrollbar: trough click pages toward the click; Shift+click jumps; thumb
grab keeps offset (no jump); arrow hover highlight.

## Status (2026-10-12)

Classic scrollbar: wider track (14px), ↑/↓ buttons, chapter ticks from outline,
search-hit ticks while leap search is active, caret mark on focused pane.

## Status (2026-10-12)

Outline jump scroll: pin to layout **box top** (not caret baseline) so
heading ascenders are not clipped; force full layout when the target has
no box yet under virtualization.

## Status (2026-10-12)

Polish: View menu numbers from ViewSettings constants; `active_focus_section()`
for layout calls; Focus mode uses `drop_height_hints_for_buf`; outline title
shows focused section name when Focus is on.

## Status (2026-10-12)

Polish: dedupe View/toolbar display menus (`fill_*_items`); margins under
Measure toolbar menu; SQLite3::SQLite3 (drop deprecation); Focus menu always
enabled; status-bar hint when section Focus is on; AGENTS notes.

## Status (2026-10-12)

Browse toolbar: Line spacing + Measure dropdowns with `linespacing` /
`measure` icons (SVG + drawn fallback). Same options as View menu.

## Status (2026-10-12)

Section **Focus** mode (outline title-bar toggle / Ctrl+Alt+F / View menu):
body layout shows only the focused Section/Article (ancestors as headers for
context; other branches omitted). Outline still lists the full tree; clicking
a row retargets the filter. View filter only — document unchanged.

## Status (2026-10-12)

Outline jump scrolls the heading to the **top** of the pane (not merely into
view at the bottom edge). Typing/arrow `scroll_caret_into_view` unchanged.

## Status (2026-10-12)

Virtualization: drop height-hint cache on undo/redo, navigate/load, New, and
Reload — spine-only invalidation left stale block heights after full tree
replace (wrong skip heights / scroll). Typing still uses spine invalidation.

## Status (2026-10-12)

Fix: declare `view_settings` + `apply_view_settings` in main (handlers were
committed without the load/apply wiring — compile error).

## Status (2026-10-12)

Outline click jump reliability: narrow ▸/▾ hit zone so heading text always
jumps; resolve Section-only rows to first text child; scroll_caret falls back
to ancestor layout boxes and force-full layout when virtualization has no
glyph for the target.

## Status (2026-10-12)

View display settings (rendering only, not document format): line spacing
(tight/normal/relaxed/loose), margins (narrow…extra), measure/column width
(full / ~720 / ~960). Persisted in `~/.config/xanatoo/view.conf`. LayoutEngine
reads LayoutOptions (margin_x/y, line_spacing, max_content_width).

HarfBuzz remains deferred — English/feature polish first.

## Status (2026-10-12)

EPUB import: post-pandoc `sanitize_epub_markdown` strips Calibre residual
HTML (`<span class="calibreN">` empty/nbsp spacers, unwrap simple spans,
empty page `<a id>` markers, `&nbsp;` / U+00A0 → space). Runs on cache hits
too so older imports clean up without re-pandoc. Unit tests covered.

## Status (2026-10-12)

Backlinks hit-test: drop unused `cx`/`ch` (only `cy` used for row pick).

## Status (2026-10-12)

Compile fix: reorder `invalidate_height_around` / `open_transclude_in_other_pane`
after their callees (`flash_status`, `scroll_caret_into_view`, `navigate_to_url`);
repair mismatched braces in Ctrl+Shift+O outline toggle (jump-to-case errors);
append include `#anchor` when opening transclude in other pane.

## Status (2026-10-12)

EPUB import via pandoc → GFM Markdown (`content.md` + `--extract-media` under
`~/.cache/xanatoo/epub-import/`). Original `.epub` stays immutable; buffer path
is the derived Markdown. Drop / open / CLI accept `.epub` when pandoc is on PATH.

## Status (2026-10-12)

Virtualization: per-pane width cache invalidation; edit/fold drops height hints along the caret/section spine only. Outline/link/include jumps expand folded ancestors (persisted in sidestore).

## Status (2026-10-12)

Docked dual-pane outline (Ctrl+Shift+O; Ctrl+Alt+O toggles float/dock). SQLite side store for section folds (~/.config/xanatoo/sidestore.sqlite).

## Status (2026-10-12)

Section promote/demote + subtree move; same-doc backlinks panel (Ctrl+Alt+B); transclude Alt+click / Open in other pane + broken status.


Minibuffer: Tab path completion, ↑↓ history (persisted under ~/.config/xanatoo/), cursor editing (C-a/e/k/u/w).


nix develop: verbose shellHook banner + expanded docs/ENVIRONMENT.md (biltoo/Pingus pattern write-up).


Design brainstorm captured in `docs/BRAINSTORM.md` (galleries, transclusion, identity, Xanadu-style links, SQLite direction).

## Status (2026-10-12) — continued

Large-document virtualization (v1): viewport-scoped sequential layout with
per-pane block height cache. Off-screen sequential blocks skip glyph
materialisation when height hints exist.

## Status (2026-10-12) — section tree

Product decisions:
- Fold / view state ultimately in side SQLite (not the document); docs trend
  toward immutability; originals may be ingested for versioning/annotation.
- Jump to outline target without auto-expand (expand later).
- Always normalize org stars and ATX/setext into nested Section + Header trees.
- Never auto-derive Article (intentional magazine-scale unit only).
- Structure highlight labels Header as headerN (level / section depth).

Implemented: org + markdown ATX/setext → Section tree; org serialize walks
sections; structure overlay shows headerN; unit tests for nest ownership.

Implemented (223): view-local Section/Article fold (layout skips body;
outline twisties + ←/→; Ctrl+Shift+F). Fold not in document (SQLite later).
Jump still does not auto-expand.

Still open: richer sidestore (annotations/versioning); independent outline UI expand vs body fold.

## Status (2026-10-11)

nix develop: xanatoo-configure/build/run/run-gdb/test PATH scripts (biltoo pattern).

More unit tests: blockquote/code/columns, gemtext structures, MD round-trip (146 asserts).

More unit tests: sexpr parse, format paths, stretch/link (130 asserts).

More unit tests: org parse, path helpers, parse_document dispatch (109 asserts).

Expanded unit tests: markup/gemtext parse + more URL/JSON edges (85 asserts).

Unit tests: tests/unit_tests.cpp + xanatoo_tests CMake target (59 assertions).

navigate_to_url: shared finish_remote_open for Nostr/Reddit/Lemmy.

Nostr: use shared json_min.hpp (drop local JSON helpers).

Centralize starts_with_ci / ascii_lower(sv) / trim_ascii in util.hpp (re-applied).

Fix: is_network_startup lambda capture of is_in_app_remote_url.

Continue: Nostr uses shared SSL init; trim unused includes; is_inapp_doc_href via is_in_app_remote_url.

Continue refactor: Gemini uses shared TLS/TCP; main is_in_app_remote_url helper.

Refactor: shared https.cpp + json_min.hpp; slim reddit/lemmy clients.

README: welcome screenshot under docs/screenshot-welcome.png.

Lemmy comments threaded via Message.alt from Lemmy path (indent in layout).

Lemmy post pages: fetch comments via /api/v3/comment/list (no longer embedded in /post).
Post titles / “N comments” / c/name link in-pane.

Lemmy read-only via API v3 (community listings + posts/comments → Thread/Message).
Reddit compile fix already on origin (201).

Reddit read-only via public `.json` HTTPS API (listings + post/comments → Thread/Message).
Nostr Message body fix already on origin (197).

Stage **01**–**04** core features in place; ImGui without X11 syswm dependency.
LCS structural diff marks; cross-document `:::include`.

- [x] Document model, layout, FreeType + SDL2
- [x] Minimal markup parser
- [x] Caret, hit-testing, insert / delete
- [x] **Enter splits paragraph** into two sibling blocks
- [x] **Selection** (shift-arrows, click-drag) with highlight
- [x] **Vertical caret movement** using layout baselines
- [x] **Stretchtext** — `:::stretch summary="…"` starts collapsed;
      click ▸ / ▾ marker to expand/collapse and reflow
- [x] Ctrl+A selects current block
- [x] `--font` / `-f` CLI option to choose the TTF
- [x] Clipboard (Ctrl+C / Ctrl+V / Ctrl+X)
- [x] Undo / redo via document snapshots (Ctrl+Z / Ctrl+Y)
- [x] Caret blink
- [x] Build fix: qualify NodeId in main.cpp
- [x] Open document from CLI (`file.md` / `--open`)
- [x] Save with Ctrl+S via `serialize_markup`
- [x] Default font via `XANATOO_FONT` + flake wrapper (DejaVu)
- [x] Image loading (stb_image: PNG/JPEG/BMP/GIF) + layout/render
- [x] Dirty flag / asterisk in window title
- [x] Side-by-side `:::columns` / `:::column` layout
- [x] Multi-node selection copy and delete
- [x] **Nostr read-only** threads (/ → Thread/Message)
- [x] Dual-pane multi-view (Ctrl+\\ toggle, Tab focus)
- [x] Two-file CLI opens independent docs in dual-pane
- [x] Draggable pane divider (split_ratio)
- [x] Per-document undo stacks and dirty flags
- [x] Leap search (Ctrl+F / F3) — Canon Cat–inspired
- [x] On-screen leap query status bar
- [x] Scroll-to-match after search
- [x] Untitled Ctrl+S → auto `untitled.md` (or untitled-N.md)
- [x] Build fix: serialize_markup inside namespace xanatoo
- [x] Link underlines + click-to-follow `#anchor`
- [x] Ctrl+←/→ word movement
- [x] Scroll caret into view on arrow navigation
- [x] Image drag-resize (display_scale + corner handle)
- [x] Home/End line movement
- [x] Persist image `{scale=…}` in markup round-trip
- [x] Double-click selects word
- [x] Bottom status bar with common keyboard shortcuts
- [x] Ctrl+B / Ctrl+I / Ctrl+K bold, italic, link on selection
- [x] Ctrl+Shift+S Save As (path entry in status bar)
- [x] Ctrl+K link href edit mode in status bar
- [x] Mouse wheel scrolls pane under cursor
- [x] Ctrl+Shift+A select whole document
- [x] Rename third_party/ → external/
- [x] Ctrl+E wrap block in stretchtext
- [x] Multi-node bold/italic/link styling
- [x] Esc clears selection (no longer quits); Ctrl+Q quits with dirty warn
- [x] Backspace at block start merges with previous paragraph
- [x] Ctrl++ / Ctrl+- font zoom (clears glyph cache)
- [x] Scrollbar thumb per pane
- [x] Ctrl+` code span style
- [x] Ctrl+H leap-replace (Tab switches find/replace)
- [x] Draggable scrollbar
- [x] README keybinding reference
- [x] Ctrl+0–6 paragraph / heading levels
- [x] Ctrl+Shift+[ / ] collapse / expand all stretchtext
- [x] Ctrl+Shift+E edit stretch summary
- [x] Ctrl+Shift+U unwrap stretchtext
- [x] Alt+↑/↓ reorder blocks
- [x] Ctrl+D duplicate block
- [x] Open external http(s)/mailto links via xdg-open (Linux) / open (macOS)
- [x] Hovered link href shown in status bar
- [x] Unordered lists (`-`/`*`/`+`) and ordered lists (`1.`) — parse, layout bullets, serialize
- [x] Enter in list item splits to sibling ListItem; empty item exits list; ordered renumber
- [x] Hover preview tooltip for internal `#anchor` links (target passage snippet)
- [x] Block quotes (`> …`) — parse, layout bar, serialize; Ctrl+Shift+Q toggle
- [x] Horizontal rules (`---`/`***`/`___`) — parse, layout line, serialize
- [x] Ctrl+Shift+8 / Ctrl+Shift+7 toggle unordered / ordered list on block
- [x] Inline transclusion: `:::include #Target` live embed + click-to-source
- [x] Drag-and-drop block reorder (left-margin grab, sibling relocate)
- [x] Adjustable column widths by dragging gutters (`Column.display_scale` weights)
- [x] Cross-parent block drag (into/out of columns & lists; ListItem↔Paragraph)
- [x] Nested lists: Tab/Shift+Tab indent/outdent; indented markup parse/serialize
- [x] F1 keyboard reference overlay (Esc/F1 to close)
- [x] Sample document moved to `examples/welcome.md` + PNG images
- [x] Dual-pane visual links: sync jump, Ctrl+Click other pane, connector line
- [x] Side-by-side diff marks (Ctrl+Shift+D, two independent files)
- [x] Heading outline (Ctrl+Shift+O) — jump via Enter / 1-9 / click
- [x] Ctrl+Enter new paragraph after block; Ctrl+Shift+- insert HR
- [x] Status-bar document stats (words, chars, headings)
- [x] Page Up/Down move caret; Ctrl+Home/End document extremes
- [x] Paste plain text splits blank lines into sibling paragraphs
- [x] Insert image (Ctrl+Shift+I path prompt)
- [x] FontConfig: bold/italic/bold-italic/mono faces for styled text
- [x] Shift+F3 / find_prev; soft background under inline code
- [x] Ctrl+R reload from disk (Ctrl+Shift+R force)
- [x] Selection word/char counts in status bar
- [x] Dear ImGui menu bar / toolbar (no X11 syswm on Linux)
- [x] Structural LCS-based dual-pane diff marks (insertions no longer cascade)
- [x] Cross-document transclude: `:::include path.md#Heading` (and whole-file)
- [x] Experimental S-expression serialize/parse (`.sexp` / `.glyph` / `.ss`)
- [x] Sexpr polish: `:id`, merged text spans, compact floats; File→Export; cache flush on reload
- [x] Drag-and-drop image files into a pane (PNG/JPEG/GIF/BMP)
- [x] Refactor: `util.hpp` (ascii_lower, anchors, image path); -Wall; dead-code cleanup
- [x] Extract CLI/bootstrap to `cli.hpp`; multi-delete no longer leaves empty husks
- [x] Leap-search match highlight (amber); `advance_caret`; ascii_lower in find
- [x] Fix mouse/selection offset (`content_y` + hit-test); triple-click; select_all/node/word
- [x] Scrollbar / page / scroll-into-view account for toolbar height
- [x] Classic Gtk2/Clearlooks-ish ImGui theme + SVG→PNG toolbar icons
- [x] Help as ImGui software window (draggable/resizable, not OS window)
- [x] Help is a **real document** (`examples/help.md`) rendered in a software window
- [x] Help window: non-modal keyboard; document Y offset matches window position
- [x] Help: stretchtext toggle + scrollbar; colorful BeOS/GNOME2 toolbar icons
- [x] ImGui UI font: DejaVu / Bitstream Vera Sans (GNOME 2 default family)
- [x] Semantic format: FORMAT.md; :label; doc meta; note; codeblock
- [x] Semantic format: deflist/term/def; figure/caption
- [x] Semantic format: cite + biblio; typed links (:rel)
- [x] Semantic format: include :excerpt ranges; semantic tables
- [x] Editor: insert note / code block / table / definition list
- [x] Project renamed glyphtoo → **xanatoo** (namespace, paths, binary, env)
- [x] Software windows for arbitrary docs (FORMAT.md, semantic.sexp, path…)
- [x] Nix build: python3 for icon rasterize; libx11 (drop deprecated xorg.libX11)
- [x] Icon install/runtime: XANATOO_ICON_DIR env, exe-relative share path, flake wrap
- [x] Soft-window mouse: browse independent of help_mode; drag/resize/scroll motion
- [x] Outline as software window (drag/resize/scroll; non-modal; stays open on jump)
- [x] Multiple document software windows (stack; raise on click; cascade open)
- [x] Soft-window docking: edge snap + double-click title maximize/restore
- [x] Markdown semantic round-trip: Note/CodeBlock/DefList/Figure/Biblio/Table
- [x] Fix `:::note` creating Paragraph instead of Note
- [x] Markup `:::include … excerpt="…"` + serialize excerpt
- [x] Inline Cite as `[text](cite:key)` and link `{rel=…}` in markup
- [x] GFM pipe tables parse/serialize under `:::table` or standalone
- [x] Table presentation: grid lines, header fills, cell padding
- [x] Code-block soft background + border
- [x] Note bar distinct (amber) from block-quote bar
- [x] Table cell layout merges images/quote/note/code decorations
- [x] Layout respects hard newlines (`\n`) in paragraphs/code blocks
- [x] Enter in CodeBlock inserts newline (does not split the block)
- [x] Enter in TableCell inserts a new row (same column count)
- [x] Tab / Shift+Tab moves between table cells
- [x] Word-level intra-block diff marks for similar modified blocks
- [x] Citation insert/edit (Ctrl+Shift+C / Format → Citation)
- [x] Bibliography entry insert (Format → Bibliography Entry)
- [x] Status bar prompts for citation key vs link href
- [x] Typed link `:rel` — edit via `href rel=name`, hover shows relation
- [x] `hit_test_link_ex` returns kind/rel/node for richer status UI
- [x] Table column weights (`display_scale` / `:weight`) + draggable separators
- [x] GUI: context menu (right-click), expanded Format/View menus
- [x] GUI: structure highlight mode (Ctrl+Shift+L / View / toolbar)
- [x] GUI: stretch wrap/summary, list indent, columns, select block reachable via menu
- [x] Soft-window tile zones (left/right/top/bottom + maximize) with drag preview
- [x] Nested block content in table cells (layout + sexpr + insert-into-cell)
- [x] Same-document transclusion write-through (embed body glyphs → source node)
- [x] Insert Include/Transclude via GUI + status prompt
- [x] Click external include opens source file in soft window
- [x] Insert Figure (image + caption) via GUI
- [x] Heading levels 1–6 / demote in Format menu (`set_heading_level`)
- [x] Caption layout uses italic face
- [x] Replace All (leap/replace mode + Edit menu)
- [x] Paste into code blocks preserves newlines
- [x] Soft-window docks reflow on window resize
- [x] duplicate_block copies label + climbs to Figure/Table; menu + context items
- [x] Drag-and-drop opens .md/.sexp/.txt in soft window (images still insert)
- [x] GFM ``` / ~~~ fenced code blocks (parse + markdown serialize)
- [x] GFM task list items (`- [ ]` / `- [x]`) parse/serialize + click toggle
- [x] GFM strikethrough (`~~text~~` / InlineKind::Strike)
- [x] Empty-doc caret recovery (seed paragraph so typing works)
- [x] Toggle Task Item (menu + Ctrl+Shift+T)
- [x] GFM autolinks (`http(s)://…` and `<url>`)
- [x] Toolbar expanded (strike/cite/headings/task/table/figure/view toggles)
- [x] Context menu: outline/diff/find/replace; iconless toolbar uses tip labels
- [x] Horizontally scrollable toolbar on narrow windows
- [x] Setext headings (`===` / `---`) in markdown parse
- [x] Markdown backslash escapes (parse + plain-text serialize)
- [x] GFM hard line breaks (two trailing spaces) in paragraphs and quotes
- [x] Esc closes path-in-window prompt, help, and top soft window
- [x] Fix path-in-window TEXTINPUT (was typing into the document)
- [x] Underscore `_emphasis_` (word-boundary aware)
- [x] Markdown nested table cells via :::row / :::cell / :::th
- [x] UI: missing toolbar icons (strike/cite/h1–h3/para/task/table/figure/note/replace/outline/copy/paste/new/open)
- [x] UI: File → New / Open… (Ctrl+N / Ctrl+O); Insert + Help menus
- [x] UI: toolbar New/Open/Copy/Paste buttons
- [x] Event routing: status-bar prompts no longer blocked by ImGui WantCaptureKeyboard
- [x] Event routing: smarter want_capture_keyboard (text/popup/active only)
- [x] Event routing: status prompts absorb non-prompt keys (no caret drift)
- [x] Event routing: right-click on soft windows does not open doc context menu
- [x] Event routing: document click dismisses status-bar prompts
- [x] UI: zoomin/zoomout/structure/diff toolbar icons
- [x] UI: Unwrap Stretch menu item (Ctrl+Shift+U)
- [x] Format menu: Structure submenu (Insert no longer duplicated)
- [x] Help menu: FORMAT.md + semantic demo entries
- [x] Ctrl+V pastes into status-bar prompts (paths, search, links…)
- [x] Middle-click paste at caret (Linux-style)
- [x] Mouse motion over soft windows no longer drives pane hover/selection underneath
- [x] Dirty-buffer protection for New / Open / Quit (repeat to confirm discard)
- [x] Status-bar flash notices for warnings and open/new feedback
- [x] File→Quit uses the same unsaved-changes warn as Ctrl+Q
- [x] Status bar excluded from document mouse hit-tests and wheel scroll
- [x] Save success flashes status bar; clears discard-armed state
- [x] Menu/toolbar commands release ImGui input capture for the document
- [x] help.md documents Ctrl+N / Ctrl+O / middle-click / drag-open
- [x] Safer ImGui capture release (clear active/nav; no popup stack churn)
- [x] Status bar ignored during mouse motion (non-drag) and image drops
- [x] Open dirty-confirm status message; Ctrl+W closes soft window/help/outline
- [x] Consistent status_bar_h instead of magic 28 for layout/hit tests
- [x] Alt+F/E/O/I/V/H opens File/Edit/Format/Insert/View/Help menus
- [x] Thread / Message nodes (mailing-list & forum threading, about= comments)
- [x] examples/thread-rfc.md lengthy RFC discussion example
- [x] Diff demo pair (examples/diff-v1.md + diff-v2.md)
- [x] Examples menu (View + Help); LoadDiffDemo dual-pane with marks
- [x] Structure highlight: kind tags on the right edge of each region
- [x] Fix ImGui 1.91 field names in release_input_capture (HoveredId, NavCursorVisible)
- [x] Diff: status feedback + can_diff disables menu when only one buffer
- [x] LoadDiffDemo respects dirty-buffer discard arming
- [x] Structure tags skip table-row shells (less noise)
- [x] Fix overlay screen Y (+ ui_top) for diff bars, word marks, gutters, drag
- [x] Grip-dot hit-test uses content_y; dual-pane caret connector aligned
- [x] Scrollbar click uses content view height (ui_top + status bar)
- [x] Structure tags skip paragraphs; status flash on link follow
- [x] PageUp/Down scrolls soft window / help / outline under cursor
- [x] Context menu Diff Marks respects can_diff
- [x] Semantic Header / Section / Article (HTML-like sectioning)
- [x] examples/sectioning.md + Format structure commands
- [x] Sectioning polish: keys, help, Header in editor text paths
- [x] Enter on Header starts a body paragraph; wrap status flashes
- [x] Browse mode (read-only) + gamepad navigation
- [x] Browse mode gates menus, paste, drag-edit; steady caret
- [x] Gemtext parser (.gmi) + optional gemini:// client (OpenSSL)
- [x] URL bar (Ctrl+L) for gemini:// and local paths
- [x] Shared navigate_to_url; Gemini 10/11 input; flake OpenSSL; Open URL menu
- [x] Gemini: socket timeouts; non-text MIME notice; README/AGENTS
- [x] Gemini history (Alt+Left/Right), reload, CLI gemini:// startup
- [x] Copy page URL; quiet gemini startup; gamepad history back
- [x] File Back/Forward; status bar shows capsule URL + history index
- [x] Interactive menu-bar URL field; default window 1024×768
- [x] Fix broken multi-line string in Gemini unsupported-MIME notice
- [x] Session history for local + gemini://; History panel (Ctrl+Shift+H)
- [x] Bookmarks menu + manager; persist ~/.config/xanatoo/bookmarks; Ctrl+Shift+B
- [x] Welcome hub links to all examples; in-app open for local doc links
- [x] Hover affordances: link wash/underline, stretch/image/gutter, hand cursor, target tooltip
- [x] Hover: task checkbox, block grip, transclude region (status/tooltip/cursor)
- [x] Org-mode subset parser/serialiser (.org); Node.tags; sample.org
- [x] Multi-doc redo: shared buffers, tab strip, pop-out/pop-in windows
- [x] Bugfix: dirty checks, TAB cases, soft layout base, tab UI, open-switch
- [x] Bugfix: soft-window doc access, stretch undo, reload/new soft sync
- [x] Build fix: org unused var; soft relative links; tab close keeps floats
- [x] Perf: large-doc render cull, history depth, org parse, outline, hit_test
- [x] Perf: y-sorted glyph index (`glyphs_by_y`) for pointer hit tests; big pages no longer freeze on mouse motion. Scrollbar section marks and status word counts cached per layout generation (were whole-document walks every frame). Huge single blocks (10 MB source view): line-level virtualization + per-block line tables in LayoutEngine (relayout ~3 ms). The renderer draws only glyphs in the clip band (`glyphs_in_band`, matters in paged mode); `page_has_navigation` reads `Pane::nav_parts` counted at layout time instead of walking the document every frame; `append_result` carries `auto_links` over. Open: diff-word highlight still visits all glyphs per frame (diff mode only); the first layout of a 10 MB block still takes ~1 s
- [x] Initial layout uses real window size (was stuck at 920 until resize)
- [x] Fix endless relayout when window size reports 0; column width clamp; tags copy
- [x] Diff uses pane buffers; navigate switches existing tab; Next/Prev tab title
- [x] Split browse/edit toolbars; Back/Forward/URL on browse row
- [x] Compact edit toolbar with format/structure/lists/insert/view menus
- [x] Fix tab bar flicker; icon text fallbacks + lists icon
- [x] Multi-dir icon load; drawn fallbacks for browse/menu icons
- [x] Diff demo crash: relayout after UI; clear soft/hover on buffer replace
- [x] R36S / PortMaster flake outputs; XANATOO_DATA_DIR for examples
- [x] Flake: hostPlatform.isLinux; drop x86_64-darwin (nixpkgs 26.11+)
- [x] R36S: SDL2 include path; C++17 starts_with polyfill
- [x] R36S: stick to kurvenrausch eoan SDL; ImGui legacy renderer path

### R36S / PortMaster — confirmed working; polish later
- [x] UI font restored to pre-R36S DejaVu 14px (throw away scale/Proggy experiments)
- [x] Gamepad: connect hint, Y=history forward, browse-mode status hints; ImGui NavEnableGamepad
- [x] On-screen virtual keyboard (F3 / Guide / View menu)
- [x] Right-stick software cursor (A/B click) for R36S
- [x] Stick cursor always on with pad; accel; LB+A caret; disconnect cleanup
- [x] --fullscreen + R36S launcher uses it
- [x] Stick cursor: drawn sprite (not system/X11 cursor) — visible on KMS/DRM
- [x] Stick cursor fully separate from hardware mouse (no WarpMouse)
- [x] Stick sprite alpha fixed (ABGR8888 upload, same as glyphs)
- [x] Stick sprite is extra; real system mouse unchanged

## Open work / next steps

0. **Large-document navigation** — section Focus mode (246); virtualization — v1 in (viewport + height-hint skip for sequential blocks). Still open: tighter invalidation on edits, column-internal skip, measure-only pass without FreeType for far blocks, history depth already capped.

1. Optional: HarfBuzz for complex scripts
2. Replace snapshot undo with a tighter operation log if memory becomes an issue
3. Editable transclusion mirror (same-doc write-through in; external still read-only)
4. Word-level / intra-block diff highlighting (basic pairing in)
5. **Tables** — grid + column weights + nested block cells (markdown :::row/:::cell in)
6. **Docking** — edge snap + maximize + tile zones in
7. **Citations** / typed link relations / range transclusion (insert+jump+:rel edit/hover in)

## Design notes

- Stretch nodes carry `summary` + `expanded`. Layout synthesises a
  one-line marker when collapsed; children are skipped.
- Selection is two Carets (anchor + focus). Highlight is derived from
  the glyph list, not stored on the document.
- Block split creates a new sibling via `Document::insert_after` and
  moves the trailing spans across.
- List: `level` 0 = unordered, 1 = ordered. ListItem `level` holds the
  ordered display number (0 for bullets). Layout draws "•" or "N." as
  synthetic glyphs on the ListItem node.
- Enter on ListItem: same-kind sibling + ordered renumber. Enter on an
  empty ListItem exits the list (paragraph after the list; empty list
  removed). Backspace-merge drops empty List parents.
- BlockQuote: text node with left bar (`LayoutResult::quote_bars`).
  Ctrl+Shift+Q toggles; Ctrl+0 demotes to paragraph.
- HorizontalRule: non-text node; `hr_lines` in layout. Toggle list wraps
  a text block in a List or unwraps a ListItem back to Paragraph.
- Transclude: `src` holds `#anchor` or `path.md[#anchor]`. Layout snapshots
  the target's spans (glyphs tagged with the Transclude node). Local click
  jumps to the source. Cross-doc paths resolve relative to the host file's
  directory via a process-wide external document cache.
- Diff marks: LCS of plain-text block fingerprints; only non-common nodes
  are marked (insertions/deletions no longer cascade).
- Block drag: grab left 16px of a layout box; drop on a same-parent sibling
  (top/bottom half = before/after). `relocate_block` splices the child list.
- Column widths: `Column.display_scale` is a relative weight (default 1).
  Layout emits `column_gaps`; dragging a gap shifts weight between neighbours.
  Markup: `:::column weight=1.5`.
- Cross-parent `relocate_block`: reparents across Columns/Lists; converts
  ListItem↔Paragraph when crossing a List; drops emptied lists.
- Nested lists: ListItem may own a child List. Tab nests under the previous
  sibling; Shift+Tab promotes. Markup uses 2-space indent per level.
- Shared helpers live in `util.hpp` (ascii_lower, collect_text_nodes,
  find_anchor_node, is_raster_image_path) so layout/editor/main do not
  each reimplement anchor matching or extension checks.

## Bundle history

- `xanatoo-001.*` — stage 01 scaffold
- `xanatoo-002.*` — markup, caret, basic edit
- `xanatoo-003.*-selection-stretch-…` — selection, stretchtext
- `xanatoo-004.*-font-cli-…` — `--font` CLI
- `xanatoo-005.*-clipboard-undo-…` — clipboard, undo, blink + NodeId fix
- `xanatoo-006.*-open-save-font-…` — open/save + default font
- `xanatoo-007.*-images-dirty-…` — images + dirty flag
- `xanatoo-008.*-columns-multisel-…` — columns + multi-sel
- `xanatoo-009.*-dual-pane-…` — dual-pane multi-view
- `xanatoo-010.*-two-docs-divider-…` — two docs + divider
- `xanatoo-011.*-undo-leap-…` — per-doc undo + leap search
- `xanatoo-012.*-search-ui-save-…` — search UI + untitled save + ns fix
- `xanatoo-013.*-links-words-…` — links + word move + scroll fix
- `xanatoo-014.*-image-resize-…` — image resize + Home/End
- `xanatoo-015.*-scale-persist-…` — scale persist + dblclick
- `xanatoo-016.*-status-bar-…` — shortcuts status bar
- `xanatoo-017.*-style-saveas-…` — styles + save as
- `xanatoo-018.*-link-edit-…` — link href edit + wheel + select-all
- `xanatoo-019.*-external-stretch-…` — external/ + Ctrl+E stretch
- `xanatoo-020.*-multistyle-quit-…` — multi-node style + quit safety
- `xanatoo-021.*-merge-zoom-…` — merge + zoom
- `xanatoo-022.*-scroll-replace-…` — scrollbar + replace + code style
- `xanatoo-023.*-scroll-drag-docs-…` — scroll drag + README
- `xanatoo-024.*-heading-stretch-…` — heading levels + expand-all
- `xanatoo-025.*-stretch-edit-…` — stretch summary + unwrap
- `xanatoo-026.*-block-move-…` — block reorder + duplicate
- `xanatoo-027.*-external-links-…` — external links + hover
- `xanatoo-028.*-lists-…` — list parse/layout/serialize
- `xanatoo-029.*-list-edit-…` — list Enter/exit/renumber
- `xanatoo-030.*-link-preview-…` — anchor hover preview
- `xanatoo-031.*-blockquote-…` — block quotes
- `xanatoo-032.*-hr-list-toggle-…` — HR + list toggle
- `xanatoo-033.*-transclude-…` — :::include transclusion
- `xanatoo-034.*-block-drag-…` — block drag reorder
- `xanatoo-035.*-column-width-…` — column width drag
- `xanatoo-036.*-cross-parent-drag-…` — cross-parent block drag
- `xanatoo-037.*-nested-lists-…` — nested lists
- `xanatoo-038.*-f1-help-…` — F1 help overlay
- `xanatoo-039.*-example-doc-…` — examples/welcome.md + images
- `xanatoo-040.*-pane-links-…` — dual-pane visual links
- `xanatoo-041.*-diff-marks-…` — dual-pane diff marks
- `xanatoo-042.*-outline-…` — heading outline
- `xanatoo-043.*-insert-blocks-…` — Ctrl+Enter / HR insert
- `xanatoo-044.*-doc-stats-…` — status-bar document stats
- `xanatoo-045.*-page-nav-…` — page / document navigation
- `xanatoo-046.*-paste-paras-…` — structured multiline paste
- `xanatoo-047.*-insert-image-…` — insert image by path
- `xanatoo-048.*-fontconfig-…` — FontConfig styled faces
- `xanatoo-049.*-find-prev-code-bg-…` — find prev + code background
- `xanatoo-050.*-reload-…` — Ctrl+R reload from disk
- `xanatoo-051.*-rebased-…` — rebased onto origin/master
- `xanatoo-052.*-sel-stats-…` — selection status stats
- `xanatoo-053.*-imgui-…` — Dear ImGui menu/toolbar
- `xanatoo-054.*-imgui-no-x11-…` — ImGui without X11 syswm
- `xanatoo-055.*-lcs-diff-xdoc-…` — LCS diff + cross-doc include
- `xanatoo-056.*-sexpr-…` — S-expression format
- `xanatoo-057.*-sexpr-polish-…` — sexpr polish
- `xanatoo-058.*-dnd-image-…` — drag-and-drop images
- `xanatoo-059.*-refactor-cleanup-…` — util refactor
- `xanatoo-060.*-cli-delete-cleanup-…` — CLI extract + delete husks
- `xanatoo-061.*-search-highlight-…` — search highlight
- `xanatoo-062.*-mouse-select-…` — mouse offset + selection
- `xanatoo-063.*-classic-ui-icons-…` — classic theme + icons
- `xanatoo-064.*-help-window-…` — ImGui help window
- `xanatoo-065.*-help-document-…` — help as real document
- `xanatoo-066.*-help-window-fix-…` — help non-modal + Y fix
- `xanatoo-067.*-help-resize-…` — help resize
- `xanatoo-068.*-help-stretch-icons-…` — help stretch + icons
- `xanatoo-069.*-ui-font-…` — UI font
- `xanatoo-070.*-semantic-format-…` — meta/label/note/code
- `xanatoo-071.*-deflist-figure-…` — deflist + figure
- `xanatoo-072.*-cite-rel-…` — cite + :rel
- `xanatoo-073.*-excerpt-table-…` — excerpt + table
- `xanatoo-074.*-insert-semantic-…` — insert semantic (as glyphtoo tip before rename)
- `xanatoo-075.*-rename-…` — rename glyphtoo → xanatoo
- `xanatoo-076.*-doc-window-…` — software windows for arbitrary files
- `xanatoo-077.*-nix-icons-libx11-…` — Nix python3 icons + libx11
- `xanatoo-078.*-icon-install-…` — icon install + XANATOO_ICON_DIR
- `xanatoo-079.*-softwin-mouse-…` — soft-window mouse hit-testing
- `xanatoo-080.*-outline-window-…` — outline software window
- `xanatoo-081.*-multi-softwin-…` — multiple document software windows
- `xanatoo-082.*-softwin-dock-…` — soft-window docking
- `xanatoo-083.*-md-semantic-…` — markdown semantic round-trip
- `xanatoo-084.*-table-present-…` — table grid presentation
- `xanatoo-085.*-newline-table-enter-…` — newlines + table Enter
- `xanatoo-086.*-word-diff-table-tab-…` — word diff + table Tab
- `xanatoo-087.*-cite-biblio-…` — citation + biblio insert
- `xanatoo-088.*-link-rel-…` — typed link :rel
- `xanatoo-089.*-table-weights-…` — table column weights
- `xanatoo-090.*-gui-structure-…` — context menu + structure highlight
- `xanatoo-091.*-dock-tiles-…` — soft-window tile zones
- `xanatoo-092.*-nested-cells-…` — nested table cells
- `xanatoo-093.*-transclude-edit-…` — same-doc write-through
- `xanatoo-094.*-insert-include-…` — insert include GUI
- `xanatoo-095.*-figure-headings-…` — figure + heading menu
- `xanatoo-096.*-replace-all-…` — replace all
- `xanatoo-097.*-paste-dock-…` — code paste + dock resize
- `xanatoo-098.*-duplicate-gui-…` — this delivery
- `xanatoo-099.*-drop-docs-…` — this delivery
- `xanatoo-100.*-gfm-fences-…` — this delivery
- `xanatoo-101.*-task-lists-…` — this delivery
- `xanatoo-102.*-strikethrough-…` — this delivery
- `xanatoo-103.*-empty-caret-task-…` — this delivery
- `xanatoo-104.*-autolink-…` — this delivery
- `xanatoo-105.*-gui-toolbar-…` — this delivery
- `xanatoo-106.*-toolbar-setext-…` — this delivery
- `xanatoo-107.*-md-escapes-…` — this delivery
- `xanatoo-108.*-hard-breaks-…` — this delivery
- `xanatoo-109.*-esc-soft-…` — this delivery
- `xanatoo-110.*-path-input-em-…` — this delivery
- `xanatoo-111.*-nested-table-md-…` — nested table markdown
- `xanatoo-112.*-ui-icons-events-…` — icons, New/Open, capture fix
- `xanatoo-113.*-events-icons-…` — prompt keys, soft right-click
- `xanatoo-114.*-menus-paste-…` — menus, prompt paste, middle-click
- `xanatoo-115.*-dirty-status-…` — dirty New/Open/Quit notices
- `xanatoo-116.*-status-focus-…` — status hits, ImGui release, help
- `xanatoo-117.*-ctrlw-statusbar-…` — Ctrl+W, status bar routing
- `xanatoo-118.*-alt-menus-…` — Alt+letter menus
- `xanatoo-119.*-thread-messages-…` — Thread/Message markup
- `xanatoo-120.*-diff-examples-…` — diff demo + Examples menu
- `xanatoo-121.*-structure-labels-…` — structure kind tags
- `xanatoo-122.*-imgui-hoverid-…` — ImGui 1.91 field fix
- `xanatoo-123.*-diff-feedback-…` — diff menu feedback
- `xanatoo-124.*-overlay-y-…` — overlay Y alignment
- `xanatoo-125.*-grip-connector-…` — grip dots + connector Y
- `xanatoo-126.*-scrollbar-click-…` — scrollbar click jump
- `xanatoo-127.*-structure-links-…` — structure tags + link flash
- `xanatoo-128.*-page-soft-…` — PageUp soft chrome
- `xanatoo-129.*-sectioning-…` — Header/Section/Article model
- `xanatoo-130.*-sectioning-polish-…` — sectioning keys/help
- `xanatoo-131.*-header-enter-…` — Enter on Header → paragraph
- `xanatoo-132.*-browse-gamepad-…` — browse + gamepad
- `xanatoo-133.*-browse-gate-…` — browse gates
- `xanatoo-134.*-gemini-…` — gemtext + gemini client
- `xanatoo-135.*-gemini-polish-…` — navigate_to_url polish
- `xanatoo-136.*-gemini-timeout-…` — timeouts + MIME
- `xanatoo-137.*-gemini-history-…` — history + reload
- `xanatoo-138.*-gemini-copy-url-…` — copy URL
- `xanatoo-139.*-gemini-status-nav-…` — status + nav menu
- `xanatoo-140.*-url-bar-interactive-…` — interactive URL field + 1024×768
- `xanatoo-141.*-fix-gemini-mime-string-…` — fix Gemini MIME notice string
- `xanatoo-142.*-history-bookmarks-…` — history + bookmarks
- `xanatoo-143.*-welcome-hub-…` — welcome hub + in-app doc links
- `xanatoo-144.*-hover-affordances-…` — link/stretch/image/gutter hover
- `xanatoo-145.*-hover-task-grip-include-…` — task/grip/include hover
- `xanatoo-146.*-org-mode-…` — org-mode subset
- `xanatoo-147.*-tabs-mdi-…` — tabs + MDI shared buffers
- `xanatoo-148.*-bugfix-mdi-…` — first MDI bugfix pass
- `xanatoo-149.*-bugfix-soft-…` — soft-window shared-buffer fixes
- `xanatoo-150.*-build-soft-links-…` — soft links / tab close
- `xanatoo-151.*-large-doc-perf-…` — large-doc performance
- `xanatoo-152.*-initial-layout-size-…` — initial layout width
- `xanatoo-153.*-layout-loop-guard-…` — layout loop guard
- `xanatoo-154.*-diff-nav-tabs-…` — diff/nav/tabs
- `xanatoo-155.*-browse-edit-toolbars-…` — dual toolbars
- `xanatoo-156.*-compact-edit-toolbar-…` — compact edit toolbar
- `xanatoo-157.*-tabs-icons-…` — tab flicker + icon fallbacks
- `xanatoo-158.*-icon-load-fallbacks-…` — icon load
- `xanatoo-159.*-diff-demo-crash-…` — diff demo crash
- `xanatoo-160.*-r36s-portmaster-…` — R36S port
- `xanatoo-161.*-flake-platforms-…` — flake platforms
- `xanatoo-162.*-r36s-build-fixes-…` — SDL/C++17
- `xanatoo-163.*-r36s-sdl-2.0.20-…` — (reverted)
- `xanatoo-164.*-r36s-eoan-imgui-…` — eoan SDL + ImGui legacy
- `xanatoo-165.*-r36s-polish-notes-…` — polish notes
- `xanatoo-166.*-ui-scale-gamepad-…` — UI scale / gamepad
- `xanatoo-167.*-virtual-keyboard-…` — virtual keyboard
- `xanatoo-168.*-stick-cursor-…` — stick cursor
- `xanatoo-169.*-stick-cursor-polish-…` — stick cursor polish
- `xanatoo-170.*-sprite-cursor-ui-font-…` — sprite cursor + UI font
- `xanatoo-171.*-stick-separate-alpha-…` — stick separate + alpha
- `xanatoo-172.*-ui-font-rollback-…` — ui font rollback
- `xanatoo-173.*-dual-cursor-fixed-font-…` — dual cursor + fixed font
- `xanatoo-174.*-proggyclean-ui-font-…` — proggyclean attempt
- `xanatoo-175.*-restore-pre-r36s-ui-font-…` — restore attempt
- `xanatoo-176.*-font-atlas-surface-geom-cursor-…` — font atlas + geom cursor
- `xanatoo-177.*-r36s-org-gemini-examples-…` — examples in-pane + gemini TLS
- `xanatoo-178.*-fix-stale-node-crash-…` — soft-link node crash
- `xanatoo-179.*-no-abort-invalid-node-…` — no-abort invalid node
- `xanatoo-180.*-harden-nav-layout-caret-…` — nav/layout caret harden
- `xanatoo-181.*-ssl-gamepad-tab-soft-…` — ssl/gamepad/tab
- `xanatoo-182.*-image-key-caret-collect-…` — image key/caret collect
- `xanatoo-183.*-compact-gemini-font-detach-…` — compact/gemini/font
- `xanatoo-184.*-stale-caret-mutate-guard-…` — stale caret mutate
- `xanatoo-185.*-hit-test-invalid-glyph-…` — hit-test invalid glyph
- `xanatoo-186.*-move-serialize-bounds-…` — move/serialize bounds
- `xanatoo-187.*-doc-mutate-outline-…` — doc mutate/outline
- `xanatoo-188.*-clamp-windows-under-chrome-…` — clamp windows under chrome
- `xanatoo-189.*-block-grip-left-gutter-…` — block grip gutter
- `xanatoo-190.*-nostr-threads-…` — Nostr v1 threads
- `xanatoo-191.*-nostr-profiles-multirelay-…` — Nostr profiles/multirelay
- `xanatoo-192.*-welcome-nostr-links-…` — welcome Nostr links
- `xanatoo-193.*-nostr-connect-resilience-…` — nostr connect resilience
- `xanatoo-194.*-fix-nostr-string-literals-…` — fix string literals
- `xanatoo-195.*-nostr-recent-firehose-…` — nostr:recent firehose
- `xanatoo-196.*-fix-query-recent-…` — on origin (add missing query_recent + seed WS carry)
- `xanatoo-197.*-nostr-message-body-…` — on origin (Message body as child Paragraph; real reply-to only)
- `xanatoo-198.*-reddit-json-…` — prior (Reddit .json listings/posts)
- `xanatoo-199.*-reddit-welcome-warn-…` — on origin (welcome links + unused-var warning)
- `xanatoo-200.*-reddit-403-oauth-…` — prior (403 hardening + optional OAuth)
- `xanatoo-201.*-fix-reddit-compile-…` — on origin (oauth parse + children literal)
- `xanatoo-202.*-lemmy-api-…` — prior (Lemmy API v3)
- `xanatoo-203.*-lemmy-post-links-…` — on origin (title/comments/community hyperlinks)
- `xanatoo-204.*-lemmy-comment-list-…` — prior (comment/list API)
- `xanatoo-205.*-lemmy-comment-thread-…` — prior (path → alt indent)
- `xanatoo-206.*-readme-screenshot-…` — prior (welcome PNG in README)
- `xanatoo-207.*-shared-https-json-…` — prior (extract https + json_min)
- `xanatoo-208.*-gemini-shared-tls-…` — prior (Gemini TLS + main URL helper)
- `xanatoo-209.*-nostr-shared-ssl-…` — prior (Nostr SSL init + small cleanups)
- `xanatoo-211.*-fix-remote-url-capture-…` — prior
- `xanatoo-212.*-shared-string-helpers-…` — prior
- `xanatoo-213.*-nostr-json-min-…` — prior
- `xanatoo-214.*-finish-remote-open-…` — prior
- `xanatoo-215.*-unit-tests-…` — prior
- `xanatoo-216.*-expand-unit-tests-…` — prior
- `xanatoo-217.*-more-unit-tests-…` — prior
- `xanatoo-218.*-sexpr-unit-tests-…` — prior
- `xanatoo-219.*-more-markup-tests-…` — prior
- `xanatoo-220.*-nix-develop-helpers-…` — prior
- `xanatoo-221.*-layout-virtualization-…` — this delivery
- `xanatoo-224.*-fix-fold-compile-…` — prior
- `xanatoo-225.*-brainstorm-doc-…` — prior
- `xanatoo-237.*-epub-import-…` — prior
- `xanatoo-238.*-fix-compile-order-braces-…` — prior
- `xanatoo-239.*-backlinks-unused-vars-…` — prior
- `xanatoo-240.*-epub-sanitize-calibre-html-…` — prior
- `xanatoo-241.*-view-display-settings-…` — prior
- `xanatoo-242.*-outline-jump-reliable-…` — prior
- `xanatoo-243.*-fix-view-settings-scope-…` — prior
- `xanatoo-244.*-virt-drop-hints-undo-load-…` — prior
- `xanatoo-245.*-outline-jump-to-top-…` — prior
- `xanatoo-246.*-section-focus-mode-…` — prior
- `xanatoo-247.*-toolbar-linespace-measure-…` — prior
- `xanatoo-248.*-polish-view-menus-sqlite-…` — prior
- `xanatoo-249.*-polish-focus-view-constants-…` — prior
- `xanatoo-250.*-outline-scroll-box-top-…` — prior
- `xanatoo-251.*-classic-scrollbar-marks-…` — prior
- `xanatoo-252.*-scrollbar-page-hover-…` — prior
- `xanatoo-253.*-scrollbar-marks-virt-…` — prior
- `xanatoo-254.*-justify-scrollbar-gutter-…` — prior
- `xanatoo-255.*-justify-quality-gutter-…` — prior
- `xanatoo-256.*-wrap-width-test-clip-…` — prior
- `xanatoo-257.*-fix-tests-images-link-…` — prior
- `xanatoo-258.*-fix-tests-stb-include-…` — prior
- `xanatoo-259.*-fix-wrap-test-warning-…` — prior
- `xanatoo-260.*-fix-scrollbar-clip-wrap-…` — prior
- `xanatoo-261.*-rewrite-paragraph-wrap-…` — prior
- `xanatoo-262.*-context-menu-keep-sel-…` — this delivery

## Window chrome unification (partial)

Done: ImGui windows (Preferences / History / Bookmarks) now share the canvas
windows' look — square corners, 12px scrollbar with the `scroll_trough`
palette colours, 8px padding; Backlinks uses `help_pad` like all other
canvas windows.

Still different (decide later): ImGui windows use ImGui's title bar and a
triangular resize grip, canvas windows use `theme::draw_window_chrome`
(gradient title, ridged SE grip, maximize box). Real unification means moving
Preferences/History/Bookmarks to `FloatWindow` roles (dialogs vs tool windows
should then differ explicitly, e.g. title colour). Close box is on the right
everywhere (Gnome2 HIG). Check the grip is actually visible on narrow docked
windows (`resizable` is false when docked, by design).

Update: canvas windows share `window_client_rect` (app.hpp): the sunken well
under the title, left inset only, scrollbar flush at the right edge, and a
`help_grip_h` strip at the bottom for the resize grip (room for a future
horizontal scrollbar). Not yet done: History / Bookmarks (ImGui) vs Outline
should become the same `FloatWindow` kind of list panel; ImGui windows have
no bottom grip strip. Not checked visually — look at it in the running app.

## Wayback / WASM network (2026-11-13)

Done: `wayback:` refs, View → Old Version (archive.org) / Live Page, 404 banner
link (`docs/ARCHIVE.md`). Next: WASM `fetch` transport behind `https_request`
(emscripten_fetch, sync on worker threads, `-sFETCH=1`); CORS measured with
curl: Wikipedia REST, HN Algolia/Firebase and `archive.org/wayback/available`
are open, ordinary pages and `web.archive.org` snapshots are not. Then an
opt-in CORS proxy prefix setting (cors.dev or a self-hosted worker; the proxy
sees every URL).

Done (WASM fetch transport): `src/https_wasm.cpp`, Wikipedia / HN / web reader
verified in Firefox (Xvfb). Remaining: opt-in CORS proxy prefix; remote
images and downloads in the browser; WebSocket Nostr; `final_url` after
browser redirects.

## Digg native reader (2026-11-22)

Implemented `digg:` as a read-only forum service using the official Digg
MCP endpoint: all seven topics and Home, view selection, cursor paging,
recent-search queries, UUID post summaries and original source links.
Static JSON fallback for AI and Technology; no write, vote or login support.
Services menu, About, unified Digg search (`dg`) and documentation updated.
`xanatoo_digg_tests` runs
without SDL/TLS; live Digg network tests remain pending (network inaccessible
in this development environment). Cumulative Web handover bundle 290
includes this change from the original history. A live `digg:` request exposed
an MCP validation error: `digg_get_feed` rejects `limit: 30` (maximum 20).
Fixed by constructing the feed arguments in a tested pure helper with a
20-item limit (search remains at 30, within its documented 50-item maximum).
Reserve bundle 291 for this Web handover, then 292 for the next.

## Decoder exception containment (2026-11-22)

Report: after an unrelated image 404, `nix develop -L . -c xanatoo-run`
aborted with uncaught `DJVU::GException`. No stack trace, so the exact
throwing library call is unconfirmed; the preceding 404 is not addressed.
`read_fixed_layout` now converts std and non-std decoder exceptions into a
regular page error; guarded detached page and image fetches always publish
completion; the thumtoo thumbnail callbacks do not strand pending requests
when an image decoder throws. Plain-data App/FetchShared/ImageFetchShared
continue to be consumed by polling systems; no new framework. The standalone
Digg offline tests can be rerun without networking. Full native build and
DjVu runtime reproduction require the Nix development environment (not
available in the Web container). Bundle 292 is the cumulative handover; next
number 293. If the abort recurs, capture `thread apply all bt` under gdb: a
DjVuLibre *internal* thread exception is not catchable at the caller.

## Digg MCP result ownership regression (2026-11-22)

User reported `digg:` failing with `Cannot load page: basic_string::_M_create`
after fixing the request limit. Investigation found a concrete memory safety
bug in `src/forum_digg.cpp`: `unwrap()` performed `reply = *result` where
`result` was a pointer into `reply`'s own JSON tree. That invalidates the
source during copy assignment for some nested result shapes. Reproduced an
ASan heap-use-after-free with a JSON-RPC result with regular fields; also
confirmed the newly added regression test fails under ASan with the old
`src/forum_digg.cpp` at `unwrap()` and passes with the fixed code. Decoder
now walks an unmodified JSON tree using a const `result` pointer and copies
only the extracted return value. Tests include variations of metadata field
order/count and a full 20-story page. Debug ASan/UBSan and GCC release
standalone Digg tests pass; GCC forum transport source builds. Nix is not
installed here, so full native application build and live MCP calls remain
unverified. Clang on this host's libstdc++ still rejects the pre-existing
recursive `Json` pair type in `json_dom.hpp` (not introduced by this change).
Favicon handling was not touched. Web handover bundle 293 supersedes 292.

## Digg editorial copy in native post view (2026-11-22)

After the memory-safety fix, `digg:post/UUID` loaded, but some posts displayed
only their Sources. The converter recognized only four flat text keys, although
Digg's post pages distinguish teaser, TLDR, and editorial copy. Add bounded,
explicit text-field mappings for flat post fields, known nested copy/story
records and copy alongside `post` in the MCP detail envelope. Render intro,
TLDR and editorial body ahead of sources; avoid duplicating identical text;
show an explanatory note when the post lacks copy. Source excerpts remain
under Sources. Digg does not distribute full original articles through MCP;
following a Source should use the existing web reader. Tests exercise flat,
nested, array-of-paragraph, envelope and absent-copy variants. Release,
ASan and UBSan standalone Digg tests passed locally. No live MCP response or
full Nix application build was possible in the sandbox (no network or Nix).
Bundle 294 supersedes 293; reserve 295 next.

## Digg native page polish (2026-11-22)

Re-read Digg `https://digg.com/llms.txt` and published MCP tool descriptions:
Digg posts are summaries of events with attributed X/web Sources, not mirrors
of publishers' full text. Home defaults to Trending; topics to Top, with
Best/Hot/Newest available. Search uses an opaque `nextCursor` and only covers
recent posts (90 days), while post sources have `nextSourceOffset` and may be
partial. Align the native renderer with those semantics: compact one-summary
feed entries, distinct topic/view nav rows, proper default selection, Digg
Score / source counts / update times when present, one article headline,
separate Digg editorial text and grouped source title/author/outlet/date/
excerpt Article nodes, explicit web link for additional sources. Accept search
cursor pages without inventing numbered pages; keep the request arguments
small and tested. Restrict "View on Digg" links to actual digg.com URLs.
The offline structural, search, pagination and sanitizer regressions validate
these shapes; there is still no direct network access or Nix available in the
Web container, so full live API and Nix app tests remain for local follow-up.
Favicon handling is deliberately unchanged. Cumulative handover 295
supersedes 294; reserve 296 next.

## Digg document layout refinement (2026-11-22)

User found previous page layout too cluttered; do not spend time on new
pagination. The earlier UI built a separate large `Header` for *every* story
and source and put sorting controls under the Thread title. Reworked the pure
JSON-to-Document mapper: a single Thread headline, body-sized bold links for
feed stories and source citations, source excerpts kept with the correct
attribution, concise preview text with UTF-8-safe clipping only on feed pages,
a quiet score/date line without repeated source-author statistics, and
editorial intro/brief/body without extra oversized heading bands. Topic and
sorting controls share the existing Chrome region. Supplied an optional
`styles/digg.xss` editorial look and made `service:digg` a valid style-pin
key (explicit, not imposed over the reader's current theme). Added layout
structure, empty-metadata, and UTF-8 clipping tests; retained previous API
and existing pagination untouched. GCC optimized regression tests and
AddressSanitizer + UndefinedBehaviorSanitizer tests pass for the final mapper.
The `digg.xss` source parses as one stylesheet form. Full stylesheet load,
SDL visual review and the Nix application build still need Nix/FreeType/SDL
in the development environment. Web handover bundle 296 supersedes 295;
reserve 297 next.

## Digg missing media and content audit (2026-11-22)

User pointed out that the native reader silently dropped thumbnails and other
post metadata. Confirmed by inspecting `forum_digg.cpp`: no Digg `Image`
nodes were created. Digg's HTML web pages contain featured/related imagery,
fuller Digg-authored articles, Useful links, tags, engagement signals and
native comments. The **published MCP documentation does not promise all of
these fields**, so website/API parity cannot be claimed without a real MCP
capture. Implemented shallow, explicit mapping for thumbnails and featured
images (normal xanatoo image system; alt, credit, originals; video URL not
misused as image), structured Digg editorial sections, useful links, related
stories, entity tags, source-author counts, rank and *clearly labelled*
aggregated source engagement metrics. No new pagination or favicon changes.
Synthetic fixtures cover feed/post media, invalid/over-nested URLs, structured
copy and sparse payloads. The app still cannot retrieve comments when MCP
does not supply a discussion array; contributor avatars and web-only article
content remain outside the native reader. Live API verification and visual
SDL/Nix review still required on a networked machine.

## Digg source-media fallback and citation links (2026-11-22)

Continue from bundle 298; no pagination or favicon work. Reviewed Digg's
published `llms.txt` and MCP connection guide. The public read-only MCP
contract does not promise media fields or native comments. Added fallback
from post-level images to explicit image/poster metadata on attributed
Sources (up to the first 24 supplied Source records), preserving image alt
text and publisher credit; feed thumbnails use the existing right-float image
node, while post images use the existing article image node. Source citations
now expose explicitly supplied image/video/audio links as compact metadata
instead of silently dropping attachments. Fixed the Digg field selector:
`list_field` must keep looking when the first named key is not an array
(`media` object coexisting with `attachments` array). Hardened video/MIME
handling so playback URL is never used as a thumbnail. No new UI systems or
C++ classes. Expanded offline synthetic-response fixtures cover source
attribution, nested posters, simultaneous media/attachments, source-only
image fields, media links, invalid URLs and video-only payloads. Live MCP
schema and full SDL visual review remain unverified in this environment.
Web handover bundle 299 supersedes 298; reserve 300 next.
