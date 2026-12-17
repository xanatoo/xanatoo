// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// The "about:" page (Help → About xanatoo): services, formats, images and
// libraries of this build, from the feature switches it was compiled with
// and the library versions it runs against. Every service is listed, also
// the ones that are always built, so it stays the one place that says what
// xanatoo talks to.

#include "xanatoo/about.hpp"
#include "xanatoo/app.hpp"
#include "xanatoo/audio.hpp"
#include "xanatoo/epub_import.hpp"
#include "xanatoo/image_backend.hpp"
#include "xanatoo/math_font.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/tls.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"

#include "xanatoo/sdl.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <imgui.h>
#if XANATOO_SQLITE
#include <sqlite3.h>
#endif

#if XANATOO_FONTCONFIG
#include <fontconfig/fontconfig.h>
#endif
#if XANATOO_THUMTOO
#include <thumtoo/version.hpp>
#endif

namespace xanatoo::app {

namespace {

using xanatoo::AboutItem;
using xanatoo::AboutSection;

#if XANATOO_HTTPS
constexpr bool kHttps = true;
#else
constexpr bool kHttps = false;
#endif

std::string join(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const std::string& s : v) out += (out.empty() ? "" : sep) + s;
  return out;
}

std::string code_list(const std::vector<std::string>& v) {
  std::vector<std::string> q;
  for (const std::string& s : v) q.push_back("`" + s + "`");
  return join(q, ", ");
}

std::string version3(int a, int b, int c) {
  return std::to_string(a) + "." + std::to_string(b) + "." + std::to_string(c);
}

AboutSection services() {
  AboutSection s{"Services", "Pages xanatoo fetches and maps to its own "
                             "document model. Every one is read-only.",
                 {}};
  s.items.push_back({"Web pages", XANATOO_WEB,
                     "http(s) reader view; unsupported MIME types and "
                     "attachments stream to the Downloads panel",
                     "https://example.org/", "`-DXANATOO_WEB=ON`"});
  s.items.push_back({"Site maps", XANATOO_WEB,
                     "`sitemap:host` — a site's structure from its XML "
                     "sitemaps (also the Sitemap panel)",
                     "sitemap:www.gnu.org", "`-DXANATOO_WEB=ON`"});
  s.items.push_back({"Wikipedia", XANATOO_WIKIPEDIA,
                     "`wikipedia:Title` articles via the Wikimedia REST API",
                     "wikipedia:Project_Xanadu", "`-DXANATOO_WIKIPEDIA=ON`"});
  s.items.push_back({"YouTube", XANATOO_YOUTUBE,
                     "`youtube:@handle` channels with every upload, playlists "
                     "and `youtube:watch?v=ID` pages with comments (InnerTube)",
                     "youtube:@GoogleDevelopers", "`-DXANATOO_YOUTUBE=ON`"});
  s.items.push_back({"Video sites", XANATOO_VIDEO,
                     "`peertube:host/c/channel`, `odysee:@channel:id`, "
                     "`dailymotion:xID` and `mediaccc:c/38c3` (media.ccc.de) listings, search and video pages with "
                     "comments and a Watch-with-mpv link (public JSON APIs)",
                     "peertube:video.blender.org", "`-DXANATOO_VIDEO=ON`"});
  s.items.push_back({"Internet Archive", kHttps,
                     "`ia:ID` items (details, description, downloads, Watch-with-mpv) "
                     "and collections with their members, from the public JSON "
                     "APIs; archive.org itself needs JavaScript",
                     "ia:prelinger", "a build with a network feature"});
  s.items.push_back({"PubMed Central", XANATOO_WEB,
                     "`pmc:PMCID` open-access journal articles (JATS XML) with "
                     "figures from the PMC Open Access bucket, also by "
                     "`pmc:pmid:N` / `pmc:doi:10.…`; search with `pmc words`; "
                     "local `.nxml` / JATS `.xml` files read too",
                     "pmc:PMC3257301", "`-DXANATOO_WEB=ON`"});
  s.items.push_back({"Hacker News", XANATOO_HN,
                     "`hn:` lists and threads (Firebase + Algolia APIs)",
                     "hn:", "`-DXANATOO_HN=ON`"});
  s.items.push_back({"Forums", XANATOO_FORUMS,
                     "`discourse:host`, `lobsters:`, `fourchan:board/`, "
                     "`stackexchange:host`, `bsky:handle`, `twitter:handle`, `fxtwitter:handle`, `flarum:host` and "
                     "`lesswrong:` listings and threads (public JSON / GraphQL "
                     "APIs; LessWrong search)",
                     "lobsters:", "`-DXANATOO_FORUMS=ON`"});
  s.items.push_back({"Digg", XANATOO_FORUMS,
                     "`digg:` feeds, `digg:search?query=…` and posts with "
                     "attributed source links (public read-only MCP)",
                     "digg:", "`-DXANATOO_FORUMS=ON`"});
  s.items.push_back({"Reddit", XANATOO_REDDIT,
                     "`reddit:r/…` subreddits and threads (public .json)",
                     "reddit:r/linux/", "`-DXANATOO_REDDIT=ON`"});
  s.items.push_back({"Lemmy", XANATOO_LEMMY,
                     "`lemmy:instance/c/…` communities and posts (API v3)",
                     "lemmy:lemmy.world/c/technology", "`-DXANATOO_LEMMY=ON`"});
  s.items.push_back({"Mastodon", kHttps,
                     "Profiles, conversations, hashtag timelines and trends (public REST API)",
                     "mastodon:mastodon.social/@Mastodon", "a build with HTTPS"});
  s.items.push_back({"Threads", kHttps,
                     "Public profiles and keyword search. Meta API access needs a Threads user token.",
                     "threads:@threads", "a build with HTTPS"});
  s.items.push_back({"ActivityPub", kHttps,
                     "Read public actors, posts, and collections by their HTTPS object address.",
                     "activitypub:pixelfed.social/users/dansup", "a build with HTTPS"});
  s.items.push_back({"Matrix", XANATOO_MATRIX,
                     "`matrix:r/room:server` rooms, `matrix:u/user:server` "
                     "profiles and `matrix:directory/server` public room "
                     "directories (read-only; messages need an access token)",
                     "matrix:directory/matrix.org", "`-DXANATOO_MATRIX=ON`"});
  s.items.push_back({"Nostr", XANATOO_NOSTR,
                     "`note1…` / `npub1…` / `nostr:…` notes, threads and "
                     "profiles over relay WebSockets",
                     "nostr:recent", "`-DXANATOO_NOSTR=ON`"});
  s.items.push_back({"Search", true,
                     "search bar (Ctrl+K) and `search:<engine>:<words>` "
                     "pages over the engines of `search.sexp`; every engine "
                     "is a URL template, so each needs the client that "
                     "reads its results (web, feeds, ebooks)",
                     "search:wikipedia:xanadu", ""});
  s.items.push_back({"Gemini", XANATOO_GEMINI, "`gemini://` capsules",
                     "gemini://geminiprotocol.net/", "`-DXANATOO_GEMINI=ON`"});
  s.items.push_back({"Usenet (NNTP)", XANATOO_NNTP,
                     "`news://server/group` threads, group lists and "
                     "articles over NNTP (`nntps://` with TLS); anonymous "
                     "reading only",
                     "datadir:docs/services/usenet.md", "`-DXANATOO_NNTP=ON`"});
  s.items.push_back({"RSS / Atom feeds", XANATOO_FEEDS,
                     "feed URLs, `feed:` finds a page's feed",
                     "examples/feeds.md", "`-DXANATOO_FEEDS=ON`"});
  s.items.push_back({"Ebooks", XANATOO_EBOOKS,
                     "Standard Ebooks catalogue, Project Gutenberg and "
                     "`.epub` downloads",
                     "examples/books.md", "`-DXANATOO_EBOOKS=ON`"});
  if (kHttps)
    s.items.push_back({"TLS", true,
                       std::string(xanatoo::TlsStream::backend()) +
                           " (peer certificates are not verified yet)",
                       {}, {}});
  else
    s.items.push_back({"TLS", false, "every network service needs it",
                       {}, "a network service"});
  return s;
}

AboutSection formats() {
  AboutSection s{"Document formats", {}, {}};
  s.items.push_back({"Markdown", true, "`.md`, editable", {}, {}});
  s.items.push_back({"Org", true, "`.org`, editable", {}, {}});
  s.items.push_back({"XML", true, "`.xml`, xanatoo's own tree (canonical)",
                     "examples/semantic.xml", {}});
  s.items.push_back({"S-expressions", true, "`.sexp`, read-only (older form)",
                     "examples/sample.sexp", {}});
  s.items.push_back({"Gemtext", true, "`.gmi`, `.gemini`",
                     "examples/gemini-sample.gmi", {}});
  s.items.push_back({"HTML", true, "`.html`, read-only", {}, {}});
  s.items.push_back({"EPUB", true, "`.epub`, read-only, built in when pandoc is missing",
                     {}, {}});
  const bool pandoc = xanatoo::pandoc_available();
  s.items.push_back(
      {"Pandoc import", pandoc,
       code_list(xanatoo::pandoc_extensions()) +
           ", read-only through cached Markdown",
       {}, "`pandoc` on PATH"});
  // Fixed-layout pages (docs/FIXED_LAYOUT.md): page lists, sizes and tiles
  // all come from thumtoo.
#if XANATOO_THUMTOO
  s.items.push_back({"PDF", thumtoo::feature_mupdf(),
                     "`.pdf` pages with outline, read-only", {},
                     "thumtoo with MuPDF"});
  s.items.push_back({"DjVu", thumtoo::feature_djvu(),
                     "`.djvu`, `.djv` pages with outline, read-only", {},
                     "thumtoo with DjVuLibre"});
  s.items.push_back({"Comic archives", true,
                     "`.cbz`, `.cbr`, `.cb7`, `.cbt` pages in name order, read-only",
                     {}, {}});
#else
  s.items.push_back({"PDF, DjVu, comic archives", false, "fixed-layout pages", {},
                     "`-DXANATOO_THUMTOO=ON`"});
#endif
  s.items.push_back({"Style sheets", true, "`styles/*.xss` (Layout → Style sheet)",
                     {}, {}});
  // TeX formulas need an OpenType math font; without one they show their source.
  const std::string math_font = xanatoo::find_math_font_path();
  s.items.push_back({"TeX math", !math_font.empty(),
                     "`$…$` and `$$…$$` formulas, also from web pages and "
                     "Wikipedia; set from the MATH table of `" +
                         (math_font.empty() ? std::string("a math font")
                                            : math_font) +
                         "`",
                     "examples/math.md", "an installed math font (Latin Modern Math, STIX Two Math, …)"});
  return s;
}

AboutSection images() {
  AboutSection s{"Images", {}, {}};
#if XANATOO_THUMTOO
  s.items.push_back({"thumtoo", true,
                     std::string(thumtoo::version_string()) +
                         "; thumbnails from a tile cache shared with galapix "
                         "and biltoo",
                     {}, {}});
  s.items.push_back({"libvips", true,
                     xanatoo::image_backend_vips_version() + ": " +
                         code_list(xanatoo::image_backend_suffixes()),
                     {}, {}});
  // Only the backends that change what xanatoo shows: thumbnails of
  // documents used as images. Archives / curl / D-Bus are not used here.
  s.items.push_back({"MuPDF", thumtoo::feature_mupdf(),
                     "PDF / EPUB pages as image thumbnails", {},
                     "thumtoo with MuPDF"});
  s.items.push_back({"DjVuLibre", thumtoo::feature_djvu(),
                     "DjVu pages as image thumbnails", {},
                     "thumtoo with DjVuLibre"});
#else
  s.items.push_back({"thumtoo", false, "libvips formats, shared tile cache",
                     {}, "`-DXANATOO_THUMTOO=ON`"});
  s.items.push_back({"stb_image", true, "PNG, JPEG, GIF, BMP", {}, {}});
#endif
  s.items.push_back({"Remote images", kHttps,
                     "http(s) images download in the background", {},
                     "a network service"});
  return s;
}

AboutSection sound() {
  AboutSection s{"Sound", {}, {}};
#if defined(__ANDROID__) || defined(__linux__)
  std::string speech =
      "Open Panels → Text to Speech, or right-click or long-press a "
      "sentence and choose Read Aloud from Here. Reading starts at once; "
      "Play and Pause control it. The panel shows the sentence being read. "
      "Drag the estimated timeline to jump through the passage. "
      "The highlight fills as the sentence is spoken. "
      "Use Follow to keep the spoken line in the upper third of the view. "
      "Use Speed and Voice to change how the text is read. ";
#if defined(__ANDROID__)
  speech += "No Xanatoo setting is required. Android 5.1 and later use "
            "voices from the system text-to-speech engine. If playback fails, check "
            "that Android has a speech engine and a voice installed.";
#else
  speech += "Requires a running text2sprech Piper server. The default socket "
            "is `/tmp/text2sprech-piper.sock`. Set `TEXT2SPRECH_PIPER_SOCKET` "
            "to use a different socket.";
#endif
  s.items.push_back({"Text to Speech", true, std::move(speech), {}, {}});
#else
  s.items.push_back({"Text to Speech", false, {}, {}, "Linux or Android"});
#endif
  s.items.push_back({"Audio links", true,
                     "MP3, FLAC, Ogg Vorbis and WAV play in the Media panel (" +
                         xanatoo::audio_decoder_versions() + ")",
                     "examples/sound.md", {}});
  s.items.push_back({"Remote audio", kHttps, "http(s) audio links download, then play",
                     {}, "a network service"});
  const std::string backend = xanatoo::media_backend_name();
  s.items.push_back({"Video, Opus, AAC", !backend.empty(),
                     backend.empty() ? "not in this build; mpv links on video pages"
                                     : "play in the Media panel (" + backend + ")",
                     backend.empty() ? std::string() : std::string("examples/video.md"),
                     backend.empty() ? "XANATOO_FFMPEG" : ""});
  return s;
}

AboutSection libraries(App& app) {
  AboutSection s{"Platform", {}, {}};
  std::string sdl = xanatoo::sdl::runtime_version() + " on " + SDL_GetPlatform();
  if (const char* v = SDL_GetCurrentVideoDriver()) sdl += ", video " + std::string(v);
  if (app.sdl)
    if (const char* name = xanatoo::sdl::renderer_name(app.sdl))
      sdl += ", renderer " + std::string(name);
  s.items.push_back({"SDL", true, sdl, {}, {}});
  s.items.push_back({"FreeType", true,
                     version3(FREETYPE_MAJOR, FREETYPE_MINOR, FREETYPE_PATCH),
                     {}, {}});
#if XANATOO_FONTCONFIG
  const int fc = FcGetVersion();
  s.items.push_back({"FontConfig", true,
                     version3(fc / 10000, fc / 100 % 100, fc % 100) +
                         ", font families by name",
                     {}, {}});
#else
  s.items.push_back({"FontConfig", false, "font families by name", {},
                     "`-DXANATOO_FONTCONFIG=ON`"});
#endif
#if XANATOO_SQLITE
  s.items.push_back({"SQLite", true,
                     std::string(sqlite3_libversion()) +
                         ", persisted folds and view state",
                     {}, "`-DXANATOO_SQLITE=ON`"});
#else
  s.items.push_back({"SQLite", false, "persisted folds and view state",
                     {}, "`-DXANATOO_SQLITE=ON`"});
#endif
  s.items.push_back({"Dear ImGui", true, IMGUI_VERSION ", menus and toolbars",
                     {}, {}});
  s.items.push_back({"Drafts", true, "unsaved edits in the revision store",
                     "drafts:", {}});
  for (const auto& [label, dir] :
       {std::pair<const char*, std::string>{"Settings", xanatoo::config_dir()},
        {"State", xanatoo::state_dir()},
        {"User data", xanatoo::user_data_dir()},
        {"Cache", xanatoo::cache_dir()},
        {"Data", xanatoo::data_dir()}})
    if (!dir.empty()) s.items.push_back({label, true, "`" + dir + "`", {}, {}});
  return s;
}

}  // namespace

std::string about_page_markdown(App& app) {
  xanatoo::AboutInfo info;
  info.version = xanatoo::version_string();
  info.revised = xanatoo::revision_date();
  info.sections = {services(), formats(), images(), sound(), libraries(app)};
  return xanatoo::about_markdown(info);
}

void open_about_page(App& app) {
  show_doc_in_pane(app, app.focus,
                   xanatoo::parse_document(about_page_markdown(app), {}),
                   kAboutPage);
}

}  // namespace xanatoo::app
