// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/mathml.hpp"

#include "xanatoo/html_min.hpp"
#include "xanatoo/util.hpp"

#include <cstdlib>
#include <vector>

namespace xanatoo {

namespace {

// A small element tree: text nodes have an empty name.
struct MNode {
  std::string name;   // local name, prefix dropped
  std::string attrs;  // raw attribute text
  std::string text;   // decoded text (text nodes)
  std::vector<MNode> kids;
};

std::string local_name(std::string_view n) {
  if (auto c = n.find(':'); c != std::string_view::npos) n.remove_prefix(c + 1);
  return ascii_lower(n);
}

// Parses siblings from `i` until the closing tag of the parent (consumed)
// or the end. Comments, processing instructions and CDATA are skipped;
// CDATA text is kept.
void parse_into(std::string_view s, size_t& i, std::vector<MNode>& out, int depth) {
  while (i < s.size()) {
    const size_t lt = s.find('<', i);
    if (lt != i) {
      const size_t e = lt == std::string_view::npos ? s.size() : lt;
      MNode t;
      t.text = html_decode_entities(s.substr(i, e - i));
      out.push_back(std::move(t));
      i = e;
      continue;
    }
    if (s.compare(lt, 4, "<!--") == 0) {
      const size_t e = s.find("-->", lt);
      i = e == std::string_view::npos ? s.size() : e + 3;
      continue;
    }
    if (s.compare(lt, 9, "<![CDATA[") == 0) {
      const size_t e = s.find("]]>", lt);
      MNode t;
      t.text = std::string(s.substr(lt + 9, (e == std::string_view::npos ? s.size() : e) - lt - 9));
      out.push_back(std::move(t));
      i = e == std::string_view::npos ? s.size() : e + 3;
      continue;
    }
    const size_t gt = s.find('>', lt);
    if (gt == std::string_view::npos) {
      i = s.size();
      return;
    }
    if (s[lt + 1] == '?' || s[lt + 1] == '!') {
      i = gt + 1;
      continue;
    }
    if (s[lt + 1] == '/') {  // our parent's end tag (or a stray one)
      i = gt + 1;
      return;
    }
    std::string_view tag = s.substr(lt + 1, gt - lt - 1);
    const bool self_close = ends_with(tag, "/");
    if (self_close) tag.remove_suffix(1);
    const size_t sp = tag.find_first_of(" \t\r\n");
    MNode el;
    el.name = local_name(tag.substr(0, sp));
    if (sp != std::string_view::npos) el.attrs = std::string(tag.substr(sp));
    i = gt + 1;
    if (!self_close && depth < 200) parse_into(s, i, el.kids, depth + 1);
    out.push_back(std::move(el));
  }
}

// The element children (text between them is layout whitespace).
std::vector<const MNode*> elems(const MNode& n) {
  std::vector<const MNode*> v;
  for (const MNode& k : n.kids)
    if (!k.name.empty()) v.push_back(&k);
  return v;
}

std::string all_text(const MNode& n) {
  if (n.name.empty()) return n.text;
  std::string s;
  for (const MNode& k : n.kids) s += all_text(k);
  return s;
}

std::string trimmed_text(const MNode& n) {
  std::string t = all_text(n);
  std::string_view v = t;
  trim_ascii(v);
  return std::string(v);
}

size_t code_points(std::string_view s) {
  size_t n = 0;
  for (char c : s)
    if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++n;
  return n;
}

// TeX-special ASCII escaped; invisible operators (U+2061…2064) dropped.
std::string escape(std::string_view s) {
  std::string o;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (s.compare(i, 3, "\xE2\x81\xA1") == 0 || s.compare(i, 3, "\xE2\x81\xA2") == 0 ||
        s.compare(i, 3, "\xE2\x81\xA3") == 0 || s.compare(i, 3, "\xE2\x81\xA4") == 0) {
      i += 2;
      continue;
    }
    switch (c) {
      case '\\': o += "\\backslash "; break;
      case '{': o += "\\{"; break;
      case '}': o += "\\}"; break;
      case '#': o += "\\#"; break;
      case '$': o += "\\$"; break;
      case '%': o += "\\%"; break;
      case '&': o += "\\&"; break;
      case '_': o += "\\_"; break;
      case '^': o += "\\hat{}"; break;
      case '~': o += "\\sim "; break;
      default: o += c;
    }
  }
  return o;
}

// Inside \text{…}.
std::string escape_text(std::string_view s) {
  std::string o;
  for (char c : s) {
    if (c == '{' || c == '}' || c == '#' || c == '$' || c == '%' || c == '&' || c == '_')
      o += '\\';
    if (c == '\\') o += "\\textbackslash{}";
    else o += c;
  }
  return o;
}

std::string group(const std::string& s) { return "{" + s + "}"; }

struct Conv {
  std::string node(const MNode& n);

