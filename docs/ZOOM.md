# Text zoom

How xanatoo sizes text per view, per site, per tab and per panel without
filling the GUI with settings.

## Model

There is one **base size** (`App::body_px` / `heading_px`; set from the
chrome scale and the compact-screen rule at start-up). Every zoom is a
number of **steps** relative to it: a step is one body pixel and two
heading pixels, clamped to 10–48 / 14–64 px (`zoom.hpp`). The percentage
shown is the zoomed body size against the size the session started with
(`App::default_body_px`, rescaled along with the chrome scale).

A single setting, **Zoom Applies To** (`view.conf` `zoom_scope`), says
where the steps of a *page* live:

| Scope | Ctrl+± / Ctrl+wheel / pinch change… | Kept |
|-------|---------------------------------------|------|
| All Pages Together (`shared`) | the base size itself | for the session |
| Each Site (`site`, default) | the steps of the page's site | `zoom.conf` |
| Each Tab (`tab`) | `DocBuffer::zoom` of the tab | for the session |

A site is the first of `style_pin_keys(url)` — `domain:host`, else
`service:name` — the same keys style pins use; local files and built-in
pages share the key `local`. Two views of one site follow each other;
switching the scope keeps the stored steps of the other scopes.

The **document panels** always keep their own steps, independent of the
scope, because they show other documents next to the page:
`view.conf` `context_zoom` (Context panel) and `help_zoom` (Help and
hover Help). They follow the base size, so a shared zoom moves them too.

## UI

- **Ctrl++ / Ctrl+-** zoom what has the keys: the Context or Help panel
  when focused, else the focused view. Ctrl+0 is not used (heading
  shortcut while editing); reset is in the menus.
- **Ctrl+wheel** zooms what is under the pointer (view or document panel),
  holding the text under the pointer in place. Pinch zooms its view.
- **View** menu: Zoom In / Zoom Out / Reset Zoom (N %), and the
  *Zoom Applies To* submenu.
- Document context menu → **Zoom**: the same three items for the clicked
  view plus the scope choice, showing the current site.
- Right-click in the Context or Help panel: Zoom In / Out / Reset for
  the panel.
- Each change flashes `Zoom 120 % · example.org` (or `this tab`,
  `all pages`, `Context panel`, `Help`) in the status line.

Reset in the site or tab scope clears the page's own steps; when it has
none, it resets the base size.

## Implementation

- `include/xanatoo/zoom.hpp` — pure helpers: scopes, sizes, limits,
  percent, `zoom.conf` parsing and writing (tests in `tests/zoom_tests.cpp`).
- `src/app_zoom.cpp` — `view_zoom`, `zoom_fonts`, `zoom_in_target`,
  `reset_zoom`, `set_zoom_scope`, `zoom.conf` load / save.
- A `Font` caches glyphs for one size, so other sizes get their own
  `FontSet` from `App::zoom_font_pool` (keyed by body / heading px, made
  on first use, kept for the session, reloaded / resized with the style
  sheet in `install_style` / `apply_font_sizes`). Step 0 uses `app.fonts`.
- `LayoutResult::fonts` records the set a layout was made with (the
  `FontScope` around `LayoutEngine::layout` in `layout_panes`,
  `force_full_pane_layout`, footnotes, Context, Help, hover Help). The
  renderer draws a layout with its own set, `glyph_extents(layout)` and
  `layout_fonts(app, layout)` measure with it — use those, never
  `app.fonts`, for anything placed relative to a layout.
- A change relayouts only the views whose size changed, with their
  reading position held and their height hints scaled.
