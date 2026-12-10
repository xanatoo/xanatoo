# Authors and attribution

> Proposal, 2026-12-01. Not implemented. See also
> [SEMANTIC_MARKUP.md](SEMANTIC_MARKUP.md) ("Identity and identifiers"),
> [XML.md](XML.md) (`<metadata>`, social markup), [QUOTES.md](QUOTES.md),
> [PASSAGES.md](PASSAGES.md).

## Goal

Every passage can answer **"who wrote this, and when?"** as data, not as a
string that happens to look like a name. Uses:

- Text to speech: one voice per author, so a thread reads like a dialogue.
- Actions on the author: open profile, send a direct message, show all
  posts by them in this thread, mute, save as a contact / Nostr account.
- Later: filter and search by author, author-coloured margins, provenance of
  transcluded and quoted text.

## What an author is

An **agent**: an account on a service, identified by a **ref**, with a
**name** that is only a label.

| Part | Example | Rule |
|------|---------|------|
| `ref` | `hn:user?id=mort96`, `nostr:npub1…`, `mailto:a@b.org` | The address that opens the author's profile in xanatoo. Identity: two agents are the same exactly when their canonical refs are equal. |
| `name` | `mort96`, `Alice 🌻`, `Ada Lovelace` | What the page shows. Can change (Nostr profiles, display names) without changing identity. |

Rules:

- **The ref is service specific, the concept is not.** Each service says
  how to canonicalize its account refs (`canonical_agent_ref`, next to the
  service ref parsers in `native.hpp`). The canonical form is the native
  ref where one exists, else the https profile URL:

  | Service | Canonical author ref | Notes |
  |---------|----------------------|-------|
  | Hacker News | `hn:user?id=NAME` | case-sensitive; today's links use the https URL |
  | Reddit | `https://www.reddit.com/user/NAME` (a `reddit:` user ref once one exists) | case-insensitive → lower-case |
  | Lemmy | `lemmy:HOST/u/NAME` | the account's home instance, not the viewing one |
  | Nostr | `nostr:npub1…` | hex pubkeys and nprofiles normalize to npub |
  | Bluesky | `bsky:did:plc:…` | DID, not the handle (handles change) |
  | Mastodon / fediverse | the actor URL | |
  | Matrix | `matrix:u/USER:SERVER` | |
  | YouTube / video sites | `youtube:channel/ID` | channel, not display name |
  | NNTP / mailing lists | `mailto:ADDR` from `From:` | |
  | Feeds | `mailto:` when the feed gives an e-mail, else name only | |

- **No ref is allowed.** A feed author "John Smith" or a book's byline has
  only a name. Such an agent's identity is the name *scoped to the
  document* (two "John Smith"s in one feed are one voice, but never merged
  with a "John Smith" elsewhere), and it has no actions besides copy.
- **Never merge across services** on equal names or handles
  (SEMANTIC_MARKUP.md). `hn:user?id=alice` and `reddit … /user/alice` are
  two agents. An explicit, user-made link between them is a later feature.
- **Reposter is not author.** A repost, crosspost or boost keeps the
  original author; the reposter is a separate relation (`rel="via"`,
  later).
- **Placeholders are not agents.** `[deleted]`, `[removed]`, a 4chan
  "Anonymous" without a poster ID: no agent (unknown author), never one
  shared identity for everyone deleted or anonymous. A stable pseudonymous
  ID the service gives (4chan thread poster ID) is a ref like any other.
- **The name is a snapshot** from fetch or writing time. A profile lookup
  may show the current name beside it, but never rewrites the document.
- **Identity, not locator.** Relay hints in an `nprofile`, query
  parameters, trailing slashes are dropped by the service's
  canonicalization; there is no generic lower-casing or URL normalization.
- **Attribution is a claim, not proof.** Anyone can write
  `<author ref="nostr:npub…">`. A verified Nostr signature, an API's
  account field, an e-mail `From:` and a local document's byline are
  different levels of evidence; verification (where it exists) is tracked
  apart from the document and shown in the Author submenu, never implied
  by the markup.
- Wikipedia articles, generic web pages, and most local documents have no
  per-passage author; that is the normal case, not an error.
  Outside `.html`: `rel="author"` links, `<meta name="author">`,
  microformats `p-author` / `dt-published` and JSON-LD can feed this later,
  but only what the page marks — no guessing from text.

