// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/render.hpp"
#include "xanatoo/math_font.hpp"
#include <algorithm>
#include <cmath>

namespace xanatoo {

// Vertical positions floor (not truncate) so that shifting scroll_y by a
// whole pixel shifts every element by exactly that pixel, also above the
// clip top — the pane raster cache relies on this to blit scrolled content.
static int px(float v) { return static_cast<int>(std::floor(v)); }

// Light text takes the other coverage curve (Font::raster).
static bool light_text(const Rgba& c) {
  return 2126 * c.r + 7152 * c.g + 722 * c.b > 10000 * 128;
}

static void set_color(SDL_Renderer* sdl, const Rgba& c) {
  SDL_SetRenderDrawColor(sdl, c.r, c.g, c.b, c.a);
}

static const DocStyle& fallback_style() {
  static const DocStyle style = builtin_style();
  return style;
}

Renderer::Renderer(SDL_Renderer* sdl, FontSet& fonts, ImageCache* images)
    : sdl_(sdl), fonts_(&fonts), images_(images) {}

namespace {
// Draws a layout with the faces it was made with (its zoom).
struct UseLayoutFonts {
  FontSet*& slot;
  FontSet* saved;
  UseLayoutFonts(FontSet*& s, const LayoutResult& layout) : slot(s), saved(s) {
    if (layout.fonts) slot = layout.fonts;
  }
  ~UseLayoutFonts() { slot = saved; }
  UseLayoutFonts(const UseLayoutFonts&) = delete;
  UseLayoutFonts& operator=(const UseLayoutFonts&) = delete;
};
}  // namespace

void Renderer::clear(uint8_t r, uint8_t g, uint8_t b) {
  SDL_SetRenderDrawColor(sdl_, r, g, b, 255);
  SDL_RenderClear(sdl_);
}

// `img` repeated over `rect`, the pattern anchored at (ax, ay).
static void tile_image(SDL_Renderer* sdl, const Image& img, SDL_Rect rect,
                       int ax, int ay) {
  if (!img.ok || !img.texture || img.width <= 0 || img.height <= 0) return;
  SDL_Rect old{};
  const bool was = xanatoo::sdl::clip_enabled(sdl);
  if (was) xanatoo::sdl::get_clip_rect(sdl, &old);
  SDL_Rect clip = rect;
  if (was && !xanatoo::sdl::intersect_rect(&old, &rect, &clip)) return;
  xanatoo::sdl::set_clip_rect(sdl, &clip);
  SDL_SetTextureBlendMode(img.texture, SDL_BLENDMODE_BLEND);
  auto first = [](int from, int anchor, int size) {
    return anchor + static_cast<int>(std::floor(
                        static_cast<float>(from - anchor) / size)) * size;
  };
  for (int y = first(clip.y, ay, img.height); y < clip.y + clip.h;
       y += img.height)
    for (int x = first(clip.x, ax, img.width); x < clip.x + clip.w;
         x += img.width) {
      SDL_Rect to{x, y, img.width, img.height};
      xanatoo::sdl::copy(sdl, img.texture, nullptr, &to);
    }
  if (was) xanatoo::sdl::set_clip_rect(sdl, &old);
  else xanatoo::sdl::set_clip_rect(sdl, nullptr);
}

void Renderer::draw_backdrop(const LayoutResult& layout, const SDL_Rect& area,
                             float scroll_y, float origin_x) {
  const UseLayoutFonts use_fonts(fonts_, layout);
  const DocStyle& st = style_ ? *style_ : fallback_style();
  SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
  const Image* margin_img = nullptr;
  const Image* paper_img = nullptr;
  if (images_) {
    if (!st.margin_image.empty())
      margin_img = &images_->get(style_asset_path(st.margin_image));
    if (!st.paper_image.empty())
      paper_img = &images_->get(style_asset_path(st.paper_image));
  }
  const int ox = static_cast<int>(std::floor(origin_x));
  const int oy = px(-scroll_y);
  auto paper = [&](SDL_Rect r, int ax) {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(sdl_, st.paper.r, st.paper.g, st.paper.b, 255);
    xanatoo::sdl::fill_rect(sdl_, &r);
    if (paper_img) tile_image(sdl_, *paper_img, r, ax, oy);
  };
  if (!st.has_margin() || layout.page_w <= 0.f) {
    paper(area, ox);
    return;
  }
  const Rgba m = st.margin.visible() ? st.margin : st.paper;
  auto margin = [&](SDL_Rect r) {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(sdl_, m.r, m.g, m.b, 255);
    xanatoo::sdl::fill_rect(sdl_, &r);
    if (margin_img) tile_image(sdl_, *margin_img, r, ox, oy);
  };
  margin(area);
  SDL_Rect sheet{px(layout.page_x + origin_x), area.y,
                 static_cast<int>(layout.page_w), area.h};
  SDL_Rect vis{};
  if (!xanatoo::sdl::intersect_rect(&sheet, &area, &vis)) return;
  paper(vis, sheet.x);
  for (const LayoutBox& g : layout.page_gaps) {
    SDL_Rect r{sheet.x, px(g.y - scroll_y), sheet.w,
               std::max(1, static_cast<int>(g.height))};
    SDL_Rect hit{};
    if (xanatoo::sdl::intersect_rect(&r, &vis, &hit)) margin(hit);
  }
}

void Renderer::draw(const LayoutResult& layout, float scroll_y, float origin_x,
                    const SelectionWash* sel,
                    const std::vector<uint8_t>* visited,
                    const SelectionWash* find,
                    const SelectionWash* speech,
                    const SelectionWash* speech_read,
                    const SelectionWash* author) {
  const UseLayoutFonts use_fonts(fonts_, layout);
  const DocStyle& st = style_ ? *style_ : fallback_style();
  // Cull against the active SDL clip rect (pane / soft-window client area).
  SDL_Rect clip{};
  const bool clipped = xanatoo::sdl::clip_enabled(sdl_);
  if (clipped) xanatoo::sdl::get_clip_rect(sdl_, &clip);
  auto visible = [&](int x, int y, int w, int h) -> bool {
    if (!clipped) return true;
    if (y + h < clip.y || y > clip.y + clip.h) return false;
    if (x + w < clip.x || x > clip.x + clip.w) return false;
    return true;
  };
  // Glyphs whose baseline is near the clip (a paged layout holds the whole
  // document), in layout order. The margin covers ascenders, descenders
  // and decorations of the tallest faces.
  std::vector<uint32_t> near;
  if (clipped) {
    const float margin = 4.f * static_cast<float>(
                                   fonts_->pick(FontRole::Heading).line_height());
    glyphs_in_band(layout, scroll_y + static_cast<float>(clip.y) - margin,
                   scroll_y + static_cast<float>(clip.y + clip.h) + margin,
                   near);
  } else {
    near.resize(layout.glyphs.size());
    for (size_t i = 0; i < near.size(); ++i)
      near[i] = static_cast<uint32_t>(i);
  }

  // Message cards (drawn under images, text, code blocks and table fills)
  {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    for (const RoleBox& rb : layout.role_fills) {
      set_color(sdl_, layout.style_for(rb.box.node, st)[rb.role].background);
      SDL_Rect r{static_cast<int>(rb.box.x + origin_x), px(rb.box.y - scroll_y),
                 static_cast<int>(rb.box.width),
                 static_cast<int>(rb.box.height)};
      if (visible(r.x, r.y, r.w, r.h)) xanatoo::sdl::fill_rect(sdl_, &r);
    }
    for (const RoleBox& rb : layout.role_frames) {
      set_color(sdl_, layout.style_for(rb.box.node, st)[rb.role].border);
      SDL_Rect r{static_cast<int>(rb.box.x + origin_x), px(rb.box.y - scroll_y),
                 static_cast<int>(rb.box.width),
                 static_cast<int>(rb.box.height)};
      if (visible(r.x, r.y, r.w, r.h)) xanatoo::sdl::draw_rect(sdl_, &r);
    }
    for (const auto& mc : layout.message_cards) {
      const BlockRole role = mc.alt ? BlockRole::MessageAlt : BlockRole::Message;
      const Rgba& fill = layout.style_for(mc.box.node, st)[role].background;
      if (!fill.visible()) continue;
      set_color(sdl_, fill);
      SDL_Rect r{
          static_cast<int>(mc.box.x + origin_x),
          px(mc.box.y - scroll_y),
          static_cast<int>(mc.box.width),
          static_cast<int>(mc.box.height)};
      if (!visible(r.x, r.y, r.w, r.h)) continue;
      xanatoo::sdl::fill_rect(sdl_, &r);
    }
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
  }

  if (images_) {
    for (const auto& pi : layout.images) {
      if (pi.page_w > 0) {
        // Fixed-layout page: only its sheet and frame live in the raster;
        // the tiles are painted over it every frame (app_pagetiles.cpp).
        SDL_Rect r{static_cast<int>(pi.x + origin_x), px(pi.y - scroll_y),
                   static_cast<int>(pi.width), static_cast<int>(pi.height)};
        if (!visible(r.x, r.y, r.w, r.h)) continue;
        const BlockStyle& ps = layout.style_for(pi.node, st)[BlockRole::Page];
        SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
        set_color(sdl_, ps.background);
        xanatoo::sdl::fill_rect(sdl_, &r);
        SDL_Rect frame{r.x - 1, r.y - 1, r.w + 2, r.h + 2};
        set_color(sdl_, ps.border);
        xanatoo::sdl::draw_rect(sdl_, &frame);
        SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
        continue;
      }
      SDL_Rect dst{
          static_cast<int>(pi.x + origin_x),
          px(pi.y - scroll_y),
          static_cast<int>(pi.width),
          static_cast<int>(pi.height)};
      if (dst.w <= 0 || dst.h <= 0 || !visible(dst.x, dst.y, dst.w, dst.h))
        continue;
      const Image& img = pi.thumb > 0 ? images_->thumb(pi.src, pi.base, pi.thumb)
                                      : images_->get(pi.src, pi.base);
      if (img.ok && img.texture) {
        xanatoo::sdl::copy(sdl_, img.texture, nullptr, &dst);
      } else {
        if (!img.pending && !show_failed_images_) continue;
        SDL_SetRenderDrawColor(sdl_, 230, 230, 235, 255);
        xanatoo::sdl::fill_rect(sdl_, &dst);
        if (img.pending) {
          SDL_SetRenderDrawColor(sdl_, 200, 200, 210, 255);
          xanatoo::sdl::draw_rect(sdl_, &dst);
        } else {
          const auto& figure = layout.style_for(pi.node, st)[BlockRole::Figure];
          set_color(sdl_, figure.color);
          xanatoo::sdl::draw_rect(sdl_, &dst);
          const int size = std::min({10, dst.w, dst.h});
          const int x = dst.x + std::min(4, (dst.w - size) / 2);
          const int y = dst.y + std::min(4, (dst.h - size) / 2);
          xanatoo::sdl::draw_line(sdl_, x, y, x + size - 1, y + size - 1);
          xanatoo::sdl::draw_line(sdl_, x, y + size - 1, x + size - 1, y);
        }
      }
      // Collection cards / remote images (click opens the viewer) and
      // images in the text are not resized by hand.
      if (pi.thumb > 0 || pi.in_text) continue;
      // Resize handle (bottom-right corner)
      const int hs = 10;
      SDL_Rect handle{dst.x + dst.w - hs, dst.y + dst.h - hs, hs, hs};
      SDL_SetRenderDrawColor(sdl_, 25, 90, 170, 255);
      xanatoo::sdl::fill_rect(sdl_, &handle);
    }
  }

  // Table header cell fills (drawn under text)
  {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    for (const auto& fill : layout.table_header_fills) {
      set_color(sdl_,
                layout.style_for(fill.node, st)[BlockRole::Table].background);
      SDL_Rect r{
          static_cast<int>(fill.x + origin_x),
          px(fill.y - scroll_y),
          static_cast<int>(fill.width),
          static_cast<int>(fill.height)};
      xanatoo::sdl::fill_rect(sdl_, &r);
    }
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
  }

  // Fenced code-block soft background
  {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    for (const auto& cb : layout.code_blocks) {
      const BlockStyle& code =
          layout.style_for(cb.node, st)[BlockRole::CodeBlock];
      set_color(sdl_, code.background);
      SDL_Rect r{
          static_cast<int>(cb.x + origin_x),
          px(cb.y - scroll_y),
          static_cast<int>(cb.width),
          static_cast<int>(cb.height)};
      if (code.background.visible()) xanatoo::sdl::fill_rect(sdl_, &r);
      set_color(sdl_, code.border);
      if (code.border.visible()) xanatoo::sdl::draw_rect(sdl_, &r);
    }
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
  }

  SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
  // Block-quote (and transclusion) left bars
  for (const auto& qb : layout.quote_bars) {
    set_color(sdl_, layout.style_for(qb.node, st)[BlockRole::BlockQuote].border);
    int bw = static_cast<int>(qb.width);
    if (bw < 2) bw = 2;
    SDL_Rect bar{
        static_cast<int>(qb.x + origin_x),
        px(qb.y - scroll_y),
        bw,
        static_cast<int>(qb.height)};
    xanatoo::sdl::fill_rect(sdl_, &bar);
  }

  // Note left bars (amber, distinct from quotes)
  for (const auto& nb : layout.note_bars) {
    set_color(sdl_, layout.style_for(nb.node, st)[BlockRole::Note].border);
    int bw = static_cast<int>(nb.width);
    if (bw < 2) bw = 2;
    SDL_Rect bar{
        static_cast<int>(nb.x + origin_x),
        px(nb.y - scroll_y),
        bw,
        static_cast<int>(nb.height)};
    xanatoo::sdl::fill_rect(sdl_, &bar);
  }

  // Message / comment bars (teal — discussion thread)
  for (const auto& mb : layout.message_bars) {
    set_color(sdl_, layout.style_for(mb.node, st)[BlockRole::Message].border);
    int bw = static_cast<int>(mb.width);
    if (bw < 2) bw = 2;
    SDL_Rect bar{
        static_cast<int>(mb.x + origin_x),
        px(mb.y - scroll_y),
        bw,
        static_cast<int>(mb.height)};
    xanatoo::sdl::fill_rect(sdl_, &bar);
  }

  // Table grid lines
  for (const auto& tl : layout.table_lines) {
    set_color(sdl_, layout.style_for(tl.node, st)[BlockRole::Table].border);
    int w = static_cast<int>(tl.width);
    int h = static_cast<int>(tl.height);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    SDL_Rect line{
        static_cast<int>(tl.x + origin_x),
        px(tl.y - scroll_y),
        w, h};
    xanatoo::sdl::fill_rect(sdl_, &line);
  }

  // Rules under headers
  for (const RoleBox& rb : layout.role_rules) {
    set_color(sdl_, layout.style_for(rb.box.node, st)[rb.role].border);
    SDL_Rect line{static_cast<int>(rb.box.x + origin_x), px(rb.box.y - scroll_y),
                  static_cast<int>(rb.box.width),
                  std::max(1, static_cast<int>(rb.box.height))};
    xanatoo::sdl::fill_rect(sdl_, &line);
  }

  // Horizontal rules
  for (const auto& hr : layout.hr_lines) {
    set_color(sdl_, layout.style_for(hr.node, st)[BlockRole::Rule].border);
    int th = static_cast<int>(hr.height);
    if (th < 1) th = 1;
    SDL_Rect line{
        static_cast<int>(hr.x + origin_x),
        px(hr.y - scroll_y),
        static_cast<int>(hr.width),
        th};
    xanatoo::sdl::fill_rect(sdl_, &line);
  }
  SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);

