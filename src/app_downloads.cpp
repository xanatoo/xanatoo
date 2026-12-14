// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/app.hpp"
#include "imgui.h"
#if defined(XANATOO_SDL3) && XANATOO_SDL3 && !defined(EMSCRIPTEN)
#include <SDL3/SDL_dialog.h>
#endif
#include "xanatoo/paths.hpp"
#include "xanatoo/platform.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <sstream>

namespace xanatoo::app {
namespace {

int row_height(const App& app) {
  return std::max(58, app.ui_font.line_height() * 2 + 20);
}

std::vector<std::shared_ptr<xanatoo::DownloadProgress>> visible(const App& app) {
  std::vector<std::shared_ptr<xanatoo::DownloadProgress>> result;
  for (auto it = app.downloads.rbegin(); it != app.downloads.rend(); ++it) {
    const auto phase = (*it)->phase.load(std::memory_order_acquire);
    if (phase != xanatoo::DownloadPhase::Pending &&
        phase != xanatoo::DownloadPhase::Skipped)
      result.push_back(*it);
  }
  return result;
}

std::string bytes_label(uint64_t n) { return xanatoo::transfer_bytes_label(n); }

std::string status(const xanatoo::DownloadProgress& d,
                   xanatoo::DownloadPhase phase) {
  const uint64_t n = d.received.load(std::memory_order_relaxed);
  const int64_t total = d.total.load(std::memory_order_relaxed);
  if (phase == xanatoo::DownloadPhase::Active) {
    return total > 0 ? bytes_label(n) + " / " + bytes_label(total) :
                       bytes_label(n) + " received";
  }
  if (phase == xanatoo::DownloadPhase::Complete)
    return "Finished · " + bytes_label(n) + " · " + d.path;
  if (phase == xanatoo::DownloadPhase::Cancelled) return "Cancelled";
  return "Failed: " + d.error;
}

std::string file_uri(const std::string& path) {
  std::string uri = "file://";
  static constexpr char hex[] = "0123456789ABCDEF";
  for (unsigned char c : path) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '.' ||
        c == '_' || c == '~')
      uri.push_back(static_cast<char>(c));
    else {
      uri.push_back('%');
      uri.push_back(hex[c >> 4]);
      uri.push_back(hex[c & 15]);
    }
  }
  return uri;
}

std::string folder_uri(const std::string& filename) {
  return file_uri(
      std::filesystem::path(filename).parent_path().generic_string());
}

struct DownloadButtons {
  SDL_Rect open{};
  SDL_Rect side{};  // Dir, or Cancel while the transfer runs
  bool has_open = false;
  bool has_side = false;
};

int button_width(xanatoo::Font& font, const char* label) {
  return std::max(38, font.measure(std::string(label)) + 16);
}

DownloadButtons download_buttons(App& app, int cx, int cw, int ry, int step,
                                 xanatoo::DownloadPhase phase) {
  DownloadButtons buttons;
  const int height = std::min(step - 15, 30);
  const int y = ry + 8;
  if (phase == xanatoo::DownloadPhase::Active) {
    const int width = button_width(app.ui_font, "×");
    buttons.side = SDL_Rect{cx + cw - 11 - width, y, width, height};
    buttons.has_side = true;
  } else if (phase == xanatoo::DownloadPhase::Complete) {
    const int dir = button_width(app.ui_font, "Dir");
    const int open = button_width(app.ui_font, "Open");
    buttons.side = SDL_Rect{cx + cw - 11 - dir, y, dir, height};
    buttons.open = SDL_Rect{buttons.side.x - 6 - open, y, open, height};
    buttons.has_open = true;
    buttons.has_side = true;
  }
  return buttons;
}

bool in_column(int mx, int my, const SDL_Rect& rect, int ry, int step, int right) {
  const int x1 = rect.x;
  const int x2 = std::max(rect.x + rect.w, right);
  return mx >= x1 && mx < x2 && my >= ry && my < ry + step;
}

void paint_button(App& app, const SDL_Rect& rect, const char* label) {
  const auto& pal = xanatoo::theme::palette();
  xanatoo::theme::fill(app.sdl, rect, pal.face_dark);
  app.renderer.draw_text(app.ui_font, static_cast<float>(rect.x + 6),
      static_cast<float>(rect.y + 2 + app.ui_font.ascender()), label,
      pal.text.r, pal.text.g, pal.text.b);
}

