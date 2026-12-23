# App structure and view rules

Developer notes split out of `AGENTS.md` (which keeps the short list of
rules). Read this before touching views, panes, tabs, windows, docks,
navigation, buffers, prompts or drafts.

## Source layout (app = world + systems)

`main()` only creates the SDL window/renderer and loops `run_frame`.
All state is the plain-data `xanatoo::app::App` (`include/xanatoo/app.hpp`);
behaviour is free functions ("systems") taking `App&`:

| File | System |
|------|--------|
| `app_init.cpp` | build initial world, shutdown |
| `app_events.cpp` | `handle_event` → one `on_<sdl_event>` per event type |
| `app_frame.cpp` | frame stages: sync size, relayout, `run_chrome` (UiState + `execute_command`), draw panes, overlays |
| `app_scrollmarks.cpp` | scrollbar markers: `scroll_markers` collects a view's `ScrollMarker`s (sections from `scroll_section_marks`, fresh items, bookmarks, annotations, find hits, selection, reply target) every frame; `draw_scroll_markers` paints point symbols in a lane on the document side of the range lines, with half-triangle selection caps across the `kSbMarkW` strip and a `kSbMarkGap` gap next to the track (`scroll_marker_strip_x`, inside `kSbLayoutGutter`); `scroll_marker_at` is the one hit-test for `Hover::scroll_marker`, the hand cursor, the tooltip (`scroll_marker_tip`), the `@scroll-marker` help key and the click (`jump_to_scroll_marker` → `select_bookmark` / `select_annotation` / a find hit / the selection / `jump_to_node`) |
| `app_passage.cpp` | the passage a view shows (`docs/PASSAGES.md`): selectors of the address are view state on `Pane`, `pane_address` / `pane_cut` / `apply_locator`; pure address parsing in `locator.hpp` |
| `app_chrome.cpp` | status line (`compute_status` is pure data → `draw_status_bar`), floating window frame, client scrollbar |
| `app_windows.cpp` | floating windows (`FloatWindow`, role = Help/Outline/Backlinks/Sitemap/Page/History/Styles/Document): one z-stack, shared hit-test / drag / resize / scroll / draw |
| `app_softwin.cpp` / `dock_slices.hpp` | docked panel geometry: adjacent panels in a side column or top/bottom band have persisted relative `dock_share` sizes; drag the separator between them to resize, independently of the dock's outer width/height handle |
| `service_bar.cpp` | the service strip of an address (`service_bar`, pure; dispatches to `hn_service_bar` / `forum_service_bar` / `nntp_service_bar`); the app keeps it per view in `Pane::service` (`pane_service_bar`, `pane_head_h`), `Ui::service_bars` centers the controls above the accent rule and aligns the search field with the navigation buttons — docs/UI.md "Service strips" |
| `search.cpp` | search engines (built-in table + user `search.sexp`), the `search:<engine>:<query>` address, query encoding, Ctrl+L keywords — pure, `search.hpp`, `docs/SEARCH.md` |
| `opensearch.cpp` | a site's OpenSearch description → engine (`parse_opensearch`, `engine_sexp`, `save_user_engine` to `search.sexp`, worker-thread `fetch_opensearch`), `opensearch.hpp` |
| `page_links.cpp` | what a web page declares in `<link rel>`: icons, next / prev / contents …, OpenSearch, canonical (`safe_canonical`), hreflang, language names, Accept-Language value — pure, `page_links.hpp`, `docs/dev/CONTENT.md` "Page links" |
| `search_results.cpp` | JSON search engines → Markdown result documents (`search_results_markdown`, pure; `search_fetch` needs HTTPS): wikipedia / hn / archive / gutendex / lemmy / bluesky mappers; link text is literal in our parser, only brackets are changed |
| `app_search.cpp` | search bar state (`App::search`, engine = `ViewSettings::search_engine`): show / toggle / select engine / `run_search`; the ImGui field is in `ui.cpp` (right end of the icon row when the buttons leave room, otherwise right of the location field; the bookmark icon is on the location row, in front of the address); "Add …" OpenSearch engines (`add_search_engine_from` / `poll_search_engine_adds`); preferred languages → Accept-Language (`set_preferred_languages`) |
| `app_softwin.cpp` | window placement: `Dock` (None / Left / Right / Max) for every role — `dock_window` / `undock_window` / `toggle_maximize`, `place_windows` derives docked geometry, `dock_column_w` is what `layout_panes` leaves out |
| `app_dragdrop.cpp` | link and page drags (press → click or drag, drop on a view, Esc cancels, accept / refuse cursor from `drag_cursor.cpp`), drops from files / text / another xanatoo onto the view under the pointer; platform part in `drag_drop.cpp` (X11 XDND source and xanatoo-address receiver), payload and MIME types in `drag_payload.cpp` |
| `app_focus.cpp` | keyboard focus: `key_owner`, `focus_panel` / `focus_document` / `focus_at`, `sync_focus` with ImGui; `open_panel` maps a role to its window |
| `app_touch.cpp` | touchscreen gestures: tap → click, drag/fling scroll (speed from the touch event's timestamp, `touch_scroll.hpp`; a relayout during the pan or the fling keeps that delta and adds only the anchored caret's height change), long press (on the 500 ms timer, finger still down) selects the word and opens the context menu, dragging on closes it and extends the selection; on ImGui chrome (`TouchMode::UiHold`) a held touch becomes an ImGui right click via `Ui::touch_long_press`, which also releases ImGui's touch-synthesised left button so the lift clicks nothing; pinch: pane text zoom; on a single gallery image pan, swipe to step, pinch zoom; two fingers either side of a tile divider, dock split or docked panel edge grab that gutter and drag it (search from the fingers' midpoint outward: `segment_hit_near_middle` in `touch_gutter.hpp`; the gesture starts the gutter drag directly, including over the tile badge or diff track, then shares the mouse motion and release path; a first finger on an embedded ImGui control can also start the gesture, which cancels the synthesized click; `cancel_press` drops a native drag the first finger started), one finger on any of those gutters drags it directly; a finger holding a free window's title plus a second finger anywhere span the window (`TouchMode::FloatSpan` → `float_span_begin` / `_motion` / `_end` in `app_windows.cpp`; each edge follows the finger on its side, `span_axis` in `touch_span.hpp`), lifting the second finger resumes the title drag; lifting the last finger calls `pointer_leave` (no hover until the next motion, ImGui included via `UiState::pointer_away`). SDL mouse events synthesized from a finger are tagged as a touchscreen in `imgui_sdl3.cpp`: tab items overlap their close button, and ImGui drops a click that arrives on that overlap's first hover frame, which is every tap when the events are tagged as a mouse |
| `app_zoom.cpp` | text zoom (`docs/ZOOM.md`): per-view steps by `ViewSettings::zoom_scope` (shared / site `zoom.conf` / tab `DocBuffer::zoom`), own steps of the Context and Help panels, the `zoom_font_pool` of `FontSet`s per size and `FontScope`; a `LayoutResult` carries its `fonts` — measure relative to a layout with `layout_fonts(app, layout)` / `renderer.glyph_extents(layout)`, never `app.fonts` |
| `app_buffers.cpp` / `app_view.cpp` / `app_nav.cpp` / `app_softwin.cpp` / `app_prompts.cpp` / `app_pointer.cpp` | document buffers, scroll/fold/outline, URL history + bookmarks, floating windows, minibuffer, cursor/gamepad; the Heading Outline (`draw_outline_panel`) paints where the focused view is scrolled: `outline_row_at` (`outline_place.hpp`) maps the viewport through each heading's document span onto the rows, a bar covers the visible stretch and a triangle tracks the top; the context menu's Author submenus (`collect_context_authors` / `context_author_action` in app_nav.cpp, from `attribution_of` / `nodes_by_agent`) |
| `app_fetch.cpp` | background page fetches (`FetchJob` on a worker thread → `poll_fetches`), page cache, loading indicator; a Navigate job remembers its view's buffer (`FetchJob::buf`), and `retarget_fetches` hands it to that tab when the view switched tabs meanwhile |
| `snapshot.cpp`, `object_store.cpp`, `doc_codec.cpp` | page snapshots (docs/HISTORY.md "E"): content-addressed objects, the lossless document codec, `snapshots.sqlite`, `snap:ID/URL` refs; captured in `finish_fetch`, shown by `fetch_page` when asked through `App::open_snapshot` (set by `nav_go` / History `open_line`, taken by `start_fetch`); `NavHistoryEntry::snapshot` via `note_entry_snapshot`; bookmarks pin theirs (`sync_bookmark_pins`) |
| `app_images.cpp` | remote (http/https) images: worker downloads of what `ImageCache` queued → the URL cache (`url_cache.hpp`, `cache_dir()/urls/`); an answer that is a web page switches its gallery view to that page (`gallery_image_was_page`), relayout on completion and on finished thumbnails (`poll_images`); cache pruning at startup |
| `images_thumtoo.cpp` | `image_backend.hpp` over vendored thumtoo (`XANATOO_THUMTOO`): libvips decode, thumbnails composed from the shared tile cache |
| `app_reading.cpp` / `reading.cpp` | reading trail (`docs/READING.md`): `update_reading` samples the live views every 250 ms after the scroll is applied, credits the units on screen (units cached per buffer, rebuilt a second after edits stop), keeps `ReadingState::docs` by page address and writes deltas to the side store every 15 s and in `app_shutdown`; `draw_reading_strip` paints the scrollbar after-image under the marks, placed by `scroll_block_y` (the estimated block tops of the scrollbar ticks); `continue_reading` (Go menu) jumps to `reading_continue` from the stored reading position, `offer_continue` flashes the hint for a page opened at its top, `reading_outline` gives the outline's per-row fractions and `reading_progress` the History "% read" (from `reading_docs`); `note_speech_heard` (called by `update_speech` when a sentence's clip ends) credits spoken text, `draw_reading_pages` (from `draw_page_chrome`) draws a paged view's trail under the page slider; `reading_menu_at` (from `pointer_right_down`, before the document menu) opens `Ui::open_scrollbar_menu` on a scrollbar or page bar, `reading_costs_changed` applies a new reading speed; `credit_media` credits the Media panel's file in 10 s buckets, `reading_resume_at` (from `play_audio`) resumes it, `draw_media_trail` draws its seek bar strip; `hinted_units` weights the caret's and the moving pointer's unit, `sample_pace` learns the reader's pace (side store `reading_pace`, applied by `apply_reading_pace` with Learn from My Reading), `draw_reading_margin` (from `draw_pane_overlays`) paints the optional margin bars, `mark_outline_section` serves the outline row menu (`right_click_outline` in `app_windows.cpp` → `Ui::open_outline_menu`) |
| `app_speech.cpp` / `speech_synthesis.cpp` | speech cursor, sentence ranges, spoken/unspoken highlight and timeline; Follow keeps the spoken line in the upper third of its view; its pane shows a red hatched track and a chevron thumb. Pull the thumb vertically past the release threshold to turn Follow off and continue dragging from the same reading position. The tooltip shows the gesture and progress; per-author voices (sentence speaker → `speech_cast.hpp`); structure cues (sentence role → tones, pauses and tempo spliced into the clip, `speech_cues.hpp`); Piper on Linux and system speech on Android; uses its own panel and shares the Media audio engine; the panel's right-click **Show Spoken Text** hides its copy of the spoken sentence (`speech_text` in `view.conf`); keeps reading while its view shows another tab or the page's gallery (`SpeechReader::away`; a passage change while the text is on screen still stops it) |
| `app_audio.cpp` / `audio.cpp` | sound player (`App::audio`): links to MP3 / FLAC / Ogg Vorbis / WAV play from `navigate_pane`; worker load, SDL audio callback through `sdl::AudioOut`, controls in the Media panel (`WindowRole::Media`) and Go → Sound; see `docs/dev/CONTENT.md` "Audio" |
| `media.cpp` / `media_ffmpeg.cpp` / `media_android.cpp` | video and backend audio formats (`media.hpp`): address tests, the decode-ahead pipe (`MediaPlayback`), FFmpeg (desktop) and MediaCodec (Android) sources; shown by `app_audio.cpp` in the Media panel; see `docs/dev/CONTENT.md` "Video" |
| `app_collection.cpp` | collection view state (layout / size / sort), card and image-link clicks → the page's `\|gallery\|item:N` |
| `app_gallery.cpp` / `gallery.cpp` | gallery views (`docs/PASSAGES.md` "Gallery"): `\|gallery` grid is a derived Collection in `Pane::source_doc` (built by `apply_gallery_locator` in `app_passage.cpp`, items by pure `gallery_items`); `\|gallery\|item:N` draws one image into the pane rect with view-local zoom / pan (`Pane::gallery`, `pane_image_view`). Stepping replaces the history entry. No window-wide overlay. `Pane::has_images` (set with the layout, from `document_has_images`) puts a gallery icon in the address bar |
| `app_drafts.cpp` | unsaved edits → drafts in the revision store (`revstore.hpp`): autosave, restore on load (`attach_draft`), save / revert, `drafts:` page |
| `app_about.cpp` | `about:` page (Help → About): services, document formats, images (thumtoo / libvips loaders, MuPDF / DjVu) and libraries of this build, gathered from the feature switches and runtime versions; `about_markdown` (`about.hpp`) formats it. New services and user-visible optional deps get an entry there |
| `app_report.cpp` | startup report on stderr (gamepkgstd `LOGGING.md`): version / build / compiler, features, system, SDL / loader env, each library's runtime vs built-against version and the mapped file, video, renderer + GL strings, controllers with the mapping SDL applies, directories. New libraries get a line there too; choices made while loading (fonts, icons, style, ImGui render path) are logged where they are made, as `topic: details` on stderr |
| `app_find.cpp` | find and replace in the focused view: `find_retype` (typing searches from `Prompt::origin`, so a match that still fits stays), `find_step`, `find_replace_one` / `_all`, `find_hits` (cached per view: highlight ranges, count and scrollbar ticks), the bar's geometry (`find_bar_h` / `find_bar_rect`); the search itself is `find_next` / `find_prev` / `find_all` in `editor.cpp` (case folded, matches may cross spans) |
| `app_footnotes.cpp` | footnote overlay: notes of on-screen `FootnoteRef` marks laid out in a strip at the pane bottom (`FootnoteOverlay` per pane), in as many columns as the text column fits (min 18em each, whole notes balanced by height via `balance_columns`), leaving out the last notes when their marks would sit under the strip (`fit_footnote_strip`: marks top to bottom, the most leading notes whose height keeps shown marks above and the rest under the strip, from the scroll position alone so there is no resize feedback), on a sheet a shade off the paper under a thick rule; links in notes hover, follow, middle-click into a tab and take the right-click link menu like page links; nothing of the page under the strip is hovered or targeted (`footnote_overlay_link` hit-tests `FootnoteOverlay::doc`; `Hover::link_in_footnotes` marks the hovered link as the strip's; `follow_link_hit` in app_events.cpp is shared with page clicks), a click elsewhere jumps to the note; `hovered_footnote` (mark under the pointer) is washed in the style's `mark` colour here and in the Context panel (`App::context_footnote`) |
| `app_quotes.cpp` | quote links in threads (`docs/QUOTES.md`): `quote_links_of` (`view_quote_links` for a view; also used by `attribution_at` for authors of quotes) caches `find_quote_links` per buffer (`DocBuffer::quotes`, keyed on `DocBuffer::doc_gen`), margin arrows on linked quotes (`quote_icons` / `quote_icon_at`), dotted underline under quoted originals, context menu jumps both ways (`App::context_quotes`, `UiCommand::JumpQuote`); `refresh_context_panel` fills the Context panel from the hover (quote, link, unlinked image, transclusion). Pictures (an image link's target, or an image that is no link) set `App::context_image_src` / `context_image_base` and are drawn fitted by `draw_context_image` (app_gallery.cpp, the gallery's single-image look), not laid out. A laid-out page takes clicks (`press_context` in app_windows.cpp): links open in the focused view via `follow_context_link` / `context_link_target`, resolved against `App::context_address` (the page `context_doc` came from; set wherever it is loaded, also in app_fetch.cpp); other presses select text (`App::context_sel`, Ctrl+C / Ctrl+A in `handle_context_key`). Its right-click menu (`open_zoom_menu` with a page) has "Open in Current Tab" (`OpenInView`) and "Open in New Tab" for `context_page_address` (the page, the page still loading, or the picture's file / URL; a new tab for it via `OpenImageInTab`). An in-page link to a thread message (HN's "parent", `#id:N`) sets `App::context_message`: the panel washes and outlines that card (up to its first nested reply) and `draw_context_window` ties it to the hovered link with the quote connector curve (`draw_connector` in app_frame.cpp) |
| `app_page.cpp` | Page panel (`WindowRole::Page`, `PagePanel`, Ctrl+Alt+P): navigation / sidebar Chrome (`margin_chrome`, found at any depth) of the focused page and service links from `focused_page_info` as link rows in a dockable tool window; while it is open the panes leave those regions out (`LayoutEngine::set_hide_panel_chrome`, set by `update_page_panel`) |
| `app_events.cpp` / `app_windows.cpp` / `ui.cpp` | Reply panel (`WindowRole::Reply`): right-click a semantic Message card → Reply…; `App::reply` holds the target and Markdown draft, the ImGui multiline editor overlays the custom dockable frame, and `app_frame.cpp` paints an amber card wash/scrollbar mark. Mock only; never posts or handles accounts (`docs/REPLIES.md`) |
| `app_revisions.cpp` / `revstore.cpp` | Dockable Document Revisions tree (`WindowRole::Revisions`) follows the focused document. Mouse and keyboard selection flush pending edits, move the persisted working pointer, and refresh views around their existing scroll anchors. The next autosave appends to the selected node. Local-day dividers are visual rows. Snapshot sizes come from SQLite metadata. Visible revisions get bounded parent comparisons cached by revision ID. The lock in the URL bar switches between an editable document and its read-only snapshot. The row menu opens two read-only `db-revision:` tabs in Compare mode. The two panes’ revisions are marked in the tree. Selecting a revision changes the focused pane’s snapshot address (`docs/REVISIONS.md`) |
| `app_windows.cpp` / `ui.cpp` | Annotations panel (`WindowRole::Annotations`): **native** dockable `FloatWindow`, not a standalone ImGui window. ImGui only supplies the rich editing widgets clipped to its client area, as with Reply; annotation revisions remain independent of document history |
| `app_windows.cpp` / `ui.cpp` | Bookmarks panel (`WindowRole::Bookmarks`): native dockable `FloatWindow`, not a standalone ImGui window; the bookmark list and actions are ImGui widgets inside its client. Preferences remains a separate settings dialog |
| `app_subscriptions.cpp` / `subscriptions.cpp` | Subscriptions panel (`WindowRole::Subscriptions`): a dockable persistent read-only watchlist for any fetchable address (`subscribable_source`: everything `remote_fetch_supported` accepts except `snapshot:`). Reuses `FetchPurpose::Subscription` workers with two concurrent checks and staggered automatic requests; compares stable item IDs, the chrome-free HTML conversion’s XML fingerprint, or (no items) a `doc:` fingerprint of the whole native XML for unread counts. `state_dir()/subscriptions.txt` stores the rolling item list, counts, intervals and check times. A successful check also keeps the page (`page_cache`, held past the five-minute preview TTL, and a pinned snapshot) so the menu opens that copy without another fetch. See `docs/SUBSCRIPTIONS.md` |
| `app_windows.cpp` / `ui.cpp` | Menu panel (`WindowRole::Menu`, `App::menu_panel` = menu name, `menu_win`): a torn-off main menu. `menu_body(name)` in `Ui::begin_frame` draws the items of the bar popup and of the panel alike (`kMainMenus` lists the names); the popup's tear-off handle or a middle click on its title sends `UiCommand::TearOffMenu` with the popup rect in `UiFrameResult::tear_*`, and `tear_off_menu` lines the free panel's client up with it. Session keys `menu.*` |
| `ui.cpp` | Download confirmation, Preferences and Credentials share `begin_panel_dialog` for panel-style title strips and left close controls. ImGui owns dialog placement, focus, and stacking. |
| `ui_panel_layers.hpp` / `src/ui_panel_imgui_order.hpp` / `ui.cpp` | Embedded ImGui panels are classified by exact root/child names, drawn after their native FloatWindow, and reordered for ImGui hit-testing in `float_stack` order. Native foreground frames mask obscured editor mouse events; popups/menus/dialogs remain foreground. See `docs/UI.md` |
| `app_certs.cpp` | Gemini certificates: `GeminiSiteCert` per server met this session (`App::gemini_certs`), address-bar site icon (`cert_ui_state`), dockable Certificates panel (`WindowRole::Certificates`; ImGui body in `ui.cpp`) to view, accept / keep a changed certificate, or forget a pin (`gemini_tofu_list` / `gemini_tofu_forget`) |
| `app_frame.cpp` / `ui.cpp` | Cookies panel (`WindowRole::Cookies`): follows the focused HTTPS page by default, browses other origins from the shared jar, and displays a header preview and the latest cookie names sent. Values start hidden. Site and per-cookie controls run through `execute_command`; the open panel refreshes its snapshot twice a second so CLI imports appear while the app is running. |
| `app_identity.cpp` | Identities panel (`WindowRole::Identities`, `IdentityPanel`; ImGui body in `ui.cpp`), one tab per protocol, the data stays separate. The tab follows the focused page (`IdentityPanel::section`, set once per page-kind change; a tab click reports `UiCommand::IdentitySection`). Gemini tab: client certificates to create, use on a page / site, switch, rename, delete; `note_gemini_identity` opens it on status 60/61/62; store and scopes in `gemini_identity.cpp`. Nostr tab: watch-only accounts in `nostr.sqlite` (`nostr_command`, `refresh_nostr_identities`); `show_identities(app, section)` |
| `app_hoverhelp.cpp` / `ui_help.cpp` | Help panel (`WindowRole::HoverHelp`, `HoverHelp`, Shift+F1): explains the GUI element under the pointer. ImGui widgets via ImGui's item hooks (`Ui::hover_item`), canvas chrome via `hover_help_key_at` with the action's own hit-tests; texts in the pure `ui_help.cpp` table. See `docs/UI.md` "Help panel" |
| `app_sitemap.cpp` | Sitemap panel (`WindowRole::Sitemap`, `SitemapPanel`): site tree of the focused page's host, one `SiteCache` per host loaded on a worker thread; "Page" opens `sitemap:host`; also `focused_page_info` (the focused page's `<link rel>` facts and feeds, `App::page_info`) and `focused_canonical` |
| `app_related.cpp` / `related_sites.cpp` | Related Sites panel (`WindowRole::RelatedSites`, `RelatedPanel`; Panels / Go menus): similar websites of the focused page's site, asked once per host on a worker thread while the panel is open (`update_related_sites`), kept for the session (64 hosts). ImGui list in `ui.cpp`; click opens in the focused view, middle-click / context menu a new tab. "Follow page" off (`RelatedPanel::follow`, session `related-sites.follow`) holds the list on the shown site while its rows are explored. Formerly "Recommendations" (session key `recommendations.open` still read). Sources in `docs/dev/SERVICES.md` |
| `app_downloads.cpp` / `download.cpp` | Downloads panel (`WindowRole::Downloads`): MIME/attachment routing, streaming files, live progress/cancel, and persisted completed-file history. A finished row's Open (or a click on the row) reads the file in xanatoo; Dir opens the folder; the right-click menu copies the path. On Android, `pump_download_publishing` copies the finished file into the system Downloads collection and posts the download notification (`docs/DOWNLOADS.md`). `https_get_follow_stream` decodes HTTP transfer chunks without buffering binaries |
| `http_url.cpp` / `https.cpp` | Scheme-preserving URL parsing/redirect resolution plus HTTP/1.1 over plain TCP (`http://`) or TLS (`https://`); historical `https_*` entry points accept both; parser is tested without network dependencies |
| `catalog_credentials.cpp` | `catalog-credentials.conf` in `config_dir()` holds the optional IGDB/RAWG/TMDB/Discogs keys; private 0600 Unix writes, environment overrides, loaded per fetch; Edit → Credentials is the unified editor for catalog keys and Reddit OAuth (see `docs/SEARCH.md`) |
| `reddit_credentials.cpp` | `reddit.conf` in `config_dir()` holds optional app-only OAuth credentials with private Unix permissions; `XANATOO_REDDIT_CLIENT_ID` and `XANATOO_REDDIT_CLIENT_SECRET` override only as a complete pair, read on each fetch; Edit → Credentials provides masked editing, save, clear and official signup links (see `docs/REDDIT.md`) |
| `app_pages.cpp` | paged reading (`docs/PAGED.md`): `Pane::paged` / `PageView`, `paginate_pane` (called by `layout_panes`, cuts the layout with `paginate.hpp`), `page_turn`, page bar + edge zones + column rules (`draw_page_chrome`, `page_pointer_*`); while `pages.on`, `scroll_y` is a multiple of `stride`, `Pane::h` leaves out the bar, `sb_reserve` is 0 — use `pane_max_scroll`, `spread_at`, `page_goto_spread`, never pixel scrolling |
| `fixed_layout.cpp` / `fixed_layout_thumtoo.cpp` / `app_pagetiles.cpp` | PDF / DjVu / CBZ / CBR (`docs/FIXED_LAYOUT.md`): `read_fixed_layout` (thumtoo page list, sizes, outline; worker) → `fixed_layout_document` (pure: `NodeKind::Page` nodes in outline Sections). Page sizes come only from thumtoo, never guessed. `app_pagetiles.cpp` draws thumtoo LOD tiles over the raster each frame (`PositionedImage::page_w > 0`); paginate breaks before every page |
| `sheets.cpp` / `app_sheets.cpp` | the page viewer for page documents (`docs/FIXED_LAYOUT.md` "Page viewer"): `sheets.hpp` is pure (`sheet_pages`, `sheet_groups`, `layout_sheets` → `LayoutResult` + slots); `app_sheets.cpp` keeps `Pane::sheets` (`SheetView`: mode, fit / zoom, `scroll_x`, anchor), lays out instead of `layout_panes`' text path (`layout_sheet_pane`), draws the desk, handles wheel / drag / keys / pointer cursor / touch (`sheet_touch_pan`, `sheet_pinch`, from `app_touch.cpp`) and the page strip's `SheetSet` commands (`sheet_command`); per-document settings and last page in `state_dir()/pages.conf` (`App::sheet_memories`, `flush_sheet_memories`). While `sheets.on`, `pane_paged` is false |
| `math_parse.cpp` / `math_layout.cpp` / `math_font.cpp` | TeX math (`docs/MATH.md`): `parse_math` (TeX subset → `MathNode`), `layout_math` (TeXbook App. G on a `MathFace`, em units, y up) and the FreeType `MathFont` (MATH table, glyph rasters by glyph id, `draw_math`); `FontSet::math_font()` finds the font on first use. A formula is an `InlineKind::Math` span (`src` = TeX, `display`) laid out as an atom by `layout_paragraph` (`PositionedMath`); never draw math through `Font`. Pure parts are unit-tested with a fake `MathFace` |
| `app_split.cpp` | Trail-mode linked navigation: first-tile links open the second, second-tile links advance the trail; hover previews (`SplitPreview`, only with `ViewSettings::hover_preview`, off by default) |
| `theme.cpp` / `ui.cpp` | GTK2 Clearlooks-inspired grey and shared native/ImGui palette; BeOS-style title bars tinted per panel family (`theme::Tint` / `title_tint`, picked from the window role in `window_tint`, app_chrome.cpp): documents keep the yellow tab, navigation is blue, links teal, sites green, annotations lime, feeds / downloads orange, history / revisions amber, media red, bookmarks rose, social plum, style sheets violet, help mint, certificates steel; saturated while active, a faint hint on the grey strip when idle. Consistently sized window controls. **Regular panel buttons stay raised; toolbar actions are flat until hover.** The edit strip's lock and toggles without alternate graphics stay sunken while active (`tool_button(..., latched)` supplies the state *inside* the style stack); Split/Join and empty/filled Bookmark use alternate SVGs under `icons/svg/` and remain flat, including when active. Reload uses opposed green arrows. Native scrollbar thumbs use `theme::draw_scroll_thumb` (separate from button faces) for strong contrast; ImGui uses matching grab colours. `scrollbar_geometry.hpp` shares full-height, arrowless scrollbar thumb mathematics between paint and mouse paths |
| `style.cpp` | document style sheets (`styles/*.xss`, S-expressions): `DocStyle` roles → layout spacing/fonts/glyph colours + renderer decoration colours; `apply_style` in `app_view.cpp` |