  // Soft background runs under inline code
  {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    float run_x0 = 0.f, run_y = 0.f, run_x1 = 0.f;
    bool in_run = false;
    Rgba run_color{};
    auto flush_run = [&]() {
      if (!in_run) return;
      int x = static_cast<int>(run_x0 + origin_x) - 2;
      int y = px(run_y - scroll_y) - 2;
      int w = static_cast<int>(run_x1 - run_x0) + 4;
      int h = fonts_->pick(FontRole::Code).line_height() + 2;
      set_color(sdl_, run_color);
      SDL_Rect r{x, y, w, h};
      xanatoo::sdl::fill_rect(sdl_, &r);
      in_run = false;
    };
    for (uint32_t gi : near) {
      const PositionedGlyph& pg = layout.glyphs[gi];
      if (pg.caret_only || pg.kind != InlineKind::Code) {
        flush_run();
        continue;
      }
      const Rgba bg = layout.style_for(pg.node, st)[InlineKind::Code].background;
      if (!bg.visible()) {
        flush_run();
        continue;
      }
      Font& font = fonts_->pick(pg.font);
      const Glyph& g = font.glyph(pg.codepoint);
      float adv = g.advance > 0 ? g.advance_px()
                                : static_cast<float>(g.width + 1);
      float top = pg.y - static_cast<float>(font.ascender());
      if (!in_run) {
        run_x0 = pg.x;
        run_x1 = pg.x + adv;
        run_y = top;
        run_color = bg;
        in_run = true;
      } else if (bg == run_color && std::abs(top - run_y) < 0.5f &&
                 pg.x <= run_x1 + 2.f) {
        run_x1 = pg.x + adv;
      } else {
        flush_run();
        run_x0 = pg.x;
        run_x1 = pg.x + adv;
        run_y = top;
        run_color = bg;
        in_run = true;
      }
    }
    flush_run();
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
  }

