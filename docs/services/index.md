# Services

Every site and protocol xanatoo reads **natively** — through its API or its
own protocol, not by scraping web pages. The *Services* menu is the quick
way in; each client has its own page here.

None of these clients log in, post or vote: they read public data only.
An entry the build left out (no TLS, no video support, …) still opens its
page, but its links say what is missing.

## Reference

- [Wikipedia](wikipedia.md) — `wikipedia:Title`, `wikipedia:de:Title`
- [Internet Archive](archive.md) — `ia:ID`
- [PubMed Central](pmc.md) — `pmc:PMCID`, `pmc:pmid:N`, `pmc:doi:10.…`
- [MEGA](mega.md) — public `mega:` file and folder links
- [Wayback Machine](wayback.md) — `wayback:URL`, `wayback:YYYYMMDD/URL`
- [Headless browser](headless.md) — `headless:URL` when a bot check blocks a page
- [Sitemaps](sitemap.md) — `sitemap:host`
- [Standard Ebooks](https://standardebooks.org/ebooks) and more in [Books and long reads](../../examples/books.md)

## Repositories

- [GitHub](github.md) — `github:owner/repo`
- [GitLab](gitlab.md) — `gitlab:group/project`
- [Git file download](git.md) — `git:host/owner/repo?path=PATH`

## News and forums

- [Hacker News](hn.md) — `hn:`
- [Lobsters](lobsters.md) — `lobsters:`
- [Digg](digg.md) — `digg:`
- [LessWrong](lesswrong.md) — `lesswrong:`
- [Reddit](reddit.md) — `reddit:r/…`
- [4chan](fourchan.md) — `fourchan:`
- [Lemmy instances](lemmy.md)
- [Discourse forums](discourse.md)
- [Flarum forums](flarum.md)
- [Stack Exchange sites](stackexchange.md)
- [Usenet servers](usenet.md)

## Social and chat

- [X (twitter:)](twitter.md) — accounts and posts through xnotme.com
- [FxTwitter](fxtwitter.md) — the older embed reader
- [Bluesky](bluesky.md) — `bsky:HANDLE`
- [Nostr](nostr.md) — `nostr:recent`, people and groups
- [Matrix homeservers](matrix.md) — `matrix:directory/server`
- [Mastodon](mastodon.md)
- [Threads](threads.md)
- [ActivityPub](activitypub.md)
- More feeds and web links: [Social and the Fediverse](../../examples/directory/social.md)

## Video

- [media.ccc.de](mediaccc.md) — `mediaccc:`
- [PeerTube instances](peertube.md) — `peertube:HOST`
- [YouTube channels](youtube.md) — `youtube:@handle`
- [Odysee](odysee.md) — `odysee:@channel:N`, `odysee:search?s=WORDS`
- [Dailymotion](dailymotion.md) — `dailymotion:user/NAME`, `dailymotion:search?search=WORDS`
- More channels as feeds: [Video and podcasts](../../examples/directory/media.md); playback: [Video](../../examples/video.md)

Video pages have **▶ Play** (the Media panel) where the build has a decoder,
and *Watch with mpv* links otherwise.

## The small net

- [Gemini capsules](gemini.md) — `gemini://`
- [Gopher holes](gopher.md) — `gopher://`
- [Spartan hosts](spartan.md) — `spartan://`
- [Nex hosts](nex.md) — `nex://`
- [Finger hosts](finger.md) — `finger://`
- [Usenet servers](usenet.md) — `news://`

## Directories of HTML sites

- [Directory](../../examples/directory.md) — links by topic
- [Feeds](../../examples/feeds.md) — RSS and Atom; `feed:https://site/` finds a page's feed
- [Books and long reads](../../examples/books.md)
- [Search](../../examples/directory/search.md) — location-bar keywords (`w`, `hn`, `pt`, `ccc`, `yt`, `ia`, …)

## Typing addresses

**Ctrl+L** takes any of the address forms above. Most web links to these
sites open in the native view by themselves (unless Preferences →
*Open services in native views* is off); the URL bar's **Native view**
toggle shows the site's own HTML, and links on it stay there. A scheme with nothing after it (`twitter:`, `lemmy:`,
`gemini://`) opens that service's page here, or a live home when the
client already has one (`hn:`, `reddit:`, `bsky:`, `github:`).
