// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "xanatoo/attribution.hpp"
#include "xanatoo/app.hpp"
#include "xanatoo/fold.hpp"
#include "xanatoo/speech_cast.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace xanatoo::app {
namespace {

struct SpeechChar {
  std::string_view bytes;
  Caret first;
  Caret last;
};

bool whitespace(std::string_view c) {
  return c == " " || c == "\t" || c == "\r" || c == "\n" || c == "\u00a0";
}

bool sentence_end(std::string_view c) {
  return c == "." || c == "!" || c == "?" || c == "…" ||
         c == "。" || c == "！" || c == "？";
}

bool sentence_closer(std::string_view c) {
  return c == "\"" || c == "'" || c == ")" || c == "]" || c == "”" || c == "’";
}

// Keep the caret mapping across inline spans. Bound long utterances for
// engines with a maximum input size, preferring a whitespace break.
void append_sentences(SpeechReader& reader, const xanatoo::Node& node) {
  std::vector<SpeechChar> chars;
  // A byline record is read with its glue ("by Ann · 2026-10-27"); the glue
  // maps to the start of the field it precedes.
  const xanatoo::RecordGlue glue = xanatoo::record_glue(node);
  for (size_t span = 0; span < node.spans.size(); ++span) {
    const auto& s = node.spans[span];
    if (!glue.shown.empty()) {
      if (!glue.shown[span]) continue;
      const std::string_view g = glue.before[span];
      for (size_t i = 0; i < g.size();) {
        const size_t first = i++;
        while (i < g.size() && (static_cast<unsigned char>(g[i]) & 0xc0) == 0x80) ++i;
        chars.push_back({g.substr(first, i - first),
                         {node.id, span, 0}, {node.id, span, 0}});
      }
    }
    if (is_inline_object(s.kind)) {
      chars.push_back({" ", {node.id, span, 0}, {node.id, span, 1}});
      continue;
    }
    const std::string_view text = s.text;
    for (size_t i = 0, cp = 0; i < text.size(); ++cp) {
      const size_t first = i++;
      while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xc0) == 0x80)
        ++i;
      chars.push_back({text.substr(first, i - first),
                       {node.id, span, cp}, {node.id, span, cp + 1}});
    }
  }

  constexpr size_t max_chars = 600;
  for (size_t begin = 0; begin < chars.size();) {
    if (whitespace(chars[begin].bytes)) {
      ++begin;
      continue;
    }
    size_t end = begin;
    size_t space = begin;
    while (end < chars.size() && end - begin < max_chars) {
      const auto c = chars[end++].bytes;
      if (whitespace(c)) space = end - 1;
      if (c == "\n") break;
      if (!sentence_end(c)) continue;
      size_t tail = end;
      while (tail < chars.size() && tail - begin < max_chars &&
             (sentence_end(chars[tail].bytes) || sentence_closer(chars[tail].bytes)))
        ++tail;
      if (tail == chars.size() || whitespace(chars[tail].bytes) ||
          c == "。" || c == "！" || c == "？") {
        end = tail;
        break;
      }
    }
    if (end - begin == max_chars && space > begin) end = space;
    size_t last = end;
    while (last > begin && whitespace(chars[last - 1].bytes)) --last;
    SpeechSentence sentence;
    sentence.range = {chars[begin].first, chars[last - 1].last};
    for (size_t i = begin; i < last; ++i) sentence.text += chars[i].bytes;
    reader.sentences.push_back(std::move(sentence));
    begin = end;
  }
}

bool speech_node_visible(const App& app, const Document& doc,
                         const DocBuffer& buffer, const SpeechReader& speech,
                         NodeId node) {
  const auto& branches = app.panes[speech.view].layout.message_branches;
  if (fold_hiding(doc, node, &buffer.folds, &branches) != INVALID_NODE)
    return false;
  for (NodeId id = node, child = INVALID_NODE; id != INVALID_NODE;
       child = id, id = doc.get(id).parent) {
    const auto kind = doc.get(id).kind;
    if (kind == NodeKind::Footnote || (speech.reader && kind == NodeKind::Chrome))
      return false;
    if (child != INVALID_NODE && (kind == NodeKind::Section || kind == NodeKind::Article) &&
        app.folded_sections.contains(id) && doc.get(child).kind != NodeKind::Header &&
        doc.get(child).kind != NodeKind::Heading)
      return false;
    if (id == speech.cut) break;
  }
  return true;
}

