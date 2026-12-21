# Service status

What each network service can do in xanatoo today, as of 2026-12-01.
This page is the overview. Details are in the linked notes and in
`docs/dev/SERVICES.md`. Update the row whenever a client gains or loses a
feature.

Legend: **yes** works · **part** works with limits (see the notes) · **no**
not implemented · **n/a** the service has no such thing · **?** not
checked.

## Overview

| Service | Read | Search | Subscribe | Post / reply | Account / login | Browser build |
|---|---|---|---|---|---|---|
| Web pages (reader view) | yes | part | yes | no | part | part |
| RSS / Atom feeds | yes | part | yes | n/a | no | part |
| Wikipedia | yes | yes | no | no | no | yes |
| Hacker News | yes | yes | yes | no | no | yes |
| Reddit | part | part | yes | no | part | no |
| Lemmy / PieFed | yes | part | yes | no | no | yes |
| Mastodon | part | part | no | no | no | yes |
| Threads | part | part | no | no | part | no |
| ActivityPub (generic) | part | no | no | no | no | no |
| Bluesky | yes | yes | yes | no | no | yes |
| Nostr | yes | part | yes | yes | yes | yes |
| Matrix | part | part | no | no | part | yes |
| Usenet / NNTP | yes | no | no | no | no | no |
| Discourse | yes | no | yes | no | no | part |
| Lobsters | yes | no | yes | no | no | no |
| 4chan | yes | no | yes | no | no | no |
| Stack Exchange | yes | no | yes | no | no | yes |
| Flarum | yes | no | yes | no | no | part |
| LessWrong | yes | yes | yes | no | no | no |
| Digg | yes | yes | yes | no | no | no |
| GitHub / GitLab | yes | yes | no | no | no | yes |
| YouTube | part | yes | no | no | no | no |
| PeerTube / Odysee / Dailymotion / media.ccc.de | yes | yes | no | no | no | yes |
| Internet Archive | yes | yes | no | n/a | no | yes |
| Wayback Machine | yes | no | no | n/a | n/a | no |
| MEGA (public links) | yes | n/a | no | n/a | no | no |
| Ebooks (Standard Ebooks, Gutenberg, EPUB) | yes | yes | no | n/a | n/a | part |
| Gemini | yes | n/a | no | part | yes | no |
| Gopher / Finger / Spartan / Nex | yes | part | no | no | n/a | no |

"Browser build" means the WebAssembly edition. It reads only sites that
send CORS headers and has no raw sockets (`docs/PORTS.md` "Network in the
browser"). The Windows builds have every native client (Winsock + Mbed TLS,
`docs/PORTS.md` "Network on Windows"), except what needs a subprocess: the
`headless:` bot-wall fetch.
Measured CORS (2026-12-05): Mastodon, GitHub / GitLab / Codeberg,
archive.org, Stack Exchange and Bluesky send
`Access-Control-Allow-Origin: *`. Discourse and Flarum depend on the
instance (meta.discourse.org, discourse.nixos.org and discuss.flarum.org do
not). Lobsters, Digg (its MCP endpoint and `clusters.json`), LessWrong
(allows only forum.effectivealtruism.org) and 4chan (only boards.4chan.org)
refuse. Nostr goes through the browser's WebSocket, which
has no CORS check.

Most clients are behind a CMake switch (`XANATOO_HN`, `XANATOO_NOSTR`, …;
all ON by default on the desktop builds).

## Notes per service

### Web pages and feeds

- **Read:** any http(s) page as a reader view. Bylines, `<time>` dates,
  footnotes, tables and images are mapped (`docs/dev/CONTENT.md`).
  RSS 2.0, RSS 1.0 and Atom feeds work; RFC 4685 threading is not read.
- **Search:** the search bar's engines (DuckDuckGo html, Marginalia, Wiby,
  arXiv, Flickr tags, …; `docs/SEARCH.md`). There is no "search this site"
  for hosts without OpenSearch, and no result paging.
- **Login:** opt-in cookie jar and `--import-cookies` for signed-in pages.
  There are no forms or JavaScript.
- **Browser build:** only CORS-enabled sites are readable; a CORS proxy is
  still open.

### Hacker News

The read-only client shows front page lists, items with the whole comment
tree and user profiles with paged submissions and comments. Algolia supplies
search and profile activity. Replies open the Reply panel as a mockup.
Nothing is sent.

### Reddit

- **Read:** subreddits, posts and comments through the public `.json`
  endpoints. Anonymous requests are often refused with 403, so it
  depends on Reddit.
- **Login:** optional script-app OAuth credentials
  (`XANATOO_REDDIT_CLIENT_ID` / `…_SECRET`) or imported cookies.
- **Search:** through the RSS search feed. Reddit is ending its RSS feeds
  (announced for 2026-11-13).
- `r/sub` in bodies is not linked yet.

### Lemmy and PieFed

