// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// Offline tests for the Internet Archive refs and Markdown mapping; replies
// are cut-down copies of what archive.org sends.
#include "xanatoo/archive.hpp"

#include <cassert>
#include <string>

using namespace xanatoo;

static bool has(const std::string& s, const char* part) {
  return s.find(part) != std::string::npos;
}

int main() {
  // Refs.
  assert(parse_ia_ref("ia:prelinger")->id == "prelinger");
  assert(parse_ia_ref("ia:details/foo_bar-1.2")->id == "foo_bar-1.2");
  assert(parse_ia_ref("ia:foo?page=3")->page == 3);
  assert(parse_ia_ref("ia:") && parse_ia_ref("ia:")->id.empty());
  assert(parse_ia_ref("ia:/") && parse_ia_ref("ia:/")->id.empty());
  assert(ia_ref_string(*parse_ia_ref("ia:")) == "ia:");
  assert(ia_web_url(*parse_ia_ref("ia:")) == "https://archive.org/");
  assert(!parse_ia_ref("ia:a b"));
  assert(!parse_ia_ref("https://archive.org/details/x"));
  assert(ia_ref_string({"x", 2}) == "ia:x?page=2");
  assert(ia_ref_from_web_url("https://archive.org/details/foo?q=1") == "ia:foo");
  assert(ia_ref_from_web_url("https://archive.org/download/foo") == "ia:foo");
  assert(ia_ref_from_web_url("https://archive.org/download/foo/") == "ia:foo");
  assert(ia_ref_from_web_url("https://archive.org/download/foo/a.pdf").empty());
  assert(ia_ref_from_web_url("https://archive.org/download/foo/a.mp3?cnt=0").empty());
  assert(ia_ref_from_web_url("https://archive.org/search?query=x").empty());
  assert(ia_ref_from_web_url("https://example.com/details/foo").empty());
  assert(ia_web_url({"foo", 1}) == "https://archive.org/details/foo");
  {
    const auto u = parse_ia_ref("ia:uploader:a.b+c@x.org?page=2");
    assert(u && u->uploader == "a.b+c@x.org" && u->page == 2 && u->id.empty());
    assert(ia_ref_string(*u) == "ia:uploader:a.b+c@x.org?page=2");
    assert(has(ia_members_url(*u), "q=uploader%3A%22a.b%2Bc%40x.org%22"));
    assert(ia_web_url(*u) == "https://archive.org/search?query=uploader%3A%22a.b%2Bc%40x.org%22");
    assert(!parse_ia_ref("ia:uploader:no-at"));
    assert(!parse_ia_ref("ia:uploader:a b@x"));
    const char* ups = R"({"response":{"numFound":60,"start":0,"docs":[
      {"identifier":"one","title":"First","mediatype":"audio"}]}})";
    const std::string um = ia_uploads_markdown(ups, *u);
    assert(has(um, "# Uploads by a.b+c@x.org"));
    assert(has(um, "[First](ia:one) — audio"));
    assert(has(um, "[Previous page](ia:uploader:a.b+c@x.org)"));
    assert(!has(um, "Next page"));
    assert(has(um, "external:https://archive.org/search?query="));
  }

  // An item.
  const char* item = R"({"files":[
    {"name":"book.pdf","format":"Text PDF","source":"original","size":"2048"},
    {"name":"book_meta.xml","format":"Metadata","source":"original"},
    {"name":"book.torrent","format":"Archive BitTorrent"},
    {"name":"my book.epub","format":"EPUB","source":"derivative","size":"3145728"}],
   "metadata":{"identifier":"book","title":"A *Book* [1]","mediatype":"texts",
     "creator":["Doe, Jane","Roe, R."],"date":"1901-02-03","collection":["gutenberg"],
     "subject":["Travel","Maps"],"language":["eng","ger"],"contributor":"The \"Big\" [Lib]","description":"<p>First.</p><p>Second</p>",
     "licenseurl":"http://creativecommons.org/publicdomain/zero/1.0/"}})";
  assert(ia_mediatype(item) == "texts");
  const std::string md = ia_markdown(item, "", {"book", 1});
  assert(has(md, "# A \\*Book\\* \\[1\\]"));
  assert(has(md, ":::infobox\n![](https://archive.org/services/img/book)\n\n"
                 ":::properties\n:::property\n"));
  assert(has(md, ":::\n:::\n:::\n\nia-description-slot\n"));
  // Creator, date, language and contributor link to searches for the value.
  assert(has(md, ":::name Creator\n:::value [Doe, Jane](search:archive:creator%3A%22Doe%2C+Jane%22); "
                 "[Roe, R.](search:archive:creator%3A%22Roe%2C+R.%22)\n"));
  assert(has(md, ":::name Date\n:::value [1901-02-03](search:archive:date%3A1901-02-03)\n"));
  assert(has(md, ":::name Language\n:::value [eng](search:archive:language%3A%22eng%22), "
                 "[ger](search:archive:language%3A%22ger%22)\n"));
  assert(has(md, "[The \"Big\" (Lib)](search:archive:contributor%3A%22The+Big+%5BLib%5D%22)\n"));
  auto dated = [](const char* d) {
    return ia_markdown(std::string(R"({"metadata":{"identifier":"d","mediatype":"texts","date":")") +
                       d + "\"}}", "", {"d", 1});
  };
  assert(has(dated("1997"), ":::name Date\n:::value [1997](search:archive:date%3A1997)\n"));
  assert(has(dated("1997-03-04T00:00:00Z"), "](search:archive:date%3A1997-03-04)\n"));
  assert(has(dated("[19--?]"), ":::name Date\n:::value \\[19--?\\]\n"));
  assert(has(dated("1997/98"), ":::name Date\n:::value 1997/98\n"));
  assert(has(md, "[gutenberg](ia:gutenberg)"));
  // The description is HTML: it replaces a placeholder of the parsed page.
  assert(has(md, "\n\nia-description-slot\n\n"));
  auto described = [](const char* json_text) {
    const std::string reply =
        std::string(R"({"metadata":{"identifier":"d","description":)") + json_text + "}}";
    Document doc;
    const NodeId root = doc.create(NodeKind::Document);
    auto para = [&](const char* t) { doc.append_text(doc.create(NodeKind::Paragraph, root), t); };
    para("before");
    para("ia-description-slot");
    para("after");
    ia_insert_description(doc, reply, {"d", 1, {}});
    std::string out;  // "p:text[href]|…" of the root's children
    for (NodeId c : doc.get(doc.root).children) {
      assert(doc.get(c).parent == root);
      out += doc.get(c).kind == NodeKind::Paragraph ? "p:" : doc.get(c).kind == NodeKind::List ? "list:" : "?:";
      for (const InlineSpan& s : doc.get(c).spans) {
        if (s.kind == InlineKind::Strong) out += "*" + s.text + "*";
        else out += s.text;
        if (!s.href.empty()) out += "[" + s.href + "]";
      }
      out += "|";
    }
    return out;
  };
  assert(described(R"("<p>First.</p><p><b>Second</b><br />x</p>")") ==
         "p:before|p:First.|p:*Second*\nx|p:after|");
  // archive.org's searches open here; other schemes are no links.
  assert(described(R"("<a href=\"https://archive.org/search.php?query=g%3A(a%20b)\">g</a>")") ==
         "p:before|p:g[search:archive:g%3A%28a+b%29]|p:after|");
  assert(described(R"("<a href=\"/details/x\">i</a> <a href=\"external:mpv:x\">j</a>")") ==
         "p:before|p:i[https://archive.org/details/x] j|p:after|");
  // Plain text keeps its lines, HTML only its blank lines, lists neither.
  assert(described(R"("a\r\nb\r\n\r\nc")") == "p:before|p:a\nb|p:c|p:after|");
  assert(described(R"("a\nb<p>c\n\nd")") == "p:before|p:a b|p:c|p:d|p:after|");
  assert(described(R"("<ul><li>a</li>\n\n<li>b</li></ul>")") == "p:before|list:|p:after|");
  // Several values, and one without any text.
  assert(described(R"(["a","b"])") == "p:before|p:a|p:b|p:after|");
  assert(described(R"("<div></div>")") == "p:before|p:after|");
  assert(has(md, "[book.pdf](https://archive.org/download/book/book.pdf)"));
  assert(has(md, "my%20book.epub"));
  assert(!has(md, "book_meta.xml") && !has(md, "torrent"));
  assert(has(md, "external:https://archive.org/details/book"));
  // The license is an ordinary page: it opens in-app like any other link.
  assert(has(md, "](http://creativecommons.org/publicdomain/zero/1.0/)"));
  assert(!has(md, "external:http://creativecommons.org"));
  assert(!has(md, "mpv"));  // texts are not played

  // Media gets a mpv link.
  const char* movie = R"({"files":[{"name":"a.mp4","format":"MPEG4","source":"original"}],
    "metadata":{"identifier":"m","title":"Film","mediatype":"movies"}})";
  assert(has(ia_markdown(movie, "", {"m", 1}), "external:mpv:https://archive.org/download/m/a.mp4"));
  // ... and a Media panel link where this build plays the file.
  assert(!has(ia_markdown(movie, "", {"m", 1}), "Play]("));
  auto mp3_only = [](std::string_view name) { return name.size() > 4 && name.substr(name.size() - 4) == ".mp3"; };
  const char* album = R"({"files":[{"name":"a.ogv","format":"Ogg Video","source":"original"},
    {"name":"t 1.mp3","format":"VBR MP3","source":"derivative"}],
    "metadata":{"identifier":"al","title":"Album","mediatype":"audio"}})";
  const std::string am = ia_markdown(album, "", {"al", 1}, +mp3_only);
  assert(has(am, "Play](https://archive.org/download/al/t%201.mp3)"));
  assert(has(am, "external:mpv:https://archive.org/download/al/a.ogv"));
  assert(has(am, "\n- [a.ogv]"));

  // A collection lists its members and pages.
  const char* coll = R"({"metadata":{"identifier":"c","title":"Coll","mediatype":"collection"}})";
  const char* members = R"({"response":{"numFound":120,"start":0,"docs":[
    {"identifier":"one","title":"First item","mediatype":"texts","creator":"Ann"},
    {"identifier":"bad id","title":"x"}]}})";
  const std::string cm = ia_markdown(coll, members, {"c", 1});
  assert(has(cm, "[First item](ia:one) — texts · Ann"));
  assert(!has(cm, "bad id"));
  assert(has(cm, "[Next page](ia:c?page=2)"));
  assert(!has(cm, "Previous page"));
  assert(has(ia_markdown(coll, members, {"c", 2}), "[Previous page](ia:c)"));
  assert(has(ia_members_url({"c", 2}), "q=collection%3Ac"));

  // Originals with their derivatives nested below; book details; reviews.
  const char* scan = R"({"files":[
    {"name":"b.pdf","format":"Text PDF","source":"original","size":"4096"},
    {"name":"b_jp2.zip","format":"Single Page Processed JP2 ZIP","source":"derivative","original":"b.pdf"},
    {"name":"b_djvu.txt","format":"DjVuTXT","source":"derivative","original":["b_jp2.zip","b.pdf"]},
    {"name":"x.ogg","format":"Ogg Vorbis","source":"derivative","original":"x.mp3","title":"Song"},
    {"name":"lost.gif","format":"Animated GIF","source":"derivative","original":"gone.avi"},
    {"name":"x.mp3","format":"VBR MP3","source":"original","length":"245.4","title":"Song","track":"3"},
    {"name":"loop.a","source":"derivative","original":"loop.b"},
    {"name":"loop.b","source":"derivative","original":"loop.a"},
    {"name":"cover.jpg","format":"JPEG","source":"metadata"}],
   "item_size":3145728,"files_count":9,"item_last_updated":1700000000,
   "reviews":[{"reviewtitle":"Great","reviewer":"ann","reviewdate":"2020-01-02 03:04:05",
               "stars":"4","reviewbody":"Worth *reading*.\nTwice.\n\n1. Get it\n| no table"}],
   "metadata":{"identifier":"b","title":"B","mediatype":"texts","imagecount":"312",
     "isbn":["0123456789"],"oclc-id":"12345","openlibrary_edition":"OL1M",
     "scanningcenter":"Hong Kong","ppi":"400","access-restricted-item":"true",
     "addeddate":"2015-06-07 08:09:10","uploader":"scan-x@archive.org"}})";
  const std::string sm = ia_markdown(scan, "", {"b", 1});
  assert(has(sm, "## Original files"));
  assert(has(sm, "\n- [+] [b.pdf](https://archive.org/download/b/b.pdf) — Text PDF, 4.0 KB\n"
                 "  - [+] [b_jp2.zip]"));
  assert(has(sm, "\n    - [b_djvu.txt]"));  // derived from the derivative
  assert(has(sm, "VBR MP3, 4:05 · 3. “Song”"));
  assert(has(sm, "x.ogg) — Ogg Vorbis\n"));  // the original's title is not repeated
  assert(has(sm, "## Other derived files\n\n- [lost.gif]"));
  assert(has(sm, "(from gone.avi)"));
  assert(has(sm, "[loop.a]") && has(sm, "[loop.b]"));  // a cycle still lists both
  assert(has(sm, "## Other files\n\n- [cover.jpg]"));
  assert(has(sm, ":::name Pages\n:::value 312"));
  assert(has(sm, ":::name Uploader\n:::value [scan-x@archive.org](ia:uploader:scan-x@archive.org)"));
  assert(has(sm, ":::name ISBN\n:::value 0123456789"));
  assert(has(sm, "[12345](https://search.worldcat.org/title/12345)"));
  assert(has(sm, "[OL1M](https://openlibrary.org/books/OL1M)"));
  assert(has(sm, ":::name Scanned\n:::value Hong Kong, 400 ppi"));
  assert(has(sm, ":::name Access\n:::value lending library"));
  assert(has(sm, ":::name Added\n:::value 2015-06-07\n"));
  assert(has(sm, ":::name Updated\n:::value 2023-11-14"));
  assert(has(sm, ":::name Size\n:::value 3.0 MB in 9 files"));
  assert(has(sm, "## Reviews\n\n★★★★☆ **Great** — ann, 2020-01-02\n\n"
                 "Worth \\*reading\\*.  \nTwice.\n\n1\\. Get it  \n\\| no table\n\n"));
  // Replies without `source` keep one plain list.
  assert(has(md, "## Original files") && !has(ia_markdown(movie, "", {"m", 1}), "## Files"));
  const char* bare = R"({"files":[{"name":"a.txt"}],"metadata":{"identifier":"z","mediatype":"texts"}})";
  assert(has(ia_markdown(bare, "", {"z", 1}), "## Files\n\n- [a.txt]"));

  // Unknown / malformed replies.
  assert(has(ia_markdown("{}", "", {"nope", 1}), "# Not found"));
  assert(has(ia_markdown("garbage", "", {"nope", 1}), "# Not found"));
  assert(ia_mediatype("{}").empty());

  // Search options: relevance by default, sort / type / field on the address.
  {
    const ArchiveSearch plain = parse_archive_search("Heavy+Metal+Vol.");
    assert(plain.query == "Heavy Metal Vol." && plain.opts.sort.empty() &&
           plain.opts.type.empty() && plain.opts.field.empty());
    const std::string url = archive_search_url(plain);
    assert(has(url, "user_query=Heavy%20Metal%20Vol."));
    assert(!has(url, "sort="));
    assert(archive_search_note(url) == "the best matches first");
    assert(archive_search_ref("Heavy Metal Vol.", {}) == "search:archive:Heavy+Metal+Vol.");
    assert(archive_search_ref("", {}).empty());
  }
  {
    const ArchiveSearch s =
        parse_archive_search("Heavy+Metal?sort=downloads&type=texts&field=title");
    assert(s.query == "Heavy Metal" && s.opts.sort == "downloads" &&
           s.opts.type == "texts" && s.opts.field == "title");
    const std::string url = archive_search_url(s);
    assert(has(url, "title%3A%28Heavy%20Metal%29"));
    assert(has(url, "mediatype%3Atexts"));
    assert(has(url, "sort=downloads%3Adesc"));
    assert(archive_search_note(url) ==
           "the most downloaded first, in the title, texts only");
    assert(archive_search_ref(s.query, s.opts) ==
           "search:archive:Heavy+Metal?sort=downloads&type=texts&field=title");
  }
  {
    const ArchiveSearch bad = parse_archive_search("Heavy+Metal?sort=nope&type=texts");
    assert(bad.opts.sort.empty() && bad.opts.type == "texts");
    assert(!has(archive_search_url(bad), "sort="));
    const ArchiveSearch kept =
        parse_archive_search("Heavy+Metal?sort=downloads&sort=nope");
    assert(kept.opts.sort == "downloads");
    const ArchiveSearch qmark = parse_archive_search("Heavy+Metal%3F");
    assert(qmark.query == "Heavy Metal?" && qmark.opts.sort.empty());
    assert(has(archive_search_url(qmark), "user_query=Heavy%20Metal%3F"));
  }
  {
    const ArchiveSearch fielded =
        parse_archive_search("creator%3A%22Doe%2C+Jane%22?field=title");
    assert(fielded.query == "creator:\"Doe, Jane\"");
    const std::string url = archive_search_url(fielded);
    assert(!has(url, "title%3A%28"));
    assert(has(url, "creator%3A%22Doe%2C%20Jane%22"));
  }
  assert(archive_search_note(
             "https://archive.org/advancedsearch.php?q=x&sort%5B%5D=downloads+desc") ==
         "the most downloaded first");
  assert(!archive_search_bar("ia:prelinger"));
  assert(!archive_search_bar("search:archive:"));
  {
    const auto bar = archive_search_bar("search:archive:Heavy+Metal");
    assert(bar && bar->id == "ia" && bar->rows.size() == 4);
    assert(bar->rows[1].label == "Sort" && bar->rows[2].label == "Type" &&
           bar->rows[3].label == "In");
    bool relevance = false, downloads = false, radio = false;
    for (const ServiceLink& l : bar->rows[1].links) {
      if (l.text == "Relevance") {
        assert(l.current);
        relevance = true;
      }
      if (l.text == "Most downloaded") {
        assert(l.ref == "search:archive:Heavy+Metal?sort=downloads" && !l.current);
        downloads = true;
      }
    }
    for (const ServiceLink& l : bar->rows[2].links)
      if (l.text == "Radio") radio = l.ref == "search:archive:Heavy+Metal?type=radio";
    assert(relevance && downloads && radio);
  }
  {
    const auto bar =
        archive_search_bar("search:archive:Heavy+Metal?sort=downloads&field=title");
    assert(bar);
    bool texts = false;
    for (const ServiceLink& l : bar->rows[2].links)
      if (l.text == "Texts") {
        assert(l.ref ==
               "search:archive:Heavy+Metal?sort=downloads&type=texts&field=title");
        texts = true;
      }
    assert(texts);
  }
  {
    const auto bar = archive_search_bar("search:archive:creator%3A%22Doe%22");
    assert(bar && bar->rows.size() == 3);
    assert(bar->rows[1].label == "Sort" && bar->rows[2].label == "Type");
  }
  return 0;
}