## Markup: fields in `<metadata>`, layout writes the byline

### Where the line is

| Concern | Belongs in |
|---------|------------|
| What something *is* (an author, a publication date) | an element: `<author>`, `<published>`, `<updated>` |
| How a link relates to its target | `rel` on `<a>` (`mention`, `tag`): HTML's meaning of `rel` |
| Something the writer chose to make clickable | `<a href>` |
| Order, "by", separators, date format, which fields show | layout and style sheet |

An author is not a link: it is an entity the reader *can* make clickable
because it knows what it is (SEMANTIC_MARKUP.md "entity"), and a
name-only author ("Ada Lovelace") has nothing to link to. A date is not a
linked resource either, so `rel="published"` on a date would misuse
`rel`.

### Two modes of `<metadata>`

The Message header already works like an NNTP newsreader: the service
stores author, date and reply as fields, and the layout writes
"author · date · parent". Most other bylines are baked prose today
(`hackernews.cpp` writes `"312 points by "`, `" · "` and a formatted
date), so a saved page keeps the fetch-time wording and ignores the
reader's date preference. The document itself is the intermediate layer
once services write **fields**, not sentences:

1. **Record** (services): `<metadata>` holds only fields — `<author>`,
   `<published>`, `<updated>`, metadata text spans (`rel="score"`) and
   links — with no prose between them (whitespace is ignored). The layout
   writes the byline: "by" before the authors (" by " after another field,
   as in "312 points by mort96"), ", " between authors, " · " between the
   other fields (`record_glue`; speech and text exports use the same). The glue is decoration, like the
   Message header's separators: not in the document, not editable, not
   copied as text.

   ```xml
   <metadata>
     <author ref="hn:user?id=mort96">mort96</author>
     <published datetime="2026-11-30T09:12:00Z" href="hn:item?id=42">2026-11-30 09:12</published>
     <text role="metadata" rel="score">312 points</text>
     <a href="hn:item?id=42">87 comments</a>
   </metadata>
   ```

   shows as "by mort96 · 2026-11-30 09:12 · 312 points · 87 comments".

2. **Prose** (free-form writing): `<metadata>` contains text of its own,
   and is shown exactly as written. The same elements mark the data inside:

   ```xml
   <metadata>Notes by <author>Ada Lovelace</author>, <published datetime="1843">1843</published></metadata>
   ```

`attribution_of` reads `<author>` / `<published>` / `<updated>` in both
modes; text to speech and the author menu do not care which one a byline
uses. A record is told apart from prose by content alone
(`metadata_is_record`): no text span without a type.

The field's text is shown as stored in the first slice. Later the layout
may format a `<published>` date by reader preference (relative, local,
ISO) from its `datetime`; the stored text stays the fallback.

### Elements and their spans

The elements are surface syntax for ordinary inline spans, so every
format, the binary codec, links, hover and the editor keep working:

| XML | Span | Notes |
|-----|------|-------|
| `<author ref="R">Name</author>` | Link, `href` = R, `rel` ∋ `author` | click opens the profile |
| `<author>Name</author>` | Text, `rel` ∋ `author` | name-only agent |
| `<published datetime="D" href="P">Label</published>` | Link (with `href`) or Text, `rel` ∋ `published`, `datetime` = D | `href` = permalink |
| `<updated …>` | as `published`, `rel` ∋ `updated` | last edit |

Other attributes (`role`, `marks`, further `rel` tokens) are kept as on
any inline tag. Markdown writes the same spans with its attribute suffix:
`[mort96](hn:user?id=mort96){rel=author}`, and for spans without a link a
bracketed span `[Ada Lovelace]{rel=author}`,
`[1843]{rel=published datetime=1843}`. S-expressions (read only) take
`(author :ref "R" "Name")` and `(published :datetime "D" "Label")`.

Dates keep the precision the source has: `datetime="1895"` or
`"2026-12"` is a year or month, never padded to midnight on the first.
Fetch times and local revision times are storage data (revstore), not
authored `published` / `updated` dates. `<time>`-like dates in prose
stay plain spans with `datetime`, saying nothing about the composition.

### Rejected forms

