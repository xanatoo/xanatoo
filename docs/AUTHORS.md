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
  `rel="author" href="nostr:npub…"`. A verified Nostr signature, an API's
  account field, an e-mail `From:` and a local document's byline are
  different levels of evidence; verification (where it exists) is tracked
  apart from the document and shown in the Author submenu, never implied
  by the markup.
- Wikipedia articles, generic web pages, and most local documents have no
  per-passage author; that is the normal case, not an error.
  Outside `.html`: `rel="author"` links, `<meta name="author">`,
  microformats `p-author` / `dt-published` and JSON-LD can feed this later,
  but only what the page marks — no guessing from text.

## Markup: the byline *is* the data

Three options were considered:

1. `<article author="hn:user?id=x" date="…">` — attributes on the node.
2. `<article><author>…</author><date>…</date>` — new child elements.
3. Typed spans inside the existing `<metadata>` byline.

**Choice: 3.** `<metadata>` already exists, already "belongs to the
enclosing composition" (XML.md), and producers (HN, feeds, Lobsters,
StackExchange, …) already put the author link and the date into it. What
is missing is only the *type* of those spans. HTML has the word for it:
`rel="author"`. Spans already carry `rel` and `datetime`.

```xml
<article>
  <h><a href="https://example.org/story">Story title</a></h>
  <metadata>312 points by <a href="hn:user?id=mort96" rel="author">mort96</a>
    · <a href="hn:item?id=42" rel="published" datetime="2026-11-30T09:12:00Z">yesterday</a>
    · <a href="hn:item?id=42">87 comments</a></metadata>
  …
</article>
```

Markdown (the `datetime=` key in `{…}` is new, see the migration plan):

```markdown
:::article
:::heading [Story title](https://example.org/story)
:::metadata 312 points by [mort96](hn:user?id=mort96){rel=author} · [yesterday](hn:item?id=42){rel=published datetime=2026-11-30T09:12:00Z}
…
:::
```

Why not attributes (1):

- The byline is shown anyway. An attribute duplicates it, and the two
  drift as soon as someone edits the visible name.
- A span holds name **and** ref in one place (`text` / `href`);
  an attribute holds one string, so the name needs a second attribute.
- Several authors are several spans; attributes need a list syntax.
- No new `Node` field (DESIGN-node-payloads.md: fewer overloaded fields,
  not more).

Why not new `<author>` / `<date>` elements (2): they are a second, parallel
way to write a byline, and `<datetime>` alone says nothing about *what* the
date is (published? edited? event date?). A `rel` token says it.

Principle: **attribution is visible.** What the reader claims about an
author is something the page shows. A layout may still *elide* a repeated
name (consecutive chat messages), but that is presentation of present
data, not hidden data.

A structured form (`<metadata><author href="…">Ada</author><published
datetime="…"/></metadata>`) was also weighed. It reads cleaner for
machines and allows metadata nobody sees, but it is a second byline next
to the visible one (or replaces the free-form byline every service writes
today), and invisible claims are exactly what the reader should not make.
The span form gives the same data to `attribution_of`; if a structured
syntax is ever wanted, it can be sugar that parses into these spans.

Dates keep the precision the source has: `datetime="1895"` or
`"2026-12"` is a year or month, never padded to midnight on the first.
Fetch times and local revision times are storage data (revstore), not
authored `published` / `updated` dates.

### Vocabulary

Span `rel` tokens (`types.hpp`, next to `kRelMention`):

| Token | On | Meaning |
|-------|----|---------|
| `author` | Link or metadata text span | an author of the enclosing composition; `href` = ref, `text` = name |
| `published` | span with `datetime` | first publication |
| `updated` | span with `datetime` | last edit |
| `via` (later) | Link | reposter / boosted by / crossposted from |
| `speaker` (later) | Link or text | who is represented as speaking in a quote (a character in a novel, a person in an interview), not its author |
| `translator`, `editor` (later) | Link or text | other contributor roles, for books and imports |

`author` differs from `mention`: a mention is *someone the text talks
about*, an author is *someone who wrote it*. Only `author`, `published`
and `updated` are in the first slice; the later roles are listed so the
model does not assume one role per agent.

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
   as if they were a `Metadata` child. Producers set `rel="author"` on
   slot 0 so both forms read the same; the resolver accepts slot 0 without
   it for old documents. (When `Node` gets per-kind payloads, this becomes
   `MessageData::author`.)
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

Several authors: all `rel="author"` spans of the winning node, in order.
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
The Transclude node itself has no attribution; the app-level resolver
(`app_passage.cpp` already resolves the target) continues in the source
document. Copy-pasted text has no such link and gets the author of where it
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
- Option "Per-author voices" (on by default once implemented) next to
  Voice in the Text to Speech panel. Later: pin a voice to an agent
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
- Show All by Author in this thread (highlight / filter like Find).
- Send Message… when the service has one and an account is connected:
  Nostr (NIP-17 DM, signing account from Identities), Matrix (DM room),
  `mailto:` (hand off to the system mail client); Reddit / Lemmy later
  with accounts. Read-only services simply omit the item.
- Save as Nostr Account (watch-only), as the Identities panel does now.

Capability lookup is per service, by the ref's scheme
(`agent_capabilities(ref)`), like the existing reply dispatch.

## Migration plan

1. `types.hpp`: `kRelAuthor`, `kRelPublished`, `kRelUpdated`.
   `attribution.hpp/.cpp`: `Agent`, `Attribution`, `own_attribution`,
   `attribution_of`, `agent_key`; tests for inheritance, boundaries
   (nested Article, Message, BlockQuote), dates not inherited, Message
   slot 0, `[deleted]` as unknown, multiple authors, root fallback.
2. Producers set the tokens: Message header slot 0 / date in every service
   (`link_message_header` and its siblings), HN / feed / forum list
   bylines, Nostr, Matrix, Lemmy, YouTube comments. Per service
   `canonical_agent_ref` with tests (HN https → `hn:user`, npub
   normalization, Reddit case).
3. Serializers: XML already round-trips `rel` and `datetime`. Markdown's
   `{…}` link suffix reads only `rel=` today and the S-expression writer
   keeps no `datetime`: extend both to `{rel=published
   datetime=…}` / `:datetime`, with round-trip tests.
4. Text to speech: voice key per sentence, first-appearance cast, panel
   option.
5. Author submenu: Open Profile, Copy, Show All by Author.
6. Quotes (`quoted`, via quote links) and transclusion source lookup.
7. Send Message for Nostr, then Matrix and `mailto:`.
8. HTML import: `rel="author"`, `<meta name="author">`, microformats,
   only where marked.

## Open questions

- Should `Message` move to a real `Metadata` child, removing the
  fixed-slot header special case? Cleaner, but touches every service and
  the message layout; not needed for the first slices.
- `DocumentMeta::author` is one string: allow a list and refs in front
  matter, or leave documents to an explicit top-level `:::metadata`?
- Voice assignment per buffer or per thread when one buffer holds several
  threads (feeds, search results)?