`fetch_page_guarded` is the final exception boundary for detached page workers (also used in single-threaded WASM): exceptions from a parser, decoder or service complete `FetchShared` as an error, never leave a pending job or escape the thread. Remote image workers independently complete failed image requests on exception. The application state is still only changed by the frame-loop polling systems.

## Views, navigation, buffers, prompts, windows

View → Fullscreen (F11) hides the app chrome and, except on Android,
puts the window in borderless fullscreen (`sdl::set_fullscreen`). Leaving
restores the window unless `--fullscreen` or video fullscreen still holds
it. The document context menu offers Exit Fullscreen while this mode is
active. Open it with a right click or a touch long press.

View → Overscroll (`ViewSettings::overscroll`, `overscroll=` in view.conf,
on by default) extends a scrolling view past the last line until that line
sits about a third of the way down the pane (`kOverscrollPlace`, two thirds
of the way up). The extra room is a scroll tail (`scroll_tail` /
`scroll_lift` in `scrollbar_geometry.hpp`, applied by `pane_max_scroll`),
which Page Down, End and the wheel share. Below the page the view paints a
desk: the style's margin colour when the sheet has one, otherwise the paper
blended toward the chrome face with faint rules, and a shadow along the
bottom edge. The scrollbar track darkens past the page and a mark beside
the track shows where the page ends. Paged reading and the page viewer do
not overscroll. Speech Follow still adds its own tail when Overscroll is off.