size_t code_points(std::string_view text) {
  return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](char c) {
    return (static_cast<unsigned char>(c) & 0xc0) != 0x80;
  }));
}

xanatoo::SpeechCueSound reader_cue(const App& app, size_t index,
                                   const SpeechReader& reader) {
  const auto& settings = app.view_settings;
  if (!settings.speech_cues || index >= reader.sentences.size()) return {};
  auto sound = xanatoo::speech_cue_sound(reader.sentences[index].cue);
  sound.other_voice = sound.other_voice && settings.speech_heading_voice;
  return sound;
}

// The estimated starts of the sentences: a stable estimate lets users seek
// into text that has yet to be spoken.
void time_sentences(const App& app, SpeechReader& reader) {
  reader.duration = 0;
  for (size_t i = 0; i < reader.sentences.size(); ++i) {
    auto& sentence = reader.sentences[i];
    sentence.start = reader.duration;
    const auto sound = reader_cue(app, i, reader);
    reader.duration +=
        std::max(0.4, static_cast<double>(code_points(sentence.text)) / 15.0) * 100.0 /
            sound.rate +
        (sound.lead() + sound.tail()) * app.view_settings.speech_rate / 100.0;
  }
}

// The structure cues of the sentences, then their timing.
void cue_sentences(const App& app, const xanatoo::Document& doc, SpeechReader& reader) {
  std::vector<xanatoo::SpeechCue> cues;
  cues.reserve(reader.sentences.size());
  for (const auto& sentence : reader.sentences)
    cues.push_back(xanatoo::speech_cue_of(doc, sentence.range.anchor.node, reader.cut));
  xanatoo::mark_speech_cues(cues);
  for (size_t i = 0; i < cues.size(); ++i) reader.sentences[i].cue = cues[i];
  time_sentences(app, reader);
}

double clip_span(const SpeechReader& reader, size_t index) {
  const double end = index + 1 < reader.sentences.size()
                         ? reader.sentences[index + 1].start : reader.duration;
  return end - reader.sentences[index].start;
}

// Code points a span contributes to a sentence. Inline objects are one
// caret position even when their text is the object-replacement character.
size_t span_chars(const xanatoo::InlineSpan& span) {
  if (is_inline_object(span.kind)) return 1;
  size_t n = 0;
  for (size_t i = 0; i < span.text.size(); ++n) {
    ++i;
    while (i < span.text.size() &&
           (static_cast<unsigned char>(span.text[i]) & 0xc0) == 0x80)
      ++i;
  }
  return n;
}

size_t chars_between(const xanatoo::Node& node, const Caret& from, const Caret& to) {
  if (from.node != node.id || to.node != node.id || from.span_index > to.span_index)
    return 0;
  size_t n = 0;
  for (size_t si = from.span_index; si <= to.span_index && si < node.spans.size(); ++si) {
    const size_t start = si == from.span_index ? from.char_index : 0;
    const size_t end = si == to.span_index ? to.char_index : span_chars(node.spans[si]);
    if (end > start) n += end - start;
  }
  return n;
}

Caret caret_after(const xanatoo::Node& node, const Caret& from, const Caret& to,
                  size_t count) {
  for (size_t si = from.span_index; si <= to.span_index && si < node.spans.size(); ++si) {
    const size_t start = si == from.span_index ? from.char_index : 0;
    const size_t end = si == to.span_index ? to.char_index : span_chars(node.spans[si]);
    const size_t n = end > start ? end - start : 0;
    if (count <= n) return {node.id, si, start + count};
    count -= n;
  }
  return to;
}

void show_cursor(App& app) {
  auto& speech = app.speech;
  if (speech.detached || speech.view < 0 || speech.view >= kMaxViews ||
      speech.sentences.empty())
    return;
  Pane& pane = app.panes[speech.view];
  if (pane.buf != speech.buffer || pane_has_gallery(pane)) return;
  const Selection read = speech_spoken(app, speech.view);
  const Caret caret = read.empty() ? speech.sentences[speech.current].range.anchor
                                   : read.focus;
  scroll_caret_to_center(app, pane, caret, kSpeechFollowPlace);
}