  // Selection over every fill (opaque cards would hide it), under the text.
  for (const auto* wash : {author, find, speech, speech_read, sel}) {
    if (!wash || wash->rects.empty()) continue;
    const Rgba& c = wash->color;
    draw_selection(wash->rects, origin_x, c.r, c.g, c.b, c.a);
  }

  const auto& glyphs = layout.glyphs;
  for (uint32_t i : near) {
    const PositionedGlyph& pg = glyphs[i];
    if (pg.caret_only) continue;
    if (pg.kind == InlineKind::Image) continue;  // drawn with the images
    // The caret slot of a formula (its fallback text is drawn as code).
    if (pg.kind == InlineKind::Math && pg.codepoint == kInlineImageCp) continue;
    Font& font = fonts_->pick(pg.font);
    const Glyph& g = font.glyph(pg.codepoint);
    const bool was_visited = visited && pg.kind == InlineKind::Link &&
                             i < visited->size() && (*visited)[i];
    const Rgba color =
        was_visited ? layout.style_for(pg.node, st).visited_link_color(pg.color)
                    : pg.color;

    if (g.texture) {
      // pg.x is the phase-0 bitmap's left edge; draw from the pen.
      SDL_Rect dst;
      const Glyph& rg =
          font.raster(pg.codepoint, pg.x + origin_x - g.bearing_x,
                      light_text(color), &dst.x);
      dst.y = px(pg.y - rg.bearing_y - scroll_y);
      dst.w = rg.width;
      dst.h = rg.height;
      if (rg.texture && visible(dst.x, dst.y, dst.w, dst.h)) {
        if (rg.color)  // emoji keep their own colours
          SDL_SetTextureColorMod(rg.texture, 255, 255, 255);
        else
          SDL_SetTextureColorMod(rg.texture, color.r, color.g, color.b);
        SDL_SetTextureAlphaMod(rg.texture, color.a);
        xanatoo::sdl::copy(sdl_, rg.texture, nullptr, &dst);
      }
    }

    const bool underline = layout.style_for(pg.node, st)[pg.kind].underline;
    const bool strike =
        pg.kind == InlineKind::Strike || (pg.marks & kMarkStrike);
    if (underline || strike) {
      // Decorations bridge to the next glyph when it continues the same
      // decoration on the same line, so spaces (no bitmap, justified gaps)
      // stay covered; a trailing space at a line or run end is left bare.
      const PositionedGlyph* next =
          i + 1 < glyphs.size() ? &glyphs[i + 1] : nullptr;
      const bool joins = next && next->node == pg.node &&
                         std::abs(next->y - pg.y) < 0.5f && next->x > pg.x &&
                         next->kind == pg.kind && next->marks == pg.marks;
      if (pg.codepoint == ' ' && !joins) continue;
      const int ux = static_cast<int>(pg.x + origin_x);
      const int uw =
          joins ? static_cast<int>(next->x + origin_x) - ux
                : (g.advance > 0 ? static_cast<int>(std::lround(g.advance_px()))
                                 : g.width + 1);
      if (!visible(ux, px(pg.y - g.bearing_y - scroll_y), uw,
                   g.height + 4))
        continue;
      SDL_SetRenderDrawColor(sdl_, color.r, color.g, color.b, 255);
      if (underline) {
        const int uy = px(pg.y + 2.f - scroll_y);
        xanatoo::sdl::draw_line(sdl_, ux, uy, ux + uw, uy);
      }
      if (strike) {
        const int mid =
            px(pg.y - static_cast<float>(g.bearing_y) * 0.35f - scroll_y);
        xanatoo::sdl::draw_line(sdl_, ux, mid, ux + uw, mid);
      }
    }
  }

