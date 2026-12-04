# Reading trail

Status: slices 1–4 implemented (2026-12-04): `reading.hpp` (pure
units / credit / gates / Continue Reading), `app_reading.cpp` (sampling,
store, strip, outline bars, history percentages).

A **reading trail** records what the user has actually taken in, without
the user placing anything: an automatic bookmark that copes with skipped
sections, jumping around and random scrolling. Its main face is an
after-image on the scrollbar that darkens where the view has rested long
enough to read the text there.

## Goals

- No user action needed; Continue Reading finds the place again.
- Skips stay unread: a section scrolled past quickly gets nothing.
- Independent of zoom, window width, style sheet, pagination: the record is
  about **content**, never about scrollbar pixels.
- Survives restarts and small edits of the page (a changed paragraph is new
  text, so becomes unread; unchanged paragraphs keep their state).
- Covers content without regular text: text to speech, comics / scanned
  PDFs (fixed layout pages), images, audio and video.
- Can be hidden, paused and cleared; writes nothing under `--no-save`.

## Model: units, cost and credit

Everything readable is cut into **reading units**. Each unit has

- a **key**, derived from its content (see "Identity"),
- a **cost**: the seconds an average reader needs for it,
- a **credit**: the seconds of attention it has received so far.

`read = min(credit / cost, 1)` is what gets drawn. Credit beyond the cost
is kept up to 2× (re-read / studied passages can show a shade deeper);
nothing is ever credited past that.

Units by kind:

| Content | Unit | Cost |
|---------|------|------|
| Text block (paragraph, list item, cell, quote, code …) | the block; blocks over ~2000 characters split into chunks at sentence ends | characters ÷ reading rate × kind factor (code, math, tables ≈ 2×; headings ≈ 0.5×) |
| Inline image, figure, formula | counted into its block | fixed extra (≈ 1.5 s per image) |
| Fixed layout page (PDF, DjVu, CBZ / CBR; `NodeKind::Page`) | the page | its text layer like text if it has one, else a per-page cost (default 8 s; comics learn it, see "Rate") |
| Gallery / single image view | the image | fixed (≈ 3 s) |
| Audio / video | 10 s buckets of media time | bucket length |

The reading rate defaults to 250 words/min (≈ 25 characters/s) and is a
preference; the kind factors live in code as constants.

## Crediting attention

A timer samples the focused state every 250 ms and spends the elapsed
`dt` seconds on the units on screen. A sample counts only when all hold:

1. The window has input focus and is not minimised; the view is shown
   (not a background tab, not a hidden pane). Every visible pane is
   credited, the focused one fully and the others at a quarter (a reader
   looks at one place at a time, but side-by-side reading is real).
2. **Not moving fast**: the viewport moved less than a third of its height
   during the last 0.5 s. Flinging, dragging the thumb, Page Down
   repeated, jumping via the outline: none of it credits the text passed.
   Smooth slow scrolling (reading while scrolling) still counts.
3. **Not idle**: some input (key, wheel, pointer motion, touch) happened
   within `max(30 s, 2 × cost of what is on screen)`. A page left open over
   lunch stops collecting after that; the screen's text would have been
   read by then anyway.

The `dt` of a counted sample is a budget of attention, split over the
visible units **in proportion to their visible cost**: a block half on
screen contributes half its cost and gets credit only for that half. When
everything on screen is full, the remaining budget is dropped.

