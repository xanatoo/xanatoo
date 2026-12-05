# Social and the Fediverse

[← Directory](../directory.md)

## What is actually open

| Platform | Reading without an account | In xanatoo |
|----------|----------------------------|------------|
| Mastodon | Public REST API and RSS | ✔ native `mastodon:` ([start here](../../docs/services/mastodon.md)) |
| ActivityPub | Public actors, posts and collections | ✔ native `activitypub:` ([start here](../../docs/services/activitypub.md)) |
| Threads | Federated profiles where available | ✔ native `threads:` ([start here](../../docs/services/threads.md)) |
| Bluesky | RSS per profile; open AT-protocol API (`public.api.bsky.app`) | ✔ native `bsky:` ([start here](../../docs/services/bluesky.md)) |
| Lemmy | RSS per community; JSON API v3 | ✔ native `lemmy:` |
| Reddit | `.rss` / `.json` (rate limited) | ✔ native `reddit:` |
| Tumblr | RSS per blog | ✔ feeds |
| Pixelfed | Atom per user | ✔ feeds |
| Flickr | public photo feeds by tag / user | ✔ feeds |
| Pinterest | RSS per profile | ✔ feeds |
| YouTube | Atom per channel | ✔ feeds |
| Medium, Substack, DEV | RSS per author / tag | ✔ feeds |
| Telegram | public channels as web pages (`t.me/s/name`) | ✔ web page |
| Twitter / X | public frontends via [xnotme.com](https://xnotme.com/) (no account) | ✔ native `twitter:` ([start here](../../docs/services/twitter.md)); older reader [fxtwitter:](../../docs/services/fxtwitter.md) |
| **Instagram** | none — login wall, no public feed, API needs a business app review | ✘ |
| **TikTok** | none — no feeds, JavaScript-only pages | ✘ |

For the two ✘ platforms the practical route is the account owner's own
feed: most organisations also post to Mastodon, Bluesky or YouTube (see below).

## X

- [@ID_AA_Carmack](twitter:ID_AA_Carmack) · [@NASA](twitter:NASA) · [one post](twitter:jack/status/20)
- The older reader, popular posts only: [fxtwitter:ID_AA_Carmack](fxtwitter:ID_AA_Carmack)

## Mastodon: hashtags

- [#scifi](mastodon:mastodon.social/tags/scifi) · [#space](mastodon:mastodon.social/tags/space) · [#photography](mastodon:mastodon.social/tags/photography)
- [#linux](mastodon:fosstodon.org/tags/linux) · [#programming](mastodon:hachyderm.io/tags/programming) · [#browser](mastodon:social.vivaldi.net/tags/browser) · [#fediverse](mastodon:chaos.social/tags/fediverse)

## Mastodon: people and accounts

- [Eugen Rochko (Mastodon founder)](mastodon:mastodon.social/@Gargron)
- [Mastodon project](mastodon:mastodon.social/@Mastodon)

## Bluesky

Native: [feeds, hashtags and accounts](../../docs/services/bluesky.md). As RSS:

- [Bluesky team](https://bsky.app/profile/bsky.app/rss)
- [NPR](https://bsky.app/profile/npr.org/rss) · [The Onion](https://bsky.app/profile/theonion.com/rss)

## Lemmy and Reddit

- [Lemmy: technology](lemmy:lemmy.world/c/technology) · [space](lemmy:lemmy.world/c/space) · [Linux](lemmy:lemmy.ml/c/linux) · [Ask Lemmy](lemmy:lemmy.world/c/asklemmy)
- [r/scifi](reddit:r/scifi/) · [r/printSF](reddit:r/printSF/) · [r/Fantasy](reddit:r/Fantasy/) · [r/space](reddit:r/space/) · [r/programming](reddit:r/programming/) · [r/oldschoolcool](reddit:r/oldschoolcool/)
- [Hacker News](hn:) · [Lobsters](https://lobste.rs/rss) · [Tildes](https://tildes.net/) · [Slashdot](https://slashdot.org/slashdot.rss) · [MetaFilter](https://www.metafilter.com/rss.xml)

## Tumblr, Pixelfed, Medium, DEV

- [Tumblr staff](https://staff.tumblr.com/rss)
- [Pixelfed: dansup](https://pixelfed.social/users/dansup.atom)
- [Medium: science fiction](https://medium.com/feed/tag/science-fiction) · [Evan Williams](https://medium.com/feed/@ev)
- [DEV Community](https://dev.to/feed)
- [Product Hunt](https://www.producthunt.com/feed)

## Pictures

- [Flickr: public photos](https://api.flickr.com/services/feeds/photos_public.gne?format=atom)
- [Flickr: tag nasa](https://www.flickr.com/services/feeds/photos_public.gne?tags=nasa&format=rss2) · [tag scifi](https://www.flickr.com/services/feeds/photos_public.gne?tags=scifi&format=rss2) · [tag retro](https://www.flickr.com/services/feeds/photos_public.gne?tags=retrocomputing&format=rss2)
- [DeviantArt: sci-fi](https://backend.deviantart.com/rss.xml?q=scifi) · [concept art](https://backend.deviantart.com/rss.xml?q=concept+art)
- [Pinterest staff](https://www.pinterest.com/pinterest/feed.rss)
- [Behance: projects](https://www.behance.net/feeds/projects)
- [Wikimedia Commons: picture of the day](https://commons.wikimedia.org/w/api.php?action=featuredfeed&feed=potd&feedformat=atom)

## Messaging, forums, Q&A

- [Telegram: Telegram News](https://t.me/s/telegram) — a public channel as a web page
- [Stack Overflow](feed:https://stackoverflow.com/feeds) · [Unix & Linux](feed:https://unix.stackexchange.com/feeds) · [Science Fiction & Fantasy](feed:https://scifi.stackexchange.com/feeds) · [Retrocomputing](feed:https://retrocomputing.stackexchange.com/feeds)
- [GitHub: torvalds](https://github.com/torvalds.atom) · [Linux tags](https://github.com/torvalds/linux/tags.atom)
- [Nostr: recent notes](nostr:recent)