Read-only through API v3 (PieFed's `/api/alpha`): communities, users,
posts, comments, the federated feed. The Lemmy Explorer panel discovers
instances, communities and people. Search uses lemmy.world only.
**Unsupported:** Lemmy 1.0 servers that only speak API v4.

### Mastodon, Threads and ActivityPub

- **Mastodon:** profiles, statuses with their context, hashtag timelines,
  trending tags. Media attachments are links only. Servers may refuse
  anonymous timelines. Account and hashtag search (`/api/v2/search`) is
  not done; the `mt` keyword opens a tag timeline.
- **Threads:** profiles and keyword search need an official API token
  (`XANATOO_THREADS_ACCESS_TOKEN`). Without one, profiles fall back to
  what mastodon.social received over federation.
- **ActivityPub:** anonymous reads of actors, outboxes and objects. Servers
  that require signed fetches refuse them.

### Bluesky

Read-only: profiles and their tabs, post threads, custom feeds, hashtags,
search. No login, no posting.

### Nostr

- **Read:** notes, threads, profiles, NIP-29 public groups, recent notes.
  Events are cached in `nostr.sqlite` with signature checks.
- **Post:** kind-1 notes, replies (NIP-10, NIP-C7 group chat, NIP-22
  comments), and NIP-17 direct messages from the Author menu.
- **Private messages:** `nostr:messages` reads the gift-wrapped DMs sent
  to the active account. It answers NIP-42 AUTH on the account's inbox
  relays. "Publish inbox" creates a kind-10050 inbox list.
- **Accounts:** local signing keys (NIP-49 encrypted, or without a
  password) and watch-only public keys.
- **Search:** only over the local cache (Nostr Explorer). There is no
  relay search (NIP-50).
- **Not done:** `naddr` addressable events (long-form articles), NIP-65
  relay lists, NIP-46 remote signers, group membership, joining and
  private groups, reactions, reposts and zaps. NIP-42 AUTH is used only
  for reading DMs. AUTH on a recipient-only relay and "Publish inbox" have
  not been tried against live relays yet (`docs/NOSTR.md`).
- **Browser build:** relays are reached through the browser's WebSocket.
  Signatures, accounts, posting and the event cache work as on the desktop
  (libsecp256k1 and SQLite built for WASM; the cache and keys live in
  IndexedDB). Automatic relay discovery cannot see DNS results, so it skips
  only local-looking host names and private IP literals. Posting, DMs and
  AUTH have not been tried in a browser yet.

### Matrix

- **Read without an account:** the public room directory of a server,
  room summaries, profiles. Rooms with `world_readable` history need an
  access token.
- **Login:** a homeserver and access token (Credentials dialog). With
  them, room messages, spaces and directory search work.
- **Not done:** registering, logging in by password, joining rooms,
  sending, end-to-end encrypted rooms (encrypted events show as
  placeholders). The Author menu's Send Message hands Matrix users to
  `matrix.to`.

### Usenet / NNTP

Read-only: servers, hierarchies, groups, threads, articles, MIME bodies.
`nntps:` verifies certificates. **Not done:** AUTHINFO, posting,
`STARTTLS`, a newsrc or read marks, subscriptions to groups, charsets
other than UTF-8 and Latin-1 (`docs/NNTP.md`).

### Forums: Discourse, Lobsters, 4chan, Stack Exchange, Flarum, LessWrong, Digg

Read-only listings, threads and (where the site has them) user pages; all
listings can be subscribed to. Search engines exist for LessWrong and
Digg only. **Not done:** accounts, posting, public-inbox
(lore.kernel.org) (`docs/FORUMS.md`).

### GitHub and GitLab

Read-only and anonymous: file trees, file previews (256 KiB), README and
license, issues and merge requests with their discussions, releases, tags,
project search, raw file downloads (`git:`). Anonymous API rate limits
apply; GitLab means gitlab.com only.

### Video

- **YouTube:** channels, playlists, video pages with comments and
  replies, video search, through the unofficial InnerTube API. **Not
  done:** Shorts and Live tabs, recommendations, channel and playlist
  results in search, login (`docs/YOUTUBE.md`).
- **PeerTube, Odysee, Dailymotion, media.ccc.de:** videos, channels,
  search, comments. Odysee comments are in top order only; Dailymotion
  comments are untested. **Not done:** Piped, Rumble, Vimeo, Bilibili
  (`docs/VIDEO_SITES.md`).
- Playback is the built-in player (`docs/dev/CONTENT.md`).

### Archives, files and books

- **Internet Archive:** items and collections with metadata and files,
  `ia` search.
- **Wayback Machine:** snapshots of a page (View → Old Version).
- **MEGA:** public file and folder links, decrypted downloads. No account.
- **Ebooks:** the Standard Ebooks catalogue, Gutenberg (Gutendex search),
  any `.epub` link, opened through the EPUB import.

### Small net

- **Gemini:** pages, input prompts, TOFU certificate pins (Certificates
  panel), client certificates as identities (Identities panel). Posting
  is "part": sites that take posts through input prompts (status 10)
  work, Titan uploads are not done.
- **Gopher, Finger, Spartan, Nex:** read. Gopher type-7 search and Spartan
  input lines send queries. Gopher binary items download.

## Authors across services

Bylines become `Metadata` records with `rel=author` fields
(`docs/AUTHORS.md`), so every service above that shows an author name
gets the Author menu (Open Profile, Copy Author Ref, Copy Name, Next /
Previous by Author) and a per-author TTS voice.

- **Send Message:** Nostr authors get a NIP-17 DM in the Reply panel;
  `mailto:` authors (Usenet, feeds) go to the mail client; Matrix users to
  `matrix.to`. Other services have no message action.
- **Profiles:** author names link to their profile on the service; where
  xanatoo has a native profile view (for example HN, Lemmy, Mastodon,
  Bluesky, Nostr, Matrix, Stack Exchange, LessWrong) it opens natively.