Proportional rather than top-down: after half the time a screen needs,
everything on it reads as half done. That is honest (we cannot know where
the eyes are) and it keeps a reader who starts at the bottom of the screen
from being misrecorded. A hint biases it: the unit under the caret (and
the selection's other end) while it moved within the last 30 s, and the
unit under a pointer that moved within 30 s and is over the view's text,
get three times their share (`ReadingVisible::weight`,
`kReadingHintWeight`). A caret left where the page put it is no hint. The
line Follow centres for speech needs none: speech credits what it reads
itself (`heard`).

### Rate

The default rate is good enough to start. Later the rate adapts per user:
when the reader advances by at least half a screen after a dwell, `dwell
÷ cost of the text that left the screen` is a sample; an exponential
average of these (clamped to 100–800 words/min, outliers dropped) scales
all costs. Fixed layout pages learn their per-page cost the same way from
page turns, kept separately for pages with and without a text layer, so a
comic reader's pace and a PDF reader's pace do not mix. The learned values
go into the state store, not `view.conf`.

As built (`sample_pace`, `reading_pace_*`): the focused view keeps the
attention it got since a scroll position, and the fresh part of it. When
it moved on by ½–1½ screens (back, a jump or another page starts over)
after at least 2 s of which at least a third went to text not read before
(a reader slower than assumed fills the screen early, so not more), the
units that left the screen are the sample: text as characters at the
current costs, pages without text as pages, the attention split between
the two by cost. `ReadingPace` keeps decayed sums (each sample against
0.9 of all before); a sample under a third or over three times the
current rate is dropped. Words per minute come after a minute of samples
(100–800), seconds per page after five pages (1–120). Units carry their
`ReadingKind` for this. The sums are kept in the side store table
`reading_pace` (`text`, `page`); pages with and without a text layer are
not told apart yet (a page with a text layer gives text units as well,
the per-page cost is learned from pictures only). They are always
learned; **Learn from My Reading** (`ViewSettings::reading_learn`, the
Reading Speed and Time per Picture Page submenus, Preferences, off by
default) makes them the reading speed whenever they differ by over 5 %
(`apply_reading_pace`); picking a preset turns it off.

## Content without regular text

- **Text to speech** is the clearest signal there is: a sentence that was
  spoken was taken in, whether or not it was on screen (the reader may be
  `away`). Each finished `SpeechSentence` credits its character range in
  full to the units it covers (`reading_hear`: up to the unit's cost, the
  touched slices marked seen), flagged **heard**, and moves the reading
  position there. While speech plays, visual crediting of that view pauses
  so the two do not double up. A `detached` reader (the page changed under
  it) credits nothing: its node ids no longer hold.
- **Comics, scanned books** have no text to count; the page is the unit
  and its cost is time-based (above). The page viewer lays each page out
  as one box, so partial pages are credited by visible area and two-up
  spreads are two units without special code.
- **Paged reading** (`docs/PAGED.md`) cuts blocks at page breaks; a
  block's boxes, in order, are put together again (`reading_visible` with
  `pieces`), so a paragraph split over two pages is credited by the part
  on the spread. A page turn is fast movement (0.5 s without credit). The
  trail shows as a line under the page bar's slider, one segment per
  spread (`draw_reading_pages`).
- **Audio and video** credit the buckets the playhead actually played at
  normal or near-normal speed (0.5–2.5×); seeking credits nothing. The
  media player's timeline shows the trail like the scrollbar does, and it
  is what makes "resume where I stopped" work across sessions.
  Implementation: `reading_play` takes the playhead step between two
  samples (250 ms) and credits it only when it is no larger than the wall
  time × speed allows (×1.5 + 0.25 s), so a seek or a jump back gets
  nothing; buckets are keyed `t:<n×10>`, cost their length (the last one
  shorter), are flagged `played` and may reach twice their cost on
  replay. The trail key is `canonical_media_address` (the History
  address), so History shows "% played" like "% read". The play position
  goes to `reading_docs.media_ms` (written when it moved, even without
  credit; 0 once the file ended). Opening a file without `#t=` resumes
  there (`reading_resume_at`, not within the first 5 s or the last 15 s),
  with a "Resuming … at m:ss" flash. The seek bar gets an amber line per
  bucket along its bottom (`draw_media_trail`). Speech clips (the Text to
  Speech panel) are left out: they have `heard`. Sampled even while the
  window is in the background, as listening goes on there.
- **Images**: the single image view of `//gallery` credits the picture to
  its page's trail (the page's `image:` unit when it has one, else a key of
  its own at the image cost); inline images are a fixed extra in their
  block.

Each stored unit carries flags: `seen`, `heard`, `played`, `manual`
(marked by hand). The scrollbar can tint heard spans differently from seen
ones; everything else treats them alike.

## Identity: tied to text, not to pixels

- **Document**: the base of `pane_address` (never a selector; never
  `path_of`), so a cut or a `#` passage shares the trail of its page.
  Local files use their `file:` doc key (survives renames through the
  revstore like drafts do). Snapshots share the live page's trail.
- **Unit key**: 64-bit hash of the unit's normalised text (inline markup
  stripped, whitespace collapsed) plus an occurrence number for repeated
  text ("Reply", "—"). Chunks of long blocks hash their own text. Pages of
  a fixed layout document use `page:<n>` (the file is immutable; a new
  file is a new document), media buckets `t:<seconds>`.
