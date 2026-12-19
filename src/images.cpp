// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/images.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#include "stb_image.h"

#include "xanatoo/image_backend.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/snapshot.hpp"
#include "xanatoo/url_cache.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <utility>
#include <iostream>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;

namespace xanatoo {

ImageCache::ImageCache(SDL_Renderer* renderer) : renderer_(renderer) {
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  backend_ = image_backend_open();
#endif
}

ImageCache::~ImageCache() {
  clear();
}

void ImageCache::set_base_dir(const std::string& dir) {
  base_dir_ = dir;
}

void ImageCache::clear() {
  for (auto& [k, img] : cache_) {
    if (img.texture) SDL_DestroyTexture(img.texture);
  }
  cache_.clear();
  texture_bytes_ = 0;
}

Image ImageCache::to_texture(const unsigned char* rgba, int w, int h) {
  Image img;
  SDL_Surface* surf = xanatoo::sdl::rgba_surface_from(
      const_cast<unsigned char*>(rgba), w, h, w * 4);
  if (!surf) return img;
  img.texture = SDL_CreateTextureFromSurface(renderer_, surf);
  xanatoo::sdl::destroy_surface(surf);
  if (!img.texture) return img;
  SDL_SetTextureBlendMode(img.texture, SDL_BLENDMODE_BLEND);
  img.width = w;
  img.height = h;
  img.ok = true;
  return img;
}

namespace {

// Downloaded files are untrusted: refuse absurd dimensions before decoding.
constexpr long long kMaxPixels = 64ll * 1024 * 1024;

unsigned char* load_rgba(const std::string& path, int& w, int& h,
                         std::string& error) {
  int comp = 0;
  if (stbi_info(path.c_str(), &w, &h, &comp) &&
      static_cast<long long>(w) * h > kMaxPixels) {
    std::cerr << "image too large: " << path << " (" << w << "x" << h << ")\n";
    error = "too large (" + std::to_string(w) + "×" + std::to_string(h) +
            " pixels)";
    return nullptr;
  }
  if (auto* pixels = stbi_load(path.c_str(), &w, &h, &comp, 4)) return pixels;
  // ICO containers commonly hold PNG images. Pick the largest decodable
  // entry; bounds-check offsets because downloaded files are untrusted.
  std::ifstream in(path, std::ios::binary);
  std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), {});
  auto u16 = [&](size_t p) { return unsigned(bytes[p]) | (unsigned(bytes[p+1]) << 8); };
  auto u32 = [&](size_t p) { return uint32_t(bytes[p]) | (uint32_t(bytes[p+1]) << 8) |
                                    (uint32_t(bytes[p+2]) << 16) | (uint32_t(bytes[p+3]) << 24); };
  if (bytes.size() < 6 || u16(0) != 0 || u16(2) != 1) return nullptr;
  const unsigned count = u16(4);
  if (count > (bytes.size() - 6) / 16) return nullptr;
  unsigned char* best = nullptr;
  int best_area = 0;
  for (unsigned i = 0; i < count; ++i) {
    const size_t p = 6 + i * 16;
    const uint32_t len = u32(p + 8), off = u32(p + 12);
    if (off > bytes.size() || len > bytes.size() - off || len > 12 * 1024 * 1024) continue;
    int iw = 0, ih = 0, ic = 0;
    if (!stbi_info_from_memory(bytes.data() + off, static_cast<int>(len), &iw, &ih, &ic) ||
        iw <= 0 || ih <= 0 || static_cast<long long>(iw) * ih > kMaxPixels ||
        iw * ih <= best_area) continue;
    auto* candidate = stbi_load_from_memory(bytes.data() + off, static_cast<int>(len), &iw, &ih, &ic, 4);
    if (candidate) {
      stbi_image_free(best);
      best = candidate; w = iw; h = ih; best_area = iw * ih;
    }
  }
  return best;
}

}  // namespace