bool open_finished_download(App& app, const xanatoo::DownloadProgress& d) {
  std::error_code ec;
  if (d.path.empty() || !std::filesystem::exists(d.path, ec)) {
    flash_status(app, "File no longer exists: " + d.path);
    return false;
  }
  return navigate_to_url(app, d.path);
}

// True while a pane or an in-flight fetch still reads `path`, so publishing
// must not remove that staging file out from under it.
bool download_path_open(App& app, const std::string& path) {
  if (path.empty()) return false;
  for (const DocBuffer& b : app.buffers)
    if (b.path == path || content_file(b) == path) return true;
  for (const FetchJob& job : app.fetches) {
    if (job.url == path) return true;
    if (job.shared && job.shared->content_path == path) return true;
  }
  return false;
}

}  // namespace

void load_download_history(App& app) {
  if (xanatoo::no_save()) return;
  const std::string dir = xanatoo::state_dir();
  if (dir.empty()) return;
  std::ifstream in(std::filesystem::path(dir) / "downloads.conf");
  std::string line;
  size_t count = 0;
  std::vector<std::shared_ptr<xanatoo::DownloadProgress>> loaded;
  while (count < 100 && std::getline(in, line)) {
    std::istringstream s(line);
    std::string path, url;
    uint64_t bytes = 0;
    if (!(s >> std::quoted(path) >> std::quoted(url) >> bytes)) continue;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) continue;
    auto d = std::make_shared<xanatoo::DownloadProgress>();
    d->path = path;
    d->name = std::filesystem::path(path).filename().string();
    d->final_name = d->name;
    d->url = url;
    d->received.store(bytes);
    d->total.store(static_cast<int64_t>(bytes));
    d->announced.store(true);
    d->recorded.store(true);
    d->publish.store(xanatoo::DownloadPublish::Done);
    d->phase.store(xanatoo::DownloadPhase::Complete, std::memory_order_release);
    loaded.push_back(std::move(d));
    ++count;
  }
  for (auto it = loaded.rbegin(); it != loaded.rend(); ++it)
    app.downloads.push_back(*it);
}

void save_download_history(const App& app) {
  if (xanatoo::no_save()) return;
  const std::string dir = xanatoo::state_dir();
  if (dir.empty() || !xanatoo::ensure_dir(dir)) return;
  std::ostringstream out;
  size_t count = 0;
  for (auto it = app.downloads.rbegin();
       it != app.downloads.rend() && count < 100; ++it) {
    const auto& d = **it;
    if (d.phase.load(std::memory_order_acquire) !=
            xanatoo::DownloadPhase::Complete || d.path.empty() ||
        d.path.find('\n') != std::string::npos ||
        d.url.find('\n') != std::string::npos) continue;
    out << std::quoted(d.path) << ' ' << std::quoted(d.url) << ' '
        << d.received.load(std::memory_order_relaxed) << '\n';
    ++count;
  }
  xanatoo::write_file_atomic(
      (std::filesystem::path(dir) / "downloads.conf").string(), out.str());
}

