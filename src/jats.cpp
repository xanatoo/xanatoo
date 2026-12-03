// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "xanatoo/jats.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

#include "xanatoo/html_min.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/util.hpp"

namespace xanatoo {

namespace {

// --- XML scanning -----------------------------------------------------------

std::string esc(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out.push_back(c);
    }
  }
  return out;
}

struct Tag {
  std::string name;        // as written, prefix kept ("mml:math")
  std::string_view attrs;  // raw attribute text
  size_t lt = 0;
  size_t after = 0;  // just past '>'
  bool end = false;  // </name>
  bool self_close = false;
};

size_t tag_close(std::string_view s, size_t lt) {
  char quote = 0;
  for (size_t i = lt + 1; i < s.size(); ++i) {
    const char c = s[i];
    if (quote) {
      if (c == quote) quote = 0;
    } else if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == '>') {
      return i;
    }
  }
  return std::string_view::npos;
}

// Past a comment, CDATA section, DOCTYPE (with its [ … ] subset) or
// processing instruction starting at `lt`; `lt` itself when it starts a tag.
size_t skip_markup(std::string_view s, size_t lt) {
  const std::string_view r = s.substr(lt);
  auto past = [&](std::string_view close, size_t from) {
    const size_t e = s.find(close, from);
    return e == std::string_view::npos ? s.size() : e + close.size();
  };
  if (starts_with(r, "<!--")) return past("-->", lt + 4);
  if (starts_with(r, "<![CDATA[")) return past("]]>", lt + 9);
  if (starts_with(r, "<?")) return past("?>", lt + 2);
  if (starts_with(r, "<!")) {
    int depth = 0;
    for (size_t k = lt + 2; k < s.size(); ++k) {
      if (s[k] == '[') ++depth;
      else if (s[k] == ']') --depth;
      else if (s[k] == '>' && depth <= 0) return k + 1;
    }
    return s.size();
  }
  return lt;
}

// The next tag at or after `i`, comments and the like skipped.
bool next_tag(std::string_view s, size_t i, Tag& t) {
  while ((i = s.find('<', i)) != std::string_view::npos) {
    const size_t past = skip_markup(s, i);
    if (past != i) {
      i = past;
      continue;
    }
    const size_t gt = tag_close(s, i);
    if (gt == std::string_view::npos) return false;
    std::string_view in = s.substr(i + 1, gt - i - 1);
    t.lt = i;
    t.after = gt + 1;
    t.end = !in.empty() && in.front() == '/';
    if (t.end) in.remove_prefix(1);
    t.self_close = !t.end && !in.empty() && in.back() == '/';
    if (t.self_close) in.remove_suffix(1);
    size_t n = 0;
    while (n < in.size() && !std::isspace(static_cast<unsigned char>(in[n])))
      ++n;
    t.name = std::string(in.substr(0, n));
    t.attrs = in.substr(n);
    return true;
  }
  return false;
}

// The element whose start tag is `t`: its content and the index just past
// its end tag (nesting of the same name counted).
struct Span {
  std::string_view inner;
  size_t end = 0;
};

Span element(std::string_view s, const Tag& t) {
  if (t.self_close) return {{}, t.after};
  int depth = 1;
  Tag u;
  size_t i = t.after;
  while (next_tag(s, i, u)) {
    i = u.after;
    if (u.name != t.name || u.self_close) continue;
    depth += u.end ? -1 : 1;
    if (depth == 0) return {s.substr(t.after, u.lt - t.after), u.after};
  }
  return {s.substr(t.after), s.size()};
}

struct El {
  bool found = false;
  std::string_view attrs;
  std::string_view inner;
  std::string_view whole;  // start tag through end tag
};

// First element `name` at any depth of `s`.
El find_el(std::string_view s, std::string_view name) {
  Tag t;
  size_t i = 0;
  while (next_tag(s, i, t)) {
    if (!t.end && t.name == name) {
      const Span sp = element(s, t);
      return {true, t.attrs, sp.inner, s.substr(t.lt, sp.end - t.lt)};
    }
    i = t.after;
  }
  return {};
}

