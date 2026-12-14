# xanatoo

**A document you can walk around in.**

xanatoo is a lightweight, native hypertext workspace: a live document editor,
reader, and explorer built with **C++20, SDL3, FreeType, and Dear ImGui**. It
draws inspiration from Ted Nelson's Xanadu and stretchtext, HyperCard, classical
typesetting, and the Canon Cat.

Edit a document directly on the page, unfold a detailed explanation, follow a
link to a particular passage, or read a web article and an ebook side by side.
Local files, imported books, journal articles, feeds, forums, and many online
services share one semantic document model and layout engine. It is
deliberately **not** a full CSS/JavaScript web browser.

![xanatoo with the Outline panel docked on the left, the document tour in the middle and the Wikipedia article on Ted Nelson as a native view on the right](docs/screenshot-workspace.png)

*The bundled document tour next to Wikipedia's article on Ted Nelson, read
through its API as a native view. Photo of Ted Nelson by Dgies,
[CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/).*

Website and downloads: **[xanatoo.github.io](https://xanatoo.github.io/)**.
For the original vision see [PROPOSAL.md](PROPOSAL.md); for the evolving design,
see [docs/BRAINSTORM.md](docs/BRAINSTORM.md) and [TODO.md](TODO.md).

## What it does

- **Write on the page.** Edit paragraphs, headings, lists, tables, code, links,
  figures, and notes without switching between source and preview. Documents
  open locked for reading; **F2** or the padlock unlocks them. Reorder blocks,
  adjust columns and image sizes, and undo edits.
- **Follow passages, not just pages.** Expand/collapse stretchtext, sections
  and list items; link to a named section, selected text, or a line of a text
  file (`line:N`); show just a passage (`//`), or navigate to and highlight it
  (`#`). Embed labelled passages with `:::include`. In discussion threads,
  quoted text links back to its origin, and the **Context** panel previews
  quotes, transclusions and links without leaving the page.
- **Read your way.** Switch between scrolling and paged spreads (one to three
  columns), use section focus and the outline, toggle web reader mode, show
  footnotes in a bottom strip, zoom text per view, site, tab, or panel, and
  choose semantic S-expression style sheets (previewed on menu hover).
- **Know what you have read.** The *reading trail* tracks what you actually
  read, without bookmarks: read passages darken on the scrollbar,
  **Continue Reading** finds your place again, and items that are new since
  your last visit to a page are marked. Speech, page views, gallery images,
  audio and video count too.
- **Listen.** **Text to Speech** reads a document aloud from the caret or any
  sentence, highlights the spoken words and follows them on the page (system
  voices on Android, a local Piper server on Linux). A **Media** panel plays
  audio and video while it downloads, including HLS streams, with speed
  control, A-B loops, fullscreen, and position bookmarks.
- **Arrange the workspace.** Tabs (also as a dockable vertical tab tree that
  keeps link tabs under their opener), tiled panes, movable/dockable document
  windows and panels, per-view Back/Forward history, reopening closed tabs,
  bookmarks in folders, and session restoration. The **History** panel shows
  every visit as a branching trail and keeps a snapshot of each page as it
  was seen.
- **Explore written material.** Open HTML pages, RSS/Atom feeds, Wikipedia,
  Hacker News, Reddit, Lemmy/PieFed, Mastodon, Bluesky, X, Nostr, Matrix,
  Usenet, Discourse, Lobsters, Stack Exchange, LessWrong, Digg and other
  forums, GitHub/GitLab repositories, YouTube, PeerTube and other video
  sites, the Internet Archive and the Wayback Machine, public MEGA links,
  and the small net (Gemini, Gopher, Finger, Spartan, Nex) in native document
  views. Subscribe to any fetchable address and follow its unread items in
  the **Subscriptions** menu. Nostr accounts can sign, post and reply.
  Search with a configurable engine list and browse a curated directory.
- **Read books, papers, and images.** Open EPUB, DOCX, and ODT natively,
  browse Standard Ebooks and Gutenberg, read JATS journal articles and
  PubMed Central papers (`pmc:`, search through Europe PMC) with their
  figures, view PDF, DjVu, and comic archives in a page viewer with pinch
  zoom and swipe page turns, import many other formats through Pandoc, and
  view any page's images as a zoomable gallery (`page//gallery`). TeX math
  and MathML use an OpenType MATH font.
- **Browse source code.** Source files open as highlighted code; **F12** or
  Ctrl+click goes to a definition through a language server or ctags, and
  a language server's semantic tokens colour the code.
- **Keep drafts and revisions.** Unsaved local edits are autosaved to a
  content-addressed SQLite revision store. Revision history branches on
  edits; compare any two revisions in a diff, revert, reopen drafts, and
  continue where you left off without an automatic discard of unfinished work.

For a guided tour of actual document elements, open
[`examples/tour.md`](examples/tour.md) (also in **Help → Examples**).

## Run it

The easiest path on Linux with Nix flakes is:

```sh
nix run github:xanatoo/xanatoo
nix run github:xanatoo/xanatoo -- notes.md
nix run github:xanatoo/xanatoo -- wikipedia:Ted_Nelson
```

From a checkout:

```sh
nix build
./result/bin/xanatoo                       # opens the welcome document
./result/bin/xanatoo notes.md other.md     # two panes
./result/bin/xanatoo examples/tour.md
```

Or build with CMake and a C++20 compiler, SDL3, FreeType, and the libraries
required by the selected optional features (see `CMakeLists.txt`):

```sh
cmake -S . -B build -DXANATOO_THUMTOO=OFF
cmake --build build -j
./build/xanatoo examples/welcome.md
```

`--font PATH` selects a TTF/OTF face, followed by `XANATOO_FONT` and the normal
font search. Run `xanatoo --help` or `man xanatoo` for options, including
`--fullscreen`, `--geometry`, `--ui-scale`, and the directory overrides.

### Android and handhelds

The Nix flake also builds an **Android 5.1+ APK** and an **R36S/PortMaster**
package:

```sh
nix build .#xanatoo-android
nix build .#xanatoo-r36s-portmaster-zip
```

Android supports touch gestures and the system keyboard; on R36S, a gamepad
drives navigation, a software pointer, and an on-screen keyboard. See
[docs/ANDROID.md](docs/ANDROID.md) and [mk/r36s/README.md](mk/r36s/README.md).
Prebuilt development snapshots are linked on the
[website](https://xanatoo.github.io/#download).

An **aarch64 Linux** package (`nix build .#xanatoo-aarch64-linux`) is
cross-compiled on x86_64.

### Windows and WebAssembly (experimental)

The flake also builds **32-/64-bit Windows** packages with MinGW-w64 and a
**WebAssembly** version for the browser with Emscripten:

```sh
nix build .#xanatoo-win32-zip
nix build .#xanatoo-win64-zip
nix build .#xanatoo-wasm
nix run .#xanatoo-wasm   # serve the browser version locally
```

Those builds default to `XANATOO_MINIMAL_PORT=ON`, which omits FontConfig
and the PDF / DjVu / comics page viewer on Windows. The Windows builds keep
the network services (web pages, feeds, forums, Wikipedia, Nostr, Gemini,
Gopher and the rest, over Winsock and Mbed TLS) and the SQLite stores for
revisions, history and bookmarks.

The **browser edition** goes further: it reads Wikipedia, Hacker News, feeds,
Lemmy, Mastodon, Bluesky, Matrix, Stack Exchange, GitHub/GitLab, the
Internet Archive, the video sites and Nostr (with signing) through the
browser's fetch and WebSocket APIs, for every site that allows cross-origin
requests. Settings, bookmarks, history, drafts, and revisions are kept in
SQLite stores saved to the browser's IndexedDB. "Open file…" and drag and drop
load local files; PDF, DjVu and comics open through the bundled page
viewer. Saving back to the host is not supported yet.

GitHub Actions builds these same flake outputs and uploads the resulting
artifacts. See [docs/PORTS.md](docs/PORTS.md) for the optional standalone
CMake commands, packaged assets, and the currently unsupported features.

## Documents, formats, and addresses

| Input | How xanatoo handles it |
| --- | --- |
| Markdown (`.md`), Org (`.org`) | Direct, editable semantic documents |
| XML (`.xml`) | Canonical structured document form: fixed tags, quoted attributes, builtin escapes; lossless, editable and exportable ([subset definition](docs/XML.md)) |
| S-expression (`.sexp`, `.glyph`, `.ss`) | Older structured form; read only |
| Local `.html`, HTTP(S) pages | Simplified semantic HTML, read-only; no CSS/JavaScript engine |
| Gemtext (`.gmi`, `.gemini`), `gemini://` | Native document parser and optional network client |
| Plain text (`.txt`) | Kept line by line in monospace (blank lines split blocks); saved back as plain text |
| Source code | Highlighted code, `line:N` addresses, Go to Definition (ctags / language server) |
| PDF, DjVu, CBZ/CBR/CB7/CBT | Page viewer (fit, spreads, pinch zoom), also for web links |
| Audio and video | Media panel (built-in MP3/FLAC/Vorbis/WAV; FFmpeg or Android MediaCodec for the rest, HLS) |
| Other binary files (archives, …) | A short "binary data" page instead of the bytes |
| RSS / Atom feeds | Read-only threads and entries, subscribable |
| `wikipedia:`, `hn:`, `reddit:`, `lemmy:`, `bsky:`, `twitter:`, `nostr:`, `matrix:`, `news:`, `youtube:`, `ia:`, `wayback:`, `mega:`, … | Service-specific document views ([status per service](docs/SERVICE_STATUS.md)) |
| `gemini://`, `gopher://`, `finger://`, `spartan://`, `nex://` | Small-net clients; Gemini with TOFU certificates and client identities |
| JATS XML, `pmc:` | Journal articles with figures, references and MathML |
| EPUB, DOCX, ODT | Native importers for reading, no Pandoc needed |
| reStructuredText, LaTeX, and more | Read-only import through optional Pandoc |
| Images and `:::collection` | Inline/block images, cards, thumbnails, `//gallery` view |

The document language includes headings/sections/articles, nested lists and
tasks, links and typed relations, tables, definition lists, figures, citations,
footnotes, margin asides, columns, transclusion, stretchtext, and `$…$` /
`$$…$$` TeX math. See [FORMAT.md](FORMAT.md),
[examples/tour.md](examples/tour.md), and [docs/MATH.md](docs/MATH.md).

Addresses can identify *part* of a document:

```text
notes.md#id:introduction       whole document, passage marked
notes.md//id:introduction      that section as the current view
notes.md#text:hypertext        selected text, marked in context
main.cpp#line:120              a line of a text or source file
page.html//gallery             the page's images as a gallery
notes.md//source-raw            original Markdown/HTML text
notes.md//source-xml            live semantic tree as XML
```

The `#text:` form accepts a richer quote/context selector as documented in
[docs/PASSAGES.md](docs/PASSAGES.md). Some advanced selectors (such as
image-region crops and clipped multi-block text ranges) are still planned;
see that document for their status. Source URLs and imported formats remain
read-only, with Save As offering an editable Markdown copy.

## Everyday controls

| Action | Shortcut |
| --- | --- |
| Open a file or address | **Ctrl+L** |
| Find in the current document / next match (Shift: previous) | **Ctrl+F** / **Enter** or **F3** |
| Search the web/services (choose engine) | **Ctrl+Alt+K** |
| Toggle split view | **Ctrl+\\** |
| New tab / close / reopen closed tab | **Ctrl+T** / **Ctrl+W** / **Ctrl+Shift+T** |
| Next / previous tab | **Ctrl+PgDn** / **Ctrl+PgUp** |
| Outline / page navigation panel | **Ctrl+Shift+O** / **Ctrl+Alt+P** |
| Bookmark a selection or page | **Ctrl+Shift+B** |
| Paged reading / web reader mode | **F8** / **F9** |
| Lock / unlock document | **F2** |
| Go to definition (source files) | **F12** or **Ctrl+click** |
| Image gallery of the page | **Ctrl+Alt+I** |
| Save / Save As / undo | **Ctrl+S** / **Ctrl+Shift+S** / **Ctrl+Z** |
| Keyboard reference | **F1** |

The menu bar and toolbar expose more commands: structure editing, dragging
blocks and column gutters, dockable windows, styles, bookmarks, collections,
and per-view reading options. See [examples/help.md](examples/help.md) for
the complete keyboard reference.

## Display and state

Style sheets (`styles/*.xss`) control *semantic roles*, not CSS selectors.
They can change typography, spacing, margins, side boxes, colours, and paper
backgrounds; reader preferences like zoom and paged mode stay separate from
the document. See [docs/STYLESHEETS.md](docs/STYLESHEETS.md).

| Data | Default location |
| --- | --- |
| Preferences (`view.conf`) | `$XDG_CONFIG_HOME/xanatoo/` |
| Drafts/revisions, folds, bookmarks, history and snapshots, reading trail, sessions, cookies | `$XDG_STATE_HOME/xanatoo/` |
| Your style sheets and search engines (`search.sexp`) | `$XDG_DATA_HOME/xanatoo/` |
| Images, thumbnails, media, EPUB import cache | `$XDG_CACHE_HOME/xanatoo/` |
| Files downloaded from web links | `XDG_DOWNLOAD_DIR` / user Downloads folder; Android uses the system Downloads collection ([details](docs/DOWNLOADS.md)) |

Use `--config-dir`, `--state-dir`, `--user-data-dir`, or `--cache-dir` to
redirect these. `--portable` keeps them under `userdata/` beside the
executable; `--no-save` disables persistent state, and `--new-session` skips
restoring the previous workspace. `--show-paths` prints the resolved paths.

## Development status and scope

xanatoo is experimental. The HTML reader prioritizes text structure over
browser fidelity: it does not execute JavaScript, apply site CSS, or support
interactive web forms. Several services rely on public APIs and may stop
working when those services change.
[docs/SERVICE_STATUS.md](docs/SERVICE_STATUS.md) lists what each service
supports (reading, search, subscriptions, posting, accounts).

**Network security:** HTTPS and Nostr WSS connections now require a trusted
server certificate and matching hostname. Missing CA stores and invalid
certificates fail closed (see [TLS notes](docs/TLS.md)); this change has not
yet been device-tested on all Android targets. Gemini permits self-signed
certificates using TOFU pinning: the first certificate of a server is
trusted and pinned automatically, which does not authenticate the **first**
connection. A later certificate change stops the request before the URL is
sent and shows a warning; the Gemini icon in the address bar opens the
dockable Certificates panel, where the new certificate is trusted or the old
one kept, and pins are viewed (subject, issuer, validity, fingerprints) or
forgotten. Verify fingerprints independently when that matters.
Plain `http://` URLs are supported but carry data without encryption or
authentication. Redirects may upgrade HTTP to HTTPS, never downgrade HTTPS
to HTTP.

The project follows [gamepkgstd](https://github.com/Grumbel/gamepkgstd)
where applicable, with editor-specific exceptions documented in the
implementation. The code and design notes live in:

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — content, layout, interaction,
  and rendering;
- [docs/REVISIONS.md](docs/REVISIONS.md) — draft store and future identity;
- [docs/PASSAGES.md](docs/PASSAGES.md) — addresses, cuts, marks, and embeds;
- [docs/READING.md](docs/READING.md) — the reading trail;
- [docs/HISTORY.md](docs/HISTORY.md) — visit graph, snapshots, shared SQLite;
- [docs/SOURCE_CODE.md](docs/SOURCE_CODE.md) — code view and definitions;
- [docs/SERVICE_STATUS.md](docs/SERVICE_STATUS.md) — what each service supports;
- [GLOSSARY.md](GLOSSARY.md) — terms used throughout the project;
- [docs/DOWNLOADS.md](docs/DOWNLOADS.md) — MIME routing, progress and saved files;
- [docs/PORTS.md](docs/PORTS.md) — Windows and WebAssembly builds and limits;
- [docs/BRAINSTORM.md](docs/BRAINSTORM.md) — long-term hypertext direction;
- [TODO.md](TODO.md) — current status and open work.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