  std::string kids(const MNode& n) {
    std::string o;
    for (const MNode* k : elems(n)) o += node(*k);
    return o;
  }

  std::string arg(const std::vector<const MNode*>& v, size_t i) {
    return i < v.size() ? group(node(*v[i])) : std::string("{}");
  }

  // A script base; a big operator stays bare so it keeps its limits.
  std::string base(const std::vector<const MNode*>& v) {
    if (v.empty()) return "{}";
    const std::string b = node(*v[0]);
    return is_big_op(b) ? b : group(b);
  }

  static bool is_big_op(std::string_view s) {
    static constexpr std::string_view kOps[] = {
        "\\sum", "\\prod", "\\coprod", "\\int", "\\iint", "\\oint", "\\bigcup",
        "\\bigcap", "\\lim", "\\max", "\\min", "\\sup", "\\inf"};
    for (std::string_view op : kOps)
      if (s.starts_with(op) && s.size() <= op.size() + 1) return true;
    return false;
  }

  std::string mi(const MNode& n) {
    const std::string t = trimmed_text(n);
    if (t.empty()) return {};
    const std::string var = ascii_lower(html_attr(n.attrs, "mathvariant"));
    if (code_points(t) > 1) {
      static constexpr std::string_view kFuncs[] = {
          "sin", "cos", "tan", "cot", "sec", "csc", "sinh", "cosh", "tanh",
          "arcsin", "arccos", "arctan", "log", "ln", "lg", "exp", "lim",
          "max", "min", "sup", "inf", "det", "dim", "ker", "deg", "gcd", "arg", "Pr"};
      for (std::string_view f : kFuncs)
        if (t == f && var.empty()) return "\\" + t + " ";
    }
    const std::string e = escape(t);
    if (var == "bold") return "\\mathbf{" + e + "}";
    if (var == "bold-italic") return "\\boldsymbol{" + e + "}";
    if (var == "double-struck") return "\\mathbb{" + e + "}";
    if (var == "script" || var == "bold-script") return "\\mathcal{" + e + "}";
    if (var == "fraktur" || var == "bold-fraktur") return "\\mathfrak{" + e + "}";
    if (var == "sans-serif") return "\\mathsf{" + e + "}";
    if (var == "monospace") return "\\mathtt{" + e + "}";
    if (var == "normal" || code_points(t) > 1) return "\\mathrm{" + e + "}";
    return e;
  }

  static std::string mo_text(std::string_view t) {
    struct Map { std::string_view from, to; };
    static constexpr Map kOps[] = {
        {"\xE2\x88\x92", "-"},                // − minus
        {"\xE2\x88\x91", "\\sum "},           // ∑
        {"\xE2\x88\x8F", "\\prod "},          // ∏
        {"\xE2\x88\x90", "\\coprod "},        // ∐
        {"\xE2\x88\xAB", "\\int "},           // ∫
        {"\xE2\x88\xAC", "\\iint "},          // ∬
        {"\xE2\x88\xAE", "\\oint "},          // ∮
        {"\xE2\x8B\x83", "\\bigcup "},        // ⋃
        {"\xE2\x8B\x82", "\\bigcap "},        // ⋂
        {"\xE2\x80\xA6", "\\ldots "},         // …
        {"\xE2\x8B\xAF", "\\cdots "},         // ⋯
        {"\xE2\x9F\xA8", "\\langle "},        // ⟨
        {"\xE2\x9F\xA9", "\\rangle "},        // ⟩
        {"\xE2\x80\x96", "\\| "},             // ‖
        {"\xE2\x88\xA5", "\\| "},             // ∥
    };
    for (const Map& m : kOps)
      if (t == m.from) return std::string(m.to);
    if (t == "{") return "\\{";
    if (t == "}") return "\\}";
    return escape(t);
  }

  // The \left / \right form of a fence; "" when it has none.
  static std::string fence(std::string_view t) {
    if (t.empty()) return ".";
    if (t == "(" || t == ")" || t == "[" || t == "]" || t == "|" || t == "/") return std::string(t);
    if (t == "{") return "\\{";
    if (t == "}") return "\\}";
    if (t == "\xE2\x9F\xA8" || t == "\xE2\x8C\xA9") return "\\langle";
    if (t == "\xE2\x9F\xA9" || t == "\xE2\x8C\xAA") return "\\rangle";
    if (t == "\xE2\x80\x96" || t == "\xE2\x88\xA5") return "\\|";
    if (t == "\xE2\x8C\x88") return "\\lceil";
    if (t == "\xE2\x8C\x89") return "\\rceil";
    if (t == "\xE2\x8C\x8A") return "\\lfloor";
    if (t == "\xE2\x8C\x8B") return "\\rfloor";
    return {};
  }