// Every element `name` of `s` (not looking inside a match).
std::vector<El> find_all(std::string_view s, std::string_view name) {
  std::vector<El> out;
  Tag t;
  size_t i = 0;
  while (next_tag(s, i, t)) {
    if (!t.end && t.name == name) {
      const Span sp = element(s, t);
      out.push_back({true, t.attrs, sp.inner, s.substr(t.lt, sp.end - t.lt)});
      i = sp.end;
    } else {
      i = t.after;
    }
  }
  return out;
}

// The children of `s` (its top-level elements).
std::vector<El> children(std::string_view s) {
  std::vector<El> out;
  Tag t;
  size_t i = 0;
  while (next_tag(s, i, t)) {
    if (t.end) {
      i = t.after;
      continue;
    }
    const Span sp = element(s, t);
    El e{true, t.attrs, sp.inner, s.substr(t.lt, sp.end - t.lt)};
    out.push_back(e);
    i = sp.end;
  }
  return out;
}

std::string el_name(const El& e) {
  Tag t;
  return next_tag(e.whole, 0, t) ? t.name : std::string();
}

// Text content: tags dropped, CDATA kept, entities decoded, white space
// collapsed and trimmed.
std::string plain(std::string_view s) {
  std::string raw;
  size_t i = 0;
  while (i < s.size()) {
    if (s[i] != '<') {
      size_t lt = s.find('<', i);
      if (lt == std::string_view::npos) lt = s.size();
      raw += html_decode_entities(s.substr(i, lt - i));
      i = lt;
      continue;
    }
    if (starts_with(s.substr(i), "<![CDATA[")) {
      const size_t e = s.find("]]>", i + 9);
      raw.append(s.substr(i + 9, (e == std::string_view::npos ? s.size() : e) - i - 9));
      i = e == std::string_view::npos ? s.size() : e + 3;
      continue;
    }
    const size_t past = skip_markup(s, i);
    if (past != i) {
      i = past;
      continue;
    }
    const size_t gt = tag_close(s, i);
    if (gt == std::string_view::npos) break;
    raw.push_back(' ');  // a tag may separate words (<surname>A</surname><given-names>…)
    // … but not inside a word: <sub>, <sup>, <italic> and friends do not.
    std::string_view n = s.substr(i + 1, gt - i - 1);
    if (n.starts_with('/')) n.remove_prefix(1);
    n = n.substr(0, n.find_first_of(" \t\r\n/"));
    if (n == "sub" || n == "sup" || n == "italic" || n == "bold" ||
        n == "sc" || n == "underline" || n == "monospace" || n == "xref" ||
        n == "named-content" || n == "styled-content")
      raw.pop_back();
    i = gt + 1;
  }
  std::string out;
  bool space = false;
  for (char c : raw) {
    if (std::isspace(static_cast<unsigned char>(c))) {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

std::string attr(std::string_view attrs, std::string_view name) {
  return html_attr(attrs, name);
}

std::string id_attr(std::string_view attrs) {
  const std::string id = attr(attrs, "id");
  return id.empty() ? std::string() : " id=\"" + esc(id) + "\"";
}

// The TeX of a <tex-math>: a whole LaTeX document cut to its body, display
// delimiters dropped.
std::string tex_of(std::string_view inner) {
  std::string tex = plain(inner);
  if (size_t b = tex.find("\\begin{document}"); b != std::string::npos) {
    tex.erase(0, b + 16);
    if (size_t e = tex.find("\\end{document}"); e != std::string::npos)
      tex.resize(e);
  }
  std::string_view t = tex;
  trim_ascii(t);
  for (auto [open, close] : {std::pair<std::string_view, std::string_view>{"$$", "$$"},
                             {"\\[", "\\]"}, {"\\(", "\\)"}, {"$", "$"}}) {
    if (t.size() >= open.size() + close.size() && starts_with(t, open) &&
        ends_with(t, close)) {
      t = t.substr(open.size(), t.size() - open.size() - close.size());
      trim_ascii(t);
      break;
    }
  }
  return std::string(t);
}

// An identifier as a link: DOIs, PubMed and PMC IDs; URLs as they are.
std::string id_url(std::string_view type, std::string_view id) {
  if (starts_with_ci(id, "http://") || starts_with_ci(id, "https://") ||
      starts_with_ci(id, "ftp://") || starts_with_ci(id, "mailto:"))
    return std::string(id);
  if (type == "doi") return "https://doi.org/" + std::string(id);
  if (type == "pmid") return "https://pubmed.ncbi.nlm.nih.gov/" + std::string(id) + "/";
  if (type == "pmcid" || type == "pmc") {
    std::string n(id);
    if (!starts_with_ci(n, "PMC")) n = "PMC" + n;
    return "https://pmc.ncbi.nlm.nih.gov/articles/" + n + "/";
  }
  if (type == "uri" || type == "url" || type.empty()) return std::string(id);
  return {};
}

std::string id_text(std::string_view type, std::string_view id) {
  if (type == "doi") return "doi:" + std::string(id);
  if (type == "pmid") return "PMID " + std::string(id);
  if (type == "pmcid" || type == "pmc")
    return starts_with_ci(id, "PMC") ? std::string(id) : "PMC" + std::string(id);
  return std::string(id);
}

// Short name of an identifier's link, for when its text shows the ID.
std::string id_label(std::string_view type, std::string_view id) {
  if (type == "doi") return "DOI";
  if (type == "pmid") return "PubMed";
  if (type == "pmcid" || type == "pmc") return "PMC";
  return std::string(id);
}

std::string link(std::string_view url, std::string_view text) {
  return "<a href=\"" + esc(url) + "\">" + esc(text) + "</a>";
}

bool is_section(std::string_view n) {
  return n == "sec" || n == "app" || n == "ack" || n == "glossary" ||
         n == "notes" || n == "bio" || n == "fn-group" || n == "ref-list" ||
         n == "boxed-text" || n == "abstract" || n == "trans-abstract";
}

bool is_figure(std::string_view n) {
  return n == "fig" || n == "table-wrap" || n == "chem-struct-wrap";
}

// Heading for a section without a <title> of its own.
std::string_view default_heading(std::string_view n) {
  if (n == "ack") return "Acknowledgments";
  if (n == "ref-list") return "References";
  if (n == "fn-group") return "Notes";
  if (n == "glossary") return "Glossary";
  if (n == "app") return "Appendix";
  if (n == "abstract") return "Abstract";
  return {};
}

// Whether the first child of `inner` (past a <label>) is its <title>.
bool has_title(std::string_view inner) {
  for (const El& c : children(inner)) {
    const std::string n = el_name(c);
    if (n == "label" || n == "sec-meta" || n == "object-id") continue;
    return n == "title";
  }
  return false;
}

std::string mathml(std::string_view whole, bool display) {
  std::string m;
  m.reserve(whole.size());
  for (size_t i = 0; i < whole.size();) {
    if (starts_with(whole.substr(i), "<mml:")) {
      m += "<";
      i += 5;
    } else if (starts_with(whole.substr(i), "</mml:")) {
      m += "</";
      i += 6;
    } else {
      m.push_back(whole[i++]);
    }
  }
  if (display && starts_with(m, "<math") && m.find("display=") > m.find('>'))
    m.insert(5, " display=\"block\"");
  return m;
}

// Elements left out with all their content: metadata, peer review, the
// search-engine links Europe PMC adds to every reference.
bool skipped(std::string_view n, std::string_view attrs) {
  static constexpr std::string_view kSkip[] = {
      "object-id", "alt-text", "long-desc", "permissions", "related-article",
      "counts", "funding-group", "custom-meta-group", "sec-meta",
      "processing-meta", "kwd-group", "history", "self-uri", "sub-article",
      "response", "front-stub", "article-meta", "journal-meta", "trans-abstract",
      "author-notes", "contrib-group", "aff", "pub-date", "issn", "isbn"};
  if (std::find(std::begin(kSkip), std::end(kSkip), n) != std::end(kSkip))
    return true;
  return n == "ext-link" && attr(attrs, "ext-link-type") == "google-scholar";
}

// --- conversion -------------------------------------------------------------

class Conv {
 public:
  std::string out;
  int depth = 0;           // section nesting: <sec> at depth 1 → <h2>
  bool inline_p = false;   // in a caption: <p> becomes running text

  void run(std::string_view s) {
    const size_t base = stack_.size();
    size_t i = 0;
    Tag t;
    while (i < s.size()) {
      const size_t lt = s.find('<', i);
      out.append(s.substr(i, (lt == std::string_view::npos ? s.size() : lt) - i));
      if (lt == std::string_view::npos) break;
      if (starts_with(s.substr(lt), "<![CDATA[")) {
        const size_t e = s.find("]]>", lt + 9);
        out += esc(s.substr(lt + 9, (e == std::string_view::npos ? s.size() : e) - lt - 9));
        i = e == std::string_view::npos ? s.size() : e + 3;
        continue;
      }
      if (const size_t past = skip_markup(s, lt); past != lt) {
        i = past;
        continue;
      }
      if (!next_tag(s, lt, t) || t.lt != lt) break;
      if (t.end) {
        close(t.name, base);
        i = t.after;
      } else {
        i = start(s, t);
      }
    }
    while (stack_.size() > base) pop();
  }

 private:
  struct Open {
    std::string name;
    std::string close;
    bool section = false;
  };
  std::vector<Open> stack_;
  std::string pending_label_;  // a <sec>'s <label>, for its <title>
  std::string ref_text_;       // text of the current <ref>

  void pop() {
    out += stack_.back().close;
    if (stack_.back().section) --depth;
    stack_.pop_back();
  }

  void close(std::string_view name, size_t base) {
    for (size_t k = stack_.size(); k-- > base;) {
      if (stack_[k].name != name) continue;
      while (stack_.size() > k) pop();
      return;
    }
  }

  std::string_view parent() const {
    return stack_.empty() ? std::string_view() : std::string_view(stack_.back().name);
  }

  void push(const Tag& t, std::string open, std::string close,
            bool section = false) {
    out += open;
    if (t.self_close) {
      out += close;
      return;
    }
    stack_.push_back({t.name, std::move(close), section});
    if (section) ++depth;
  }

  std::string inline_html(std::string_view s) {
    Conv c;
    c.inline_p = true;
    c.run(s);
    return c.out;
  }

  // The start tag `t` of `s`: emits it and returns where to go on (past
  // the element when it was handled whole).
  size_t start(std::string_view s, const Tag& t) {
    const std::string& n = t.name;
    const Span el = element(s, t);
    const size_t inside = t.after;
    if (skipped(n, t.attrs)) return el.end;
    if (n == "body" || n == "back" || n == "floats-group") return inside;

    if (is_section(n)) {
      // A <ref-list> inside a "References" <sec> needs no heading of its own.
      const bool nested = std::any_of(stack_.begin(), stack_.end(),
                                      [](const Open& o) { return o.section; });
      push(t, "<section" + id_attr(t.attrs) + ">", "</section>", true);
      if (const std::string_view h = default_heading(n);
          !h.empty() && !nested && !has_title(el.inner)) {
        const std::string hn = std::to_string(std::min(6, depth + 1));
        out += "<h" + hn + ">" + std::string(h) + "</h" + hn + ">";
      }
      return inside;
    }
    if (n == "title") {
      const std::string_view p = parent();
      if (is_section(p)) {
        const std::string hn = std::to_string(std::min(6, depth + 1));
        std::string open = "<h" + hn + ">";
        if (!pending_label_.empty()) open += esc(pending_label_) + " ";
        pending_label_.clear();
        push(t, open, "</h" + hn + ">");
      } else {
        push(t, "<b>", "</b> ");
      }
      return inside;
    }
    if (n == "label") {
      const std::string text = plain(el.inner);
      const std::string_view p = parent();
      if (is_section(p)) pending_label_ = text;
      else if (is_figure(p)) {}  // in the caption already
      else if (p == "ref") out += esc(text) + " ";
      else if (p == "disp-formula") {}
      else if (!text.empty()) out += "<b>" + esc(text) + "</b> ";
      return el.end;
    }
    if (n == "caption") {
      if (is_figure(parent())) return el.end;  // in the caption already
      out += "<p>" + inline_html(el.inner) + "</p>";
      return el.end;
    }
    if (is_figure(n)) return figure(t, el);
    if (n == "fig-group" || n == "table-wrap-group") {
      push(t, "<div" + id_attr(t.attrs) + ">", "</div>");
      return inside;
    }
    if (n == "supplementary-material" || n == "media") {
      supplement(t, el);
      return el.end;
    }
    if (n == "graphic" || n == "inline-graphic") {
      const std::string href = attr(t.attrs, "xlink:href");
      if (href.empty() || attr(t.attrs, "content-type") == "thumb") return el.end;
      std::string img = "<img src=\"" + esc(href) + "\"";
      if (El a = find_el(el.inner, "alt-text"); a.found)
        img += " alt=\"" + esc(plain(a.inner)) + "\"";
      out += img + ">";
      return el.end;
    }
    if (n == "alternatives") {
      alternatives(el.inner);
      return el.end;
    }
    if (n == "disp-formula" || n == "inline-formula") {
      formula(t, el, n == "disp-formula");
      return el.end;
    }
    if (n == "tex-math") {
      out += "<script type=\"math/tex" +
             std::string(parent() == "disp-formula" ? "; mode=display" : "") +
             "\">" + esc(tex_of(el.inner)) + "</script>";
      return el.end;
    }
    if (n == "mml:math" || n == "math") {
      out += mathml(s.substr(t.lt, el.end - t.lt), parent() == "disp-formula");
      return el.end;
    }
    if (n == "element-citation" || n == "nlm-citation") {
      out += citation(el.inner);
      return el.end;
    }
    if (n == "xref") {
      std::string rid = attr(t.attrs, "rid");
      rid = rid.substr(0, rid.find(' '));
      if (rid.empty() || el.inner.empty()) return inside;
      push(t, "<a href=\"#" + esc(rid) + "\">", "</a>");
      return inside;
    }
    if (n == "ext-link" || n == "uri" || n == "pub-id" || n == "email") {
      const std::string type = n == "pub-id" ? attr(t.attrs, "pub-id-type")
                               : n == "ext-link" ? attr(t.attrs, "ext-link-type")
                                                 : std::string();
      std::string id = attr(t.attrs, "xlink:href");
      const std::string text = plain(el.inner);
      if (id.empty()) id = text;
      std::string url = n == "email" ? "mailto:" + id : id_url(type, id);
      if (url.empty()) url = id_url("", id);
      if (url.empty() || id.empty()) return inside;
      if (text.empty()) {
        // Europe PMC appends the IDs a reference's text already spells out.
        const bool spelled = !ref_text_.empty() && ref_text_.find(id) != std::string::npos;
        out += " " + link(url, spelled ? id_label(type, id) : id_text(type, id));
        return el.end;
      }
      push(t, "<a href=\"" + esc(url) + "\">", "</a>");
      return inside;
    }
    if (n == "p") {
      if (inline_p) push(t, "<span>", "</span> ");
      else push(t, "<p" + id_attr(t.attrs) + ">", "</p>");
      return inside;
    }
    if (n == "list") {
      static constexpr std::string_view kOrdered[] = {
          "order", "alpha-lower", "alpha-upper", "roman-lower", "roman-upper"};
      const std::string type = attr(t.attrs, "list-type");
      const bool ol =
          std::find(std::begin(kOrdered), std::end(kOrdered), type) != std::end(kOrdered);
      push(t, ol ? "<ol>" : "<ul>", ol ? "</ol>" : "</ul>");
      return inside;
    }
    if (n == "ref") {
      ref_text_ = plain(el.inner);
      push(t, "<p" + id_attr(t.attrs) + ">", "</p>");
      return inside;
    }
    if (n == "fn") {
      push(t, "<div" + id_attr(t.attrs) + ">", "</div>");
      return inside;
    }
    if (n == "table" || n == "thead" || n == "tbody" || n == "tfoot" ||
        n == "tr" || n == "th" || n == "td" || n == "col" || n == "colgroup") {
      std::string open = "<" + n;
      for (const char* a : {"colspan", "rowspan", "align"})
        if (const std::string v = attr(t.attrs, a); !v.empty())
          open += " " + std::string(a) + "=\"" + esc(v) + "\"";
      push(t, open + ">", n == "col" ? "" : "</" + n + ">");
      return inside;
    }
    if (n == "break") {
      out += "<br>";
      return el.end;
    }
    if (n == "verse-line") {
      push(t, "<span>", "</span><br>");
      return inside;
    }
    if (n == "attrib") {
      push(t, "<p>— ", "</p>");
      return inside;
    }
    if (n == "etal") {
      out += " et al.";
      return el.end;
    }
    struct Rename {
      std::string_view from, to;
    };
    static constexpr Rename kRename[] = {
        {"italic", "i"},          {"bold", "b"},       {"underline", "u"},
        {"monospace", "code"},    {"strike", "s"},     {"sub", "sub"},
        {"sup", "sup"},           {"list-item", "li"}, {"def-list", "dl"},
        {"term", "dt"},           {"def", "dd"},       {"disp-quote", "blockquote"},
        {"preformat", "pre"},     {"code", "pre"},     {"verse-group", "blockquote"},
        {"table-wrap-foot", "div"}, {"source", "i"},   {"hr", "hr"}};
    for (const Rename& r : kRename) {
      if (n != r.from) continue;
      const std::string to(r.to);
      push(t, "<" + to + ">", to == "hr" ? "" : "</" + to + ">");
      return inside;
    }
    // Anything else (named-content, styled-content, abbrev, x, mixed-
    // citation, person-group, name, …): its content, without the tag.
    push(t, "", "");
    return inside;
  }

  // <fig>: images first, caption below; <table-wrap>: caption above.
  size_t figure(const Tag& t, const Span& el) {
    std::string cap;
    if (El l = find_el(el.inner, "label"); l.found && !plain(l.inner).empty()) {
      std::string label = plain(l.inner);
      if (!ends_with(label, ".") && !ends_with(label, ":")) label += ".";
      cap = "<b>" + esc(label) + "</b> ";
    }
    for (const El& c : children(el.inner))
      if (el_name(c) == "caption") cap += inline_html(c.inner);
    if (t.name == "fig") {
      std::string tail = cap.empty() ? "" : "<figcaption>" + cap + "</figcaption>";
      push(t, "<figure" + id_attr(t.attrs) + ">", tail + "</figure>");
    } else {
      push(t, "<div" + id_attr(t.attrs) + ">" + (cap.empty() ? "" : "<p>" + cap + "</p>"),
           "</div>");
    }
    return t.after;
  }

  void supplement(const Tag& t, const Span& el) {
    std::string href = attr(t.attrs, "xlink:href");
    if (href.empty())
      if (El m = find_el(el.inner, "media"); m.found) href = attr(m.attrs, "xlink:href");
    std::string p = "<p" + id_attr(t.attrs) + ">";
    if (El l = find_el(el.inner, "label"); l.found)
      p += "<b>" + esc(plain(l.inner)) + "</b> ";
    if (El c = find_el(el.inner, "caption"); c.found) p += inline_html(c.inner) + " ";
    if (!href.empty()) p += link(href, href.substr(href.rfind('/') + 1));
    out += p + "</p>";
  }

  // One of the equivalent forms: TeX, MathML, an image, else the first.
  void alternatives(std::string_view inner) {
    const std::vector<El> kids = children(inner);
    auto pick = [&](auto pred) -> const El* {
      for (const El& k : kids)
        if (pred(k)) return &k;
      return nullptr;
    };
    const El* e = pick([](const El& k) { return el_name(k) == "tex-math"; });
    if (!e) e = pick([](const El& k) {
      const std::string n = el_name(k);
      return n == "mml:math" || n == "math";
    });
    if (!e) e = pick([](const El& k) {
      return el_name(k) == "graphic" && attr(k.attrs, "content-type") != "thumb";
    });
    if (!e && !kids.empty()) e = &kids.front();
    if (e) run(e->whole);
  }

  void formula(const Tag& t, const Span& el, bool display) {
    if (display) push(t, "<div" + id_attr(t.attrs) + ">", "</div>");
    else push(t, "", "");
    // run() handles <alternatives>, <tex-math>, <mml:math> and images;
    // `parent()` is this formula, which tells them display from inline.
    run(el.inner);
    if (display)
      if (El l = find_el(el.inner, "label"); l.found && !plain(l.inner).empty())
        out += "<p>" + esc(plain(l.inner)) + "</p>";
    close(t.name, 0);
  }

  // <element-citation>: fields without punctuation, put in reference order.
  std::string citation(std::string_view inner) {
    std::vector<std::string> names;
    for (const El& g : find_all(inner, "person-group")) {
      for (const El& c : children(g.inner)) {
        const std::string n = el_name(c);
        if (n == "name") {
          std::string sur = plain(find_el(c.inner, "surname").inner);
          const std::string given = plain(find_el(c.inner, "given-names").inner);
          if (!given.empty()) sur += " " + given;
          names.push_back(sur);
        } else if (n == "string-name" || n == "collab") {
          names.push_back(plain(c.inner));
        } else if (n == "etal") {
          names.push_back("et al.");
        }
      }
    }
    for (const El& c : find_all(inner, "collab"))
      if (names.empty()) names.push_back(plain(c.inner));
    std::string o;
    for (size_t k = 0; k < names.size(); ++k)
      o += (k ? ", " : "") + esc(names[k]);
    auto field = [&](std::string_view name) { return plain(find_el(inner, name).inner); };
    if (!o.empty()) o += ends_with(o, ".") ? " " : ". ";
    if (const std::string y = field("year"); !y.empty()) o += "(" + esc(y) + ") ";
    for (const char* f : {"article-title", "chapter-title", "data-title"})
      if (const std::string x = field(f); !x.empty()) {
        o += esc(x);
        if (!ends_with(x, ".") && !ends_with(x, "?")) o += ".";
        o += " ";
        break;
      }
    if (const std::string src = field("source"); !src.empty()) o += "<i>" + esc(src) + "</i>";
    if (const std::string v = field("volume"); !v.empty()) o += " " + esc(v);
    if (const std::string is = field("issue"); !is.empty()) o += "(" + esc(is) + ")";
    if (const std::string fp = field("fpage"); !fp.empty()) {
      o += ": " + esc(fp);
      if (const std::string lp = field("lpage"); !lp.empty()) o += "–" + esc(lp);
    } else if (const std::string eid = field("elocation-id"); !eid.empty()) {
      o += ": " + esc(eid);
    }
    if (const std::string pub = field("publisher-name"); !pub.empty()) o += ". " + esc(pub);
    o += ".";
    for (const El& p : find_all(inner, "pub-id")) {
      const std::string type = attr(p.attrs, "pub-id-type");
      const std::string id = plain(p.inner);
      if (const std::string url = id_url(type, id); !url.empty() && !id.empty())
        o += " " + link(url, id_text(type, id));
    }
    for (const char* tag : {"ext-link", "uri"})
      for (const El& e : find_all(inner, tag)) {
        std::string url = attr(e.attrs, "xlink:href");
        if (url.empty()) url = plain(e.inner);
        if (!url.empty() && attr(e.attrs, "ext-link-type") != "google-scholar")
          o += " " + link(url, url);
      }
    return o;
  }
};

// <front>: title, authors, affiliations, journal line, abstracts, keywords.
std::string front_html(std::string_view front) {
  const std::string_view meta = find_el(front, "article-meta").inner;
  const std::string_view journal = find_el(front, "journal-meta").inner;
  std::string o;
  auto inline_html = [](std::string_view s) {
    Conv c;
    c.inline_p = true;
    c.run(s);
    return c.out;
  };
  const El tg = find_el(meta, "title-group");
  if (El at = find_el(tg.inner, "article-title"); at.found)
    o += "<h1>" + inline_html(at.inner) + "</h1>";
  if (El st = find_el(tg.inner, "subtitle"); st.found)
    o += "<p><i>" + inline_html(st.inner) + "</i></p>";

  std::vector<std::string> authors;
  for (const El& g : find_all(meta, "contrib-group")) {
    for (const El& c : find_all(g.inner, "contrib")) {
      const std::string type = attr(c.attrs, "contrib-type");
      if (!type.empty() && type != "author") continue;
      std::string who;
      if (El nm = find_el(c.inner, "name"); nm.found) {
        who = plain(find_el(nm.inner, "given-names").inner);
        const std::string sur = plain(find_el(nm.inner, "surname").inner);
        who += (who.empty() ? "" : " ") + sur;
      } else if (El sn = find_el(c.inner, "string-name"); sn.found) {
        who = plain(sn.inner);
      } else if (El co = find_el(c.inner, "collab"); co.found) {
        who = plain(co.inner);
      }
      if (!who.empty()) authors.push_back(esc(who));
    }
  }
  if (!authors.empty()) {
    o += "<p>";
    for (size_t k = 0; k < authors.size(); ++k) o += (k ? ", " : "") + authors[k];
    o += "</p>";
  }
  for (const El& a : find_all(meta, "aff")) {
    const El l = find_el(a.inner, "label");
    const std::string label = plain(l.inner);
    std::string rest(a.inner);
    if (l.found) rest.erase(rest.find(l.whole), l.whole.size());
    const std::string text = plain(rest);
    if (text.empty()) continue;
    o += "<p>" + (label.empty() ? "" : "<sup>" + esc(label) + "</sup> ") + esc(text) + "</p>";
  }

  std::string line = plain(find_el(journal, "journal-title").inner);
  std::string year;
  for (const El& d : find_all(meta, "pub-date"))
    if (year.empty()) year = plain(find_el(d.inner, "year").inner);
  if (!year.empty()) line += (line.empty() ? "" : " ") + year;
  if (const std::string v = plain(find_el(meta, "volume").inner); !v.empty()) {
    line += ", " + v;
    if (const std::string is = plain(find_el(meta, "issue").inner); !is.empty())
      line += "(" + is + ")";
  }
  if (const std::string fp = plain(find_el(meta, "fpage").inner); !fp.empty()) {
    line += ": " + fp;
    if (const std::string lp = plain(find_el(meta, "lpage").inner); !lp.empty())
      line += "–" + lp;
  } else if (const std::string e = plain(find_el(meta, "elocation-id").inner); !e.empty()) {
    line += ": " + e;
  }
  std::string ids;
  for (const El& id : find_all(meta, "article-id")) {
    const std::string type = attr(id.attrs, "pub-id-type");
    if (type != "doi" && type != "pmcid" && type != "pmc" && type != "pmid") continue;
    std::string v = plain(id.inner);
    if (type == "pmc" && !starts_with_ci(v, "PMC")) v = "PMC" + v;
    if (ids.find(v) != std::string::npos) continue;  // pmc and pmcid alike
    ids += " " + link(id_url(type, v), id_text(type, v));
  }
  if (!line.empty() || !ids.empty()) o += "<p>" + esc(line) + ids + "</p>";

  for (const El& a : find_all(meta, "abstract")) {
    const std::string type = attr(a.attrs, "abstract-type");
    if (type == "toc" || type == "teaser" || type == "graphical") continue;
    Conv c;
    c.run(a.whole);
    o += c.out;
  }
  for (const El& g : find_all(meta, "kwd-group")) {
    std::string kw;
    for (const El& k : find_all(g.inner, "kwd"))
      kw += (kw.empty() ? "" : "; ") + esc(plain(k.inner));
    if (kw.empty()) continue;
    std::string title = plain(find_el(g.inner, "title").inner);
    if (title.empty()) title = "Keywords";
    o += "<p><b>" + esc(title) + ":</b> " + kw + "</p>";
    break;  // further groups are translations or other schemes
  }
  return o;
}

}  // namespace

bool path_uses_jats(std::string_view path) {
  const std::string low = ascii_lower(path);
  return ends_with(low, ".nxml") || ends_with(low, ".jats");
}

bool looks_like_jats(std::string_view body) {
  const std::string_view head = body.substr(0, 16384);
  Tag t;
  size_t i = 0;
  while (next_tag(head, i, t) && t.end) i = t.after;
  if (t.end || t.name != "article") return false;
  if (const size_t d = head.find("<!DOCTYPE"); d != std::string_view::npos && d < t.lt) {
    const std::string_view decl = head.substr(d, t.lt - d);
    if (decl.find("JATS") != std::string_view::npos ||
        decl.find("NLM") != std::string_view::npos)
      return true;
  }
  const std::string_view rest = body.substr(t.after);
  return rest.substr(0, 65536).find("<front>") != std::string_view::npos ||
         rest.substr(0, 65536).find("<article-meta") != std::string_view::npos ||
         !attr(t.attrs, "dtd-version").empty();
}

std::string jats_to_html(std::string_view xml) {
  std::string_view article = xml;
  if (El a = find_el(xml, "article"); a.found) article = a.inner;
  const std::vector<El> parts = children(article);
  std::string title;
  for (const El& p : parts)
    if (el_name(p) == "front")
      title = plain(find_el(find_el(p.inner, "title-group").inner, "article-title").inner);
  std::string html = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>" +
                     esc(title) + "</title></head><body><article>";
  for (const El& p : parts) {
    const std::string n = el_name(p);
    if (n == "front") {
      html += front_html(p.inner);
    } else if (n == "body" || n == "back" || n == "floats-group") {
      Conv c;
      c.run(p.inner);
      html += c.out;
    }
  }
  return html + "</article></body></html>";
}

Document jats_document(std::string_view xml, std::string_view base_url) {
  return parse_html_page(jats_to_html(xml), base_url, false);
}

}  // namespace xanatoo
