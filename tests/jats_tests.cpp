// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for JATS articles (jats.hpp): detection and the mapping to
// HTML and on to documents. Part of xanatoo_tests (test_jats is called from
// unit_tests.cpp).

#include "xanatoo/jats.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/pmc.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

namespace {
using namespace xanatoo;

bool has(const std::string& s, std::string_view needle) {
  return s.find(needle) != std::string::npos;
}

constexpr std::string_view kArticle = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE article PUBLIC "-//NLM//DTD JATS (Z39.96) Journal Publishing DTD v1.3 20210610//EN" "JATS-journalpublishing1-3.dtd">
<article xmlns:mml="http://www.w3.org/1998/Math/MathML" xmlns:xlink="http://www.w3.org/1999/xlink" article-type="research-article" dtd-version="1.3">
<front>
<journal-meta><journal-title-group><journal-title>Philosophies</journal-title></journal-title-group><issn>2409-9287</issn></journal-meta>
<article-meta>
<article-id pub-id-type="doi">10.3390/x11050161</article-id>
<title-group><article-title>On <italic>Things</italic> &amp; Stuff</article-title></title-group>
<contrib-group>
<contrib contrib-type="author"><name><surname>Doe</surname><given-names>Jane</given-names></name><xref ref-type="aff" rid="af1">1</xref></contrib>
<contrib contrib-type="author"><collab>The Team</collab></contrib>
<contrib contrib-type="editor"><name><surname>Ed</surname><given-names>Itor</given-names></name></contrib>
</contrib-group>
<aff id="af1"><label>1</label>Dept. of Things, Some University</aff>
<pub-date pub-type="epub"><year>2026</year></pub-date><volume>11</volume><issue>5</issue><elocation-id>161</elocation-id>
<permissions><license><license-p>CC BY</license-p></license></permissions>
<abstract><p>We look at things.</p></abstract>
<kwd-group><kwd>things</kwd><kwd>stuff</kwd></kwd-group>
</article-meta>
</front>
<body>
<sec id="s1"><label>1.</label><title>Introduction</title>
<p>See <xref ref-type="bibr" rid="B1">[1]</xref> and <xref ref-type="fig" rid="f1">Figure 1</xref>, where <inline-formula><mml:math id="m1"><mml:semantics><mml:mi>x</mml:mi><mml:annotation encoding="application/x-tex">x^2</mml:annotation></mml:semantics></mml:math></inline-formula> grows.</p>
<disp-formula id="e1"><label>(1)</label><alternatives><tex-math><![CDATA[\documentclass{article}\begin{document}$$E = mc^2$$\end{document}]]></tex-math><mml:math><mml:mi>E</mml:mi></mml:math></alternatives></disp-formula>
<list list-type="order"><list-item><p>first</p></list-item><list-item><p>second</p></list-item></list>
<sec id="s1-1"><title>Details</title><p>Deeper.</p></sec>
<fig id="f1"><label>Figure 1</label><caption><title>A figure.</title><p>Its legend.</p></caption><graphic xlink:href="fig1.png"/></fig>
<table-wrap id="t1"><label>Table 1</label><caption><p>Numbers.</p></caption>
<table><thead><tr><th>a</th><th>b</th></tr></thead><tbody><tr><td colspan="2">1</td></tr></tbody></table>
<table-wrap-foot><fn><p>A note.</p></fn></table-wrap-foot></table-wrap>
</sec>
</body>
<back>
<ack><p>Thanks.</p></ack>
<ref-list>
<ref id="B1"><label>1.</label><element-citation publication-type="journal"><person-group person-group-type="author"><name><surname>Smith</surname><given-names>A.</given-names></name><etal/></person-group><article-title>A paper</article-title><source>J. Things</source><year>2020</year><volume>3</volume><issue>2</issue><fpage>10</fpage><lpage>20</lpage><pub-id pub-id-type="doi">10.1000/xyz</pub-id></element-citation></ref>
<ref id="B2"><label>2.</label><mixed-citation>Jones B. Another. doi: 10.1000/abc.</mixed-citation><ext-link ext-link-type="doi" xlink:href="10.1000/abc"/><ext-link ext-link-type="google-scholar" xlink:href="title=Another"/></ref>
</ref-list>
</back>
</article>
)";