A message fold uses the buffer's `folds` map even in edit mode. The
byline stays in place. Clicking the line beside a long message brings
the byline back if it is above the viewport. `hit_test_fold` takes
precedence over a block drag grip. `Hover::block_fold` identifies either
a list item or a message, and `block_fold_action` supplies the tooltip and
status line. Ctrl+Shift+F works at the saved text caret, reopening the
outermost folded message first. Find and jumps reveal the path to their
target. See `CONTENT.md` for the reply index.

Middle-clicking a source in the Subscriptions menu uses the same tab-opening
path as History and Bookmarks, and marks the subscription read.
Any other menu item or tool button that goes to a page opens that page in
a background tab on a middle click: `middle_cmd` (ui.cpp) sets
`UiFrameResult::in_tab`, and the frame hands `page_of_command` (Home, Up,
About, Drafts, Local documents, FORMAT.md, examples and the Services
guides under `docs/services/`, plain URLs) to `open_link_in_tab` instead of
running the command. Commands without a page do nothing then.
`open_link_in_tab` builds the generated pages (`about:`, `drafts:`,
`documents:`) itself (`*_markdown` builders), since they have no file to
resolve.
New subscriptions check every six hours by default. Existing subscriptions use
their saved intervals.

Document views: `App::panes[kMaxViews]` — slots 0 / 1 are the centre
(split), document windows own a slot from `kCentreViews` up
(`FloatWindow::view`, `alloc_view` / `release_view` / `close_doc_window`).
Every view has its own rect (`Pane::x/y/w/h`, centre rows from
`place_centre_rows`, windows from `place_windows`), so the whole pane path
(layout, raster, caret, editing, overlays, footnotes) serves windows too.
Centre tiling currently has two slots: `App::tile_axis` chooses columns or
rows; `App::tile_mode` chooses independent or linked Trail. Compare is a
diff-marked independent pair (`App::diff_mode`), with a wider mode-coloured
divider and clickable badge. The divider's right-click menu and badge are
handled by `open_tile_menu`; `tile_divider_rect` and `tile_mode_button_rect`
are shared by hit-testing and drawing. This is the two-leaf foundation for
the planned arbitrary tiling tree (`docs/TILING.md`). Session save/restore
persists axis and relation, with old split sessions mapped to Trail.
The pure recursive geometry/split/close model is `tile_tree.hpp`: it is
unit-tested without SDL, and `place_centre_rows` uses its two-leaf adapter.
Do not equate its capacity for N leaves with N-view application support:
navigation, hit-testing, windows and sessions still assume centre slots 0/1.
Compare dividers draw the two-lane overview from `App::diff_overview`;
`diff_overview_positions` (`diff_overview.hpp`, pure C++20) derives markers
from document-tree order rather than the virtualized visible layout.
`tile_diff_track_rect` is the common hit/draw geometry; dragging the track
scrolls both panes to a normalized position, not an exact aligned hunk.
`app.focus` may be any live slot; tabs act on `app.centre_focus`. Use
`focus_view`, `live_views` (never `pi < 2`), `other_pane` (never
`1 - app.focus`), `pane_at(app, x, y)` and `content_y(app, y, pi)`;
after replacing a buffer's document call `refresh_views_of_buf`.
The tab right-click menu allows targeted tear-off, closing other tabs or tabs
to either side (relative to the clicked tab), and stable case-insensitive sorting
by the displayed title (ignoring the unsaved marker). Bulk closes use
`stash_or_confirm` for each buffer and stop if confirmation is needed.
Application order changes are copied into ImGui before tab layout;
the selected buffer stays selected. Tab menu items use the shared icon renderer.
New Tab uses an addressless, read-only buffer with a blank canvas and URL
bar. Navigation replaces its contents in the same tab. Empty tabs are
transient and omitted from session files.
Opening a link in a new tab records the source buffer as its parent and inserts
the tab after the opener's contiguous descendants. Blank tabs, bookmarks
opened in new tabs, and documents opened independently start their own trees.
The horizontal strip adds space between adjacent tabs with different roots.
Dragging and title sorting change the strip order while preserving parent
links. Removing a buffer reparents its children to its parent. Tear-off keeps
the buffer and its parent links.
Ctrl+Shift+T restores the most recently closed tab at its former position.
Startup restores visible panes first. Remote tabs outside those panes
keep their saved positions and history as placeholders, then load one at
a time when page fetches are idle. Bringing a queued tab into view starts
its request immediately.
A ten-entry in-memory stack keeps closed buffers and their Back / Forward
trails for the current session.
The session stores parent links by saved tab position so they survive new buffer
IDs. Older sessions restore their saved tabs as roots.
**View → Tab Bar** toggles the horizontal strip. Its tabs stand on the strip's
bottom edge (no bottom padding, window border or ImGui separator); a hand-drawn
baseline in `ImGuiCol_Border` runs across the strip and leaves a gap under
the active tab so it joins the page below. The active tab rises two
pixels above the bar and the inactive tabs start two below it. The blue focus
bar (`Palette::focus_bar`) marks the focused tile only while two tiles show
(and on a focused document window); it is a solid line along the top of the
tile, above its edit or service strip (the strip draws it, `draw_focus_bar`
in `ui.cpp`; without a strip `draw_pane_content` does). **Panels → Vertical Tabs**
opens a native tool window that can dock using the usual title drag.
It groups the same tabs by opener, indents children beneath their parent,
and keeps siblings in tab order. An opener in a floating document is skipped
in favor of its nearest ancestor that is still a tab. Click a row to switch,
its × to close, or the title's + to open a new tab. The session saves the
horizontal strip's visibility and the panel's open state and placement.
The Services menu also uses that renderer, with icon names assigned alongside
service targets in `app_frame.cpp`.
The native document-window title has a **Tab** button
(`kDocWindowTabLabel`, drawn in `draw_soft_window`, hit in `press_title`)
that runs `UiCommand::PopIn` for that window's buffer. The title context
menu does the same (only `WindowRole::Document`). A finger on the native
title is `TouchMode::Direct`: it presses at once and a hold drags, so the
menu does not open from a long press. The button is the tap.
View source projections (`|source-raw`, `|source-xml`; the old `|source-sexpr` is an alias of `|source-xml`) are
pane-local and switch in View → View Source; see `docs/UI.md`.
SDL `DropText` and URL-shaped `DropFile` events navigate the specific view at
the drop location via `drop_view_at` / `open_dropped_at` (`app_dragdrop.cpp`),
not the linked Trail click handler. `drop_url.hpp` parses plain text/URI lists;
test URL parsing without SDL in `tests/drop_url_tests.cpp`.