// The sentences view `pi` reads, from `origin` on: `start` is the first
// sentence ending past it (the last one when `origin` is past the end).
SpeechReader read_view(App& app, int pi, const Caret& origin, size_t& start) {
  Pane& pane = app.panes[pi];
  const auto& buffer = buf(app, pane.buf);
  const auto& doc = doc_of(app, pane);
  SpeechReader next;
  next.buffer = pane.buf;
  next.view = pi;
  next.doc_gen = buffer.doc_gen;
  next.cut = pane_cut(app, pane);
  next.reader = pane_reader(app, pane);
  next.lang = doc.meta.lang;
  next.address = pane_address(app, pane);
  std::string_view title = doc.meta.title;
  xanatoo::trim_ascii(title);
  next.title = title.empty() ? buffer_tab_label(app, pane.buf) : std::string(title);
  if (next.title.starts_with("*")) next.title.erase(0, 1);
  std::vector<NodeId> nodes;
  collect_text_nodes(doc, next.cut == INVALID_NODE ? doc.root : next.cut, nodes);
  const auto& links = view_quote_links(app, pane);
  const auto& link_order = view_quote_order(app, pane);
  std::optional<size_t> found;
  bool at_origin = false;
  for (NodeId id : nodes) {
    const bool origin_node = id == origin.node;
    at_origin |= origin_node;
    if (!speech_node_visible(app, doc, buffer, next, id)) continue;
    const size_t first = next.sentences.size();
    append_sentences(next, doc.get(id));
    // Linked quotes read in the quoted author's voice, unknown quotes in
    // the quoting one's.
    for (size_t i = first; i < next.sentences.size(); ++i) {
      const auto by = xanatoo::speaker_attribution(
          doc, id, xanatoo::attribution_at(doc, link_order, next.sentences[i].range.anchor, links));
      next.sentences[i].speaker = by.known()
          ? xanatoo::speaker_index(next.speakers, xanatoo::agent_key(by.authors[0])) : -1;
    }
    if (!at_origin || found) continue;
    for (size_t i = first; i < next.sentences.size(); ++i) {
      const auto& end = next.sentences[i].range.focus;
      if (!origin_node || std::tie(end.span_index, end.char_index) >
                              std::tie(origin.span_index, origin.char_index)) {
        found = i;
        break;
      }
    }
  }
  cue_sentences(app, doc, next);
  start = next.sentences.empty()
      ? 0 : found.value_or(at_origin ? next.sentences.size() - 1 : 0);
  return next;
}

// The page changed or went away: read on from the sentences' own text.
void detach_speech(App& app) {
  auto& s = app.speech;
  if (s.detached) return;
  s.detached = true;
  s.away = false;
  flash_status(app, "Reading on without the page; Follow shows it again");
}

std::vector<std::string> sentence_texts(const SpeechReader& reader) {
  std::vector<std::string> out;
  out.reserve(reader.sentences.size());
  for (const auto& sentence : reader.sentences) out.push_back(sentence.text);
  return out;
}

// Read view `pi` (showing the page again) on from where the detached reading
// is. False when its sentences are no longer on the page.
bool attach_speech(App& app, int pi) {
  auto& old = app.speech;
  size_t unused = 0;
  SpeechReader next = read_view(app, pi, app.panes[pi].sel.focus, unused);
  const auto at = xanatoo::resume_speech(sentence_texts(old), old.current,
                                         sentence_texts(next));
  if (!at) return false;
  next.current = at->index;
  next.playing = old.playing;
  next.finished = old.finished && at->same;
  next.fraction = at->same ? old.fraction : 0;
  // A clip synthesized ahead still fits when the next sentence is the same.
  if (old.prefetched && at->same && old.prefetched_index == old.current + 1 &&
      next.current + 1 < next.sentences.size() &&
      next.sentences[next.current + 1].text == old.sentences[old.prefetched_index].text) {
    next.prefetched = std::move(old.prefetched);
    next.prefetched_index = next.current + 1;
  } else {
    cancel_speech_load(old.prefetched);
  }
  app.speech = std::move(next);
  // The same sentence plays on; another one starts over.
  if (!at->same) {
    if (app.speech.playing) load_speech_clip(app);
    else clear_audio_clip(app);
  }
  return true;
}

// The page of `address` (its base: a reopened tab may show the whole page
// where the reading had a passage).
std::string page_of(const std::string& address) {
  return xanatoo::parse_locator(address).base;
}

bool buffer_shows(const DocBuffer* b, const std::string& page) {
  return b && !b->placeholder && !b->blank_tab && page_address(b->path) == page;
}

// A live view showing the page read (the reading's own view first).
int view_showing(App& app, const std::string& address) {
  const std::string page = page_of(address);
  auto views = live_views(app);
  std::stable_partition(views.begin(), views.end(),
                        [&](int pi) { return pi == app.speech.view; });
  for (int pi : views)
    if (buffer_shows(find_buf(app, app.panes[pi].buf), page)) return pi;
  return -1;
}