namespace {

// JPEG display size swaps axes for EXIF orientations 5–8 (the values that
// transpose the image). Orientation lives in IFD0 of the first APP1 Exif
// segment. stb_image reports the stored frame, and thumtoo draws the
// oriented one; this keeps the header size on the oriented axes. A read
// that finds no such tag leaves the axes alone.
bool jpeg_display_swaps_axes(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  unsigned char soi[2];
  if (!in.read(reinterpret_cast<char*>(soi), 2)) return false;
  if (soi[0] != 0xFF || soi[1] != 0xD8) return false;

  auto u16 = [](const unsigned char* p, bool le) -> unsigned {
    return le ? (unsigned(p[0]) | (unsigned(p[1]) << 8))
              : ((unsigned(p[0]) << 8) | unsigned(p[1]));
  };
  auto u32 = [](const unsigned char* p, bool le) -> unsigned {
    return le ? (unsigned(p[0]) | (unsigned(p[1]) << 8) |
                 (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24))
              : ((unsigned(p[0]) << 24) | (unsigned(p[1]) << 16) |
                 (unsigned(p[2]) << 8) | unsigned(p[3]));
  };
  // 0 = not in this segment, 1–8 = the tag, -1 = no swap and stop.
  auto orientation = [&](const unsigned char* app, size_t n) -> int {
    if (n < 14 || std::memcmp(app, "Exif\0\0", 6) != 0) return 0;
    const unsigned char* t = app + 6;
    const size_t tn = n - 6;
    const bool le = t[0] == 'I' && t[1] == 'I';
    const bool be = t[0] == 'M' && t[1] == 'M';
    if ((!le && !be) || tn < 8 || u16(t + 2, le) != 42) return 0;
    const unsigned ifd = u32(t + 4, le);
    if (ifd > tn - 2) return 0;
    const unsigned count = u16(t + ifd, le);
    if (count > 64 || ifd + 2 + count * 12 > tn) return 0;
    for (unsigned i = 0; i < count; ++i) {
      const unsigned char* e = t + ifd + 2 + i * 12;
      if (u16(e, le) != 0x0112 || u16(e + 2, le) != 3 || u32(e + 4, le) != 1)
        continue;
      const int v = u16(e + 8, le);
      if (v >= 1 && v <= 8) return v;
      return -1;
    }
    return 0;
  };

  for (int guard = 0; guard < 32; ++guard) {
    int b = in.get();
    if (b < 0) return false;
    while (b == 0xFF) {
      b = in.get();
      if (b < 0) return false;
    }
    if (b == 0xD9 || b == 0xDA) return false;  // EOI or start of scan
    if (b == 0x01 || (b >= 0xD0 && b <= 0xD7)) continue;
    unsigned char ln[2];
    if (!in.read(reinterpret_cast<char*>(ln), 2)) return false;
    const int len = (ln[0] << 8) | ln[1];
    if (len < 2) return false;
    const int payload = len - 2;
    if (payload > 16 * 1024 * 1024) return false;
    if (b == 0xE1) {
      const int take = std::min(payload, 65536);
      std::vector<unsigned char> app(static_cast<size_t>(take));
      if (!in.read(reinterpret_cast<char*>(app.data()), take)) return false;
      if (payload > take && !in.seekg(payload - take, std::ios::cur)) return false;
      const int orient = orientation(app.data(), app.size());
      if (orient >= 5 && orient <= 8) return true;
      if (orient != 0) return false;
      continue;
    }
    if (!in.seekg(payload, std::ios::cur)) return false;
  }
  return false;
}

// stb_image's terse reasons, said for people.
std::string decode_error(const char* reason) {
  const std::string_view r = reason ? reason : "";
  if (r.empty()) return "cannot decode";
  if (r == "can't fopen") return "cannot open file";
  if (r == "unknown image type") return "unknown or unsupported image format";
  if (r == "outofmem") return "out of memory";
  return "cannot decode (" + std::string(r) + ")";
}

}  // namespace

Image ImageCache::load(const std::string& resolved_path) {
  std::error_code ec;
  if (resolved_path.empty() || !fs::exists(resolved_path, ec)) {
    Image missing;
    missing.error = "file not found";
    return missing;
  }
  if (fs::is_directory(resolved_path, ec)) {
    Image dir;
    dir.error = "is a directory";
    return dir;
  }
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  if (backend_) {
    std::vector<unsigned char> px;
    int pw = 0, ph = 0;
    if (image_backend_decode(resolved_path, kMaxPixels, px, pw, ph))
      return to_texture(px.data(), pw, ph);
  }
#endif
  int w = 0, h = 0;
  std::string error;
  unsigned char* data = load_rgba(resolved_path, w, h, error);
  if (!data) {
    const char* reason = stbi_failure_reason();
    std::cerr << "image load failed: " << resolved_path
              << " (" << (reason ? reason : "unknown") << ")\n";
    Image failed;
    failed.error = !error.empty() ? error : decode_error(reason);
    return failed;
  }
  Image img = to_texture(data, w, h);
  stbi_image_free(data);
  return img;
}

