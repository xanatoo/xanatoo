# Bot walls: 403 Forbidden and "Just a moment…"

Many web pages answer xanatoo with **403 Forbidden** (sometimes 401, 429 or
202) even though they load fine in Firefox or Chrome. There are two different
causes, and only one of them can be fixed on our side.

## 1. User-Agent filters (fixed)

Some sites reject requests based on the `User-Agent` header alone. MDPI
(`https://www.mdpi.com/2409-9287/11/5/161`) is a typical example. Measured
2026-12-02 with a plain HTTPS GET and only the agent varied:

| User-Agent | MDPI |
|------------|------|
| `Mozilla/5.0 (compatible; xanatoo/X; +https://github.com/xanatoo/xanatoo)` (old) | 403 |
| `Mozilla/5.0 (compatible; xanatoo/X)` (new) | 200 |
| `curl/8.x`, `Wget/1.x`, `python-requests/2.x` | 403 |
| `xanatoo/X` | 403 |

The filter treats a URL in the agent (`+https://…`, the usual crawler
contact convention) as the mark of a bot. Web page loads (`web_fetch` in
`html_page.cpp`) therefore send `Mozilla/5.0 (compatible; xanatoo/X)`; they
still say honestly who they are, they just drop the contact URL. API clients
keep `user_agent("purpose")` (`version.hpp`), which carries the URL: APIs
want to know whom to contact, and they do not filter on it.

We do **not** pretend to be Chrome or Firefox. That is not needed for
filters of this kind, and it does not help against the second kind.

## 2. JavaScript challenges (detected, with fallbacks)

Commercial bot-protection services answer with a challenge page that runs
JavaScript, fingerprints the browser (canvas, WebGL, fonts, TLS handshake,
HTTP/2 frame order, timing) and only then sets a cookie that lets the real
page through. No User-Agent gets past this, and an embedded JavaScript
engine (QuickJS, Duktape) would not be enough either: the scripts probe a
full browser's DOM, layout and rendering, and the services actively flag
anything that is not one.

Survey, 2026-12-02 (same request with a browser-like agent; the result did
not depend on the agent):

| Vendor | Marker | Sites |
|--------|--------|-------|
| Cloudflare | `cf-mitigated: challenge`, `/cdn-cgi/challenge-platform/`, `<title>Just a moment` | ScienceDirect, Taylor & Francis, Wiley, Science, Cell, ResearchGate, Medium, Stack Overflow, The Economist |
| DataDome | `Server: DataDome`, `captcha-delivery.com` | Etsy, Reuters |
| PerimeterX (HUMAN) | `px-captcha`, `_pxAppId` | Zillow |
| Imperva, AWS WAF, Akamai | `Incapsula incident ID`, `awswaf`, `errors.edgesuite.net` | (recognised, none in the sample) |
| none | — | Springer, JSTOR, nature.com, MDPI (after the agent change) |

`bot_wall_vendor` (`bot_wall.hpp`, pure, `tests/bot_wall_tests.cpp`)
recognises these answers. When a web load fails with one, the error page's
banner says which service blocked it and offers, in order:

1. **Read the open-access copy** — when the URL contains a DOI
   (`doi_in_url`), xanatoo asks OpenAlex
   (`api.openalex.org/works/doi:…`) for an open copy that is *not* on the
   blocked site (`openalex_open_copy`: PDF before landing page, the best
   location first, then the others; publisher copies only as a last
   resort). Many papers behind Cloudflare have a preprint on arXiv,
   PhilPapers, PubMed Central or a university repository.
   OpenAlex needs no account. Unpaywall, the better-known service, insists
   on an e-mail address with every request, which would send the user's
   identity along; so it is not used.
2. **Look for a copy at archive.org** — `wayback:URL`. The Wayback Machine
   often has a capture, because it fetches with a real browser.
3. **Load it with a headless browser** — `headless:URL` (below), when one is
   installed; otherwise the banner says how to get one.
4. **Open it in your web browser** — `external:URL`.

## 3. The optional headless browser (`headless:`)

`headless:https://…` loads a page with an installed Chromium running
off-screen and reads the rendered DOM back (`--headless=new --dump-dom`,
with a 10 s virtual-time budget for scripts). The result goes through the
same HTML import as any web page. It is optional: nothing is linked in, the
browser is found on `PATH` at the time of the load.

Install on NixOS:

```sh
nix profile install nixpkgs#chromium
# or, system-wide, in configuration.nix:
#   environment.systemPackages = [ pkgs.chromium ];
```

Other systems: the distribution's `chromium` package or Google Chrome.
Looked for, in order: `chromium`, `chromium-browser`, `google-chrome-stable`,
`google-chrome` (and the macOS app bundles).

Not used:

- **Brave** (1.100): `--dump-dom` hangs without printing anything.
- **Firefox**: its headless mode can take screenshots but has no
  `--dump-dom`; reading the DOM would need WebDriver/Marionette.
- **WebKitGTK / QtWebEngine as a library**: large dependencies against the
  project's minimalism, and they meet the same challenges.

Details (`bot_wall_fetch.cpp`):

- The browser runs in its own process group with a clean signal mask (the
  fetch worker blocks `SIGCHLD`; a Chromium that inherits that hangs), stdin
  and stderr on `/dev/null`, and without the development shell's
  `LD_LIBRARY_PATH`.
- Its profile is `cache_dir()/headless-chromium`, separate from the user's
  own browser; cookies a site sets there are kept for the next load. One
  run at a time (a second instance on the same profile would hand its URL
  to the first).
- Stop (Esc) and a 60 s limit kill the whole process group; output is capped
  at 12 MiB.
- Only `http(s)` URLs are accepted, so a `headless:` link cannot pass
  browser flags or `file:` paths.
- Linux and macOS desktop builds only (not Android, not the browser build).

**User-Agent.** Headless Chromium stamps `HeadlessChrome` into its agent.
Sites treat that token as a bot and refuse the load before any script runs.
The dump therefore passes `--user-agent` with the reduced agent a windowed
Chromium of the same generation sends (`Chrome/158.0.0.0`, platform matching
the host: Linux, macOS or Windows). The browser is Chromium; the flag only
drops the headless label. Other headless signals (`navigator.webdriver`,
client hints, the lack of a window) stay as the browser ships them. There
is no stealth patch and no CAPTCHA solving. Pages that fingerprint past the
agent still fail, and the open-access copy, the archive and the user's own
browser remain the ways to those.

## Limits and later

- Sites behind DataDome, PerimeterX and most Cloudflare challenges stay
  unreadable in xanatoo itself; the banner points elsewhere.
- Possible later: an open-access lookup for pages without a DOI in the URL
  (from `citation_doi` meta tags of a cached copy), an "always load this
  site headless" site hint.
