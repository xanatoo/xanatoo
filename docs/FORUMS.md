# Forums (Discourse, Lobsters, 4chan, Stack Exchange, Bluesky, Flarum, LessWrong, Digg, X)

Read-only, local-only clients for discussion sites with public JSON APIs,
in the same shape as `hn:` and `lemmy:`: listings become a Thread of
`Article` entries (Header = title link, Caption = counts / author / time),
discussions a Thread of `Message` nodes. Digg groups news by event and
provides each post’s original sources. No accounts, no posting, no
cookies. Gated by `XANATOO_FORUMS` (default ON, needs a TLS backend; off in
the minimal port).

Code: `include/xanatoo/forums.hpp` (refs + document builders),
`src/forums.cpp` (refs, shared helpers), `src/forum_<site>.cpp` (pure JSON →
Document mappers), `src/forum_fetch.cpp` (the only network code: API URLs,
`forum_fetch`). Tested offline in `tests/forum_tests.cpp` with cut-down
recorded replies.

## Refs

| Ref | Shows |
|-----|-------|
| `discourse:HOST` | latest topics (`/top`, `/categories`, `/c/SLUG/ID`; `?page=N`) |
| `discourse:HOST/t/SLUG/ID[?page=N]` | topic (also `/t/ID`; `/t/SLUG/ID/N` opens the page with post N) |
| `lobsters:` | hottest stories (`newest`, `active`, `t/TAG`, `~USER/stories`; `?page=N`) |
| `lobsters:s/ID` | story + comments |
| `fourchan:` | board list (work-safe boards first) |
| `fourchan:BOARD/` | board catalog with thumbnails |
| `fourchan:BOARD/thread/NO` | thread |
| `stackexchange:HOST` | recent questions of a site (`/questions/tagged/TAG`; `?page=N`) |
| `stackexchange:HOST/questions/ID[?page=N]` | question, answers by votes, comments |
| `stackexchange:HOST/users/ID[?page=N]` | profile and the user's questions and answers by votes |
| `bsky:HANDLE[?cursor=C]` | author feed (handle or `did:plc:…`), profile on top; posts and the author's own threads |
| `bsky:HANDLE/replies` · `/media` · `/feeds` | profile tabs: with replies, with pictures or video, the custom feeds it publishes (getActorFeeds) |
| `bsky:HANDLE/post/RKEY` | post thread: parents, the post, replies |
| `bsky:HANDLE/feed/RKEY[?cursor=C]` | custom feed (feed generator), its name and creator on top |
| `bsky:hashtag/TAG[?cursor=C]` | top posts with `#TAG` (TAG percent-encoded) |
| `bsky:search?query=Q[&cursor=C]` | posts found, newest first (search engine `bluesky`, keyword `bs`) |
| `flarum:HOST` | recent discussions (`?page=N`) |
| `flarum:HOST/d/ID[-slug][?page=N]` | discussion |
| `lesswrong:` | frontpage ("magic" sort; `new`, `top`, `curated`, `quicktakes`; `?page=N`) |
| `lesswrong:posts/ID[/slug]` | post + all comments as a reply tree (best first) |
| `lesswrong:users/SLUG` | profile (karma, counts, bio) + posts, newest first |
| `lesswrong:w/SLUG` | tag / wiki page: description + posts by relevance |
| `lesswrong:search?query=Q[&page=N]` | posts found, plus matching tags and users |
| `digg:[TOPIC[/VIEW]]` | Digg feed: `all` (default), `ai`, `tech`, `gaming`, `entertainment`, `world-business`, `science`, `sports`; views `trending` (default), `top`, `best`, `hot`, `newest` (`?cursor=C`) |
| `digg:TOPIC/top/RANGE` | Top over `today` (default), `24h`, `7d`, `30d`, `1y`, `all` |
| `digg:search[/SORT]?query=Q` | stories of the last 90 days; sort `relevance` (default), `score`, `newest` |
| `digg:post/UUID[?page=N]` | story: picture, article, comments, then its sources (20 a page) |
| `digg:TOPIC/ID` | the same story by the short id of its web address (`digg.com/ai/7xbz1s0w`) |
| `digg:post/UUID/comments[/UUID]` | more comments of a story / the replies to one comment |
| `twitter:HANDLE` | X profile through [xnotme.com](https://xnotme.com/), which picks a public frontend |
| `twitter:HANDLE/status/ID[?cursor=C]` | that post on the same kind of frontend (`?cursor=` pages the timeline) |
| `twitter:i/status/ID` | the same without the author's handle (`x.com/i/web/status/ID`) |
| `fxtwitter:HANDLE` | the previous reader: bio, counts, about 100 popular posts from X's embed timeline |
| `fxtwitter:HANDLE/status/ID[?cursor=C]` | that post from FxTwitter (thread, whole text, replies) |

X's prefix is `twitter:`: `x:` would be a Windows drive letter. `fxtwitter:` is the older JSON client, kept as typed. x.com / twitter.com / xnotme.com links open as `twitter:`.

The 4chan prefix is `fourchan:` because a URI scheme must start with a
letter: `4chan:g/` would be read as a local path.

Discourse and Flarum run on any host, so their web URLs are never guessed;
type the ref. Web pages of the fixed-host sites (lobste.rs,
boards.4chan.org / 4channel.org, stackoverflow.com and the other Stack
Exchange hosts, bsky.app, x.com / twitter.com (also `mobile.`, profile tabs,
`/photo/N`), lesswrong.com: `/posts/ID/slug?commentId=C` →
`#id:C`, `/users/`, `/w/` and `/tag/`, `/quicktakes`, `/search`) map to refs for the "Native view" toggle
(`forum_ref_from_web_url`); `forum_web_url` goes back, `forum_up_ref` is Up
(thread → listing → site).

## Messages

- Header slots as in HN (`types.hpp`, Message): author, date (with
  `datetime`, linking the post's own ref + `#id:N`), reply-to `#id:N`, then
  the score ("3 likes", "9 votes · accepted", "7 likes · 2 replies").
- Indentation (`alt` = parent label) where the site has a reply tree
  (Lobsters, Stack Exchange comments under their post, Bluesky replies);
  4chan builds one from each post's first quotelink to an earlier post of
  the thread (others stay inline links) and emits posts depth-first;
  flat sites (Discourse, Flarum) only link the post answered.
- Links inside posts stay native: same-thread post links become `#id:N`
  (4chan quotelinks, Lobsters `/c/ID`, Flarum mentions, SE answer links),
  other pages of the same site become refs.
- Bluesky facets (UTF-8 byte ranges) become link spans; quoted posts are
  block quotes (BlockQuote is a leaf, one per paragraph), images and video
  posters are thumbnails, link cards a paragraph.

## API notes

- Discourse: `/latest.json` etc. (topic lists count pages from 0),
  `/t/ID.json?page=P`, `/t/ID/N.json` for a post link (the page is worked
  out from `post_stream.stream`, post numbers have gaps).
- Lobsters: the web path + `.json`.
- 4chan: `a.4cdn.org` (`boards.json`, `B/catalog.json`,
  `B/thread/N.json`), images from `i.4cdn.org` (`TIMs.jpg` thumbnails).
  Gone threads (404) point to the board archive.
- Stack Exchange: API 2.3 with `filter=withbody`, three requests per
  question page (question, answers, comments of all shown posts; a failed
  comment request still shows the page). A user page is `/users/ID`,
  `/users/ID/posts` with the permanent filter `!SyjNqbwGU2NWZ1yzUY`
  (default + `post.title`) and `/answers/{ids}` for the questions of
  the answers shown (posts carry no question id; without it an answer
  links to its web page). `www.` hosts map to the bare site name; the
  `meta.` sites of the custom domains count too. Anonymous quota is 300
  requests a day per IP.
- Bluesky: the public AppView `public.api.bsky.app` (getAuthorFeed +
  getProfile, getFeed + getFeedGenerator, getPostThread; handles of posts
  and feeds resolve through resolveHandle first; the head request is only
  made on the first page and may fail). Hashtags and search use searchPosts
  (`q=#TAG&tag=TAG&sort=top`; `q=Q&sort=latest`) on `api.bsky.app`: the
  public AppView answers searchPosts with 403. In every list of posts the
  reply count is a "N comments" / "discuss" link to the thread at the
  bottom of the post, not part of its header. Hashtag facets in posts link `bsky:hashtag/…`.
  Personalised feeds (Following, Popular With Friends) need an account.
  The Services menu opens `docs/services/bluesky.md` (feeds, hashtags,
  accounts, checked 2026-11-24).
- X: x.com is a script with no text in it, so a style sheet has nothing
  to work with. `twitter:` asks [xnotme.com](https://xnotme.com/) which
  public frontend to use (the meta refresh, then the other instances,
  up to six) and reads that host's RSS (`/HANDLE/rss`, or
  `/HANDLE/status/ID/rss`). The items become the same post thread as
  `fxtwitter:`, with `twitter:` links. A profile whose instances have
  no feed falls back to `https://fxtwitter.com/HANDLE/feed.xml`. The
  HTML page is only used when no feed answers, and for a `?cursor=`
  page. A quoted post in the item is the `<blockquote>`, and it becomes
  one `BlockQuote`: the author line and status link, then the body
  paragraphs and any media, are children of that quote. A card image
  stays out of the quoting post (a frontend `/t.co/` rewrite is dropped;
  it is not the linked address). The older reader is `fxtwitter:`. Its profiles come from X's own embed timeline
  (`syndication.twitter.com/srv/timeline-profile/screen-name/H`, the
  `__NEXT_DATA__` JSON of the page, API v1.1 posts): without an account X
  hands out only a selection of about 100 popular posts, not the latest.
  Posts come from FxTwitter (`api.fxtwitter.com/2/conversation/ID`, a
  third party that sees which posts are read): the thread above, the
  whole text of long posts, replies paged by `cursor.bottom`. When it
  fails, X's embed card (`cdn.syndication.twimg.com/tweet-result`) shows
  the post and its parent, long posts cut short, with a note. Text indices
  count code points; v1.1 text is HTML-escaped; reply mentions before
  `display_text_range` and t.co links of attached media are left out, a
  facet whose text does not match its claim is not linked. Mentions link
  `fxtwitter:H`, hashtags x.com; photos at `name=medium` link `name=orig`,
  videos are their poster and a "Video (m:ss)" link to the best MP4.
  xcancel / Nitter (blocked) and vxtwitter (Cloudflare) were tried, as was
  FxTwitter's profile timeline (404). No search, no latest posts.
- Flarum: JSON:API `/api/discussions` and
  `/api/posts?filter[discussion]=ID&sort=number`, 20 per page; only
  `comment` posts are shown (renames, tag changes are left out).

- LessWrong (ForumMagnum): GraphQL `POST /graphql` with literal arguments
  (`json_quote`d), `input: {terms: {view, limit, offset, …}}` as the RSS
  feed uses (posts views `magic`, `new`, `top`, `curated`, `userPosts` +
  `userId`, `tagRelevance` + `tagId`; comments `postCommentsTop` limit 1000,
  `shortformFrontpage`). A post and its comments come in one request (big
  threads ≈ 1 MB, a few seconds); users and tags resolve the slug to an id
  first. 30 per page; the site caps offsets at 2000 (page ≤ 60). Search is
  the site's own Algolia-style `POST /api/search` with three queries
  (`posts`, `tags`, `users` indexes; words are OR-ed, relevance order).
  Post HTML is read against the post's own page, and `[1]` links into
  `<li id="fn1">` become footnotes (`html_link_footnotes`).
  Unofficial references: the "Secrets of the LessWrong RSS Feed" post and
  Wei Dai's GraphQL gist; the code is ForumMagnum on GitHub. Not shown:
  sequences, the RSS-only views, karma thresholds, comment-only user pages,
  the Alignment Forum / EA Forum (same software, other hosts).
- The `lesswrong` search engine (keyword `lw`) opens
  `lesswrong:search?query=…`.

### Digg

Digg's public MCP server (`https://digg.com/mcp`, Streamable HTTP, JSON-RPC
`tools/call`, answers as JSON or an event stream) is anonymous and
read-only. Used tools: `digg_get_feed`, `digg_search_posts`,
`digg_get_post`, `digg_get_post_comments` and `digg_get_comment_replies`.
What the tools leave out is read from Digg's own web pages: the feed
thumbnails and, for a story, its picture (with credit) and the editorial
article; the story page also maps the short web id to the UUID the tools
take. Pictures come from Digg's image CDN in the size shown (thumbnails
cropped 240×160).

- Feeds and searches page by `nextCursor` ("More stories"); a cursor can
  expire. Without the MCP server, AI and Technology fall back to the
  published `ai-clusters-ranked.json` / `tech/clusters.json`.
- A story page shows the headline, dateline, picture, Digg's summary and
  "In brief", the article, newer / earlier stories of the same event, the
  Digg comments (replies indented; at most 8 reply calls, then "N replies →"
  links) and the sources (X posts with author and handle, web pages with
  title and host). Further source pages are `?page=N` (the tool stops at
  offset 499).
- Digg web addresses of topics and stories open natively; Up goes from
  a story to its topic.
- No votes, posting or login.

Tests: `test_digg` in `tests/forum_tests.cpp` (refs, web addresses,
tool arguments, envelopes, feed / search / story / comment documents,
web page extraction), offline, shaped after live replies (2026-11-24).

## Not done

- public-inbox (lore.kernel.org). Usenet / NNTP is its own client:
  `docs/NNTP.md`.
- Search engines for them except LessWrong, Digg and Bluesky.
  (Listings can be subscribed to: `docs/SUBSCRIPTIONS.md`.)