void draw_downloads_panel(App& app) {
  if (!app.downloads_panel_open) return;
  FloatWindow& w = app.downloads_win;
  const auto entries = visible(app);
  auto [cx, cy, cw, ch] = float_client_rect(app, w);
  const int step = row_height(app);
  const float max_scroll = std::max(0.f, static_cast<float>(entries.size() * step + 8 - ch));
  w.scroll = std::clamp(w.scroll, 0.f, max_scroll);
  if (!draw_floating_frame(app, w, "Downloads", float_active(app, w))) return;
  const auto& pal = xanatoo::theme::palette();
  SDL_Rect clip{cx, cy, cw, ch};
  xanatoo::sdl::set_clip_rect(app.sdl, &clip);
  if (entries.empty()) {
    app.renderer.draw_text(app.ui_font, static_cast<float>(cx + 10),
        static_cast<float>(cy + 14 + app.ui_font.ascender()),
        "No downloads this session", pal.text_dim.r, pal.text_dim.g,
        pal.text_dim.b);
  }
  for (size_t i = 0; i < entries.size(); ++i) {
    const int ry = cy + static_cast<int>(i * step - w.scroll);
    if (ry + step < cy || ry > cy + ch) continue;
    const auto& d = *entries[i];
    const auto phase = d.phase.load(std::memory_order_acquire);
    if (i % 2 == 1)
      xanatoo::theme::fill(app.sdl, SDL_Rect{cx, ry, cw, step}, pal.face_dark);
    const DownloadButtons buttons = download_buttons(app, cx, cw, ry, step, phase);
    const int text_right = buttons.has_open ? buttons.open.x :
                            buttons.has_side ? buttons.side.x : cx + cw - 12;
    const int textw = std::max(24, text_right - cx - 16);
    const std::string name = phase == xanatoo::DownloadPhase::Complete ?
        d.final_name : d.name;
    app.renderer.draw_text(app.ui_font, static_cast<float>(cx + 10),
        static_cast<float>(ry + 8 + app.ui_font.ascender()),
        fit_text(app.ui_font, name, textw), pal.text.r, pal.text.g, pal.text.b);
    const std::string state = status(d, phase);
    app.renderer.draw_text(app.ui_font, static_cast<float>(cx + 10),
        static_cast<float>(ry + 12 + app.ui_font.line_height() + app.ui_font.ascender()),
        fit_text(app.ui_font, state, textw), pal.text_dim.r, pal.text_dim.g,
        pal.text_dim.b);
    if (phase == xanatoo::DownloadPhase::Active) {
      const int width = std::max(12, cw - 32);
      const int y = ry + step - 7;
      xanatoo::theme::fill(app.sdl, SDL_Rect{cx + 9, y, width, 4}, pal.face_dark);
      const int64_t total = d.total.load(std::memory_order_relaxed);
      const uint64_t bytes = d.received.load(std::memory_order_relaxed);
      if (total > 0) {
        const float fraction = std::clamp(
            static_cast<float>(bytes) / static_cast<float>(total), 0.f, 1.f);
        xanatoo::theme::fill(app.sdl, SDL_Rect{cx + 9, y,
            std::max(1, static_cast<int>(width * fraction)), 4}, pal.accent);
      } else {
        const int segment = std::max(10, width / 5);
        const int start = static_cast<int>((xanatoo::sdl::ticks() / 15) %
                          static_cast<Uint32>(width + segment)) - segment;
        const int left = std::max(0, start);
        const int right = std::min(width, start + segment);
        if (right > left)
          xanatoo::theme::fill(app.sdl,
              SDL_Rect{cx + 9 + left, y, right - left, 4}, pal.accent);
      }
    }
    if (buttons.has_open) paint_button(app, buttons.open, "Open");
    if (buttons.has_side)
      paint_button(app, buttons.side,
                   phase == xanatoo::DownloadPhase::Active ? "×" : "Dir");
  }
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
  draw_client_scrollbar(app, w, max_scroll);
}

// The entry under the pointer in the panel's client area, if any.
static std::shared_ptr<xanatoo::DownloadProgress> entry_at(App& app, int mx, int my) {
  FloatWindow& w = app.downloads_win;
  auto [cx, cy, cw, ch] = float_client_rect(app, w);
  if (mx < cx || mx >= cx + cw || my < cy || my >= cy + ch) return nullptr;
  const int row = static_cast<int>((my - cy + w.scroll) / row_height(app));
  const auto entries = visible(app);
  if (row < 0 || row >= static_cast<int>(entries.size())) return nullptr;
  return entries[static_cast<size_t>(row)];
}

static void open_folder(App& app, const std::string& path) {
  const std::string uri = folder_uri(path);
  if (!xanatoo::sdl::open_url(uri.c_str()))
    flash_status(app, std::string("Could not open folder: ") + SDL_GetError());
  else
    flash_status(app, "Opening " + uri);
}