Drag and drop out of the window (`app_dragdrop.cpp`, `App::link_drag`): a
left press on a link no longer follows it at once. `press_link` records it,
the release follows it (`follow_link_hit`) and a move past ~6 px starts a
drag (`drag_motion`). The address bar's icon (`##page_handle`, or the site
button when there is one) drags the page: `UiFrameResult::page_drag` →
`begin_page_drag`. A drag carries a `DragPayload` (`drag_payload.hpp`, pure,
tested in `tests/drag_payload_tests.cpp`): the xanatoo address under
`application/x-xanatoo-address` first, then the web URL (`drag_url_for`:
the base's URL, `page_web_url`, or a `file://` URL) as `text/x-moz-url`
(UTF-16), plain text, `text/uri-list`, `_NETSCAPE_URL` and `text/html`.
Plain text comes before uri-list because SDL drops non-file URIs from uri-lists.
`drag_drop.hpp` / `drag_drop.cpp` (namespace `xanatoo::dnd`) is the platform
part. On X11 (SDL3, `XANATOO_X11_DND`) it is an XDND source: it owns
`XdndSelection` and talks to the window under the pointer. Xlib comes from
SDL's already loaded libX11 via `dlsym`, so there is no link dependency.
The build checks that the Xlib headers compile together. Set
`-DXANATOO_ENABLE_X11_DND=OFF` for SDL3 builds without an X11 backend.
`SDL_SetX11EventHook` answers `SelectionRequest` / `XdndStatus` /
`XdndFinished`. As a receiver, the hook takes an incoming drop that offers
the xanatoo type: it fetches that type and turns the drop into `XdndLeave`
for SDL. `poll_address_drops` then opens the native address, not the URL.
Elsewhere (Wayland, Windows, macOS, web) drags stay inside the window:
`dnd::motion` / `release` report `Self` or `Nowhere`.
`dnd::init` runs after the renderer is created (creating it can recreate the
X11 window); `begin` re-reads the window id. Esc cancels a drag; the status
line shows the URL being dragged.
While dragging, the pointer is `drag_cursor(app)`. The images come from
`drag_cursor.hpp` (pure pixels, tested in `tests/drag_cursor_tests.cpp`):
an arrow with a link card, and a badge. The green plus means the place
below takes the drop, the red no-entry sign means it does not, and no
badge means another program has not answered yet (`dnd::target_accepts`,
from its `XdndStatus`). Our own views take the drop when `drop_view_at`
finds one, except for the page dropped back on its own view. The cursors
are made at the UI scale on first use. `set_cursor` hands a cursor that
has no ImGui shape to `Ui::hold_cursor`, so the SDL3 ImGui backend does
not flip it back to an arrow each frame.
To change a page without moving the view, call `keep_views(app)` before the
change (it needs the old layout): the top line of each view stays on its
spot through the next `layout_panes`. To hold another spot, set
`Pane::view_anchor` from `view_anchor_at` first (pinch: the text between the
fingers). Pane width changes do this by themselves.
An address is `base|selector#selector` (`locator.hpp`, `docs/PASSAGES.md`):
pipes cut the view to a passage, `#` marks one in the whole page. Only the base
reaches buffers, caches and fetches. Use `pane_address` for what a view shows,
never `path_of`, where the address is shown or stored.

Bundled documents use read-only `datadir:examples/welcome.md`-style
addresses backed by the installed data directory (`--data-dir` can override
it). Service directories, the default home page, and Help examples use this
mount. Relative document links and directory listings stay within the mount.
`data_address_path` resolves an address for document I/O, and
`DocBuffer::content_path` supplies the backing path for relative assets.
Explicit filesystem paths still open through the normal file navigator.
Link navigation carries the span's `rel` through `prefer_native_view`.
An `external` token keeps the web form in the reader, including in new
tabs and Trail previews. Use `navigate_resolved` for a destination whose
form has already been chosen in the source pane.

Back / Forward follow the tab (`DocBuffer::tab_nav`) or floating document
window (`Pane::nav`). Use `view_nav` to get the trail for a view;
`select_view_tab` restores its current entry when switching tabs.
`open_link_in_tab` copies the opener’s trail through its displayed page
and appends the link destination. The opener retains its Forward entries.
`NavHistoryEntry` keeps the address,
caret, scroll offset, and source link. Record a shown page with
`push_nav_history(app, pi, url)`, step with `nav_step`; `sync_nav_history`
captures the current position and completes deferred restores after fetching.
`forward_nav_link` feeds the non-document link wash in `draw_pane_overlays`;
link clicks pass their `NavLink` through `navigate_to_url`; same-document
anchors use `navigate_anchor_link` so Back can return to the source. `App::visited`
is the session log (History menu, and the History panel's fallback without
a visit log). The History panel (`app_history.cpp`, state `App::history`)
draws the visit log as a trail tree: `visit_page` loads 200 visits at a time
(more on scroll, text filter as SQL `LIKE`). The **This Tab** title button
shows visits owned by the active tab and visits it inherited at opening. Without a visit log,
it shows the active tab’s Back / Forward entries. Session files store the
identity and trail for each tab, including background tabs. Older session
files have view-level trails with no tab ownership, so tabs open with fresh
trails and existing visits remain in the full History panel. Visible tabs
save the snapshot IDs of the pages they show. Startup reads those snapshots
from disk before presenting the first frame, then restores selectors and scroll.
When the saved copy is unavailable, the tab shows a loading page for its
address while the normal fetch runs. Background tabs still load on demand.
`history_trail.hpp` collapses
in-page runs and assigns lanes, `history_changed` marks it stale (after
`record_visit`, and when `poll_shared_state` sees another process write).
A click steps a view's trail to a visit it still holds (`nav_rewind_to_visit`
matches `NavHistoryEntry::visit`, via `nav_go` like `nav_step`) unless
`ViewSettings::history_rewinds` is off / Shift is held.
The persistent visit
graph is `visits.hpp` (`record_visit` in `push_nav_history`, kinds via
`App::visit_hint` / `NavHistory::pending_kind`, `docs/HISTORY.md` "Done
(step 3)"). `push_nav_history` additionally
adds normal visits to the persistent `minibuf_hist_url` ring
(`record_input_history`, stored with the bookmarks in
`state_dir()/xanatoo.sqlite` by `statedb.hpp`; `poll_shared_state` reloads
both when another process changed them), shared with the
location bar's local suggestions (`urlbar_suggestions.hpp`, also matches open
tabs and bookmarks). The URL bar closes the suggestion list and clears its
selection when the input becomes empty. Escape while the field is editing
restores the focused page's address and leaves the field. Only in Trail mode do the
centre panes share one trail instead (`App::split_history`, levels = left
page + pages opened from it on the right): `push_nav_history` forwards to
it and `nav_step` / `can_nav_step` walk it (`app_split.cpp`). The split trail
already tracks scroll/selection; `split_history_forward_href` identifies its
next link for the same wash. Selecting a different tab reseeds the paired
trail from the current tiles.