namespace {

// Box filter: each target pixel averages the source pixels it covers.
std::vector<unsigned char> downscale(const unsigned char* src, int sw, int sh,
                                     int dw, int dh) {
  std::vector<unsigned char> out(static_cast<size_t>(dw) * dh * 4);
  for (int y = 0; y < dh; ++y) {
    const int y0 = y * sh / dh;
    const int y1 = std::max(y0 + 1, (y + 1) * sh / dh);
    for (int x = 0; x < dw; ++x) {
      const int x0 = x * sw / dw;
      const int x1 = std::max(x0 + 1, (x + 1) * sw / dw);
      unsigned sum[4] = {0, 0, 0, 0};
      for (int yy = y0; yy < y1; ++yy) {
        const unsigned char* row = src + (static_cast<size_t>(yy) * sw + x0) * 4;
        for (int xx = x0; xx < x1; ++xx, row += 4)
          for (int c = 0; c < 4; ++c) sum[c] += row[c];
      }
      const unsigned n = static_cast<unsigned>((y1 - y0) * (x1 - x0));
      unsigned char* d = &out[(static_cast<size_t>(y) * dw + x) * 4];
      for (int c = 0; c < 4; ++c) d[c] = static_cast<unsigned char>(sum[c] / n);
    }
  }
  return out;
}

std::string thumb_cache_path(const std::string& resolved, int edge) {
  std::error_code ec;
  const auto size = fs::file_size(resolved, ec);
  if (ec) return {};
  const auto mtime = fs::last_write_time(resolved, ec).time_since_epoch().count();
  if (ec) return {};
  const size_t h = std::hash<std::string>{}(
      resolved + "\n" + std::to_string(size) + "\n" + std::to_string(static_cast<long long>(mtime)));
  char name[64];
  std::snprintf(name, sizeof(name), "%016zx-%d.bmp", h, edge);
  const std::string cache = cache_dir();
  if (cache.empty()) return {};
  return (fs::path(cache) / "thumbs" / name).string();
}

}  // namespace

namespace {

// Decoded thumbnail pixels of `resolved` (longer edge ≤ edge), or empty.
std::vector<unsigned char> thumb_pixels(const std::string& resolved, int edge,
                                        int& tw, int& th) {
  std::string error;
  int w = 0, h = 0;
  unsigned char* data = load_rgba(resolved, w, h, error);
  if (!data) {
    std::cerr << "thumbnail: cannot load " << resolved << " ("
              << stbi_failure_reason() << ")\n";
    return {};
  }
  tw = w;
  th = h;
  if (std::max(w, h) > edge) {
    if (w >= h) {
      tw = edge;
      th = std::max(1, h * edge / w);
    } else {
      th = edge;
      tw = std::max(1, w * edge / h);
    }
  }
  std::vector<unsigned char> small =
      (tw == w && th == h)
          ? std::vector<unsigned char>(data, data + static_cast<size_t>(w) * h * 4)
          : downscale(data, w, h, tw, th);
  stbi_image_free(data);
  return small;
}

// Write via a temporary name so a reader never sees half a file.
void save_thumb(const std::string& cached, std::vector<unsigned char>& px,
                int w, int h) {
  std::error_code ec;
  fs::create_directories(fs::path(cached).parent_path(), ec);
  const std::string tmp = cached + ".tmp";
  SDL_Surface* surf = xanatoo::sdl::rgba_surface_from(
      px.data(), w, h, w * 4);
  if (!surf) return;
  if (!xanatoo::sdl::save_bmp(surf, tmp.c_str())) {
    std::cerr << "thumbnail: cannot write " << cached << "\n";
  } else {
    fs::rename(tmp, cached, ec);
  }
  xanatoo::sdl::destroy_surface(surf);
}

}  // namespace

bool build_thumb_file(const std::string& resolved, int edge) {
  const std::string cached = thumb_cache_path(resolved, edge);
  if (cached.empty()) return false;
  if (fs::exists(cached)) return true;
  int tw = 0, th = 0;
  std::vector<unsigned char> px = thumb_pixels(resolved, edge, tw, th);
  if (px.empty()) return false;
  save_thumb(cached, px, tw, th);
  return fs::exists(cached);
}