void click_downloads_panel(App& app, int mx, int my) {
  FloatWindow& w = app.downloads_win;
  const auto [cx, cy, cw, ch] = float_client_rect(app, w);
  const auto entry = entry_at(app, mx, my);
  if (!entry) return;
  auto& d = *entry;
  const auto phase = d.phase.load(std::memory_order_acquire);
  const int step = row_height(app);
  const int row = static_cast<int>((my - cy + w.scroll) / step);
  const int ry = cy + static_cast<int>(row * step - w.scroll);
  const DownloadButtons buttons = download_buttons(app, cx, cw, ry, step, phase);
  if (phase == xanatoo::DownloadPhase::Active &&
      buttons.has_side && in_column(mx, my, buttons.side, ry, step, cx + cw)) {
    d.cancel.store(true, std::memory_order_relaxed);
    flash_status(app, "Cancelling " + d.name);
  } else if (phase == xanatoo::DownloadPhase::Complete && !d.path.empty()) {
    if (buttons.has_side && in_column(mx, my, buttons.side, ry, step, cx + cw)) {
      open_folder(app, d.path);
    } else {
      open_finished_download(app, d);
    }
  } else if (phase == xanatoo::DownloadPhase::Failed) {
    flash_status(app, d.error);
  }
}

bool right_click_downloads_panel(App& app, int mx, int my) {
  if (!app.downloads_panel_open) return false;
  FloatWindow& w = app.downloads_win;
  auto [cx, cy, cw, ch] = float_client_rect(app, w);
  if (mx < cx || mx >= cx + cw || my < cy || my >= cy + ch) return false;
  app.download_menu = entry_at(app, mx, my);
  if (app.download_menu)
    app.ui.open_download_menu(static_cast<float>(mx), static_cast<float>(my));
  return true;
}

void download_action(App& app, const std::string& action) {
  const auto entry = app.download_menu;
  app.download_menu.reset();
  if (!entry) return;
  auto& d = *entry;
  const auto phase = d.phase.load(std::memory_order_acquire);
  if (action == "cancel") {
    if (phase == xanatoo::DownloadPhase::Active) {
      d.cancel.store(true, std::memory_order_relaxed);
      flash_status(app, "Cancelling " + d.name);
    }
    return;
  }
  if (action == "copy-url") {
    if (!d.url.empty()) {
      SDL_SetClipboardText(d.url.c_str());
      flash_status(app, "Copied " + d.url);
    }
    return;
  }
  if (action == "forget") {
    if (phase == xanatoo::DownloadPhase::Active) return;
    std::erase(app.downloads, entry);
    save_download_history(app);
    flash_status(app, "Removed " + d.name + " from the list (file kept)");
    return;
  }
  // The rest need the finished file; its path is final only then.
  if (phase != xanatoo::DownloadPhase::Complete || d.path.empty()) return;
  std::error_code ec;
  if (!std::filesystem::exists(d.path, ec)) {
    flash_status(app, "File no longer exists: " + d.path);
    return;
  }
  if (action == "open") {
    navigate_to_url(app, d.path);
  } else if (action == "open-tab") {
    execute_command(app, xanatoo::UiCommand::NewTab, {});
    navigate_to_url(app, d.path);
  } else if (action == "system") {
    const std::string uri = file_uri(d.path);
    if (!xanatoo::sdl::open_url(uri.c_str()))
      flash_status(app, std::string("Could not open file: ") + SDL_GetError());
    else
      flash_status(app, "Opening " + d.final_name);
  } else if (action == "folder") {
    open_folder(app, d.path);
  } else if (action == "copy-path") {
    SDL_SetClipboardText(d.path.c_str());
    flash_status(app, "Copied path: " + d.path);
  }
}

namespace {

struct PublishNote {
  uint64_t token = 0;
  xanatoo::PublishedDownload published;
};

std::mutex g_publish_mu;
std::vector<PublishNote> g_publish_notes;
std::atomic<uint64_t> g_publish_token{1};
bool g_storage_asked = false;
bool g_storage_denied_noted = false;
uint32_t g_progress_note_ms = 0;
uint32_t g_access_ms = 0;
xanatoo::DownloadStorageAccess g_access = xanatoo::DownloadStorageAccess::Ask;

}  // namespace