// Follow on a detached reading: find its text on the page again, in a view
// or tab that shows the page, else open the page in a new tab and attach
// once it has loaded (update_speech).
void reattach_speech(App& app) {
  auto& s = app.speech;
  const std::string address = s.address;
  if (address.empty()) {
    flash_status(app, "This reading has no page to show");
    return;
  }
  int pi = view_showing(app, address);
  if (pi < 0) {
    // A tab with the page: show it in the reading's view (else the focused
    // one). None: open the page again in a new tab there.
    pi = view_live(app, s.view) ? s.view : app.focus;
    const std::string page = page_of(address);
    const auto tab = std::find_if(app.tab_order.begin(), app.tab_order.end(),
        [&](BufferId id) { return buffer_shows(find_buf(app, id), page); });
    if (tab == app.tab_order.end()) {
      const BufferId id = open_link_in_tab(app, pi, address, /*inherit_history=*/false);
      if (id == kNoBuffer) return;
      select_view_tab(app, pi, id);
      s.reopening = true;
      flash_status(app, "Opening " + address);
      return;
    }
    select_view_tab(app, pi, *tab);
  }
  if (!attach_speech(app, pi)) {
    flash_status(app, "The spoken text is no longer on the page");
    return;
  }
  show_cursor(app);
}

}  // namespace

void place_speech_cursor(App& app, std::optional<Caret> at, bool play) {
  Pane& pane = focused_pane(app);
  if (!find_buf(app, pane.buf)) return;
  size_t start = 0;
  SpeechReader next = read_view(app, app.focus, at.value_or(pane.sel.focus), start);
  if (next.sentences.empty()) {
    flash_status(app, "No text to read in this view");
    return;
  }
  next.current = start;

  const bool keep_playing = play || app.speech.playing;
  audio_stop(app);
  app.speech = std::move(next);
  app.speech.playing = keep_playing;
  app.speech_panel_open = true;
  focus_panel(app, WindowRole::Speech);
  show_cursor(app);
  preload_speech_cast(app);
  if (keep_playing) load_speech_clip(app);
}

xanatoo::SpeechCueSound sentence_cue(const App& app, size_t index) {
  return reader_cue(app, index, app.speech);
}

void retime_speech(App& app) {
  time_sentences(app, app.speech);
}

double speech_clip_fraction(const App& app, double seconds) {
  const double duration = app.audio.duration;
  if (duration <= 0) return 0;
  const auto sound = sentence_cue(app, app.speech.current);
  const double body = duration - sound.lead() - sound.tail();
  if (body <= 0) return std::clamp(seconds / duration, 0.0, 1.0);
  return std::clamp((seconds - sound.lead()) / body, 0.0, 1.0);
}

double speech_clip_time(const App& app, double fraction) {
  const double duration = app.audio.duration;
  const auto sound = sentence_cue(app, app.speech.current);
  const double body = duration - sound.lead() - sound.tail();
  if (body <= 0) return fraction * duration;
  // A seek to the start of a sentence keeps its lead-in.
  return fraction <= 0 ? 0 : sound.lead() + fraction * body;
}

double speech_duration(const App& app) {
  return app.speech.duration * 100.0 / app.view_settings.speech_rate;
}

double speech_sentence_fraction(const App& app) {
  const auto& s = app.speech;
  if (s.sentences.empty()) return 0;
  if (s.finished) return 1;
  // A loaded clip's clock is the position inside this sentence. While the
  // clip is still being synthesized, the seek fraction is the estimate.
  if (app.audio.duration > 0 && app.audio.state != AudioState::Idle &&
      app.audio.state != AudioState::Loading && app.audio.state != AudioState::Failed)
    return speech_clip_fraction(app, audio_position(app));
  return std::clamp(s.fraction, 0.0, 1.0);
}

double speech_position(const App& app) {
  const auto& s = app.speech;
  if (s.sentences.empty()) return 0;
  if (s.finished) return speech_duration(app);
  const double position = s.sentences[s.current].start +
      clip_span(s, s.current) * speech_sentence_fraction(app);
  return position * 100.0 / app.view_settings.speech_rate;
}