Image ImageCache::load_thumb(const std::string& resolved, int edge) {
  const std::string cached = thumb_cache_path(resolved, edge);
  if (!cached.empty() && fs::exists(cached)) {
    int w = 0, h = 0, comp = 0;
    if (unsigned char* data = stbi_load(cached.c_str(), &w, &h, &comp, 4)) {
      Image img = to_texture(data, w, h);
      stbi_image_free(data);
      if (img.ok) return img;
    }
  }
  int tw = 0, th = 0;
  std::vector<unsigned char> px = thumb_pixels(resolved, edge, tw, th);
  if (px.empty()) return {};
  if (!cached.empty()) save_thumb(cached, px, tw, th);
  return to_texture(px.data(), tw, th);
}

bool is_remote_image(std::string_view src) {
  // A snapshot's copy (snap:ID/URL) is remote like the picture it keeps.
  return has_image_fetch_scheme(is_snapshot_ref(src) ? live_address(src)
                                                     : std::string(src));
}

bool looks_like_image(std::string_view b) {
  auto has = [&](size_t at, std::string_view magic) {
    return b.size() >= at + magic.size() && b.substr(at, magic.size()) == magic;
  };
  if (has(0, "\x89PNG\r\n\x1a\n") || has(0, "\xff\xd8\xff") ||
      has(0, "GIF87a") || has(0, "GIF89a") || has(0, "BM") ||
      has(0, "II*\0") || has(0, "MM\0*") || has(0, "\xff\x0a") ||
      has(0, std::string_view("\0\0\0\x0cJXL \r\n\x87\n", 12)))
    return true;
  if (has(0, "RIFF") && has(8, "WEBP")) return true;
  if (has(4, "ftypavif") || has(4, "ftypavis")) return true;
  // SVG: an XML / <svg prologue near the start.
  std::string_view head = b.substr(0, std::min<size_t>(b.size(), 512));
  while (!head.empty() && (head.front() == ' ' || head.front() == '\n' ||
                           head.front() == '\r' || head.front() == '\t'))
    head.remove_prefix(1);
  if (starts_with(head, "<svg")) return true;
  return starts_with(head, "<?xml") &&
         head.find("<svg") != std::string_view::npos;
}

bool store_remote_image(std::string_view url, std::string_view bytes) {
  // Through the URL cache: the bytes become an object too, and snapshots
  // waiting for this picture keep it (snapshot_note_body).
  UrlCacheEntry e;
  e.url = live_address(url);
  return url_cache_put(std::move(e), &bytes);
}

std::string remote_image_path(std::string_view url) {
  // The URL cache keeps the bytes; a snapshot's copy is an object.
  return snapshot_image_path(url);
}

void prune_cache_dir(const std::string& dir, uint64_t max_bytes,
                     const std::unordered_set<std::string>& keep) {
  std::error_code ec;
  struct Entry {
    fs::path path;
    fs::file_time_type mtime;
    uint64_t size;
  };
  std::vector<Entry> files;
  uint64_t total = 0;
  for (const auto& de : fs::directory_iterator(dir, ec)) {
    if (!de.is_regular_file(ec)) continue;
    if (!keep.empty() && keep.count(de.path().filename().string())) continue;
    Entry e{de.path(), de.last_write_time(ec), de.file_size(ec)};
    if (ec) continue;
    total += e.size;
    files.push_back(std::move(e));
  }
  if (total <= max_bytes) return;
  std::sort(files.begin(), files.end(),
            [](const Entry& a, const Entry& b) { return a.mtime < b.mtime; });
  for (const Entry& e : files) {
    if (total <= max_bytes) break;
    if (fs::remove(e.path, ec)) total -= e.size;
  }
}

std::vector<ImageRequest> ImageCache::take_requests() {
  return std::exchange(requests_, {});
}

void ImageCache::retry_failed_downloads() {
  failed_.clear();
}

bool ImageCache::discard_stale_preview(const std::string& url) {
  if (!preview_only_.count(url) || preview_demand_.count(url)) return false;
  preview_only_.erase(url);
  pending_.erase(url);
  return true;
}

void ImageCache::reset_preview_demand() {
  preview_demand_.clear();
}

void ImageCache::remote_done(const std::string& url, bool ok,
                             const std::string& error) {
  pending_.erase(url);
  preview_only_.erase(url);
  if (ok) return;
  Image& f = failed_[url];
  f.error = !error.empty() ? error : "download failed";
}