void pump_download_publishing(App& app) {
  std::vector<PublishNote> notes;
  {
    std::lock_guard<std::mutex> lock(g_publish_mu);
    notes.swap(g_publish_notes);
  }
  std::vector<std::string> drop;
  for (PublishNote& note : notes) {
    for (const auto& entry : app.downloads) {
      if (entry->publish_token != note.token) continue;
      auto& d = *entry;
      if (!note.published.ok) {
        flash_status(app, note.published.error.empty()
                              ? "Could not copy the download into Downloads"
                              : note.published.error);
      } else if (!note.published.path.empty() && note.published.path != d.path) {
        drop.push_back(d.path);
        d.path = std::move(note.published.path);
        d.final_name = std::filesystem::path(d.path).filename().string();
        if (d.final_name.empty()) d.final_name = "download";
        flash_status(app, "Saved " + d.final_name);
      } else if (note.published.path.empty()) {
        flash_status(app, "Saved a copy to Downloads");
      }
      d.publish.store(xanatoo::DownloadPublish::Done);
      break;
    }
  }
  if (!drop.empty()) save_download_history(app);
  for (const std::string& path : drop) {
    if (download_path_open(app, path)) continue;
    std::error_code ec;
    std::filesystem::remove(path, ec);
  }

  const bool publish = xanatoo::platform_publishes_downloads();
  if (!publish) {
    for (const auto& entry : app.downloads) {
      if (entry->phase.load(std::memory_order_acquire) ==
              xanatoo::DownloadPhase::Complete &&
          entry->publish.load() == xanatoo::DownloadPublish::Idle)
        entry->publish.store(xanatoo::DownloadPublish::Done);
    }
    return;
  }

  bool pending = false;
  for (const auto& entry : app.downloads) {
    if (entry->phase.load(std::memory_order_acquire) ==
            xanatoo::DownloadPhase::Complete &&
        entry->publish.load() == xanatoo::DownloadPublish::Idle)
      pending = true;
  }
  xanatoo::DownloadStorageAccess access = xanatoo::DownloadStorageAccess::Ready;
  if (pending) {
    const uint32_t now = xanatoo::sdl::ticks();
    // The permission dialog stays up across frames. Ask Java again twice
    // a second instead of on every refresh.
    if (g_access_ms == 0 || now - g_access_ms >= 500) {
      g_access = xanatoo::platform_download_storage();
      g_access_ms = now;
      if (g_access == xanatoo::DownloadStorageAccess::Ask && !g_storage_asked) {
        g_storage_asked = true;
        xanatoo::platform_request_download_storage();
      } else if (g_access == xanatoo::DownloadStorageAccess::Denied &&
                 !g_storage_denied_noted) {
        g_storage_denied_noted = true;
        flash_status(app,
            "Allow storage access to put downloads in the Downloads folder");
      }
    }
    access = g_access;
  }

  std::shared_ptr<xanatoo::DownloadProgress> active;
  std::shared_ptr<xanatoo::DownloadProgress> saving;
  for (auto it = app.downloads.rbegin(); it != app.downloads.rend(); ++it) {
    const auto& entry = *it;
    const auto phase = entry->phase.load(std::memory_order_acquire);
    if (phase == xanatoo::DownloadPhase::Active && !active) active = entry;
    if (phase != xanatoo::DownloadPhase::Complete) continue;
    const auto state = entry->publish.load();
    if (state == xanatoo::DownloadPublish::Running && !saving) saving = entry;
    if (state != xanatoo::DownloadPublish::Idle) continue;
    if (access == xanatoo::DownloadStorageAccess::Denied) {
      entry->publish.store(xanatoo::DownloadPublish::Done);
      continue;
    }
    if (access != xanatoo::DownloadStorageAccess::Ready) continue;
    const uint64_t token = g_publish_token.fetch_add(1, std::memory_order_relaxed);
    entry->publish_token = token;
    entry->publish.store(xanatoo::DownloadPublish::Running);
    if (!saving) saving = entry;
    const std::string path = entry->path;
    const std::string name = entry->final_name.empty() ? entry->name : entry->final_name;
    const std::string mime = entry->mime;
    const std::string url = entry->url;
    try {
      std::thread([token, path, name, mime, url] {
        xanatoo::PublishedDownload published;
        try {
          published = xanatoo::platform_publish_download(path, name, mime, url);
        } catch (const std::exception& ex) {
          published.error = ex.what();
        } catch (...) {
          published.error = "could not publish the download";
        }
        std::lock_guard<std::mutex> lock(g_publish_mu);
        g_publish_notes.push_back(PublishNote{token, std::move(published)});
      }).detach();
    } catch (const std::exception&) {
      entry->publish.store(xanatoo::DownloadPublish::Done);
      flash_status(app, "Could not copy the download into Downloads");
    }
  }

  const uint32_t now = xanatoo::sdl::ticks();
  if (active || saving) {
    if (g_progress_note_ms != 0 && now - g_progress_note_ms < 500) return;
    g_progress_note_ms = now;
    const auto& d = *(active ? active : saving);
    const uint64_t got = d.received.load(std::memory_order_relaxed);
    const int64_t total = d.total.load(std::memory_order_relaxed);
    int per_mille = -1;
    if (active && total > 0) {
      per_mille = static_cast<int>(std::min<uint64_t>(
          got * 1000 / static_cast<uint64_t>(total), 1000));
    }
    const std::string detail =
        !active ? "Saving"
        : total > 0 ? xanatoo::transfer_bytes_label(got) + " / " +
                          xanatoo::transfer_bytes_label(static_cast<uint64_t>(total))
                    : xanatoo::transfer_bytes_label(got);
    const std::string label = !d.final_name.empty() ? d.final_name : d.name;
    xanatoo::platform_show_download_progress(label, detail, per_mille);
    return;
  }
  if (g_progress_note_ms != 0) {
    g_progress_note_ms = 0;
    xanatoo::platform_hide_download_progress();
  }
}