Buffers are addressed by stable `BufferId` (`DocBuffer::id`, never reused,
`kNoBuffer` = 0): use `buf(app, id)` / `find_buf` / `add_buffer` /
`remove_buffer` / `close_tab` (`app_buffers.cpp`); never index
`app.buffers` directly and never hold a `DocBuffer&` across add/remove.

`finish_open_tab` marks new background link and image tabs as unvisited
on the buffer. The tab strip uses an amber fill until the buffer is shown
in a live view. The flag is session-local and starts clear on restore.

Status-bar prompts are one `Prompt` record (`App::prompt`: `PromptKind`,
`text`, `text2` for Replace, `node`/`span` for Edit*): open with
`open_prompt` / `open_search`, close with `close_prompt`, Enter dispatches
through `commit_prompt` (`app_prompts.cpp`). At most one prompt is active;
path/URL kinds edit through `App::minibuf` (`prompt_uses_minibuf`), and
`last_search`/`last_replace` keep a closed or displaced find for F3 /
Replace All.

Open, Open in Window, Export, Save PDF, and Insert Image / Figure use
SDL file dialogs on desktop. The SDL callback captures the result and
the frame loop applies it through the existing path handlers. Emscripten
and Android keep the path prompts. Include / Transclude still
accepts a document address in the status bar.