const Image* ImageCache::remote_placeholder(const std::string& url, bool preview) {
  static const Image kPending{nullptr, 0, 0, false, true, {}};
  // unordered_map keeps element addresses across rehashing.
  if (auto it = failed_.find(url); it != failed_.end()) return &it->second;
  if (!preview) preview_only_.erase(url);
  if (pending_.count(url)) return &kPending;
  std::error_code ec;
  const std::string p = remote_image_path(url);
  if (p.empty()) {
    sync_image_arrived_ = true;
    Image& failure = failed_[url];
    failure.error = "no cache directory to download into";
    return &failure;
  }
  if (fs::exists(p, ec)) return nullptr;
#ifdef __EMSCRIPTEN__
  if (snapshot_restore_body(url, p)) return nullptr;
#endif
  pending_.insert(url);
  if (preview) preview_only_.insert(url);
  requests_.push_back({url, referring_page_});
  return &kPending;
}

std::string ImageCache::resolve(const std::string& path,
                                const std::string& base) const {
  if (is_remote_image(path)) return remote_image_path(path);
  const std::string& root = !base.empty() ? base : base_dir_;
  fs::path resolved = path;
  if (!resolved.is_absolute() && !root.empty()) resolved = fs::path(root) / path;
  return resolved.string();
}

std::string ImageCache::copy_to_clipboard(const std::string& address) const {
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  const std::string path = resolve(address);
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return "Image is unavailable";

  int w = 0, h = 0;
  std::vector<unsigned char> decoded;
  std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(
      nullptr, stbi_image_free);
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  if (backend_) image_backend_decode(path, kMaxPixels, decoded, w, h);
#endif
  if (decoded.empty()) {
    std::string error;
    pixels.reset(load_rgba(path, w, h, error));
    if (!pixels) return "Cannot decode image for the clipboard";
  }
  auto* rgba = decoded.empty() ? pixels.get() : decoded.data();
  SDL_Surface* surface = sdl::rgba_surface_from(rgba, w, h, w * 4);
  if (!surface) return SDL_GetError();
  SDL_IOStream* stream = SDL_IOFromDynamicMem();
  const bool saved = stream && SDL_SaveBMP_IO(surface, stream, false);
  SDL_DestroySurface(surface);
  if (!saved) {
    const std::string error = SDL_GetError();
    if (stream) SDL_CloseIO(stream);
    return error;
  }

  struct ClipboardImage {
    void* data;
    size_t size;
  };
  const auto props = SDL_GetIOProperties(stream);
  auto* image = new ClipboardImage{
      SDL_GetPointerProperty(props, SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER,
                             nullptr),
      static_cast<size_t>(SDL_GetIOSize(stream))};
  if (!SDL_SetPointerProperty(props, SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER,
                              nullptr)) {
    const std::string error = SDL_GetError();
    SDL_CloseIO(stream);
    delete image;
    return error;
  }
  SDL_CloseIO(stream);

  const char* types[] = {"image/bmp"};
  if (!SDL_SetClipboardData(
          [](void* userdata, const char* mime, size_t* size) -> const void* {
            if (!mime) return nullptr;
            const auto& image = *static_cast<const ClipboardImage*>(userdata);
            *size = image.size;
            return image.data;
          },
          [](void* userdata) {
            auto* image = static_cast<ClipboardImage*>(userdata);
            SDL_free(image->data);
            delete image;
          },
          image, types, 1)) {
    const std::string error = SDL_GetError();
    SDL_ClearClipboardData();
    return error;
  }
  return {};
#else
  return "Image clipboard requires SDL3";
#endif
}

namespace {

uint64_t rgba_bytes(const Image& image) {
  return image.texture ? uint64_t(image.width) * image.height * 4 : 0;
}

}  // namespace

void ImageCache::set_owner(uint32_t tab, uint64_t generation) {
  owner_ = tab;
  generation_ = generation;
}

uint64_t ImageCache::texture_bytes(uint32_t tab, uint64_t generation) const {
  uint64_t bytes = 0;
  for (const auto& [key, entry] : cache_) {
    if (!entry.texture) continue;
    const auto it = entry.owners.find(tab);
    if (it != entry.owners.end() && it->second == generation)
      bytes += rgba_bytes(entry);
  }
  return bytes;
}