- `<article author="…" date="…">`: one string per attribute (no name
  *and* ref, awkward for several authors), and it says nothing about how
  the byline looks; it is fine as **Markdown sugar** for a record
  (`:::article author="mort96 <hn:user?id=mort96>"`, later), as
  `:::message from= date=` already is.
- `rel="author"` / `rel="published"` on `<a>` (the first draft of this
  note): makes the author a link and the date a link relation, and keeps
  the byline as prose. Still read on import for HTML and old drafts.
- A separate hidden record next to a visible prose byline: two sources
  that drift. A record *is* the visible byline, written by the layout.

Principle: **attribution is visible.** A record is always shown (a style
may shrink it, a layout may elide a repeated chat name), so the reader
never claims an author the page does not show.
Style sheets colour the fields by their token: roles `author` and `date`
(with `mention`, `hashtag`, `score`; `docs/STYLESHEETS.md`).

### Vocabulary

Span `rel` tokens behind the elements (`types.hpp`, next to
`kRelMention`):

| Token | Element | Meaning |
|-------|---------|---------|
| `author` | `<author>` | an author of the enclosing composition; `href` = ref, `text` = name |
| `published` | `<published>` | first publication; `datetime` |
| `updated` | `<updated>` | last edit; `datetime` |
| `via` (later) | | reposter / boosted by / crossposted from |
| `speaker` (later) | | who is represented as speaking in a quote (a character in a novel, a person in an interview), not its author |
| `translator`, `editor` (later) | | other contributor roles, for books and imports |

`author` differs from `mention`: a mention is a link the text makes to
*someone it talks about*, an author is *someone who wrote it*.

## Scope: which nodes have authors

Any composition node may carry attribution through **its own direct
`Metadata` children**: `Document`, `Article`, `Section`, `Thread`,
`Message`, `Aside`, `Figure`, `BlockQuote`, `Note`.

Two functions, both pure and testable without SDL, kept apart on purpose:

- `own_attribution(doc, node)`: what the node itself states (its
  `Metadata` children, a Message's header). Serializers, the Properties
  view and "edit byline" use this.
- `attribution_of(doc, node)`: the *effective* attribution after scoping,
  for text to speech, menus and filters.

Scoping, like lexical scope in a program:

| Node | Author |
|------|--------|
| `Document` | root scope |
| `Section`, `Aside`, `Figure`, `Note`, paragraphs | inherit, or override with own metadata |
| `Article`, `Message`, `BlockQuote` | **boundary**: own metadata or unknown, never the outer author |
| `Thread` | its title / own metadata only; does not attribute its messages |
| `Transclude` | the source passage's (below) |

The boundary matters for aggregators: a feed or HN list is a document of
`Article`s, and an entry without a byline must not become the feed's
author (a feed producer copies a feed-level author into entries that
lack one, as Atom specifies, instead). An anthology's chapters are
`Section`s and inherit the book's author unless they name their own.

Inheritance is per property: **authors inherit, dates do not.** A
paragraph has an effective author but no publication date of its own;
`attribution_of` reports the date of the node that stated it together
with that node (`source`).

Resolution:

1. Walk from the node towards the root until a node with own attribution
   (it wins) or a boundary (unknown).
2. A `Message` is a composition with a fixed header: its header author
   span (slot 0) and date (`summary`, slot 1) are its attribution, exactly
   as if they were a record `Metadata` child (the Message header is the
   oldest record byline). The name is `src`, the ref slot 0's `href`.
   Later the Message header can become a real record child; the resolver
   hides the difference.
3. At the root, `DocumentMeta::author` (front matter `author:`, org
   `#+AUTHOR:`, `<doc author="…">`) is a name-only fallback. Front matter
   may add `author-ref:`.
4. Nothing found → unknown. Unknown is a valid answer.

```
Attribution { std::vector<Agent> authors; std::string published, updated;
              NodeId source;      // node whose metadata said so
              bool quoted; }      // reached through a quote (below)
Agent       { std::string ref, name; }
```

Several authors: all `<author>` spans of the winning node, in order.
The first is the *primary* author (voice, "reply to").

## Quotes

A quote is by **someone else** than the text around it; inheriting the
enclosing author would be wrong.

- A `BlockQuote` with its own `<metadata>` (an attribution line,
  "— Ada, *Notes*, 1843") resolves like any composition.
- A quote inside a `Message` without one: the quote link
  (`quote_links_of`, QUOTES.md) gives the origin message → its author,
  `quoted = true`. This is derived data like the links themselves,
  computed per document generation.
- Otherwise: unknown author, `quoted = true`. Consumers decide; the text
  to speech default is to keep the surrounding voice. Selecting or
  copying such a quote never offers the surrounding author as its author.
- Later, `rel="speaker"` in a quote's metadata names who speaks (dialogue
  in fiction, interviews); text to speech prefers the speaker over the
  author for voice choice.