The kinds Search and Replace are not in the status bar but in the find bar,
an ImGui strip (`Ui::find_bar`) below the text of `app.focus`, which takes its
height from the view (`pane_foot_h` = page bar + find bar, wherever a view's
height is set). It stays open while its page is used: `leave_prompt` (document
click, URL bar, F2) closes other prompts only, and code asking "does the
prompt take keys" uses `prompt_has_keys`, not `prompt_active` — true for a
search only while `Prompt::pending`, until the field is active. The bar's
commands carry "find text\nreplacement" (`find_set_texts`) and keep the keys in
the field. In a document window the bar is drawn with that window
(`float_ui_layer`, `UiPanelLayer::FindBar`). The focused view washes all
matches under the text with the stylesheet's `find-match` color and uses
`find-current` for the selected match. The display limit on the count does
not limit document highlights.

Unsaved edits are never discarded behind a confirmation: before a buffer
is replaced or dropped call `stash_draft` / `stash_or_confirm` (the latter
only asks when no store is available). After putting a local file into a
buffer call `attach_draft` (`add_buffer` / `show_doc_in_pane` do); after
writing it, `note_saved`. Mark edits with `mark_dirty` / `note_edit`, not
`dirty = true`. Design and roadmap: `docs/REVISIONS.md`.