void test_jats_detection() {
  EXPECT(path_uses_jats("a/PMC123.nxml"));
  EXPECT(path_uses_jats("x.JATS"));
  EXPECT(!path_uses_jats("x.xml"));
  EXPECT(looks_like_jats(kArticle));
  // Europe PMC: no DOCTYPE, but <front>.
  EXPECT(looks_like_jats("<?xml version=\"1.0\"?><article article-type=\"x\"><front><article-meta/></front></article>"));
  EXPECT(looks_like_jats("<article dtd-version=\"1.2\"><body/></article>"));
  EXPECT(!looks_like_jats("<doc title=\"x\"><article><p>native</p></article></doc>"));
  EXPECT(!looks_like_jats("<article><p>bare</p></article>"));
  EXPECT(!looks_like_jats("<?xml version=\"1.0\"?><rss><channel/></rss>"));
  EXPECT(!looks_like_jats(""));
}

void test_jats_html() {
  const std::string h = jats_to_html(kArticle);
  EXPECT(has(h, "<title>On Things &amp; Stuff</title>"));
  EXPECT(has(h, "<h1>On <i>Things</i> &amp; Stuff</h1>"));
  EXPECT(has(h, "<p>Jane Doe, The Team</p>"));  // no editor
  EXPECT(has(h, "<sup>1</sup> Dept. of Things, Some University"));
  EXPECT(has(h, "Philosophies 2026, 11(5): 161 <a href=\"https://doi.org/10.3390/x11050161\">"));
  EXPECT(has(h, "<h2>Abstract</h2><p>We look at things.</p>"));
  EXPECT(has(h, "<b>Keywords:</b> things; stuff"));
  EXPECT(!has(h, "CC BY"));
  EXPECT(has(h, "<section id=\"s1\">"));
  EXPECT(has(h, "<h2>1. Introduction</h2>"));
  EXPECT(has(h, "<h3>Details</h3>"));
  EXPECT(has(h, "<a href=\"#B1\">[1]</a>"));
  EXPECT(has(h, "<a href=\"#f1\">Figure 1</a>"));
  EXPECT(has(h, "<math id=\"m1\"><semantics>"));
  EXPECT(has(h, "<div id=\"e1\"><script type=\"math/tex; mode=display\">E = mc^2</script><p>(1)</p></div>"));
  EXPECT(has(h, "<ol><li><p>first</p></li>"));
  EXPECT(has(h, "<figure id=\"f1\"><img src=\"fig1.png\"><figcaption><b>Figure 1.</b> <b>A figure.</b> <span>Its legend.</span> </figcaption></figure>"));
  EXPECT(has(h, "<div id=\"t1\"><p><b>Table 1.</b> <span>Numbers.</span> </p>"));
  EXPECT(has(h, "<td colspan=\"2\">1</td>"));
  EXPECT(has(h, "<h2>Acknowledgments</h2>"));
  EXPECT(has(h, "<h2>References</h2>"));
  EXPECT(has(h, "<p id=\"B1\">1. Smith A., et al. (2020) A paper. <i>J. Things</i> 3(2): 10–20. <a href=\"https://doi.org/10.1000/xyz\">doi:10.1000/xyz</a></p>"));
  EXPECT(has(h, "doi: 10.1000/abc. <a href=\"https://doi.org/10.1000/abc\">DOI</a>"));
  EXPECT(!has(h, "google"));
}

