# Services

Every site and protocol xanatoo reads **natively** — through its API or its
own protocol, not by scraping web pages. The *Services* menu is the quick
way in; this page is the long version, with more entry points and a
directory page for each protocol that runs on many hosts.

None of these clients log in, post or vote: they read public data only.
An entry the build left out (no TLS, no video support, …) still opens its
directory page, but its links say what is missing.

## Reference

- [Wikipedia](wikipedia:Main_Page) — any article: `wikipedia:Title`; another language: `wikipedia:de:Title`, `wikipedia:fr:Title`, …
- [Internet Archive](ia:prelinger) — items and collections as `ia:ID`: [Prelinger films](ia:prelinger) · [Computer Chronicles](ia:computerchronicles) · [NASA](ia:nasa) · [old-time radio](ia:oldtimeradio)
- [PubMed Central](pmc:PMC3257301) — open-access journal articles as `pmc:PMCID` (or `pmc:pmid:N`, `pmc:doi:10.…`), with figures, from the PMC Open Access copy; PMC / Europe PMC article links open here too; search with `pmc words`
- MEGA — public file and folder links (`https://mega.nz/file/…#…`, `…/folder/…#…`) open as `mega:` pages and download decrypted; no account
- **Wayback Machine** — `wayback:URL` shows the newest archived copy, `wayback:YYYYMMDD/URL` the one nearest that date (View → *Old Version*). Example: [xanadu.com in 1999](wayback:19990101/http://www.xanadu.com/)
- **Headless browser** — `headless:URL` loads a page with an installed Chromium off-screen (`nix profile install nixpkgs#chromium`); offered when a site's bot check blocks a page
- [Standard Ebooks](https://standardebooks.org/ebooks) and more in [Books and long reads](books.md) — EPUBs open as documents

## Repositories

- [GitHub](github:) · [xanatoo](github:xanatoo/xanatoo) — enter `github:owner/repo`.
- [GitLab](gitlab:) · [GitLab project](gitlab:gitlab-org/gitlab) — enter `gitlab:group/project`, including any subgroups.

Search for projects in the service strip or use it to switch between files,
issues and pull or merge requests. **About** shows the README and license.
**Releases** shows release notes and downloads, and **Tags** links to tagged file trees.
Open a file to preview it or choose **Download** to save it. To browse a branch,
tag or commit, append `/tree?ref=REVISION` on GitHub or `/-/tree?ref=REVISION`
on GitLab. Encode a slash in a revision as `%2F`.

### Download a file at a revision

Paste a `git:` address to open the download prompt. The file is streamed
directly from the host.

- [GitHub README](git:github.com/xanatoo/xanatoo?path=README.md) · `git:github.com/OWNER/REPO?path=PATH&ref=REVISION`
- [GitLab README](git:gitlab.com/gitlab-org/gitlab?path=README.md) · `git:gitlab.com/GROUP/PROJECT?path=PATH&ref=REVISION`
- [Radicle file at a commit](git:radicle/seed.radicle.dev/rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5?path=systemd/radicle-httpd.service&ref=570a7eb141b6ba001713c46345d79b6fead1ca15) · `git:radicle/SEED/rad:RID?path=PATH&ref=COMMIT`

On GitHub and GitLab, omit `ref` for the default branch or supply a branch,
tag, or commit SHA. Radicle requires an HTTPS seed serving the repository
and a full 40-digit commit SHA. Percent-encode special characters in query
values, for example `%20` for a space and `%23` for a hash.

GitHub and GitLab also accept a full, 40-digit Git blob SHA in place of
the path and revision. The download is named after the SHA. The same bytes
can appear under different filenames and revisions.

- [GitHub blob](git:github.com/git/git?blob=665ce5f5a83647619fba9157fa9b0141ae8b228b)
- [GitLab blob](git:gitlab.com/gitlab-org/gitlab?blob=b0400317536e10b7c8895572f5b850693a113f16)

For content-addressed storage, keep the blob reachable from a branch or tag
so the host can continue serving it. Use `git hash-object FILE` in a SHA-1
repository to calculate the Git blob ID.

## News and forums

- [Hacker News](hn:) · [new](hn:newest) · [Ask HN](hn:ask) · [Show HN](hn:show)
- [Lobsters](lobsters:) · [newest](lobsters:newest) · [tag: programming](lobsters:t/programming)
- [Digg](digg:) · [Technology](digg:tech) · [Science](digg:science) · [AI](digg:ai) · [search: “graphics”](digg:search?query=graphics)
- [LessWrong](lesswrong:) · [search: “forecasting”](lesswrong:search?query=forecasting)
- [Reddit: r/popular](reddit:r/popular/) · [r/programming](reddit:r/programming/) · [r/space](reddit:r/space/) · [r/AskHistorians](reddit:r/AskHistorians/)
- [4chan](fourchan:) — board list, work-safe boards first; [/g/ technology](fourchan:g/) · [/sci/ science](fourchan:sci/)

Forum engines with many sites:

- [**Lemmy instances**](services/lemmy.md) — federated Reddit-like communities: 170 instances. Try [lemmy.world](lemmy:lemmy.world/) · [lemmy.ml/c/linux](lemmy:lemmy.ml/c/linux)
- [**Discourse forums**](services/discourse.md) — 105 project and community forums. Try [NixOS](discourse:discourse.nixos.org) · [Python](discourse:discuss.python.org) · [Discourse Meta](discourse:meta.discourse.org)
- [**Flarum forums**](services/flarum.md) — Try [Flarum Community](flarum:discuss.flarum.org)
- [**Stack Exchange sites**](services/stackexchange.md) — all 183 Q&A sites. Try [Stack Overflow](stackexchange:stackoverflow.com) · [Unix & Linux](stackexchange:unix.stackexchange.com) · [Mathematics](stackexchange:math.stackexchange.com)
- [**Usenet servers**](usenet.md) — newsgroups over NNTP: [Gmane mailing lists](news://news.gmane.io/gmane.*) · [Tildeverse](news://news.tilde.club/)

## Social and chat

- **X** — any account as `twitter:HANDLE` (through [xnotme.com](https://xnotme.com/), no account needed), a post as `twitter:HANDLE/status/ID`. The older embed / FxTwitter reader is `fxtwitter:HANDLE`. x.com links open natively. Try [@ID_AA_Carmack](twitter:ID_AA_Carmack) · [@NASA](twitter:NASA)
- [**Bluesky**](services/bluesky.md) — feeds, hashtags and accounts to start with; any account as `bsky:HANDLE`. Try [Discover](bsky:bsky.app/feed/whats-hot) · [Science](bsky:bossett.social/feed/for-science) · [#astronomy](bsky:hashtag/astronomy) · [@bsky.app](bsky:bsky.app)
- [**Nostr**](services/nostr.md) — people, public groups, publications and apps. Try [recent notes](nostr:recent) · [discover groups](nostr:groups)
- [**Matrix homeservers**](services/matrix.md) — public room directories and rooms: [matrix.org](matrix:directory/matrix.org) · [Matrix HQ](matrix:r/matrix-hq:matrix.org)
- [**Mastodon**](services/mastodon.md) — hashtag timelines, creators, projects, and newsrooms. Try [#Bookstodon](mastodon:mastodon.social/tags/bookstodon) · [Julia Evans](mastodon:social.jvns.ca/@b0rk)
- [**Threads**](services/threads.md) — topic searches, creators, and publications on Threads.
- [**ActivityPub**](services/activitypub.md) — hashtag timelines, creators, and communities across the fediverse.
- Mastodon, Pixelfed and other fediverse accounts publish feeds: see [Social and the Fediverse](directory/social.md)

## Video

- [media.ccc.de](mediaccc:) — the Chaos Computer Club's free archive of
  conference talks, from the Chaos Communication Congress to FOSDEM and
  hundreds of smaller events, every recording free to watch and download:
  [recent talks](mediaccc:) · [all conferences](mediaccc:conferences) ·
  [39C3](mediaccc:c/39c3) · [38C3](mediaccc:c/38c3) · [Camp 2023](mediaccc:c/camp2023) ·
  [GPN 24](mediaccc:c/gpn24) · [FrOSCon 2025](mediaccc:c/froscon2025) ·
  [search: “rust”](mediaccc:search?q=rust) (search keyword `ccc`)
- [**PeerTube instances**](services/peertube.md) — 1,200 federated video servers by language. Try [Blender](peertube:video.blender.org) · [Framatube](peertube:framatube.org) · [TILvids](peertube:tilvids.com) · search everything with [SepiaSearch](peertube:sepiasearch.org/search?search=linux) (keyword `pt`)
- [**YouTube channels**](services/youtube.md) — a directory of channels by topic. Open any channel with `youtube:@handle` or search with the `yt` keyword.
- [Odysee](odysee:search?s=linux) — LBRY's video site: `odysee:@channel:N`, `odysee:search?s=WORDS`
- [Dailymotion](dailymotion:search?search=documentary) — `dailymotion:user/NAME`, `dailymotion:search?search=WORDS`
- More channels as feeds, podcasts and archive films: [Video and podcasts](directory/media.md); how playback works: [Video](video.md)

Video pages have **▶ Play** (the Media panel) where the build has a decoder,
and *Watch with mpv* links otherwise.

## The small net

Protocols older or simpler than the web, each with its own directory of hosts:

- [**Gemini capsules**](services/gemini.md) — TLS, gemtext, a lively community: [geminiprotocol.net](gemini://geminiprotocol.net/) · [Kennedy search](gemini://kennedy.gemi.dev/)
- [**Gopher holes**](services/gopher.md) — the 1991 menu protocol: [Floodgap](gopher://gopher.floodgap.com/1/) · [Gopherpedia](gopher://gopherpedia.com/1/)
- [**Spartan hosts**](services/spartan.md) — Gemini without TLS: [spartan.mozz.us](spartan://spartan.mozz.us/)
- [**Nex hosts**](services/nex.md) — the tiniest of them: [Nightfall City](nex://nightfall.city/)
- [**Finger hosts**](finger.md) — user `.plan` notes: [tilde.town](finger://tilde.town/) · [plan.cat](finger://reiver@plan.cat)
- [**Usenet servers**](usenet.md) — newsgroups (also listed under forums)

## Directories of HTML sites

Everything that is not its own protocol is an ordinary web page, read in
reader mode, or a feed:

- [Directory](directory.md) — a hand-made link directory by topic: blogs, news, science, tech, culture, games, the old web
- [Feeds](feeds.md) — RSS and Atom; `feed:https://site/` finds any page's feed
- [Books and long reads](books.md) — ebooks, Project Gutenberg, Standard Ebooks
- [Search](directory/search.md) — the location bar's search keywords (`w`, `hn`, `pt`, `ccc`, `yt`, `ia`, …)

## Typing addresses

**Ctrl+L** takes any of the address forms above. Most web links to these
sites (`https://lemmy.world/c/…`, `https://media.ccc.de/v/…`,
`https://stackoverflow.com/questions/…`, a PeerTube `/w/` link, …) open in
the native view by themselves; View → *Web Page* shows the site's own HTML.