Keyboard focus (`app_focus.cpp`): `App::key_window` is the panel with the
keys, `Document` for the focused view (`App::focus`). Its title bar is the lit
one. Set it only with `focus_document`, `focus_panel` (also raises) and
`focus_float`. Read it with `panel_has_keys`, `document_has_keys` or
`float_active`. A closed, rolled-up or hidden panel never has the keys, so
closing one needs no focus code.

- `key_owner(app)` decides every key event: `Ui` (an open menu), `Prompt`,
  `Ui` (text field, dialog, held widget), `Panel`, `Document`. ImGui is only
  sent the keys it owns (`ui_gets_key`); a panel with an ImGui body also gets
  plain keys for Tab / arrow navigation.
- A focused panel keeps plain keys (`panel_key`): what it does not use is
  dropped and never reaches the page. Native panels scroll with the arrows,
  Page Up / Down, Space, Home and End (`scroll_panel_key`).
  `global_shortcut` lists the combinations that still work there; none of
  them edits the page. Escape closes the panels that always did and
  otherwise gives the keys back to the document.
- A press goes through `focus_at`, for the mouse and for touch. It activates
  and raises the window under the pointer, or lets go of an active ImGui
  field when the press is outside ImGui.
- ImGui gets SDL's touch-synthesised mouse events only for a touch that began
  on it (`Touch::imgui_mouse`): scrolling the page with a finger leaves an
  active text field alone, a tap on the page ends it.
- Android Back is Escape for whoever has the keys, then history; a gallery
  steps back at once, but only when the document has the keys.
- Which shortcuts are the application's is one rule (`shortcut_scope.hpp`,
  pure, tested): `global_shortcut` in a panel, `field_passes_shortcut` in a
  text field, which keeps only its editing keys (Ctrl+X/C/V/A/Z/Y, arrows,
  AltGr characters). They never edit the page behind a panel or field. Add a
  shortcut there, not in a per-panel list. An open menu or status prompt keeps
  everything but function keys / Ctrl+K, L, T.
- Ctrl+W closes what has the focus: prompt, dialog, panel or document window,
  else the tab (toolbar fields and the find bar belong to the page). A held
  key closes one thing. Closing never discards typed text: panel drafts stay,
  a pending annotation note is saved, unsaved style source is kept.
- Escape goes to what has the keys. In the document it undoes one thing per
  press: find bar, load, selection, Help, Outline, document window.
- After a shortcut in a text field the field stays active unless the shortcut
  changed the page, window or prompt (`keydown_and_focus`).
- `cancel_prompt` ends a prompt without a trace: a link or citation inserted
  before its prompt opened is undone (`Prompt::provisional`).
- `sync_focus` runs once per frame after the widgets. A text field that
  became active takes `key_window` to its panel. If `key_window` moved, the
  field is let go. Do not call `ImGui::SetWindowFocus` for this.
- `Ui::focus_url_bar` / `focus_search` and a new reply need two frames until
  the field is active; `Ui::hold_key_event` keeps typing until then.
- Escape leaves a multi-line ImGui field and keeps its text (a change in the
  vendored `InputTextEx`); a single-line field reverts.
- `run_chrome` calls `release_input_capture` after a command unless a text
  field is still active, so a field may issue commands while it is typed in.

In Outline, clicking a heading or moving with
Up, Down, Home or End jumps the document while keeping panel focus.
Enter jumps and returns focus to the document. Page Navigation follows
page link rows on clicks and when those movement keys select them. Enter
activates the selected row.

On native 4chan and Discourse pages, Page Navigation shows Boards or
Categories for the focused service. It reuses an open directory document
when available and otherwise loads it on a worker. The panel keeps the
most recently requested directory and reuses it while navigating within
that service scope. Directory rows use click or Enter to open a native
link. Arrow keys move the selection. The current board or category page
is bold, and a link opens the full directory document.

Never pass a constant `active` to `draw_floating_frame`; use `float_active`.

Context menus: `ui.cpp` keeps page-content actions separate from View/Panels
controls. The location and search fields use the shared icon menu renderer
for their clipboard and field-specific actions. Back/Forward buttons show
nearest-first targets derived from the focused pane's `NavHistory`, or
`SplitHistory` when split browsing. `NavJump` uses a signed offset and must
preserve the destination's caret/scroll state.

Right-clicking a document image or a single gallery image adds actions to
copy its full-resolution pixels, copy its source address, and open the
source in a new gallery tab. Linked images also keep their link actions.
Copy image uses the bitmap clipboard. The address and tab actions
are in the same menu.

The context menu of a downloaded PDF offers **Save PDF…**. The file
dialog captures the cached file from the clicked view and suggests the
server's filename in Downloads.

Ctrl+A expands the selection in document views and laid-out Context pages.
It starts with the current text block, then uses the smallest enclosing
subtree that adds to the range. Ctrl+Shift+A selects the whole document in
one step.

Primary selection (X11 / Wayland, `sdl::kMiddleClickPastesPrimary`: Linux
desktop):
- Document views: `publish_primary_selection` (in `run_frame` after the
  chrome commands) sends the focused view's selection through
  `sdl::set_primary_selection` when it changed in a frame with user input
  (`App::primary_sel_input`, set in `handle_event`) in the same view and
  buffer. Program-set selections (history restore, passage addresses, undo,
  find) and switching to a view that has one are only recorded in
  `App::primary_sel`; find matches are set from user input, so they call
  `note_program_selection`. Read-only pages publish too.
- Middle-click paste in edit mode reads `sdl::primary_selection()` (the
  clipboard where the platform has no primary selection).
- ImGui text fields (`Ui::publish_text_field_selection`, `prepare_render`):
  the active field's selection from `ImGuiContext::InputTextState`, once
  the left button is up; not password or read-only fields.