// ---- Download confirmation dialog ------------------------------------------

bool download_folder_dialog_available() {
  // SDL_ShowOpenFolderDialog is an SDL3 API; SDL2 / R36S / wasm have no
  // equivalent, so fall back to the default download directory.
#if defined(XANATOO_SDL3) && XANATOO_SDL3 && !defined(EMSCRIPTEN) && \
    (defined(SDL_PLATFORM_WIN32) || defined(SDL_PLATFORM_MACOS) || \
     defined(SDL_PLATFORM_LINUX) || defined(__linux__) || defined(_WIN32) || \
     defined(__APPLE__))
  return true;
#else
  return false;
#endif
}

namespace {

// SDL may run the folder dialog's callback on another thread, so it only
// queues the answer; poll_download_folder_picks hands it to the main loop.
struct FolderPick {
  std::string url;
  std::string folder;  // empty: cancelled
};
std::mutex g_folder_picks_mutex;
std::vector<FolderPick> g_folder_picks;

#if defined(XANATOO_SDL3) && XANATOO_SDL3 && !defined(EMSCRIPTEN)
void folder_dialog_callback(void* userdata, const char* const* filelist,
                            int /*filter*/) {
  std::unique_ptr<std::string> url(static_cast<std::string*>(userdata));
  if (!url) return;
  FolderPick pick{std::move(*url), {}};
  if (filelist && filelist[0] && filelist[0][0]) pick.folder = filelist[0];
  std::lock_guard<std::mutex> lock(g_folder_picks_mutex);
  g_folder_picks.push_back(std::move(pick));
}
#endif

}  // namespace

void pick_download_folder(App& app, const std::string& url) {
#if defined(XANATOO_SDL3) && XANATOO_SDL3 && !defined(EMSCRIPTEN)
  if (!download_folder_dialog_available()) {
    begin_download(app, url, {});
    return;
  }
  SDL_ShowOpenFolderDialog(folder_dialog_callback, new std::string(url),
                           app.window, nullptr, false);
#else
  begin_download(app, url, {});
#endif
}

void poll_download_folder_picks(App& app) {
  std::vector<FolderPick> picks;
  {
    std::lock_guard<std::mutex> lock(g_folder_picks_mutex);
    if (g_folder_picks.empty()) return;
    picks.swap(g_folder_picks);
  }
  for (FolderPick& p : picks) {
    if (p.folder.empty())
      flash_status(app, "Download cancelled");
    else
      begin_download(app, p.url, p.folder);
  }
}

void draw_download_confirm(App& /*app*/) {
  // Dialog lives in Ui::begin_frame (Preferences-style) so it participates in
  // the same ImGui frame as the rest of the chrome.
}

}  // namespace xanatoo::app
