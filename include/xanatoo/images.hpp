// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/sdl.hpp"
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <cstdint>
#include <vector>

namespace xanatoo {

struct ImageBackend;  // image_backend.hpp

struct Image {
  SDL_Texture* texture = nullptr;
  int width = 0;
  int height = 0;
  bool ok = false;
  bool pending = false;  // remote source downloading / thumbnail building
  // Why it is not ok (not pending): "file not found", the decoder's or the
  // download's reason. Empty when unknown.
  std::string error;
};

// Remote (http(s) / gemini / spartan / gopher / nex) image sources are downloaded by the app's image
// fetcher (app_images.cpp) into the URL cache (url_cache.hpp,
// cache_dir()/urls/) and then served like
// local files. ImageCache itself never touches the network: it queues the
// URLs it is asked for (take_requests) and reports them pending until the
// fetcher calls remote_done.
bool is_remote_image(std::string_view src);
// Where a remote image is read from: its URL cache body file; for a
// snapshot's copy (snap:ID/URL, snapshot.hpp) the kept object, else the
// URL cache file of URL.
std::string remote_image_path(std::string_view url);
// Write the downloaded `bytes` of `url` (a snap: ref: of the picture it
// wraps) to the URL cache; false without a cache directory or on a write
// error.
bool store_remote_image(std::string_view url, std::string_view bytes);
// File signature of a picture format we decode (PNG, JPEG, GIF, WebP, BMP,
// TIFF, AVIF, JPEG XL, SVG): for answers without a MIME type (Nex, Gopher).
bool looks_like_image(std::string_view bytes);
// Thumbnail edge used for block-level remote images (large enough for a
// figure across a wide column); the fetcher prebuilds it.
constexpr int kRemoteThumbEdge = 1024;
// Thumbnail edge for remote images in running text (inline spans, pictures
// of image addresses): they stay small, so a smaller texture will do.
constexpr int kInlineThumbEdge = 512;

// Longest thumbnail step that covers a w×h destination, or 0 when the
// destination is larger than every step (128 / 256 / 512 / 1024).
inline int thumb_cover_edge(int w, int h) {
  const int longest = w > h ? w : h;
  if (longest <= 128) return 128;
  if (longest <= 256) return 256;
  if (longest <= 512) return 512;
  if (longest <= 1024) return 1024;
  return 0;
}

// Decode `resolved` and write its thumbnail cache file (see
// ImageCache::thumb). No SDL renderer involved: safe on a worker thread.
bool build_thumb_file(const std::string& resolved, int edge);

// Delete the oldest files (by mtime) under `dir` until it holds at most
// `max_bytes`. For cache directories only. Files named in `keep` are
// neither deleted nor counted.
void prune_cache_dir(const std::string& dir, uint64_t max_bytes,
                     const std::unordered_set<std::string>& keep = {});

struct ImageRequest {
  std::string url;
  std::string referring_page;
};

// Loads and caches images by path. Paths are resolved relative to a base
// directory (typically the document's parent folder).
class ImageCache {
public:
  explicit ImageCache(SDL_Renderer* renderer);
  ~ImageCache();

  ImageCache(const ImageCache&) = delete;
  ImageCache& operator=(const ImageCache&) = delete;

  void set_base_dir(const std::string& dir);
  const std::string& base_dir() const { return base_dir_; }

  // Returns a cached entry (may have ok=false if load failed).
  // If base is non-empty, relative paths resolve against it instead of base_dir_.
  const Image& get(const std::string& path, const std::string& base = {});

  // Width and height of a local file from its header. No pixels and no
  // texture, so laying out a long page can size every picture without
  // decoding it. stb reads PNG, JPEG, GIF and BMP (JPEG axes swap when
  // EXIF orientation is 5–8); libvips is used only when stb cannot.
  // A later get() or thumb() fills in pixels. Failures are cached too.
  const Image& info(const std::string& path, const std::string& base = {});

  // Picture to draw in a destination of dest_w × dest_h. `thumb_px` > 0
  // (remote figures, collection cards) selects that thumbnail. Otherwise a
  // thumbnail that covers the box, or the full image when the box is
  // larger than every thumbnail step and the file is already about that
  // size. The gallery viewer still calls get() for one full image.
  const Image& for_display(const std::string& path, const std::string& base,
                           int dest_w, int dest_h, int thumb_px = 0);

  // Downscaled copy whose longer edge is at most `max_px` (rounded up to
  // 128 / 256 / 512 / 1024). Thumbnails are a cache, never document data. With
  // thumtoo they come from its tile cache and arrive asynchronously
  // (pending until poll); else built from the original on first use and
  // kept under cache_dir()/thumbs/, keyed by path + size + mtime.
  const Image& thumb(const std::string& path, const std::string& base,
                     int max_px);

  // Layout reads known dimensions or failures without requesting pixels.
  Image thumb_info(const std::string& path, const std::string& base,
                   int max_px) const;

  // Resolved filesystem path for `path` (relative → base or base_dir_,
  // remote → its download target).
  std::string resolve(const std::string& path, const std::string& base = {}) const;

  // Put full-resolution pixels on the SDL3 clipboard. Returns an error on failure.
  std::string copy_to_clipboard(const std::string& address) const;

  // Remote URLs requested since the last call (each URL once).
  std::vector<ImageRequest> take_requests();
  void set_referring_page(std::string page) { referring_page_ = std::move(page); }
  void retry_failed_downloads();
  // Drop a queued preview when no renderer asked for it this frame.
  bool discard_stale_preview(const std::string& url);
  void reset_preview_demand();
  // The fetcher finished `url`: its file is in place (ok) or never will be
  // (`error` says why).
  void remote_done(const std::string& url, bool ok,
                   const std::string& error = {});

  // Thumbnails finished in the background → textures. True when any
  // arrived (their size changed from the placeholder: relayout).
  bool poll();

  // Set while drawing a tab's document or gallery. Shared textures are
  // counted in every tab that used them for its current document.
  void set_owner(uint32_t tab = 0, uint64_t generation = 0);
  uint64_t texture_bytes(uint32_t tab, uint64_t generation) const;
  // Run after presenting, when ImGui and SDL have finished using textures.
  void trim();
  void clear();

private:
  SDL_Renderer* renderer_ = nullptr;
  std::shared_ptr<ImageBackend> backend_;   // null: stb_image only
  std::unordered_set<std::string> thumb_pending_;  // keys of building thumbs
  std::string base_dir_;
  struct Entry : Image {
    uint64_t last_use = 0;
    std::unordered_map<uint32_t, uint64_t> owners;
  };
  std::unordered_map<std::string, Entry> cache_;
  uint64_t use_ = 0;
  uint64_t texture_bytes_ = 0;
  uint32_t owner_ = 0;
  uint64_t generation_ = 0;
  bool sync_image_arrived_ = false;

  const Image& touch(Entry& entry);
  void store(Entry& entry, Image image);
  std::unordered_set<std::string> pending_;  // remote URLs being fetched
  std::unordered_map<std::string, Image> failed_;  // remote URL → reason
  std::vector<ImageRequest> requests_;
  std::string referring_page_;
  std::unordered_set<std::string> preview_only_;
  std::unordered_set<std::string> preview_demand_;

  // Remote `url` not ready yet: the pending / failed placeholder, else null.
  const Image* remote_placeholder(const std::string& url, bool preview = false);

  Image load(const std::string& resolved_path);
  Image load_thumb(const std::string& resolved_path, int edge);
  Image to_texture(const unsigned char* rgba, int w, int h);
};

}  // namespace xanatoo