- Changed text gets a new key and so starts unread, which is the wanted
  behaviour for live pages: new comments, edited paragraphs, a revised
  chapter. Units whose keys no longer appear stay in the store until the
  document is cleared (cheap, and an undone edit gets its state back).
- Zoom, width, style sheet, reader mode, folds, pagination: none of them
  touch keys. The scrollbar strip is re-projected from the current layout.

## Storage

In `sidestore.sqlite` (per-user view state keyed by document, like folds),
a new migration step:

```sql
CREATE TABLE reading (
  doc_key TEXT NOT NULL, unit INTEGER NOT NULL,   -- unit: 64-bit key
  cost_ms INTEGER NOT NULL, credit_ms INTEGER NOT NULL,
  seen INTEGER NOT NULL DEFAULT 0,                -- 16 slice bits
  flags INTEGER NOT NULL DEFAULT 0,
  first_time INTEGER NOT NULL, last_time INTEGER NOT NULL,
  done_time INTEGER NOT NULL DEFAULT 0,           -- first counted as read
  PRIMARY KEY (doc_key, unit)) WITHOUT ROWID;
CREATE TABLE reading_docs (
  doc_key TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '',
  last_time INTEGER NOT NULL,
  read_ms INTEGER NOT NULL DEFAULT 0,             -- Σ cost × fraction
  total_ms INTEGER NOT NULL DEFAULT 0,            -- Σ cost (0: unknown)
  position INTEGER NOT NULL DEFAULT 0);           -- reading position unit
```

(`done_time`, `read_ms`, `total_ms` and `position` came with slice 3 as
their own migration step.)

Times are integer milliseconds. **Seen slices**: each unit has 16 bits, one
per sixteenth of its height that was on screen while credited; credit is
capped at the seen share of the cost (2× once all was seen), so a block
only half scrolled into view never becomes fully read. A unit counts as
**read** from 80 % (`kReadingDone`); `done_time` records when it got there.

- A buffer loads its rows once into a `NodeId`-free map (`unit → entry`)
  when it shows a document; nothing is read per frame.
- Credit accumulates in memory; one short transaction every ~15 s, on
  leaving the page and on quit writes **deltas** with
  `ON CONFLICT DO UPDATE SET credit = min(credit + excluded.credit, 2*cost)`.
  Deltas, not totals, so several processes reading the same book add up
  instead of overwriting each other.
- `reading_docs` keeps per-document totals and the **reading position**,
  for Continue Reading and the history "62 % read" without loading every
  row.
- Size: a long novel is ~5 000 units → ~5 000 short rows. Fine.
- `no_save()`: tracking runs in memory only (the trail still shows for the
  session) and nothing is written.

## Showing it

- **Scrollbar after-image** (main face): a 1-pixel-per-row strip painted
  under the thumb on the scrollbar track, darker where read. Unit y comes
  from the layout, and off the materialised band from the estimated block
  tops the block ticks already use (`ScrollMarks::block_y`), so it works on
  virtualised long documents. The strip is rebuilt when the layout
  generation changes and at most once a second while credit grows; per
  frame it is a texture blit. Colour is chrome (`theme.hpp`), not the
  document style.
- **Outline panel**: a thin bar under each row (its range's read cost ÷
  cost, a row's range running to the next row of the same or a higher
  level), so skipped chapters stand out.
- **Continue Reading** (Go menu, and offered on the status line — "Read
  before (N %) — Go → Continue Reading" — when a page with a trail is
  opened at its top): scrolls to the first unread unit from the
  **frontier** on; if all after it is read, the first unread unit in the
  document. The frontier is the reading position: the top unit of the
  focused view once it collected 5 s of *fresh* credit (text not read
  before) without moving fast. Lingering on text read already, or a
  glance, does not move it. Without a stored position, the unit that
  became read last (`done_time`), else the one credited last. This is the
  automatic bookmark.
- Optional, off by default (`ViewSettings::reading_margin`; View menu,
  the scrollbar menu, Preferences): a faint bar in the left text margin
  per unit, its opacity the read share, 12 px left of the block (the
  `FreshMarks` bars sit at 7 px), for paged / fullscreen reading where no
  scrollbar is shown. Hidden with the trail. Its colour is the page
  property `read-mark` in `DocStyle` (style sheet `(page (read-mark …))`),
  since it sits on the page.