- Native references (Nostr `q` tags, Discourse `[quote="user, post:N"]`)
  can later fill the same slot without searching.

## Transclusion

A transclusion is a window onto another passage, so its author is the
**source passage's** author, resolved in the source document (walking up
from the target node there), never the including document's. This is the
Xanadu point of transclusion over copying: the quote keeps its provenance.
The Transclude node itself has no attribution. A same-document include
resolves at its target; an include of another file (`other.md#anchor`,
or `other.md` for the whole file) resolves in that file through an
`IncludeLoader` (the app passes the layout's cached `include_document`,
relative to the including file's directory), and the result names the
Transclude node as its source. A missing file, or no loader, leaves the
passage unattributed rather than giving it the includer's author. Copy-pasted text has no such link and gets the author of where it
was pasted. Later, **Paste as Quotation** makes the choice explicit: it
inserts a `BlockQuote` whose metadata carries the source's effective
author and a link to the source passage (the Reply composer's Quote
button can do the same). Provenance is never inferred from equal strings
outside the quote-link matcher.

The source is resolved against the source document's tree, not the
displayed tree: walking up from a transcluded node in the layout would
reach the includer. Nested transclusions repeat this per level.

Later, attributions could also come from outside the document (an
annotation in the sidestore targeting `hash:…#chapter-1`), for
read-only or content-addressed sources. Such a claim keeps its own
provenance and is shown next to the document's, never silently over it;
`attribution_of` should take its input through one place so this can be
added.

## Uses

### Text to speech voices

- The speech cursor knows the node of each sentence;
  `attribution_of` gives the primary agent; its **voice key** is the
  canonical ref, or `name@<document>` for ref-less agents.
- Voices are assigned **per buffer, in order of first appearance**:
  agent 0 (normally the OP / article author) gets the user's chosen Voice,
  agents 1, 2, … get the next voices of a *cast* list, wrapping around.
  First appearance is deterministic, keeps the OP on the familiar voice,
  and does not depend on hashing luck.
- Cast list default: the available voices with the same language as the
  chosen voice, chosen voice removed; a setting can edit it later.
  Unknown author → the voice of the nearest ancestor that has one (the
  quoted-unknown case stays in the speaker's voice).
- Option "Per-author voices" (on by default) at the top of the Voice
  menu in the Text to Speech panel. Without a chosen voice the engine's
  default (Piper's `ready` "voice") stands in for it, unless the
  document's language (`DocumentMeta::lang`) differs: then the cast is
  that language's voices.
  A sentence that needs a cast voice waits for the engine's voice list
  (`SpeechReader::awaiting_cast`) instead of reading with the chosen
  voice, so the first sentence of a reading has its author's voice too;
  a failed listing falls back to the chosen voice. Later: pin a voice to an agent
  (stored in `state_dir()` by ref), and an optional spoken "Alice:" on
  speaker change.
- Piper: switching voices loads a model; keep the per-sentence
  `set_voice` only when the voice changes.
- Voice assignments are reader state, never written into the document.
  Considered and not first: hashing the ref (stable across documents but
  collides inside one thread and moves the OP off the chosen voice).

### Author actions

The context menu on any passage (not only on the name link) gets an
**Author** submenu from `attribution_of`:

- Open Profile (navigate to the ref), Copy Author Ref, Copy Name.
- Next / Previous by Author: step through the page's passages whose own
  byline names the agent (`nodes_by_agent`, wrapping), with "N passages on
  this page".
- Highlight by Author (a check item): washes, in the focused view, every
  text node the agent wrote (`text_nodes_by_agent`, the same rule as
  `attribution_of`: nested replies by others and quotations stay plain) in
  the style sheet's `author-mark` colour. It is per view, follows edits,
  and switches off when the view shows another buffer. Scrollbar ticks
  and a filter (show only their passages) are later.
- Send Message… when the service has one (`agent_message_url`; for now
  `mailto:` and Matrix hand off to an external client):
  Nostr (NIP-17 DM, signing account from Identities), Matrix (DM room),
  `mailto:` (hand off to the system mail client); Reddit / Lemmy later
  with accounts. Read-only services simply omit the item.
- Save as Nostr Account (watch-only), as the Identities panel does now.

Capability lookup is per service, by the ref's scheme
(`agent_capabilities(ref)`), like the existing reply dispatch.

## Migration plan

1. *(done)* `attribution.hpp`: `kRelAuthor`, `kRelPublished`, `kRelUpdated`;
   `attribution.cpp`: `Agent`, `Attribution`, `own_attribution`,
   `attribution_of`, `agent_key`; tests for inheritance, boundaries
   (nested Article, Message, BlockQuote), dates not inherited, Message
   slot 0, `[deleted]` as unknown, multiple authors, root fallback.
2. *(done)* Syntax: XML `<author>` / `<published>` / `<updated>`; Markdown
   `{rel=… datetime=…}` after links and bracketed spans `[x]{…}`;
   S-expression `(author …)` / `(published …)`. Round-trip tests.
3. *(done)* Record layout: `metadata_is_record` and the byline glue in the
   Metadata layout (decoration glyphs like the Message header's).
   Producers write records: HN / feed / forum list bylines (Discourse,
   Flarum, Lobsters, LessWrong, Stack Exchange, Digg; Lemmy and Bluesky
   lists are Messages, whose header names the author); Message
   authors keep slot 0. Per service `canonical_agent_ref` with tests
   (HN https → `hn:user`, npub normalization, Reddit case; the function
   and its tests landed with step 1).
4. *(done)* Text to speech: each sentence has a speaker (index into the
   reader's first-appearance list of `agent_key`s); `speech_cast.hpp`
   picks the voice (speaker 0 and unknown: chosen voice; others: the
   same-language cast, wrapping). "Per-author voices" in the Voice menu
   (`speech_author_voices` in view.conf, on by default).
5. *(done)* Author submenus (one per author of the passage, up to four):
   Open Profile, Copy Author Ref, Copy Name, Next / Previous by Author.
6. *(done)* Quotes: `attribution_at` takes
   the thread's quote links (a linked quote is by the quoted author,
   `quoted`), `speaker_attribution` gives an unknown quote the quoting
   author's voice; author menus and speech use both. A same-document
   `Transclude` node resolves at its target, an include of another file
   in that file (`IncludeLoader`; the Author menu passes one).
7. *(done)* Send Message…: `agent_message_url`
   hands `mailto:` refs to the system mail client and Matrix users to
   `https://matrix.to/#/@user:server` (their Matrix client opens the DM).
   Nostr authors (`agent_nostr_dm_key`) get the Reply panel in message
   mode (`open_direct_message`): Send seals and gift-wraps a NIP-17 kind-14
   message (NIP-44 v2, NIP-59) as the unlocked active account and sends it
   to the recipient's kind-10050 inbox relays, plus a copy to the sender's
   own; with no inbox list it refuses instead of guessing. The item is
   left out for other services. Received DMs: Identities → Nostr →
   Messages opens `nostr:messages` (one thread per conversation).
8. *(done)* HTML import, only where marked: `rel="author"` and
   `p-author` / `u-author` links, `<time>` with `dt-published` /
   `dt-updated`, `itemprop="datePublished"` / `dateModified` or `pubdate`;
   they form a byline record inside `<metadata>`: WordPress byline blocks,
   and any short block that holds marked fields and little else
   (`map_marked_bylines`; an author bio with a `rel="author"` link stays prose).
   `<meta name="author">` (a name, not a URL) is `doc.meta.author`.

## Open questions

- When does `Message` move to a real record `Metadata` child? Cleaner,
  but touches every service and the message layout; not needed for the
  first slices.
- Glue words ("by") are English and fixed in the layout for now; a style
  sheet property or locale table later.
- `DocumentMeta::author` is one string: allow a list and refs in front
  matter, or leave documents to an explicit top-level `:::metadata`?
- Voice assignment per buffer or per thread when one buffer holds several
  threads (feeds, search results)?
