// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Page panel: service links and the navigation and side bars of the focused page
// (Chrome nodes `margin_chrome` accepts), shown in a dockable, resizable
// tool window like the heading outline instead of in the text. A tool view
// of the focused pane: no document of its own. While it is open the panes
// leave those regions out (`LayoutEngine::set_hide_panel_chrome`).

#include <algorithm>
#include <exception>
#include <thread>

#include "xanatoo/app.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/layout.hpp"
#include "xanatoo/gemini.hpp"
#include "xanatoo/forums.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"

namespace xanatoo::app {

namespace {

constexpr size_t kMaxRows = 3000;

std::string directory_ref(std::string_view address) {
#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
  if (const auto ref = xanatoo::parse_forum_ref(address)) {
    if (ref->site == ForumSite::FourChan) return "fourchan:";
    if (ref->site == ForumSite::Discourse)
      return "discourse:" + ref->host + "/categories";
  }
#else
  (void)address;
#endif
  return {};
}

bool directory_ready(const PagePanel& pg) {
  return pg.directory_load &&
         pg.directory_load->done.load(std::memory_order_acquire);
}

#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
void read_directory(PageDirectoryLoad& out, const Document& doc, bool boards) {
  using K = NodeKind;
  for (const Node& node : doc.nodes) {
    if (out.rows.size() >= kMaxRows) break;
    if (boards && node.kind == K::Header && node.parent != INVALID_NODE &&
        doc.get(node.parent).kind == K::Article) {
      out.rows.push_back({PageRow::Group, 0, plain_text(doc, node.id), {}, true});
      continue;
    }
    if (boards ? node.kind != K::ListItem : node.kind != K::Header) continue;
    for (const InlineSpan& span : node.spans) {
      if (span.kind != InlineKind::Link) continue;
      const auto ref = xanatoo::parse_forum_ref(span.href);
      if (!ref) continue;
      if (boards ? ref->site != ForumSite::FourChan || ref->path.empty()
                 : ref->site != ForumSite::Discourse ||
                       !xanatoo::starts_with(ref->path, "c/"))
        continue;
      out.rows.push_back({PageRow::Link, 0, span.text, span.href, true});
      break;
    }
  }
}
#endif

void update_directory(App& app, const std::string& ref) {
#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
  PagePanel& pg = app.page;
  if (ref.empty() || pg.directory_ref == ref) return;
  // Let the current request finish before starting another if focus moves.
  if (pg.directory_load && !directory_ready(pg)) return;
  pg.directory_ref = ref;
  pg.directory_load = std::make_shared<PageDirectoryLoad>();
  pg.built = false;
  const bool boards = ref == "fourchan:";
  if (const DocBuffer* b = find_buf(app, find_buffer(app, ref));
      b && !b->placeholder) {
    read_directory(*pg.directory_load, b->doc, boards);
    pg.directory_load->done.store(true, std::memory_order_release);
    return;
  }
  std::thread([ref, boards, out = pg.directory_load] {
    try {
      if (auto doc = xanatoo::forum_fetch(ref, &out->error))
        read_directory(*out, *doc, boards);
    } catch (const std::exception& e) {
      out->error = e.what();
    }
    out->done.store(true, std::memory_order_release);
  }).detach();
#else
  (void)app;
  (void)ref;
#endif
}

void append_directory(PagePanel& pg, const std::string& ref,
                      const std::string& address, bool ready) {
  if (ref.empty()) return;
  const bool boards = ref == "fourchan:";
  const std::string label = boards ? "Boards" : "Categories";
  pg.rows.push_back({PageRow::Label, 0, label, {}});
  pg.rows.push_back({PageRow::Link, 0, "Open " + label + " page", ref, true});
  if (!ready || pg.directory_load->rows.empty() || !pg.directory_load->error.empty()) {
    std::string status = "Loading…";
    if (ready)
      status = pg.directory_load->error.empty() ? "No entries"
                                                : pg.directory_load->error;
    pg.rows.push_back({PageRow::Text, 0, std::move(status), {}});
    return;
  }
  const auto current = xanatoo::parse_forum_ref(address);
  const auto entry_key = [boards](std::string_view path) {
    if (boards) return path.substr(0, path.find('/'));
    if (xanatoo::starts_with(path, "c/")) return path.substr(path.rfind('/') + 1);
    return std::string_view{};
  };
  const std::string_view key = current ? entry_key(current->path) : std::string_view{};
  for (PageRow row : pg.directory_load->rows) {
    if (!key.empty() && row.kind == PageRow::Link) {
      if (const auto target = xanatoo::parse_forum_ref(row.href))
        row.current = entry_key(target->path) == key;
    }
    pg.rows.push_back(std::move(row));
  }
}

std::string trimmed(std::string s) {
  std::string_view v = s;
  xanatoo::trim_ascii(v);
  return std::string(v);
}

std::string capitalised(std::string s) {
  if (!s.empty() && s[0] >= 'a' && s[0] <= 'z')
    s[0] = static_cast<char>(s[0] - 'a' + 'A');
  return s;
}

void collect(const xanatoo::Document& doc, xanatoo::NodeId id, int depth,
             std::vector<PageRow>& rows) {
  if (rows.size() >= kMaxRows || id == xanatoo::INVALID_NODE ||
      id >= doc.next_id)
    return;
  const xanatoo::Node& n = doc.get(id);
  if (n.id != id) return;
  using K = xanatoo::NodeKind;
  const bool group = n.kind == K::Header || n.kind == K::Heading;
  bool has_link = false;
  for (const xanatoo::InlineSpan& sp : n.spans)
    if (sp.kind == xanatoo::InlineKind::Link && !sp.href.empty())
      has_link = true;
  if (has_link) {
    for (const xanatoo::InlineSpan& sp : n.spans) {
      // Bold text between the links: "Site:" names a group, a bare word is
      // the current page of a "Site: a · b · c" bar.
      if (sp.kind == xanatoo::InlineKind::Strong) {
        std::string t = trimmed(sp.text);
        if (!t.empty() && t.back() == ':') {
          t.pop_back();
          t = trimmed(std::move(t));
          if (!t.empty())
            rows.push_back({PageRow::Group, depth, std::move(t), {}});
        } else if (!t.empty()) {
          rows.push_back({PageRow::Text, depth, std::move(t), {}});
        }
        continue;
      }
      if (sp.kind != xanatoo::InlineKind::Link || sp.href.empty()) continue;
      std::string t = trimmed(sp.text);
      if (t.empty() || t == xanatoo::kInlineImageText) t = sp.href;
      rows.push_back({PageRow::Link, depth, std::move(t), sp.href});
    }
  } else if (!n.spans.empty()) {
    std::string t = trimmed(xanatoo::plain_text(doc, id));
    if (!t.empty())
      rows.push_back({group ? PageRow::Group : PageRow::Text, depth,
                      std::move(t), {}});
  }
  const int sub = n.kind == K::List ? depth + 1 : depth;
  for (xanatoo::NodeId c : n.children) collect(doc, c, sub, rows);
}

// The regions the panel shows, in document order. They may sit inside a
// bigger region (a page header that holds the navigation).
std::vector<xanatoo::NodeId> panel_regions(const xanatoo::Document& doc) {
  std::vector<xanatoo::NodeId> out;
  if (doc.root == xanatoo::INVALID_NODE) return out;
  std::vector<xanatoo::NodeId> stack{doc.root};
  while (!stack.empty()) {
    const xanatoo::NodeId id = stack.back();
    stack.pop_back();
    if (id == xanatoo::INVALID_NODE || id >= doc.next_id) continue;
    const xanatoo::Node& n = doc.get(id);
    if (n.id != id) continue;
    if (xanatoo::margin_chrome(doc, n)) {
      out.push_back(id);
      continue;
    }
    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back(*it);
  }
  return out;
}

void rebuild(App& app) {
  PagePanel& pg = app.page;
  Pane& p = focused_pane(app);
  const xanatoo::Document& doc = doc_of(app, p);
  const PageInfoCache& info = focused_page_info(app);
  const std::string directory = directory_ref(info.path);
  update_directory(app, directory);
  const bool ready = !directory.empty() && directory == pg.directory_ref &&
                     directory_ready(pg);
  const uint64_t key = ((static_cast<uint64_t>(p.buf) << 32) ^
                        (static_cast<uint64_t>(doc.next_id) * 2654435761u) ^
                        doc.nodes.size()) +
                       info.gen * 0x9E3779B97F4A7C15ull + ready;
  if (key == pg.key && pg.built) return;
  pg.key = key;
  pg.built = true;
  pg.rows.clear();
  append_directory(pg, directory, info.path, ready);
  for (const xanatoo::ServiceRow& group : info.service_nav) {
    pg.rows.push_back({PageRow::Label, 0, group.label, {}});
    for (const xanatoo::ServiceLink& link : group.links) {
      const auto kind = link.ref.empty() ? PageRow::Text : PageRow::Link;
      pg.rows.push_back({kind, 0, link.text, link.ref});
    }
  }
  // What the page declares about its neighbours (<link rel=next> …): the
  // old browsers' site navigation bar, until it finds a better home.
  const xanatoo::PageLinks& links = info.links;
  const bool canonical = !links.canonical.empty() && links.canonical != info.path;
  if (!links.relations.empty() || canonical) {
    pg.rows.push_back({PageRow::Label, 0, "Page links", {}});
    for (const xanatoo::PageRelation& r : links.relations) {
      std::string text(xanatoo::page_relation_label(r.rel));
      if (!r.title.empty()) text += ": " + r.title;
      pg.rows.push_back({PageRow::Link, 0, std::move(text), r.url});
    }
    if (canonical)
      pg.rows.push_back({PageRow::Link, 0, "Canonical address", links.canonical});
  }
  for (xanatoo::NodeId region : panel_regions(doc)) {
    const xanatoo::Node& n = doc.get(region);
    pg.rows.push_back({PageRow::Label, 0, capitalised(n.summary), {}});
    const size_t before = pg.rows.size();
    for (xanatoo::NodeId c : n.children) collect(doc, c, 0, pg.rows);
    if (pg.rows.size() == before) pg.rows.pop_back();
  }
  pg.sel = std::clamp(pg.sel, 0, std::max(0, static_cast<int>(pg.rows.size()) - 1));
}

// Relayout of every pane: they show or leave out the regions.
void relayout_all(App& app) {
  for (int pi : live_views(app))
    app.panes[static_cast<size_t>(pi)].height_cache.clear();
  keep_views(app);
  app.needs_layout = true;
}

void scroll_sel_into_view(App& app) {
  auto [cx, cy, cw, ch] = page_client_rect(app);
  const float step = outline_row_step(app);
  const float top = static_cast<float>(app.page.sel) * step;
  if (top < app.pg.scroll) app.pg.scroll = top;
  if (top + step > app.pg.scroll + static_cast<float>(ch))
    app.pg.scroll = top + step - static_cast<float>(ch);
  app.pg.scroll = std::clamp(app.pg.scroll, 0.f, page_max_scroll(app));
}

// A row's link, as a click on it in the text would follow it.
void activate(App& app, const PageRow& r) {
  if (r.kind != PageRow::Link || r.href.empty()) return;
  const int pi = app.focus;
  Pane& p = app.panes[static_cast<size_t>(pi)];
  if (auto dest = xanatoo::jump_to_href(doc_of(app, p), r.href)) {
    expand_ancestors_for_node(app, dest->node);
    p.sel.focus = *dest;
    p.sel.anchor = *dest;
    scroll_caret_into_view(app, p);
    return;
  }
  if (r.href[0] == '#') return;
  std::string abs = r.href;
  const std::string base = link_base_url(app, pi);
  if (!r.directory && !xanatoo::is_gemini_url(abs) && !base.empty()) {
    const std::string resolved = xanatoo::resolve_gemini_url(base, abs);
    if (!resolved.empty()) abs = resolved;
  }
  if (is_in_app_remote_url(abs)) {
    open_address(app, abs);
  } else if (is_inapp_doc_href(app, abs)) {
    open_address(app, resolve_doc_href(app, abs));
  } else {
    flash_status(app, "Opening " + r.href);
    xanatoo::open_external_url(r.href);
  }
}

}  // namespace

size_t page_nav_regions(const xanatoo::Document& doc) {
  return panel_regions(doc).size();
}

bool page_has_navigation(App& app) {
  const PageInfoCache& info = focused_page_info(app);
  return focused_pane(app).nav_parts > 0 || !info.service_nav.empty() ||
         !directory_ref(info.path).empty() ||
         !info.links.relations.empty() ||
         (!info.links.canonical.empty() && info.links.canonical != info.path);
}

void toggle_page_panel(App& app) {
  app.page.shown = !app.page.shown;
  app.page.built = false;
  if (app.page.shown) {
    if (directory_ready(app.page) && !app.page.directory_load->error.empty())
      app.page.directory_ref.clear();
    app.key_focus = KeyFocus::Page;
    app.pg.scroll = 0.f;
    app.page.sel = 0;
  } else if (app.key_focus == KeyFocus::Page) {
    app.key_focus = KeyFocus::Document;
  }
  // update_page_panel relayouts the panes for the changed chrome.
}

void update_page_panel(App& app) {
  // The panes leave the panel's regions out while it is open. Relayout when
  // that changes: the toggle's own relayout ran before the flag was set.
  const bool visible = app.page.shown && !dock_hidden(app, app.pg.dock);
  if (app.layout_engine.hide_panel_chrome() != visible) {
    app.layout_engine.set_hide_panel_chrome(visible);
    relayout_all(app);
  }
  if (!visible) return;
  rebuild(app);
}

std::tuple<int, int, int, int> page_client_rect(App& app) {
  return window_client_rect(app.pg);
}

float page_max_scroll(App& app) {
  auto [cx, cy, cw, ch] = page_client_rect(app);
  const float content_h =
      static_cast<float>(app.page.rows.size()) * outline_row_step(app) + 8.f;
  return std::max(0.f, content_h - static_cast<float>(ch));
}

void click_page(App& app, int mx, int my) {
  auto [cx, cy, cw, ch] = page_client_rect(app);
  if (mx < cx || mx >= cx + cw || my < cy || my >= cy + ch) return;
  const int row = static_cast<int>(
      (static_cast<float>(my - cy) + app.pg.scroll) / outline_row_step(app));
  if (row < 0 || row >= static_cast<int>(app.page.rows.size())) return;
  app.page.sel = row;
  activate(app, app.page.rows[static_cast<size_t>(row)]);
}

bool page_key(App& app, SDL_Keycode sym) {
  const auto& rows = app.page.rows;
  if (rows.empty()) return false;
  const int last = static_cast<int>(rows.size()) - 1;
  const int previous = app.page.sel;
  // Up / Down skip nothing: labels and text rows can be selected too, so
  // the whole list can be read with the keys.
  switch (sym) {
    case SDLK_UP:
      app.page.sel = std::max(0, app.page.sel - 1);
      break;
    case SDLK_DOWN:
      app.page.sel = std::min(last, app.page.sel + 1);
      break;
    case SDLK_HOME:
      app.page.sel = 0;
      break;
    case SDLK_END:
      app.page.sel = last;
      break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
      scroll_sel_into_view(app);
      activate(app, rows[static_cast<size_t>(app.page.sel)]);
      return true;
    default:
      return false;
  }
  scroll_sel_into_view(app);
  if (app.page.sel != previous && !rows[static_cast<size_t>(app.page.sel)].directory)
    activate(app, rows[static_cast<size_t>(app.page.sel)]);
  return true;
}

void draw_page_panel(App& app) {
  if (!app.page.shown) return;
  FloatWindow& w = app.pg;
  if (w.dock == Dock::None) {
    w.w = std::max(w.w, 200);
    w.h = std::max(w.h, 120);
  }
  namespace th = xanatoo::theme;
  const th::Palette& pal = th::palette();
  xanatoo::Font& font = app.ui_font;
  xanatoo::Font& bold =
      app.ui_font_bold.loaded() ? app.ui_font_bold : app.ui_font;
  const bool keys = panel_has_keys(app, KeyFocus::Page);
  if (!draw_floating_frame(app, w, "Page Navigation", float_active(app, w))) return;

  auto [cx, cy, cw, ch] = page_client_rect(app);
  w.scroll = std::min(w.scroll, page_max_scroll(app));
  SDL_Rect clip{cx, cy, cw, ch};
  xanatoo::sdl::set_clip_rect(app.sdl, &clip);
  if (app.page.rows.empty()) {
    app.renderer.draw_text(
        font, static_cast<float>(cx + 8),
        static_cast<float>(cy + 6 + font.ascender()),
        fit_text(font, "No navigation on this page", cw - 16),
        pal.text_dim.r, pal.text_dim.g, pal.text_dim.b);
    xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
    return;
  }
  const float step = outline_row_step(app);
  const bool scrolls = page_max_scroll(app) > 0.f;
  const int text_right = cw - (scrolls ? 16 : 4);
  const int indent_px = std::max(10, font.line_height() / 2);
  float row_y = static_cast<float>(cy) - w.scroll;
  for (int i = 0; i < static_cast<int>(app.page.rows.size());
       ++i, row_y += step) {
    if (row_y > static_cast<float>(cy + ch)) break;
    if (row_y + step < static_cast<float>(cy)) continue;
    const PageRow& r = app.page.rows[static_cast<size_t>(i)];
    const bool sel = i == app.page.sel;
    const bool lit = sel && keys;
    const int ry = static_cast<int>(row_y);
    const int rh = static_cast<int>(step);
    if (sel)
      th::fill(app.sdl, SDL_Rect{cx + 1, ry, text_right - 1, rh},
               keys ? pal.accent : pal.face_dark);
    xanatoo::Font& f =
        r.current || r.kind == PageRow::Label || r.kind == PageRow::Group ? bold : font;
    th::Rgb ink = lit ? pal.highlight : pal.text;
    if (r.kind == PageRow::Text || r.kind == PageRow::Label)
      ink = lit ? pal.accent_soft : pal.text_dim;
    else if (r.kind == PageRow::Link && !sel)
      ink = pal.accent;  // links read as links
    const int x = cx + 6 + (r.kind == PageRow::Label ? 0 : indent_px) +
                  r.depth * indent_px;
    const float baseline =
        static_cast<float>(ry + (rh - f.line_height()) / 2 + f.ascender());
    app.renderer.draw_text(f, static_cast<float>(x), baseline,
                           fit_text(f, r.text, cx + text_right - x - 4),
                           ink.r, ink.g, ink.b);
  }
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
  draw_client_scrollbar(app, w, page_max_scroll(app));
}

}  // namespace xanatoo::app