  // TeX formulas (InlineKind::Math), over the text.
  if (!layout.maths.empty()) {
    if (MathFont* mf = fonts_->math_font()) {
      for (const PositionedMath& pm : layout.maths) {
        const MathBox& b = *pm.box;
        const int bx = static_cast<int>(pm.x + origin_x);
        const int by = px(pm.y - scroll_y);
        if (!visible(bx, by - static_cast<int>(b.ascent * pm.px) - 2,
                     static_cast<int>(b.width * pm.px) + 2,
                     static_cast<int>((b.ascent + b.depth) * pm.px) + 4))
          continue;
        draw_math(sdl_, *mf, b, static_cast<float>(bx), static_cast<float>(by),
                  pm.px, pm.color);
      }
    }
  }
}

GlyphExtents Renderer::glyph_extents(const LayoutResult& layout) const {
  return glyph_extents(layout.fonts ? *layout.fonts : *fonts_);
}

GlyphExtents Renderer::glyph_extents() const { return glyph_extents(*fonts_); }

GlyphExtents Renderer::glyph_extents(const FontSet& fonts) {
  GlyphExtents ext;
  for (FontRole role : {FontRole::Body, FontRole::BodyBold, FontRole::BodyItalic,
                        FontRole::BodyBoldItalic, FontRole::Heading,
                        FontRole::Code, FontRole::Small, FontRole::SmallBold,
                        FontRole::SmallItalic, FontRole::SmallBoldItalic,
                        FontRole::SmallCode}) {
    const Font& f = fonts.pick(role);
    ext.push_back({static_cast<float>(f.ascender()),
                   static_cast<float>(-f.descender())});
  }
  return ext;
}