const Image& ImageCache::touch(Entry& entry) {
  if (entry.texture) {
    entry.last_use = ++use_;
    if (owner_) entry.owners.insert_or_assign(owner_, generation_);
  }
  return entry;
}

void ImageCache::store(Entry& entry, Image image) {
  static_cast<Image&>(entry) = std::move(image);
  texture_bytes_ += rgba_bytes(entry);
  touch(entry);
}

namespace {

// Desktop keeps a screenful of full pictures. Android's low-memory killer
// takes the process well before that, and a picture book is thumbnails.
uint64_t texture_budget() {
#if defined(__ANDROID__)
  return 64ull * 1024 * 1024;
#else
  return 256ull * 1024 * 1024;
#endif
}

}  // namespace

void ImageCache::trim() {
  const uint64_t budget = texture_budget();
  if (texture_bytes_ <= budget) return;
  std::vector<Entry*> resident;
  for (auto& [key, entry] : cache_)
    if (entry.texture) resident.push_back(&entry);
  std::sort(resident.begin(), resident.end(), [](const Entry* a, const Entry* b) {
    return a->last_use < b->last_use;
  });
  // Drop oldest first, but keep the newest texture even when it alone is
  // over budget (one gallery picture can be larger than the budget).
  for (size_t i = 0; i + 1 < resident.size(); ++i) {
    Entry* entry = resident[i];
    texture_bytes_ -= rgba_bytes(*entry);
    SDL_DestroyTexture(entry->texture);
    entry->texture = nullptr;
    entry->owners.clear();
    // Preserve dimensions for layout when scrolling back.
    if (texture_bytes_ <= budget) break;
  }
}

namespace {

constexpr Image kBuilding{nullptr, 0, 0, false, true, {}};

int thumb_edge(int max_px) {
  return max_px <= 128 ? 128 : max_px <= 256 ? 256
         : max_px <= 512 ? 512 : 1024;
}

std::string thumb_key(std::string source, int edge) {
  source.push_back('\0');
  source += std::to_string(edge);
  return source;
}

}  // namespace

Image ImageCache::thumb_info(const std::string& path, const std::string& base,
                            int max_px) const {
  const bool remote = is_remote_image(path);
  const std::string source = remote ? path : resolve(path, base);
  const int edge = thumb_edge(max_px);
  const auto preview = cache_.find(thumb_key(source, edge));
  if (preview != cache_.end() && preview->second.ok) return preview->second;
  if (const auto full = cache_.find(source);
      full != cache_.end() && full->second.ok) {
    // Use known dimensions even if the original texture has been evicted.
    const Image& original = full->second;
    const int longest = std::max(original.width, original.height);
    const int fitted = std::min(edge, longest);
    return {nullptr,
            std::max(1, original.width * fitted / longest),
            std::max(1, original.height * fitted / longest), true, false, {}};
  }
  if (preview != cache_.end()) return preview->second;
  if (remote) {
    if (const auto failed = failed_.find(path); failed != failed_.end())
      return failed->second;
  }
  return kBuilding;
}

const Image& ImageCache::thumb(const std::string& path, const std::string& base,
                               int max_px) {
  const bool remote = is_remote_image(path);
  const std::string source = remote ? path : resolve(path, base);
  const int edge = thumb_edge(max_px);
  const std::string key = thumb_key(source, edge);
  const auto preview = cache_.find(key);
  if (preview != cache_.end() && preview->second.texture)
    return touch(preview->second);

  // While a thumbnail is queued, draw from an already resident original.
  const auto full = cache_.find(source);
  const Image* fallback = full != cache_.end() && full->second.texture
      ? &touch(full->second) : nullptr;
  if (preview != cache_.end() && !preview->second.ok)
    return fallback ? *fallback : preview->second;

  if (remote) preview_demand_.insert(path);
  // Queue the download before the thumbnail cap: a full decode queue must
  // not stop a picture that is not on disk yet from being fetched.
  if (remote)
    if (const Image* ph = remote_placeholder(path, true))
      return fallback ? *fallback : *ph;
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  // Includes submitted work and completed RGBA buffers waiting for upload.
  constexpr size_t kMaxPendingThumbs = 12;
  if (backend_ && (thumb_pending_.count(key) ||
                   thumb_pending_.size() >= kMaxPendingThumbs))
    return fallback ? *fallback : kBuilding;
#endif
  const std::string resolved = remote ? remote_image_path(path) : source;
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  if (backend_) {
    thumb_pending_.insert(key);
    image_backend_request_thumb(*backend_, key, resolved, edge);
    return fallback ? *fallback : kBuilding;
  }
#endif
  Entry& entry = cache_[key];
  store(entry, load_thumb(resolved, edge));
  sync_image_arrived_ = true;
  return fallback && !entry.texture ? *fallback : entry;
}