  static bool is_open(std::string_view t) {
    return t == "(" || t == "[" || t == "{" || t == "\xE2\x9F\xA8" || t == "\xE2\x8C\x88" ||
           t == "\xE2\x8C\x8A" || t == "\xE2\x8C\xA9";
  }
  static bool is_close(std::string_view t) {
    return t == ")" || t == "]" || t == "}" || t == "\xE2\x9F\xA9" || t == "\xE2\x8C\x89" ||
           t == "\xE2\x8C\x8B" || t == "\xE2\x8C\xAA";
  }

  // <mrow><mo>(</mo> … <mo>)</mo></mrow> → \left( … \right), so the
  // fences grow with what they hold (MathML's stretchy default).
  std::string mrow(const MNode& n) {
    const auto v = elems(n);
    if (v.size() >= 2 && v.front()->name == "mo" && v.back()->name == "mo" &&
        ascii_lower(html_attr(v.front()->attrs, "stretchy")) != "false") {
      const std::string a = trimmed_text(*v.front()), b = trimmed_text(*v.back());
      const std::string l = fence(a), r = fence(b);
      if (is_open(a) && (is_close(b) || b == "|") && !l.empty() && !r.empty()) {
        std::string o = "\\left" + l + " ";
        for (size_t i = 1; i + 1 < v.size(); ++i) o += node(*v[i]);
        return o + "\\right" + r + " ";
      }
    }
    return group(kids(n));
  }

  // Under / over: limits on big operators, accents, else stacking.
  std::string under_over(const MNode& n, bool under, bool over) {
    const auto v = elems(n);
    if (v.empty()) return {};
    const std::string base = node(*v[0]);
    const std::string u = under && v.size() > 1 ? node(*v[1]) : std::string();
    const std::string o = over ? (under ? (v.size() > 2 ? node(*v[2]) : std::string())
                                        : (v.size() > 1 ? node(*v[1]) : std::string()))
                               : std::string();
    const std::string bt = trimmed_text(*v[0]);
    if (is_big_op(base)) {
      std::string s = base;
      if (under && !u.empty()) s += "_" + group(u);
      if (over && !o.empty()) s += "^" + group(o);
      return s;
    }
    if (over && !under) {
      const std::string acc = v.size() > 1 ? trimmed_text(*v[1]) : std::string();
      struct Acc { std::string_view ch, cmd; };
      static constexpr Acc kAcc[] = {
          {"^", "\\hat"}, {"\xCB\x86", "\\hat"}, {"\xCC\x82", "\\hat"},
          {"\xC2\xAF", "\\bar"}, {"\xE2\x80\xBE", "\\overline"}, {"_", "\\overline"},
          {"\xCC\x84", "\\bar"}, {"~", "\\tilde"}, {"\xCB\x9C", "\\tilde"},
          {"\xCC\x83", "\\tilde"}, {"\xCB\x99", "\\dot"}, {"\xCC\x87", "\\dot"},
          {".", "\\dot"}, {"\xC2\xA8", "\\ddot"}, {"\xCC\x88", "\\ddot"},
          {"\xE2\x86\x92", "\\vec"}, {"\xE2\x83\x97", "\\vec"},
          {"\xE2\x8F\x9E", "\\overbrace"}, {"\xEF\xB8\xB7", "\\overbrace"}};
      for (const Acc& a : kAcc)
        if (acc == a.ch) {
          std::string cmd(a.cmd);
          if ((cmd == "\\hat" || cmd == "\\tilde" || cmd == "\\bar") && code_points(bt) > 1)
            cmd = cmd == "\\bar" ? "\\overline" : cmd == "\\hat" ? "\\widehat" : "\\widetilde";
          return cmd + group(base);
        }
      return "\\overset" + group(o) + group(base);
    }
    if (under && !over) {
      const std::string acc = v.size() > 1 ? trimmed_text(*v[1]) : std::string();
      if (acc == "_" || acc == "\xC2\xAF" || acc == "\xCC\xB2" || acc == "\xE2\x80\xBE")
        return "\\underline" + group(base);
      if (acc == "\xE2\x8F\x9F" || acc == "\xEF\xB8\xB8") return "\\underbrace" + group(base);
      return "\\underset" + group(u) + group(base);
    }
    return "\\underset" + group(u) + group("\\overset" + group(o) + group(base));
  }