Rgba Renderer::selection_color() const {
  return (style_ ? *style_ : fallback_style()).selection;
}

void Renderer::draw_selection(const std::vector<SelRect>& rects, float origin_x) {
  const Rgba c = selection_color();
  draw_selection(rects, origin_x, c.r, c.g, c.b, c.a);
}

void Renderer::draw_selection(const std::vector<SelRect>& rects, float origin_x,
                              uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(sdl_, r, g, b, a);
  for (const auto& rect : rects) {
    SDL_Rect sr{
        static_cast<int>(rect.x + origin_x), px(rect.y),
        static_cast<int>(rect.w), static_cast<int>(rect.h)};
    xanatoo::sdl::fill_rect(sdl_, &sr);
  }
  SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
}

void Renderer::draw_caret(const CaretScreenPos& pos, float origin_x) {
  if (!pos.valid) return;
  SDL_SetRenderDrawColor(sdl_, 25, 90, 170, 255);
  SDL_Rect r;
  r.x = static_cast<int>(pos.x + origin_x);
  r.y = static_cast<int>(pos.y - pos.height * 0.85f);
  r.w = 2;
  r.h = static_cast<int>(pos.height * 0.95f);
  xanatoo::sdl::fill_rect(sdl_, &r);
}

void Renderer::draw_text(Font& font, float x, float y_baseline,
                         const std::string& text,
                         uint8_t r, uint8_t g, uint8_t b) {
  size_t i = 0;
  float pen = x;
  while (i < text.size()) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    uint32_t cp = 0;
    size_t len = 1;
    if (c < 0x80) {
      cp = c;
    } else if ((c & 0xe0) == 0xc0 && i + 1 < text.size()) {
      cp = ((c & 0x1f) << 6) | (text[i + 1] & 0x3f);
      len = 2;
    } else if ((c & 0xf0) == 0xe0 && i + 2 < text.size()) {
      cp = ((c & 0x0f) << 12) | ((text[i + 1] & 0x3f) << 6) | (text[i + 2] & 0x3f);
      len = 3;
    } else if ((c & 0xf8) == 0xf0 && i + 3 < text.size()) {
      cp = ((c & 0x07) << 18) | ((text[i + 1] & 0x3f) << 12) |
           ((text[i + 2] & 0x3f) << 6) | (text[i + 3] & 0x3f);
      len = 4;
    } else {
      ++i;
      continue;
    }
    i += len;
    int gx = 0;
    const Glyph& gl = font.raster(cp, pen, light_text(Rgba{r, g, b, 255}), &gx);
    if (gl.texture) {
      if (gl.color)
        SDL_SetTextureColorMod(gl.texture, 255, 255, 255);
      else
        SDL_SetTextureColorMod(gl.texture, r, g, b);
      SDL_SetTextureAlphaMod(gl.texture, 255);  // glyphs share textures
      SDL_Rect dst{gx, static_cast<int>(y_baseline - gl.bearing_y), gl.width,
                   gl.height};
      xanatoo::sdl::copy(sdl_, gl.texture, nullptr, &dst);
    }
    pen += gl.advance_px();
  }
}

void Renderer::present() {
  SDL_RenderPresent(sdl_);
}

}  // namespace xanatoo
