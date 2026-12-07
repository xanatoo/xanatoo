# Subscriptions

Subscriptions watch anything xanatoo can fetch and render: web pages,
collections and single documents alike. **Bookmarks** mark a
specific page, passage or reading position. Subscriptions are read-only: no account,
follow API, notification server or posting rights are required.

## Using the panel

- **Panels → Subscriptions** opens a native, dockable and resizable panel.
- **Subscribe to current page** watches the currently open page (any
  address the build can fetch, except an immutable `snapshot:`); alternatively paste a source address and choose **Add
  subscription**. The Bookmarks menu offers the current-source action too.
- **Open** navigates to the watched source and clears its unread count.
  A check keeps that page (in memory, and as a snapshot). Opening it from
  the menu or the panel shows that copy at once. **Reload** fetches again.
  A signed-in page is not kept.
- Middle-click a source in the **Subscriptions** menu to open it in a new
  tab and clear its unread count.
- In **Lemmy Explorer** and **Nostr Explorer**, right-click a discovered
  community/person or Nostr author/group and choose **Subscribe**.
- **Refresh** schedules an immediate check of that source; **Refresh all**
  queues all sources. Refresh requests do not replace the foreground page.
- **Mark read** clears the count without navigating. **Remove…** asks for
  confirmation. New subscriptions check every six hours by default. Choose an
  interval of 5 minutes to 24 hours per source.

Examples, when the corresponding build feature is available:

| Source | Example |
|---|---|
| Lemmy community | `lemmy:lemmy.world/c/technology` |
| Lemmy user | `lemmy:lemmy.world/u/username` |
| Nostr author | `nostr:npub1…` or `nostr:nprofile1…` |
| Nostr group/recent | A `nostr:group@…` link or `nostr:recent` |
| HTML web page | `https://example.org/news` |
| RSS/Atom | `https://example.org/feed.xml` |
| Reddit/Hacker News lists | `reddit:r/linux/`, `hn:news` |
| Bluesky feeds and profiles | `bsky:`, `bsky:alice.example`, `bsky:alice.example/feed/news` |
| Lobsters listings | `lobsters:`, `lobsters:t/tech` |
| Other native forum listings | `discourse:forum.example/latest`, `fourchan:g/`, `stackexchange:stackoverflow.com`, `flarum:forum.example`, `lesswrong:new`, `digg:tech` |

Ordinary Lemmy web URLs for communities/users are converted to native Lemmy
addresses on addition. A single post, thread, article or profile works the
same way: its replies or posts are items, so new ones count as new. An
address the build cannot fetch shows an error.

## Change detection and scheduling

The first successful check establishes a **baseline** (existing items are not
marked new). For collections, subsequent checks compare snapshots of stable
message IDs / post permalinks, not their mutable score, summary or displayed
order. New IDs increment the **new** counter, which stays until the user
opens or marks the subscription read. For feed items without permalinks the
visible content is the fallback identity. This is a rolling comparison of up
to 256 items, not a complete history or a guarantee that items were seen by
all federated servers.

For HTML pages, xanatoo converts the response to reader content with page
chrome omitted, serializes it to native XML and compares its fingerprint
with the previous successful check. Changes to the converted content add
one to the unread count and show a “Page changed” status message. Changes
confined to discarded material, such as scripts and navigation, leave the
count alone.

Every other document (no items, not HTML: a Wikipedia article, a Gemini
page, a repository page, …) is fingerprinted whole from its native XML;
any change in the rendered content adds one update. Volatile text such as
view counts or relative times makes such a page report changes more often.

`twitter:HANDLE` is the public frontend xnotme.com picks (a recent
timeline). `fxtwitter:HANDLE` is X's own selection of about 100 popular
posts, not the latest, so a new post counts only once it shows up in
that selection.

Automatic checks are due from the time of the previous check, with at most
two workers checking subscriptions concurrently and an automatic start
throttle of one source per five seconds. Manual requests take priority and
are queued if both slots are occupied. Network errors do not clear unread
counts or the last successful snapshot; the panel shows the error and the
source can be retried. When the application is closed no checks occur; due
checks resume after launch. A change to the computer's wall clock does not
stall checks indefinitely.

Subscriptions and their unread counts, last check times and rolling snapshot keys
are persisted atomically in `state_dir()/subscriptions.txt`. `--no-save` keeps
them in memory only; no credentials are stored. There is a cap of 1024 watched
sources. No system desktop notifications are currently sent: new content is
indicated in the menu and panel, and changes appear in the status line.