  std::string table(const MNode& n) {
    std::string o = "\\begin{matrix}";
    bool first_row = true;
    for (const MNode* row : elems(n)) {
      if (row->name != "mtr" && row->name != "mlabeledtr") continue;
      if (!first_row) o += " \\\\ ";
      first_row = false;
      bool first_cell = true;
      auto cells = elems(*row);
      size_t start = row->name == "mlabeledtr" ? 1 : 0;  // the label
      for (size_t i = start; i < cells.size(); ++i) {
        if (!first_cell) o += " & ";
        first_cell = false;
        o += cells[i]->name == "mtd" ? kids(*cells[i]) : node(*cells[i]);
      }
    }
    return o + "\\end{matrix}";
  }
};

std::string Conv::node(const MNode& n) {
  const std::string& t = n.name;
  if (t.empty()) return {};  // whitespace between elements
  if (t == "mi") return mi(n);
  if (t == "mn") return escape(trimmed_text(n));
  if (t == "mo") return mo_text(trimmed_text(n));
  if (t == "mtext" || t == "ms") {
    std::string s = all_text(n);
    if (t == "ms") s = "\"" + s + "\"";
    if (s.find_first_not_of(" \t\r\n\xC2\xA0") == std::string::npos)
      return s.empty() ? std::string() : "\\ ";
    return "\\text{" + escape_text(s) + "}";
  }
  if (t == "mspace") {
    const std::string w = ascii_lower(html_attr(n.attrs, "width"));
    if (w.empty()) return {};
    const float em = std::strtof(w.c_str(), nullptr);
    if (w.ends_with("em") && em >= 1.5f) return "\\qquad ";
    if (w.ends_with("em") && em >= 0.8f) return "\\quad ";
    return "\\, ";
  }
  const auto v = elems(n);
  if (t == "msup") return base(v) + "^" + arg(v, 1);
  if (t == "msub") return base(v) + "_" + arg(v, 1);
  if (t == "msubsup") return base(v) + "_" + arg(v, 1) + "^" + arg(v, 2);
  if (t == "mmultiscripts") {
    // Base, then (sub, sup) pairs; <mprescripts/> starts the left ones.
    std::string o = arg(v, 0);
    for (size_t i = 1; i + 1 < v.size(); i += 2) {
      if (v[i]->name == "mprescripts") break;
      if (v[i]->name != "none") o += "_" + group(node(*v[i]));
      if (v[i + 1]->name != "none") o += "^" + group(node(*v[i + 1]));
    }
    return o;
  }
  if (t == "mfrac") {
    const std::string lt = html_attr(n.attrs, "linethickness");
    if (lt == "0" || lt == "0px" || lt == "0em")
      return "\\genfrac{}{}{0pt}{}" + arg(v, 0) + arg(v, 1);
    return "\\frac" + arg(v, 0) + arg(v, 1);
  }
  if (t == "msqrt") return "\\sqrt" + group(kids(n));
  if (t == "mroot") return "\\sqrt[" + (v.size() > 1 ? node(*v[1]) : std::string()) + "]" + arg(v, 0);
  if (t == "munder") return under_over(n, true, false);
  if (t == "mover") return under_over(n, false, true);
  if (t == "munderover") return under_over(n, true, true);
  if (t == "mfenced") {
    std::string open = html_has_attr(n.attrs, "open") ? html_attr(n.attrs, "open") : "(";
    std::string close = html_has_attr(n.attrs, "close") ? html_attr(n.attrs, "close") : ")";
    std::string sep = html_has_attr(n.attrs, "separators") ? html_attr(n.attrs, "separators") : ",";
    std::string_view sv = sep;
    trim_ascii(sv);
    std::string l = fence(open), r = fence(close);
    std::string o = l.empty() ? mo_text(open) : "\\left" + l + " ";
    for (size_t i = 0; i < v.size(); ++i) {
      if (i && !sv.empty()) o += escape(sv.substr(0, 1));
      o += node(*v[i]);
    }
    return o + (r.empty() ? mo_text(close) : "\\right" + r + " ");
  }
  if (t == "mtable") return table(n);
  if (t == "mphantom") return "\\phantom" + group(kids(n));
  if (t == "menclose") {
    const std::string nota = html_attr(n.attrs, "notation");
    if (nota.find("top") != std::string::npos) return "\\overline" + group(kids(n));
    if (nota.find("bottom") != std::string::npos) return "\\underline" + group(kids(n));
    return group(kids(n));
  }
  if (t == "semantics") return v.empty() ? std::string() : node(*v[0]);
  if (t == "annotation" || t == "annotation-xml" || t == "none" || t == "mprescripts" ||
      t == "maligngroup" || t == "malignmark")
    return {};
  if (t == "mrow") return mrow(n);
  // math, mstyle, mpadded, merror, maction, unknown: their content.
  return kids(n);
}

}  // namespace

std::string mathml_to_tex(std::string_view xml) {
  std::vector<MNode> top;
  size_t i = 0;
  while (i < xml.size()) parse_into(xml, i, top, 0);
  Conv c;
  std::string o;
  for (const MNode& n : top) o += c.node(n);
  std::string_view v = o;
  trim_ascii(v);
  return std::string(v);
}

}  // namespace xanatoo
