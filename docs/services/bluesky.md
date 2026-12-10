# Bluesky — places to start

[← Services](index.md)

[Bluesky](https://bsky.app/) is a microblogging network built on the open
[AT Protocol](https://atproto.com/). Every account is a domain-style handle
(`alice.bsky.social`, or a domain its owner controls, like `nature.com`), and
anyone can publish a *custom feed*: an algorithm or a curated list that picks
posts from the whole network. xanatoo reads it through the public AppView —
no account, read-only.

| Address | Shows |
|---------|-------|
| `bsky:` | the Discover feed (also `https://bsky.app/`) |
| `bsky:HANDLE` | an account's posts and reposts, its profile on top |
| `bsky:HANDLE/replies` · `/media` · `/feeds` | the same with replies, only pictures and video, or the feeds the account publishes |
| `bsky:HANDLE/post/RKEY` | a post with the thread above it and every reply |
| `bsky:HANDLE/feed/RKEY` | a custom feed published by `HANDLE` |
| `bsky:hashtag/TAG` | the top posts tagged `#TAG` |
| `bsky:search?query=WORDS` | posts found, newest first |

Links to `bsky.app` profiles, posts, feeds and hashtags open natively, and so
do the mentions and hashtags inside posts. To search all posts, use the search
keyword `bs` (see [Search](../../examples/directory/search.md)) —
[search: “hypertext”](bsky:search?query=hypertext). Replies to a post are
behind its *comments* link. Every account also has an
RSS feed at `https://bsky.app/profile/HANDLE/rss`.

## Feeds

Public custom feeds open without signing in. The additional feeds below
returned posts through the public AppView on 2026-12-10.

### Starting points

- [Discover](bsky:bsky.app/feed/whats-hot) — Bluesky's trending posts ·
  [What's Hot Classic](bsky:bsky.app/feed/hot-classic) ·
  [Bluesky Team](bsky:bsky.app/feed/bsky-team)
- [📰 News](bsky:aendra.com/feed/verified-news) — headlines from verified news
  organisations, newest first
- [Science](bsky:bossett.social/feed/for-science) — curated posts from working
  scientists
- [Astronomy](bsky:emily.space/feed/astro) — posts by astronomers
- [SciArt](bsky:flyingtrilobite.com/feed/aaadepeaxdboc) — where art meets science
- [What's History](bsky:rauchway.bsky.social/feed/aaaby3zazwhrq) — historians
- [GreenSky](bsky:ketanjoshi.co/feed/aaabkznpn5x2g) — climate and energy
- [Urbanism+](bsky:fema.monster/feed/aaaotfjzjplna) — transit, cycling, cities
- [Game Dev](bsky:trezy.codes/feed/game-dev) — every side of making games
- [BookSky](bsky:clarabelle.xyz/feed/aaabrbjcg4hmk) — reading and books
- [📽️ Film](bsky:francesmeh.reviews/feed/aaaotdzmoni2q) — film lovers
- [What's Cooking](bsky:clarabelle.xyz/feed/aaai43yetqshu) — cooking, baking,
  fermentation
- [Gardening](bsky:eepy.bsky.social/feed/aaao6g552b33o) — houseplants, flowers,
  chickens
- [Birds!](bsky:daryllmarie.bsky.social/feed/aaagllxbcbsje) ·
  [Marine Life!](bsky:daryllmarie.bsky.social/feed/aaacjerk7gwek)
- [Artists: Trending](bsky:bsky.art/feed/art-new) — image posts from artists

### News and public life

- [WorldNews](bsky:allyann.bsky.social/feed/aaajaq4ut77am) ·
  [Portland, Maine](bsky:theportlandhub.bsky.social/feed/aaaiyesff7jhc) ·
  [Southern California Local News](bsky:carolynburt.com/feed/aaahjnwp7uuda)
- [Journalism Feed](bsky:carlivelocci.com/feed/aaabz6vfcvfde) ·
  [No-Hype Tech Journalism](bsky:eryk.bsky.social/feed/nohype) ·
  [Disability Justice](bsky:sfdirewolf.bsky.social/feed/aaaba7ikg4sho)

### Science, health and nature

- [Climate Science](bsky:graocat.bsky.social/feed/aaak2fw3dx2gq) ·
  [MathSky](bsky:afreeparticle.com/feed/aaaa7a47hvldi) ·
  [Physics](bsky:afreeparticle.com/feed/aaap6gzsvt6dg)
- [Urban Geology](bsky:geohenning.bsky.social/feed/aaaiis4kprfta) ·
  [Geology, Rocks and Fossils](bsky:silverhavok.bsky.social/feed/aaaeu7zrfhx5c) ·
  [The Ocean Commotion](bsky:drandrewthaler.bsky.social/feed/aaaishbxt52m6)
- [Ocean Optimism](bsky:oceansteinmann.bsky.social/feed/aaap7r3fsydqe) ·
  [Intensive Care Medicine](bsky:whistlingdixie.bsky.social/feed/aaagtwz5tcwpi) ·
  [Emergency Medicine](bsky:moderation.medsky.network/feed/emergency-med)
- [Fungi Friends](bsky:goose.art/feed/aaaf2pqeodmpy) ·
  [Mycology and Fungi](bsky:easterncoyote.bsky.social/feed/aaaiexvr2wzgg) ·
  [Nature Photography](bsky:avianwi13.bsky.social/feed/aaaeu3w7ci7aw)

### Computing and the open web

- [Linux](bsky:mackuba.eu/feed/linux) ·
  [Open Source](bsky:skyfeed.eu/feed/h-opensource) ·
  [Python Programming](bsky:clairem.secondlife.bio/feed/aaajf4zkrdcte)
- [Graphics Programming](bsky:cohae.dev/feed/gprogramming) ·
  [IndieWeb](bsky:kevinmarks.com/feed/aaact2ln2gffk) ·
  [ATProto](bsky:mackuba.eu/feed/atproto)
- [ATProto Top Threads](bsky:mackuba.eu/feed/atproto-threads) ·
  [Retrocomputing](bsky:thomasfuchs.at/feed/aaabo5oe7bzok)

### Arts, games, books and history

- [Photography](bsky:bsky.art/feed/photography) ·
  [Comics](bsky:doginacafe.bsky.social/feed/aaais3gxsfqcm) ·
  [Graphic Design](bsky:notthinkingtoday.bsky.social/feed/aaacramas6xd4)
- [Game Art & Animation](bsky:genrouthier.bsky.social/feed/aaakfqrybls7o) ·
  [Indie Music](bsky:iplayitofflegit.bsky.social/feed/indie-music) ·
  [MusicSky](bsky:cookieduh.xyz/feed/aaagw7oidihfs)
- [Poetry](bsky:bsky.art/feed/poetry) ·
  [Book Bans & Libraries](bsky:debbieohi.com/feed/bookbans) ·
  [Libraries & Librarians](bsky:booksavvy.bsky.social/feed/aaadfdr3fhrxu)
- [Museums](bsky:friel.bsky.social/feed/aaaoudweck6uy) ·
  [Archaeology](bsky:gabriellanonino.com/feed/aaabwyaqb3pkk) ·
  [Indie Devs & Games](bsky:patrickhenschel.de/feed/aaakemvkhn4xq)
- [All Things TTRPG](bsky:johncarney.dev/feed/aaabrflewwwxc) ·
  [Chess](bsky:cyancat.bsky.social/feed/aaaeldizmv4qs)

### Food, crafts and getting around

- [Vegan Food](bsky:veganism.bsky.social/feed/aaantbkz6r4ze) ·
  [Vegetable Gardening](bsky:sabbath-schrader.bsky.social/feed/aaaeedbouxthq) ·
  [Crafts](bsky:bsky.art/feed/crafts)
- [Crochet and Knitting](bsky:snowfloe.bsky.social/feed/aaancz7hdxkia) ·
  [Cargo Bikes](bsky:cathytuttle.bsky.social/feed/aaaphiamsh6g2) ·
  [Bikesky](bsky:bikesky.social/feed/aaaeakmaujmlc)
- [Trains, Trolleys!](bsky:radobrien.myatproto.social/feed/aaahjlsiybltw) ·
  [Model Trains](bsky:rychilla.com/feed/model-trains)

### Sports

- [Soccer](bsky:benwright.bsky.social/feed/aaabwtbdpq7ze) ·
  [US Soccer](bsky:jeremydstanley.com/feed/aaab26xgrzpxq) ·
  [NBAsky](bsky:davelevitan.bsky.social/feed/aaadvxju4txkk)
- [College Basketball](bsky:syntherella.bsky.social/feed/CollegeBball) ·
  [MLB+](bsky:parkermolloy.com/feed/aaap7dpu57ve6) ·
  [Baseball Writers & Sites](bsky:mikecarlucci.org/feed/aaaj57xcfuw5o)
- [NHL](bsky:hockeyhotline.bsky.social/feed/aaacm5rbitxqa) ·
  [PWHL Hockey](bsky:warriorrabbit.bsky.social/feed/aaanyo4xmcgce) ·
  [Running](bsky:eisaxt.mountaineering.monster/feed/aaah3cphr6gag)

### Languages and regions

- [Trending Deutsch](bsky:aloa5.eurosky.social/feed/aaadibluoljzc) ·
  [Cartoons deutsch](bsky:jungdrache.bsky.social/feed/aaalkrxduqw72) ·
  [Actualités en français](bsky:pastequepasteque.bsky.social/feed/aaal7ko4ctoiy)
- [Lecture FR](bsky:leandra.eurosky.social/feed/aaancayfviudu) ·
  [Español](bsky:elguiri.bsky.social/feed/aaaozf7zxgwy2) ·
  [Bluesky Ñ](bsky:ealmuina.xyz/feed/spanish)
- [Trending Brasil](bsky:jnascim.info/feed/aaaooavxeutum) ·
  [Notícias no Brasil](bsky:stefano.infoamazonia.org/feed/aaaceuipyppyu) ·
  [ニュース（日本語）](bsky:niwaka-movie.com/feed/aaaajtub7bar2)
- [JP+Illust+Hot](bsky:hi0a.com/feed/aaajfu5lurq44) ·
  [한국어 (SkyFeed)](bsky:udaqueness.blog/feed/aaamsaqurkzls) ·
  [Україна](bsky:gregdek.bsky.social/feed/aaaopytmxybh4)

## Hashtags

### Science and the environment

- [#science](bsky:hashtag/science) ·
  [#astronomy](bsky:hashtag/astronomy) ·
  [#space](bsky:hashtag/space) ·
  [#history](bsky:hashtag/history)
- [#MathSky](bsky:hashtag/MathSky) ·
  [#Physics](bsky:hashtag/Physics) ·
  [#Geology](bsky:hashtag/Geology) ·
  [#Paleontology](bsky:hashtag/Paleontology)
- [#Archaeology](bsky:hashtag/Archaeology) ·
  [#Ocean](bsky:hashtag/Ocean) ·
  [#ClimateSky](bsky:hashtag/ClimateSky) ·
  [#Conservation](bsky:hashtag/Conservation)
- [#Biodiversity](bsky:hashtag/Biodiversity) ·
  [#Fungi](bsky:hashtag/Fungi) ·
  [#Mycology](bsky:hashtag/Mycology) ·
  [#Birds](bsky:hashtag/Birds)
- [#Birding](bsky:hashtag/Birding)

### Computing and the open web

- [#linux](bsky:hashtag/linux) ·
  [#opensource](bsky:hashtag/opensource) ·
  [#FOSS](bsky:hashtag/FOSS) ·
  [#retrocomputing](bsky:hashtag/retrocomputing)
- [#atproto](bsky:hashtag/atproto) ·
  [#IndieWeb](bsky:hashtag/IndieWeb) ·
  [#WebDev](bsky:hashtag/WebDev) ·
  [#Python](bsky:hashtag/Python)
- [#RustLang](bsky:hashtag/RustLang) ·
  [#NixOS](bsky:hashtag/NixOS) ·
  [#SelfHosting](bsky:hashtag/SelfHosting) ·
  [#Accessibility](bsky:hashtag/Accessibility)
- [#a11y](bsky:hashtag/a11y)

### Arts, photography and making

- [#art](bsky:hashtag/art) ·
  [#photography](bsky:hashtag/photography) ·
  [#pixelart](bsky:hashtag/pixelart) ·
  [#Illustration](bsky:hashtag/Illustration)
- [#Comics](bsky:hashtag/Comics) ·
  [#Sketchbook](bsky:hashtag/Sketchbook) ·
  [#Watercolor](bsky:hashtag/Watercolor) ·
  [#SciArt](bsky:hashtag/SciArt)
- [#NaturePhotography](bsky:hashtag/NaturePhotography) ·
  [#StreetPhotography](bsky:hashtag/StreetPhotography) ·
  [#FilmPhotography](bsky:hashtag/FilmPhotography) ·
  [#Pottery](bsky:hashtag/Pottery)
- [#Knitting](bsky:hashtag/Knitting) ·
  [#Crochet](bsky:hashtag/Crochet) ·
  [#Sewing](bsky:hashtag/Sewing) ·
  [#Woodworking](bsky:hashtag/Woodworking)

### Books, culture and media

- [#books](bsky:hashtag/books) ·
  [#BookSky](bsky:hashtag/BookSky) ·
  [#AmReading](bsky:hashtag/AmReading) ·
  [#WritingCommunity](bsky:hashtag/WritingCommunity)
- [#Poetry](bsky:hashtag/Poetry) ·
  [#LibrarySky](bsky:hashtag/LibrarySky) ·
  [#GLAM](bsky:hashtag/GLAM) ·
  [#Museums](bsky:hashtag/Museums)
- [#FilmSky](bsky:hashtag/FilmSky) ·
  [#Animation](bsky:hashtag/Animation) ·
  [#MusicSky](bsky:hashtag/MusicSky) ·
  [#Jazz](bsky:hashtag/Jazz)
- [#IndieMusic](bsky:hashtag/IndieMusic)

### Games and sports

- [#gamedev](bsky:hashtag/gamedev) ·
  [#IndieGameDev](bsky:hashtag/IndieGameDev) ·
  [#IndieGames](bsky:hashtag/IndieGames) ·
  [#Godot](bsky:hashtag/Godot)
- [#TTRPG](bsky:hashtag/TTRPG) ·
  [#BoardGames](bsky:hashtag/BoardGames) ·
  [#Chess](bsky:hashtag/Chess) ·
  [#WNBA](bsky:hashtag/WNBA)
- [#NBA](bsky:hashtag/NBA) ·
  [#MLB](bsky:hashtag/MLB) ·
  [#NHL](bsky:hashtag/NHL) ·
  [#PWHL](bsky:hashtag/PWHL)
- [#Football](bsky:hashtag/Football) ·
  [#Running](bsky:hashtag/Running) ·
  [#Cycling](bsky:hashtag/Cycling)

### Food, gardens and places

- [#FoodSky](bsky:hashtag/FoodSky) ·
  [#Cooking](bsky:hashtag/Cooking) ·
  [#Baking](bsky:hashtag/Baking) ·
  [#Sourdough](bsky:hashtag/Sourdough)
- [#Gardening](bsky:hashtag/Gardening) ·
  [#NativePlants](bsky:hashtag/NativePlants) ·
  [#Houseplants](bsky:hashtag/Houseplants) ·
  [#Urbanism](bsky:hashtag/Urbanism)
- [#PublicTransit](bsky:hashtag/PublicTransit) ·
  [#BikeSky](bsky:hashtag/BikeSky) ·
  [#TrainSky](bsky:hashtag/TrainSky) ·
  [#OpenStreetMap](bsky:hashtag/OpenStreetMap)

### Languages and regions

- [#Deutsch](bsky:hashtag/Deutsch) ·
  [#Actualités](bsky:hashtag/Actualit%C3%A9s) ·
  [#Québec](bsky:hashtag/Qu%C3%A9bec) ·
  [#Literatura](bsky:hashtag/Literatura)
- [#Fútbol](bsky:hashtag/F%C3%BAtbol) ·
  [#Brasil](bsky:hashtag/Brasil) ·
  [#ArteBR](bsky:hashtag/ArteBR) ·
  [#日本語](bsky:hashtag/%E6%97%A5%E6%9C%AC%E8%AA%9E)
- [#イラスト](bsky:hashtag/%E3%82%A4%E3%83%A9%E3%82%B9%E3%83%88) ·
  [#한국어](bsky:hashtag/%ED%95%9C%EA%B5%AD%EC%96%B4) ·
  [#Україна](bsky:hashtag/%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D0%B0)

## Accounts

### Bluesky and the AT Protocol

- [@bsky.app](bsky:bsky.app) — the official account: announcements, features
- [@atproto.com](bsky:atproto.com) — protocol developers
- [@safety.bsky.app](bsky:safety.bsky.app) — trust and safety updates
- [@jay.bsky.team](bsky:jay.bsky.team) (founder) ·
  [@pfrazee.com](bsky:pfrazee.com) (CTO) ·
  [@bnewbold.net](bsky:bnewbold.net) (protocol engineer)
- [@danabra.mov](bsky:danabra.mov) — Dan Abramov, essays on how atproto works
- [@mackuba.eu](bsky:mackuba.eu) — Kuba Suder, tools and deep dives on the network

### Built on atproto

- [@leaflet.pub](bsky:leaflet.pub) — blogs and newsletters
- [@whtwnd.com](bsky:whtwnd.com) — WhiteWind, Markdown blogs
- [@frontpage.fyi](bsky:frontpage.fyi) — a federated link aggregator
- [@tangled.org](bsky:tangled.org) — a code forge
- [@smokesignal.events](bsky:smokesignal.events) — events
- [@skyfeed.app](bsky:skyfeed.app) — a client with a feed builder

### Science

- [@nature.com](bsky:nature.com) · [@science.org](bsky:science.org) ·
  [@newscientist.com](bsky:newscientist.com) ·
  [@quantamagazine.org](bsky:quantamagazine.org)
- [@esa.int](bsky:esa.int) — European Space Agency
- [@uahirise.bsky.social](bsky:uahirise.bsky.social) — HiRISE images of Mars

### Technology and the open web

- [@eff.org](bsky:eff.org) · [@archive.org](bsky:archive.org) ·
  [@wikipedia.org](bsky:wikipedia.org) · [@w3.org](bsky:w3.org) ·
  [@mozilla.org](bsky:mozilla.org)
- [@timbl.bsky.social](bsky:timbl.bsky.social) — Tim Berners-Lee
- [@doctorow.pluralistic.net](bsky:doctorow.pluralistic.net) — Cory Doctorow
- [@molly.wiki](bsky:molly.wiki) — Molly White, *Citation Needed*
- [@simonwillison.net](bsky:simonwillison.net) — Simon Willison
- [@kottke.org](bsky:kottke.org) — "fine hypertext products since 1998"
- [@werd.io](bsky:werd.io) — Ben Werdmuller
- [@404media.co](bsky:404media.co) · [@arstechnica.com](bsky:arstechnica.com) ·
  [@theverge.com](bsky:theverge.com) · [@lwndotnet.bsky.social](bsky:lwndotnet.bsky.social)
- [@kde.org](bsky:kde.org) · [@gnome.org](bsky:gnome.org) ·
  [@github.com](bsky:github.com)

### News

- [@apnews.com](bsky:apnews.com) · [@reuters.com](bsky:reuters.com) ·
  [@npr.org](bsky:npr.org) · [@theguardian.com](bsky:theguardian.com) ·
  [@nytimes.com](bsky:nytimes.com) · [@propublica.org](bsky:propublica.org)

### Writers and people

- [@xkcd.com](bsky:xkcd.com) — Randall Munroe
- [@hankgreen.bsky.social](bsky:hankgreen.bsky.social) — Hank Green
- [@neilhimself.neilgaiman.com](bsky:neilhimself.neilgaiman.com) — Neil Gaiman
- [@stephenfry.bsky.social](bsky:stephenfry.bsky.social) — Stephen Fry
- [@georgetakei.bsky.social](bsky:georgetakei.bsky.social) — George Takei
- [@markhamillofficial.bsky.social](bsky:markhamillofficial.bsky.social) — Mark Hamill
- [@craigmod.com](bsky:craigmod.com) — Craig Mod, writer and photographer

### News, investigations and world affairs

- [Bellingcat](bsky:bellingcat.com) ·
  [FRANCE 24](bsky:france24.com) ·
  [Al Jazeera English](bsky:aljazeera.com)
- [Rest of World](bsky:restofworld.org) ·
  [The Conversation](bsky:theconversation.com) ·
  [The Markup](bsky:themarkup.org)
- [ICIJ](bsky:icij.org) ·
  [The Intercept](bsky:theintercept.com) ·
  [Semafor](bsky:semafor.com)
- [Byline Times](bsky:bylinetimes.bsky.social) ·
  [The Texas Tribune](bsky:texastribune.org) ·
  [Mississippi Free Press](bsky:mississippifreepress.org)
- [Mediapart](bsky:mediapart.fr) ·
  [taz](bsky:taz.de) ·
  [DIE ZEIT](bsky:zeit.de)
- [elDiario.es](bsky:eldiario.es) ·
  [The Kyiv Independent](bsky:kyivindependent.com)

### Space, science and research

- [ESO](bsky:eso.org) ·
  [CERN](bsky:cern.bsky.social) ·
  [bioRxiv Preprints](bsky:biorxivpreprint.bsky.social)
- [PNAS](bsky:pnas.org) ·
  [PLOS](bsky:plos.org) ·
  [Emily Hunt](bsky:emily.space)
- [Katie Mack](bsky:astrokatie.com) ·
  [Phil Plait](bsky:philplait.bsky.social)

### Climate, wildlife and the outdoors

- [Ketan Joshi](bsky:ketanjoshi.co) ·
  [Carbon Brief](bsky:carbonbrief.org) ·
  [Grist](bsky:grist.org)
- [Inside Climate News](bsky:insideclimatenews.org) ·
  [Climate Central](bsky:climatecentral.org) ·
  [Cornell Lab of Ornithology](bsky:cornellbirds.bsky.social)
- [Mongabay](bsky:mongabay.com) ·
  [Katharine Hayhoe](bsky:katharinehayhoe.com) ·
  [Andrew D Thaler](bsky:drandrewthaler.bsky.social)
- [AvianWI](bsky:avianwi13.bsky.social) ·
  [Business Goose](bsky:goose.art)

### Free software, web and computing

- [NixOS Foundation](bsky:nixos.org) ·
  [Godot Engine](bsky:godotengine.org) ·
  [Blender](bsky:blender.org)
- [Krita](bsky:krita.org) ·
  [Inkscape](bsky:inkscape.org) ·
  [VideoLAN](bsky:videolan.org)
- [Python Software Foundation](bsky:python.org) ·
  [Rust Language](bsky:rust-lang.org) ·
  [htmx](bsky:htmx.org)
- [Drew DeVault](bsky:drewdevault.com) ·
  [Amos Wenger](bsky:fasterthanli.me) ·
  [Cassidy Williams](bsky:cassidoo.co)
- [swyx](bsky:swyx.io) ·
  [Thomas Fuchs](bsky:thomasfuchs.at) ·
  [Kevin Marks](bsky:kevinmarks.com)

### Museums, libraries and archives

- [British Library](bsky:britishlibrary.bsky.social) ·
  [Europeana](bsky:europeana.bsky.social) ·
  [Smithsonian Magazine](bsky:smithsonianmag.bsky.social)
- [Museum of English Rural Life](bsky:themerl.bsky.social) ·
  [Wellcome Collection](bsky:wellcomecollection.bsky.social) ·
  [Museo del Prado](bsky:museodelprado.es)
- [Digital Public Library of America](bsky:dpla.bsky.social)

### Books, comics and illustration

- [Debbie Ridpath Ohi](bsky:debbieohi.com) ·
  [Stephen King](bsky:stephenking.bsky.social) ·
  [John Scalzi](bsky:scalzi.com)
- [N. K. Jemisin](bsky:nkjemisin.bsky.social) ·
  [T. Kingfisher](bsky:tkingfisher.com) ·
  [Ann Leckie](bsky:annleckie.com)
- [Bookshop.org](bsky:bookshop.org) ·
  [Tor Books](bsky:torbooks.bsky.social) ·
  [Clarkesworld](bsky:clarkesworldmagazine.com)
- [Boulet](bsky:bouletcorp.bsky.social) ·
  [Kate Beaton](bsky:katebeaton.bsky.social) ·
  [@bsky.art](bsky:bsky.art)
- [Kim Hu](bsky:kim-hu.com) ·
  [Glendon Mellow](bsky:flyingtrilobite.com)

### Games, film and music

- [Trezy](bsky:trezy.codes) ·
  [Brian Crecente](bsky:crecente.bsky.social) ·
  [itch.io](bsky:itch.io)
- [Polygon](bsky:polygon.com) ·
  [Digital Foundry](bsky:digitalfoundry.bsky.social) ·
  [Frances (Meh Reviews)](bsky:francesmeh.reviews)
- [Letterboxd](bsky:letterboxd.social) ·
  [The Criterion Collection](bsky:criterion.bsky.social) ·
  [Bandcamp](bsky:bandcamp.com)
- [Pitchfork](bsky:pitchfork.com) ·
  [MusicBrainz](bsky:musicbrainz.org) ·
  [Stephen Belovarich](bsky:iplayitofflegit.bsky.social)

### Cities, mobility, maps and policy

- [Strong Towns](bsky:strongtowns.org) ·
  [The Urbanist](bsky:theurbanist.org) ·
  [Transit](bsky:transit.app)
- [League of American Bicyclists](bsky:bikeleague.org) ·
  [Seattle Bike Blog](bsky:seattlebikeblog.com) ·
  [Bikesky](bsky:bikesky.social)
- [Cathy Tuttle](bsky:cathytuttle.bsky.social) ·
  [fema](bsky:fema.monster) ·
  [Our World in Data](bsky:ourworldindata.org)

### Sports

- [The Athletic](bsky:theathletic.com) ·
  [FanGraphs Baseball](bsky:fangraphs.com) ·
  [Baseball Reference](bsky:baseball-reference.com)
- [Defector](bsky:defector.com) ·
  [Dave Levitan](bsky:davelevitan.bsky.social) ·
  [Mike Parilla](bsky:readyedgemont.com)

### Disability and accessibility

- [Alice Wong](bsky:sfdirewolf.bsky.social) ·
  [Léonie Watson](bsky:tink.uk)

## More

- [Social and the Fediverse](../../examples/directory/social.md) — Bluesky accounts as RSS
  feeds, and the other networks
- [Bluesky feed directory (goodfeeds.co)](https://goodfeeds.co/) ·
  [atproto apps (atproto.com)](https://atproto.com/)