xanatoo::Rgba speech_read_color(xanatoo::Rgba base) {
  // Same family as the sentence highlight, deeper so the spoken prefix
  // reads as the filled part of a progress mark.
  xanatoo::Rgba c;
  c.r = static_cast<uint8_t>(std::min(255, static_cast<int>(base.r) * 72 / 100));
  c.g = static_cast<uint8_t>(static_cast<int>(base.g) * 48 / 100);
  c.b = static_cast<uint8_t>(static_cast<int>(base.b) * 32 / 100);
  c.a = static_cast<uint8_t>(std::min(230, static_cast<int>(base.a) + 40));
  return c;
}

void speech_seek(App& app, double seconds) {
  auto& s = app.speech;
  if (s.sentences.empty()) return;
  seconds = std::clamp(seconds * app.view_settings.speech_rate / 100.0, 0.0, s.duration);
  const auto next = std::upper_bound(s.sentences.begin(), s.sentences.end(), seconds,
      [](double pos, const auto& sentence) { return pos < sentence.start; });
  const size_t index = static_cast<size_t>(next - s.sentences.begin() - 1);
  s.fraction = std::min(0.999, (seconds - s.sentences[index].start) / clip_span(s, index));
  s.finished = false;
  if (index != s.current) {
    s.current = index;
    if (s.playing) load_speech_clip(app);
    else clear_audio_clip(app);
  } else if (app.audio.duration > 0 && app.audio.play) {
    audio_seek(app, speech_clip_time(app, s.fraction));
  }
  show_cursor(app);
}

void speech_toggle(App& app) {
  auto& s = app.speech;
  if (s.sentences.empty()) {
    place_speech_cursor(app, std::nullopt, false);
    if (s.sentences.empty()) return;
  }
  if (s.finished) speech_seek(app, 0);
  s.playing = !s.playing;
  if (s.playing && (app.audio.state == AudioState::Idle ||
                    app.audio.state == AudioState::Failed)) load_speech_clip(app);
  else if (app.audio.play) audio_pause(app, !s.playing);
}

bool speech_following(const App& app) {
  return app.view_settings.speech_follow && !app.speech.sentences.empty() &&
         !app.speech.detached;
}

bool speech_drives_view(const App& app, int pi) {
  const auto& s = app.speech;
  if (!s.playing || pi < 0 || pi >= kMaxViews || s.view != pi) return false;
  if (!speech_following(app)) return false;
  const Pane& pane = app.panes[pi];
  // The gallery hides the text. Scrolling it must not turn Follow off.
  return pane.buf == s.buffer && !pane_has_gallery(pane);
}

// Distance from the initial grab in units of one deliberate vertical pull.
float speech_scroll_pull(const App& app) {
  return std::abs(app.mouse_y - app.scroll_drag_start_y) /
         (32.f * app.ui_scale);
}

void toggle_speech_follow(App& app) {
  auto& settings = app.view_settings;
  auto& speech = app.speech;
  if (speech.reopening) {  // stop waiting for the page
    speech.reopening = false;
    return;
  }
  if (!speech.sentences.empty() && speech.detached) {
    // Off while the reading is away from its page: on brings it back.
    if (!settings.speech_follow) {
      settings.speech_follow = true;
      xanatoo::save_view_settings(settings);
    }
    reattach_speech(app);
    return;
  }
  settings.speech_follow = !settings.speech_follow;
  xanatoo::save_view_settings(settings);
  if (settings.speech_follow && speech.view >= 0 && view_live(app, speech.view) &&
      !speech_highlight(app, speech.view).empty())
    show_cursor(app);
}

