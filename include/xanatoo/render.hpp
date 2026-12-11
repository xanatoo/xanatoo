// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/layout.hpp"
#include "xanatoo/font.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/images.hpp"
#include "xanatoo/style.hpp"
#include "xanatoo/sdl.hpp"
#include <vector>

namespace xanatoo {

// A selection painted by Renderer::draw over the block fills (cards, asides,
// tables, code) and under the glyphs, so opaque fills cannot hide it.
struct SelectionWash {
  std::vector<SelRect> rects;
  Rgba color;
};

class Renderer {
public:
  Renderer(SDL_Renderer* sdl, FontSet& fonts, ImageCache* images = nullptr);

  // Decoration colours (bars, rules, code fills, selection); glyph colours
  // are already resolved by layout. Must outlive the renderer.
  void set_style(const DocStyle* style) { style_ = style; }
  void set_show_failed_images(bool show) { show_failed_images_ = show; }

  void clear(uint8_t r, uint8_t g, uint8_t b);
  // Page behind the text inside `area` (screen coordinates): the margin
  // colour / pattern, the paper sheet of the text column with its gaps
  // between articles, or just the paper when the style has no margin.
  void draw_backdrop(const LayoutResult& layout, const SDL_Rect& area,
                     float scroll_y, float origin_x);
  // origin_x shifts all content horizontally (for multi-pane views).
  // `find` and `sel`: washes drawn between the fills and the text.
  // `visited`: per glyph of `layout`, nonzero = a link to a visited page,
  // drawn in the style's visited-link colour. `speech` is the part of the
  // sentence still to be read; `speech_read` is the prefix already spoken.
  // `author`: Highlight by Author passages, under every other wash.
  void draw(const LayoutResult& layout, float scroll_y = 0.f,
            float origin_x = 0.f, const SelectionWash* sel = nullptr,
            const std::vector<uint8_t>* visited = nullptr,
            const SelectionWash* find = nullptr,
            const SelectionWash* speech = nullptr,
            const SelectionWash* speech_read = nullptr,
            const SelectionWash* author = nullptr);
  // The style's selection colour.
  Rgba selection_color() const;
  void draw_selection(const std::vector<SelRect>& rects, float origin_x = 0.f);
  // Custom-colour selection (e.g. leap-search match highlight).
  void draw_selection(const std::vector<SelRect>& rects, float origin_x,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t a);
  void draw_caret(const CaretScreenPos& pos, float origin_x = 0.f);
  // Ascent / descent per FontRole for selection_rects: of the faces
  // `layout` was made with (its zoom), of the default set, of `fonts`.
  GlyphExtents glyph_extents(const LayoutResult& layout) const;
  GlyphExtents glyph_extents() const;
  static GlyphExtents glyph_extents(const FontSet& fonts);
  // Simple left-to-right UTF-8 run (status bars, overlays).
  void draw_text(Font& font, float x, float y_baseline, const std::string& text,
                 uint8_t r, uint8_t g, uint8_t b);
  void present();

  SDL_Renderer* sdl() { return sdl_; }

private:
  SDL_Renderer* sdl_;
  FontSet* fonts_;
  ImageCache* images_;
  const DocStyle* style_ = nullptr;
  bool show_failed_images_ = true;
};

}  // namespace xanatoo