bool ImageCache::poll() {
  const bool synchronous = std::exchange(sync_image_arrived_, false);
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
  if (backend_) {
    constexpr size_t kMaxUploadsPerFrame = 4;
    std::vector<DecodedImage> done =
        image_backend_take_done(*backend_, kMaxUploadsPerFrame);
    for (DecodedImage& d : done) {
      thumb_pending_.erase(d.key);
      Entry& entry = cache_[d.key];
      store(entry, d.rgba.empty() ? Image{} : to_texture(d.rgba.data(), d.w, d.h));
    }
    return synchronous || !done.empty();
  }
#endif
  return synchronous;
}

const Image& ImageCache::info(const std::string& path, const std::string& base) {
  const std::string key = resolve(path, base);
  if (auto it = cache_.find(key); it != cache_.end()) {
    if (it->second.ok || !it->second.error.empty()) return it->second;
  }
  Entry& entry = cache_[key];
  auto fail = [&](std::string why) -> const Image& {
    Image failed;
    failed.error = std::move(why);
    store(entry, std::move(failed));
    return entry;
  };
  std::error_code ec;
  if (key.empty() || !fs::exists(key, ec)) return fail("file not found");
  if (fs::is_directory(key, ec)) return fail("is a directory");

  int w = 0, h = 0, comp = 0;
  // stb reads the common headers without starting libvips. A picture book
  // asks for every page; vips is reserved for formats stb does not know.
  const bool stb = stbi_info(key.c_str(), &w, &h, &comp) && w > 0 && h > 0;
  if (stb) {
    if (jpeg_display_swaps_axes(key)) std::swap(w, h);
  } else {
    w = h = 0;
#if defined(XANATOO_THUMTOO) && XANATOO_THUMTOO
    if (!image_backend_info(key, w, h)) w = h = 0;
#endif
  }
  if (w <= 0 || h <= 0)
    return fail(decode_error(stbi_failure_reason()));
  if (static_cast<long long>(w) * h > kMaxPixels)
    return fail("too large (" + std::to_string(w) + "×" + std::to_string(h) +
                " pixels)");
  Image dim;
  dim.width = w;
  dim.height = h;
  dim.ok = true;
  store(entry, std::move(dim));
  return entry;
}

const Image& ImageCache::for_display(const std::string& path, const std::string& base,
                                     int dest_w, int dest_h, int thumb_px) {
  if (thumb_px > 0) return thumb(path, base, thumb_px);
  if (const int edge = thumb_cover_edge(dest_w, dest_h))
    return thumb(path, base, edge);
  // Wider than every thumbnail. Decode the whole file only when it is
  // already about that size; a photo shown in a column must not become a
  // multi-megabyte texture.
  if (!is_remote_image(path)) {
    int nw = 0, nh = 0;
    bool known = false;
    {
      const Image& dim = info(path, base);
      nw = dim.width;
      nh = dim.height;
      known = dim.ok;
    }
    const int dest = std::max(dest_w, dest_h);
    const int native = std::max(nw, nh);
    const bool modest = known && native > 0 && native <= dest + dest / 4 &&
                        static_cast<long long>(nw) * nh <= 4ll * 1024 * 1024;
    if (modest) return get(path, base);
    return thumb(path, base, 1024);
  }
  return get(path, base);
}

const Image& ImageCache::get(const std::string& path, const std::string& base) {
  const bool remote = is_remote_image(path);
  const std::string key = remote ? path : resolve(path, base);
  if (auto it = cache_.find(key); it != cache_.end()) {
    // A header probe stores dimensions and no texture. That is not loaded
    // yet: fall through and decode.
    if (it->second.texture || !it->second.ok) return touch(it->second);
  }
  if (remote)
    if (const Image* ph = remote_placeholder(path)) return *ph;
  Entry& entry = cache_[key];
  const bool known = entry.ok;
  store(entry, load(remote ? remote_image_path(path) : key));
  if (!known) sync_image_arrived_ = true;
  return entry;
}

}  // namespace xanatoo