void update_speech(App& app, bool visible) {
  auto& s = app.speech;
  if (s.sentences.empty()) return;
  bool shown = false;
  if (!s.detached) {
    // A reload, an edit or a closed tab / view leaves the reading without its
    // page: it reads on from its own text (detach_speech).
    const auto* buffer = find_buf(app, s.buffer);
    const auto views = live_views(app);
    if (!buffer || buffer->doc_gen != s.doc_gen ||
        std::find(views.begin(), views.end(), s.view) == views.end()) {
      detach_speech(app);
    } else {
      // Another tab, or this page's gallery, hides the text: keep reading
      // in the background, without highlight or Follow. Coming back takes
      // the passage and reader mode then on screen; changing them while the
      // text shows ends the reading.
      Pane& pane = app.panes[s.view];
      shown = pane.buf == s.buffer && !pane_has_gallery(pane);
      if (!shown) {
        s.away = true;
      } else if (s.away) {
        s.away = false;
        s.cut = pane_cut(app, pane);
        s.reader = pane_reader(app, pane);
      } else if (pane_cut(app, pane) != s.cut || pane_reader(app, pane) != s.reader) {
        audio_stop(app);
        return;
      }
      if (shown && !speech_node_visible(app, doc_of(app, pane), *buffer, s,
                                        s.sentences[s.current].range.anchor.node)) {
        audio_stop(app);
        return;
      }
    }
  }
  // Follow reopened the page: attach once it has loaded and shows.
  if (s.detached && s.reopening) {
    if (const int pi = view_showing(app, s.address); pi >= 0) {
      if (attach_speech(app, pi)) {
        show_cursor(app);
        shown = app.panes[s.view].buf == s.buffer &&
                !pane_has_gallery(app.panes[s.view]);
      } else {
        s.reopening = false;
        flash_status(app, "The spoken text is no longer on the page");
      }
    }
  }
  // The voice list arrived: synthesize the clip that waited for it.
  if (s.awaiting_cast && app.audio.state == AudioState::Loading && !app.audio.load &&
      !speech_cast_pending(app, s.current))
    load_speech_clip(app);
  if (app.audio.state == AudioState::Failed) s.playing = false;
  if (app.audio.state == AudioState::Playing) prefetch_speech_clip(app);
  if (app.audio.state == AudioState::Ended && s.playing) {
    note_speech_heard(app, s.current);
    if (s.current + 1 == s.sentences.size()) {
      s.finished = true;
      s.playing = false;
    } else {
      ++s.current;
      s.fraction = 0;
      load_speech_clip(app);
    }
  }
  // Follow keeps the spoken line in the upper third while playback runs,
  // including within a sentence as the clip advances. Paused, the view stays
  // where the user scrolls it; seeking and turning Follow on still place it
  // once.
  if (visible && shown && s.playing && speech_following(app)) show_cursor(app);
}

bool right_click_speech_panel(App& app, int mx, int my) {
  if (!app.speech_panel_open) return false;
  app.ui.open_speech_menu(static_cast<float>(mx), static_cast<float>(my));
  return true;
}

void speech_action(App& app, const std::string& action) {
  if (action == "text") {
    app.view_settings.speech_text = !app.view_settings.speech_text;
    xanatoo::save_view_settings(app.view_settings);
    return;
  }
  auto& s = app.speech;
  if (s.sentences.empty()) return;
  if (action == "show") {
    if (s.detached) {
      if (!s.reopening) toggle_speech_follow(app);
    } else if (view_live(app, s.view)) {
      if (app.panes[s.view].buf != s.buffer) select_view_tab(app, s.view, s.buffer);
      s.away = false;
      show_cursor(app);
    }
  } else if (action == "copy-url" || action == "copy-title") {
    const std::string& text = action == "copy-url" ? s.address : s.title;
    if (text.empty()) return;
    SDL_SetClipboardText(text.c_str());
    flash_status(app, "Copied " + text);
  }
}

xanatoo::Selection speech_highlight(App& app, int view) {
  const auto& s = app.speech;
  if (s.detached || s.away || s.view != view || s.sentences.empty() ||
      app.panes[view].buf != s.buffer || s.finished ||
      pane_has_gallery(app.panes[view]))
    return {};
  const auto* buffer = find_buf(app, s.buffer);
  if (!buffer || buffer->doc_gen != s.doc_gen) return {};
  return s.sentences[s.current].range;
}

xanatoo::Selection speech_spoken(App& app, int view) {
  const Selection sentence = speech_highlight(app, view);
  if (sentence.empty() || sentence.anchor.node != sentence.focus.node) return {};
  const double fraction = speech_sentence_fraction(app);
  if (fraction <= 0) return {};
  const auto& node = doc_of(app, app.panes[view]).get(sentence.anchor.node);
  if (node.id != sentence.anchor.node) return {};
  const size_t total = chars_between(node, sentence.anchor, sentence.focus);
  if (total == 0) return {};
  // Linear in characters: the engine has no character-to-audio map. Close
  // enough for a progress mark, and it matches the estimated timeline.
  size_t n = fraction >= 1 ? total
                           : static_cast<size_t>(fraction * static_cast<double>(total));
  if (n == 0) return {};
  if (n > total) n = total;
  Selection read;
  read.anchor = sentence.anchor;
  read.focus = caret_after(node, sentence.anchor, sentence.focus, n);
  return read.empty() ? Selection{} : read;
}

}  // namespace xanatoo::app