- History panel: "62 % read" in the row tag (tab tooltip still to do).

Read state is never mixed into the text colour (no greying of read
paragraphs); the page itself stays as authored.

## Menus and settings

- **View → Reading trail on the scrollbar** — show / hide the after-image
  (and margin bars if enabled). `ViewSettings::reading_trail` in
  view.conf, default on. Hiding does not stop tracking.
- **History → Record Reading** — pause / resume recording
  (`ViewSettings::track_reading`, view.conf, so it holds across restarts).
  A status-line mark while paused is still to do.
- **History → Clear Reading Trail of This Page** — drops the document's
  rows.
- **History → Clear All Reading Trails ▸ Forget What Was Read on Every
  Page** — the submenu is the confirmation. Clearing browsing history
  offering to include reading trails is still to do.
- Outline right-click: **Mark Section Read / Unread** (flag `manual`;
  credit set to cost or removed). Handy after reading the same book
  elsewhere. The menu's title shows the row's "N % read". A row covers
  its section up to the next row at its level or above
  (`outline_ranges`). Read: `reading_mark_read` and an immediate save.
  Unread: the store only adds deltas, so `forget_reading_units` deletes
  the rows and sets the stored read cost at once.
- **Right-click on the scrollbar** (or a paged view's page bar): the
  reading trail menu — Show on the Scrollbar, Record Reading, Continue
  Reading, **Reading Speed ▸** (150…600 words per minute,
  `ViewSettings::reading_wpm`, default 250, i.e. 25 chars/s) and **Time per
  Picture Page ▸** (`reading_page_s`, default 8 s), and the two Clear
  entries. A speed change rebuilds the units and bumps
  `ReadingState::costs_gen`; each loaded trail then takes the units' new
  costs (`sync_costs`), so credit (seconds spent) keeps its meaning and the
  read share follows the new speed.
- The after-image is warm amber (`theme::scroll_read`), apart from the
  cool blue-grey thumb.
- Preferences: track reading and show on the scrollbar (Reading section).
- Commands go through `execute_command`; the toggle needs `checks.help`
  only if it gets a CLI option (none planned).

## Edge cases

- **Folded sections / reader-mode chrome**: not visible, so not credited.
- **Section focus / cuts**: only what the view shows is credited; keys are
  the same as on the full page, so the trail carries over.
- **Footnote overlay / hover previews**: the footnote strip's notes are
  credited like visible blocks (they are on screen); hover previews are not.
- **Find**: jumping between hits is fast movement and credits nothing; a
  pause on a hit credits what is on screen as usual.
- **Editing own documents**: tracked like anything else; the user can
  pause. Typed text is new text and starts unread, which is fine (the
  author wrote it); optionally credit the block being edited in full.
- **Huge single blocks** (10 MB plain text): chunks keep units small;
  hashing happens only for units that come on screen, cached per document
  generation.
- **Live / chat pages**: new items start unread, so the trail shows what
  came in since — the same question `FreshMarks` answers from fetch
  history, answered from attention instead.

## Slices

1. *(done)* Units + keys for text blocks (also block images and fixed
   layout pages at a fixed cost), crediting with the three gates,
   in-memory map, scrollbar after-image, View toggle. Tests in
   `tests/reading_tests.cpp`.
2. *(done)* Sidestore persistence with delta writes, Clear This Page /
   Clear All, Record Reading pause, `no_save`.
3. *(done)* Continue Reading + reading position, outline bars, history
   "% read".
4. *(done)* Text to speech credits (`heard`), paged views with the page
   bar trail, the page viewer (already covered by its page boxes), the
   gallery's single image.
5. *(done)* Audio / video buckets on the media timeline, resume from the
   trail.
6. *(done)* Adaptive rate, attention hints (caret, pointer; Follow is
   covered by `heard`), margin bars, Mark Section Read / Unread.

## Open questions

- Should hiding the trail also pause tracking? Proposed: no, separate
  switches; hiding is about clutter, pausing about privacy.
- Recency: let old reads fade over months, or keep them until cleared?
  Proposed: keep; `last_time` allows a fade later.
- Content-keyed units could recognise text already read under another
  address (mirror, archive copy, EPUB vs web version). Worth a global
  lookup by unit key later, not in the first slices.