void test_jats_document() {
  const Document doc = jats_document(kArticle);
  const std::string md = serialize_markup(doc);
  EXPECT(has(md, "# On *Things* & Stuff"));
  EXPECT(has(md, "Introduction"));
  EXPECT(has(md, "E = mc^2"));
  EXPECT(has(md, "x^2"));
  EXPECT(has(md, "fig1.png"));
  // parse_document routes by name and by content.
  EXPECT(has(serialize_markup(parse_document(kArticle, "a.nxml")), "Introduction"));
  EXPECT(has(serialize_markup(parse_document(kArticle, "a.xml")), "Introduction"));
}

void test_pmc_refs() {
  auto r = parse_pmc_ref("pmc:PMC3257301");
  EXPECT(r && r->id == "PMC3257301" && r->version == 0);
  r = parse_pmc_ref("pmc:3257301");
  EXPECT(r && r->id == "PMC3257301");
  r = parse_pmc_ref("PMC:pmc3257301.2");
  EXPECT(r && r->id == "PMC3257301" && r->version == 2);
  EXPECT(!parse_pmc_ref("pmc:"));
  EXPECT(!parse_pmc_ref("pmc:PMCabc"));
  EXPECT(!parse_pmc_ref("pmc:PMC1.0"));
  EXPECT(!parse_pmc_ref("PMC123"));
  PmcRef p5;
  p5.id = "PMC5";
  EXPECT_EQ(pmc_web_url(p5), "https://pmc.ncbi.nlm.nih.gov/articles/PMC5/");
  p5.version = 3;
  EXPECT_EQ(pmc_ref_string(p5), "pmc:PMC5.3");

  // By PubMed ID or DOI, through NCBI's ID converter.
  r = parse_pmc_ref("pmc:pmid:22253874");
  EXPECT(r && r->id.empty() && r->pmid == "22253874");
  EXPECT_EQ(pmc_ref_string(*r), "pmc:pmid:22253874");
  EXPECT_EQ(pmc_web_url(*r), "https://pubmed.ncbi.nlm.nih.gov/22253874/");
  EXPECT_EQ(pmc_idconv_url(*r), "https://pmc.ncbi.nlm.nih.gov/tools/idconv/api/v1/articles/"
                                "?tool=xanatoo&format=json&ids=22253874");
  r = parse_pmc_ref("pmc:doi:10.1371/journal.pone.0029262");
  EXPECT(r && r->id.empty() && r->doi == "10.1371/journal.pone.0029262");
  r = parse_pmc_ref("pmc:10.1002/(SICI)1097-4636(199706)35:4<x;2-#");
  EXPECT(!r);  // '<' is no DOI character here
  r = parse_pmc_ref("pmc:10.1002/(SICI)1097-4636;2-X#y");
  EXPECT(r && r->doi == "10.1002/(SICI)1097-4636;2-X#y");
  EXPECT_EQ(pmc_ref_string(*r), "pmc:doi:10.1002/(SICI)1097-4636;2-X#y");
  EXPECT_EQ(pmc_web_url(*r), "https://doi.org/10.1002/(SICI)1097-4636;2-X#y");
  EXPECT(has(pmc_idconv_url(*r), "&ids=10.1002/%28SICI%291097-4636%3B2-X%23y"));
  EXPECT(!parse_pmc_ref("pmc:pmid:"));
  EXPECT(!parse_pmc_ref("pmc:pmid:0"));
  EXPECT(!parse_pmc_ref("pmc:pmid:12a"));
  EXPECT(!parse_pmc_ref("pmc:doi:11.1/x"));
  EXPECT(!parse_pmc_ref("pmc:doi:10.1/"));
  EXPECT(!parse_pmc_ref("pmc:doi:10.1/a b"));
  EXPECT_EQ(pmc_idconv_pmcid(R"({"status":"ok","records":[{"doi":"10.1371/journal.pone.0030053",
      "pmcid":"PMC3253814","pmid":22253874,"requested-id":"22253874"}]})"), "PMC3253814");
  EXPECT_EQ(pmc_idconv_pmcid(R"({"status":"ok","records":[{"pmid":1,"requested-id":"1",
      "status":"error","errmsg":"Identifier not found in PMC"}]})"), "");
  EXPECT_EQ(pmc_idconv_pmcid(R"({"records":[{"pmcid": "PMC1/../x"}]})"), "");

  EXPECT_EQ(pmc_ref_from_web_url("https://pmc.ncbi.nlm.nih.gov/articles/PMC3257301/"), "pmc:PMC3257301");
  EXPECT_EQ(pmc_ref_from_web_url("https://www.ncbi.nlm.nih.gov/pmc/articles/PMC3257301"), "pmc:PMC3257301");
  EXPECT_EQ(pmc_ref_from_web_url("https://europepmc.org/article/PMC/PMC3257301"), "pmc:PMC3257301");
  EXPECT_EQ(pmc_ref_from_web_url("https://europepmc.org/article/PMC/3257301#x"), "pmc:PMC3257301");
  EXPECT_EQ(pmc_ref_from_web_url("https://www.ebi.ac.uk/europepmc/webservices/rest/PMC3257301/fullTextXML"), "pmc:PMC3257301");
  EXPECT_EQ(pmc_ref_from_web_url("https://pmc.ncbi.nlm.nih.gov/articles/PMC3257301/pdf/x.pdf"), "");
  EXPECT_EQ(pmc_ref_from_web_url("https://www.ebi.ac.uk/europepmc/webservices/rest/PMC3257301/references"), "");
  EXPECT_EQ(pmc_ref_from_web_url("https://europepmc.org/article/MED/22253597"), "");
  EXPECT_EQ(pmc_ref_from_web_url("https://example.org/articles/PMC1/"), "");

  EXPECT_EQ(pmc_latest_version(
                "<ListBucketResult><Prefix>PMC1.</Prefix><CommonPrefixes><Prefix>PMC1.1/</Prefix>"
                "</CommonPrefixes><CommonPrefixes><Prefix>PMC1.3/</Prefix></CommonPrefixes>"
                "<CommonPrefixes><Prefix>PMC1.2/</Prefix></CommonPrefixes></ListBucketResult>"),
            3);
  EXPECT_EQ(pmc_latest_version("<ListBucketResult><Prefix>PMC1.</Prefix><KeyCount>0</KeyCount></ListBucketResult>"), 0);
  EXPECT_EQ(pmc_xml_url("PMC1", 2), "https://pmc-oa-opendata.s3.amazonaws.com/PMC1.2/PMC1.2.xml");
  EXPECT_EQ(europepmc_xml_url("PMC1"), "https://www.ebi.ac.uk/europepmc/webservices/rest/PMC1/fullTextXML");

  // Figures resolve next to the article; PMC IDs open natively.
  const std::string md = serialize_markup(
      jats_document(kArticle, "https://pmc-oa-opendata.s3.amazonaws.com/PMC1.1/PMC1.1.xml"));
  EXPECT(has(md, "https://pmc-oa-opendata.s3.amazonaws.com/PMC1.1/fig1.png"));
  EXPECT(has(jats_to_html("<article><front><article-meta><article-id pub-id-type=\"pmcid\">PMC9</article-id>"
                          "<title-group><article-title>T</article-title></title-group></article-meta></front></article>"),
             "href=\"pmc:PMC9\""));
}

void test_jats_dump() {
  const char* f = std::getenv("XANATOO_JATS_DUMP");
  if (!f) return;
  std::ifstream in(f);
  std::stringstream ss;
  ss << in.rdbuf();
  std::printf("%s\n----\n%s\n", jats_to_html(ss.str()).c_str(),
              serialize_markup(jats_document(ss.str())).c_str());
}

}  // namespace

void test_jats(int& passed, int& failed) {
  g_passed = g_failed = 0;
  test_jats_detection();
  test_jats_html();
  test_jats_document();
  test_pmc_refs();
  test_jats_dump();
  passed += g_passed;
  failed += g_failed;
}