- Middle press on an ImGui text field: `Ui::process_event` holds the press
  (and a quick release) until `Ui::resolve_middle_click`, after the next
  frame hovered the widgets; with ImGui's text cursor showing it becomes a
  left click (caret at the click) plus the text via
  `AddInputCharactersUTF8`, which the trickling input queue applies after the
  click. Otherwise the middle press is passed on. The URL bar drops
  `AutoSelectAll` for that activation (`middle_paste_frames_`).

The URL context menu takes keyboard focus while the field draws its inactive
selection with ImGui's normal clipping and horizontal scroll. Escape resumes
the active field with its existing caret and anchor. Clipboard edits and Select
All activate the field and apply their change through its input callback.

On a touchscreen, swipe outward from a left or right dock's panel body to
hide its column. Swipe inward from the corresponding window edge to show it
again. Each column keeps its panels, order and size while hidden. Vertical
drags and two-finger gestures still use the ordinary touch handling. The
visibility change lasts for the current session.

Windows place one way regardless of role: Left / Right docks are side
columns that take width from the panes (stacked by `dock_seq`), Top /
Bottom docks are bands between the columns that take height (side by side
by `dock_seq`; `dock_band_h`, used by `place_centre_rows`). Dock neighbours
are sized by `FloatWindow::dock_share`, not forced equal; shared separator
dragging updates only the adjacent pair. The size per
side is `App::dock_w[4]` (L, R, T, B), set by gutter drags through
`dock_resize_side`. There is no share-of-window cap: a column or band grows
until the panes keep a `64 * ui_scale` px strip (`pane_room`); when both
opposite sides together do not fit, `column_w` / `band_h` shrink both in
proportion (a drag first pins the opposite side at its shown size). The
tile divider likewise keeps each pane at least that strip, not a fixed
15–85 % ratio. A `dock_gap` gutter (scaled,
painted by `draw_dock_gutters` with `theme::draw_grip_dots`; docked panels draw no drop shadow) separates neighbouring docked panels and a
dock from the panes; `dock_column_w` / `dock_band_h` include it, and the
separator / dock-edge grab zones lie in it (plus two pixels of frame), so
they never overlap a panel's or a pane's scrollbar. Side docks put panel
scrollbars at the outer window edge for Fitts' law. Native panels share
`client_scrollbar_rect` between paint, mouse and touch. All scrollbars are
`kSbW` wide and look alike: ImGui's go through the vendored hook
`ImGui::ScrollbarPaint` (`paint_scrollbar`, the counterpart of
`theme::draw_vscrollbar`; change both together). Embedded ImGui
bodies use `begin_panel` and the vendored `ImGuiWindowFlags_LeftScrollbar`
flag. Full-width child lists also reach the left edge when the body has no
vertical scrollbar. Native panel thumbs come from `theme::vscroll_thumb`
for both paint and drag: a press grabs the thumb where it was hit
(`FloatWindow::scroll_grab`); off the thumb it first centres it there. Max overlays the client area; every
frame has the close box at the title's left edge and the maximize /
restore box at its right edge, the shade box just left of it
(`title_close_zone` / `title_max_zone` / `title_shade_zone`). Shade
(`toggle_shade`, `FloatWindow::shaded`) rolls a *docked* window up to its
title strip so its neighbours get the room (a band whose panels are all
shaded shrinks to one strip and the panes get the height); it is greyed out
for free / maximized windows and cleared when the window leaves its dock.
Test `float_shaded(w)`, never the raw flag; `draw_floating_frame` returns
false for a shaded window — draw no client content then.
Title height is per window: `float_title_h(w)` is `help_title_h` for a
free window (room to grab its top edge) and the slimmer `dock_title_h`
while docked or maximized, where the controls (`float_control_w`) and
title buttons (`title_button_rect`) sit flush in the strip and the title
uses `title_font` (`ui_font_small*`). Never test against `help_title_h`
directly for a window that may be docked; `window_client_rect(w)` follows.
Tabs ↔ windows: dragging a tab past the strip (ImGui, `UiCommand::TearTab`
→ `tear_tab`) opens its buffer in a window (docked at a zone), dragging a
window title onto the strip (`over_tab_strip`) runs `pop_in_soft`. The
title's **Tab** button (`kDocWindowTabLabel`) runs `PopIn` for that
window without a drag. A touch on the title itself drags
(`TouchMode::Direct`); the button is how a tap puts the page back. Tab
reorder is ImGui's own (ids = buffer ids, `ReorderTabs` copies the order
into `tab_order`). Never add a per-panel
"docked" flag; set `FloatWindow::dock` through the helpers above.
New Document sits at the left of the horizontal strip. The New Tab plus
is a trailing tab-shaped button that stays visible when the tabs overflow.
A finger tap has to be a touchscreen click (see `app_touch.cpp`): the plus
and the tabs share ImGui's overlapping-item rule with the close button, so
a mouse-tagged tap on the first contact frame is ignored.
As space runs out, longer tabs shrink first, down to a scaled 72-pixel
minimum. Scroll arrows appear only if the resulting row still overflows.
Document tabs use dark label ink and share a bottom edge. The active tab
extends one scaled pixel above the baseline, and inactive tabs start one
scaled pixel below it. The active tab has a rounded top and left highlight
below its accent overline and a right shadow. Selected service tabs use
a lighter fill. The bevel and favicon share the scrolling tab area's clip.
Stacking: `float_stack` sorts by layer (docked < free < maximized), then
`FloatWindow::z`, then its fixed role order. Any press raises the
window (`focus_at` / `float_press`; document windows via `raise_soft`),
a title middle-click sends it to the back (`lower_float`),
right-click on the title is reserved for a context menu. A window shown in
`draw_floats` that was not shown in the pass before (just opened) is raised.
See `docs/BRAINSTORM.md` "Views, arrangement, documents" for where tabs /
split / windows are heading.

Rules: no behaviour on data types; new modal state goes in `App` (group
related fields into small records like `FloatPanel` / `Hover`); menus,
toolbar and shortcuts should route through `execute_command`.
While browsing (read-only or locked, `browsing(app)`) `execute_command`
refuses only the commands
`changes_document` (`app_frame.cpp`) lists; add a new command there when it
edits the document or replaces its buffer, and nowhere for views / toggles.
Mouse cursor feedback must use the same hit-test as the action it advertises:
`float_resize_at` for native panel edges, `dock_split_at` for neighbours,
and `tile_divider_rect` for centre tiles. Free windows resize from all four
edges and corners (`FloatWindow::resize` bits 1/2/4/8 = right/bottom/left/
top); corners use the per-corner cursors `cursor_size_nw/ne/sw/se`, since
some cursor themes draw SDL's double-arrow diagonal as a single corner.
ImGui handles its own controls.
`set_cursor` also hands the canvas cursor to ImGui (`Ui::claim_cursor`):
the backend applies ImGui's cursor in its next `new_frame`, and without
the claim it resets a canvas hand to an arrow every frame, which flickers
while frames redraw continuously (e.g. hovering a quote).
Gutters and scrollbars also light under the pointer (same hit-tests,
gated by `canvas_hover`: no ImGui window, popup or other float in front,
pointer not away) and turn accent blue while dragged — `theme::Hot`,
`draw_gutter`, `draw_scroll_thumb(…, pressed, hover)`. The pressed look
comes from the drag state (`dragging_split`, `dock_split_drag`, a docked
window's `resize`, `dragging_scroll`, `scroll_dragging`), so a touch shows
which strip it grabbed even though touches leave no hover behind.
Panel titles darken and take a sunken bevel while held for dragging.
Pending touches on content and ImGui controls show a progress bar offset
from the contact. It follows the context-menu timer and disappears on
release, when motion cancels the hold, or when the menu gesture fires.
