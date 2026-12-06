# GitLab

[← Services](index.md)

Enter `gitlab:group/project`, including every subgroup.
[GitLab itself](gitlab:gitlab-org/gitlab) is one.

The service strip searches projects and switches between files, issues and
merge requests. The project address opens **About**, as on GitHub.
**Releases** and **Tags** work the same way.
To browse a branch, tag or commit, append `/-/tree?ref=REVISION`. Encode a
slash in a revision as `%2F`.

A file at a revision is a [`git:` address](git.md).

These live on gitlab.com. GNOME, KDE, Debian and freedesktop keep their own
GitLab hosts, which this address does not open.

## GitLab itself

- [GitLab](gitlab:gitlab-org/gitlab) — the application
- [GitLab FOSS](gitlab:gitlab-org/gitlab-foss) — the open-source edition
- [GitLab Runner](gitlab:gitlab-org/gitlab-runner) — CI job runner
- [Gitaly](gitlab:gitlab-org/gitaly) — the Git storage service
- [GitLab Shell](gitlab:gitlab-org/gitlab-shell) — SSH and Git access
- [GitLab Pages](gitlab:gitlab-org/gitlab-pages) — static sites
- [Container Registry](gitlab:gitlab-org/container-registry) — container images
- [Omnibus](gitlab:gitlab-org/omnibus-gitlab) — the packaged installation
- [Helm chart](gitlab:gitlab-org/charts/gitlab) — GitLab on Kubernetes
- [Development Kit](gitlab:gitlab-org/gitlab-development-kit) — a local GitLab
- [glab](gitlab:gitlab-org/cli) — the command-line client
- [VS Code extension](gitlab:gitlab-org/gitlab-vscode-extension) — the editor client
- [GitLab Language Server](gitlab:gitlab-org/editor-extensions/gitlab-lsp) — editor language support
- [Kubernetes agent](gitlab:gitlab-org/cluster-integration/gitlab-agent) — cluster integration
- [Terraform provider](gitlab:gitlab-org/terraform-provider-gitlab) — manage GitLab from Terraform
- [GitLab UI](gitlab:gitlab-org/gitlab-ui) — the interface components
- [GitLab SVGs](gitlab:gitlab-org/gitlab-svgs) — the icon set
- [Docs](gitlab:gitlab-org/gitlab-docs) — the documentation site
- [about.gitlab.com](gitlab:gitlab-com/www-gitlab-com) — the public website

## Drawing, electronics and making

- [Inkscape](gitlab:inkscape/inkscape) — vector drawing
- [Inkscape extensions](gitlab:inkscape/extensions) — extra tools
- [Inkscape documentation](gitlab:inkscape/inkscape-docs/documentation) — the manual
- [Inkscape website](gitlab:inkscape/inkscape-web) — inkscape.org
- [KiCad](gitlab:kicad/code/kicad) — electronic design
- [KiCad symbols](gitlab:kicad/libraries/kicad-symbols) — schematic symbols
- [KiCad footprints](gitlab:kicad/libraries/kicad-footprints) — board footprints
- [KiCad 3D models](gitlab:kicad/libraries/kicad-packages3D) — package models
- [KiCad templates](gitlab:kicad/libraries/kicad-templates) — project templates
- [KiCad documentation](gitlab:kicad/services/kicad-doc) — the manuals
- [OpenRGB](gitlab:CalcProgrammer1/OpenRGB) — RGB lighting control
- [Eigen](gitlab:libeigen/eigen) — linear algebra
- [Graphviz](gitlab:graphviz/graphviz) — graph layout
- [libtiff](gitlab:libtiff/libtiff) — the TIFF library

## Phones, the desktop and the web

- [Lomiri](gitlab:ubports/development/core/lomiri) — the Ubuntu Touch shell
- [Clickable](gitlab:clickable/clickable) — build Ubuntu Touch apps
- [F-Droid client](gitlab:fdroid/fdroidclient) — the Android app store
- [F-Droid data](gitlab:fdroid/fdroiddata) — the app recipes
- [fdroidserver](gitlab:fdroid/fdroidserver) — build and publish a repository
- [Privileged extension](gitlab:fdroid/privileged-extension) — install apps without prompts
- [Repomaker](gitlab:fdroid/repomaker) — make your own F-Droid repository
- [F-Droid website](gitlab:fdroid/fdroid-website) — f-droid.org
- [Aurora Store](gitlab:AuroraOSS/AuroraStore) — a Play Store client
- [Aurora Droid](gitlab:AuroraOSS/AuroraDroid) — an F-Droid client
- [NewsFlash](gitlab:news-flash/news_flash) — a feed reader
- [NewsFlash GTK](gitlab:news-flash/news_flash_gtk) — the desktop feed reader
- [Flare](gitlab:schmiddi-on-mobile/flare) — a Signal client
- [Railway](gitlab:schmiddi-on-mobile/railway) — train departures
- [Pipeline](gitlab:schmiddi-on-mobile/pipeline) — a YouTube client
- [eg25-manager](gitlab:mobian1/eg25-manager) — the PinePhone modem
- [callaudiod](gitlab:mobian1/callaudiod) — phone call audio
- [LibreWolf source](gitlab:librewolf-community/browser/source) — a Firefox fork
- [LibreWolf settings](gitlab:librewolf-community/settings) — the default configuration
- [iTerm2](gitlab:gnachman/iterm2) — a terminal for macOS

## Systems, networking and mail

- [QEMU](gitlab:qemu-project/qemu) — a machine emulator
- [libvirt](gitlab:libvirt/libvirt) — virtualization API
- [osinfo-db](gitlab:libosinfo/osinfo-db) — operating-system metadata
- [libosinfo](gitlab:libosinfo/libosinfo) — the metadata library
- [Cockpit](gitlab:cockpit-project/cockpit) — a web console for servers
- [Wireshark](gitlab:wireshark/wireshark) — a packet analyzer
- [cryptsetup](gitlab:cryptsetup/cryptsetup) — disk encryption
- [AppArmor](gitlab:apparmor/apparmor) — mandatory access control
- [OpenConnect](gitlab:openconnect/openconnect) — a VPN client
- [vpnc-scripts](gitlab:openconnect/vpnc-scripts) — VPN routing scripts
- [GnuTLS](gitlab:gnutls/gnutls) — a TLS library
- [libtasn1](gitlab:gnutls/libtasn1) — ASN.1
- [libidn2](gitlab:libidn/libidn2) — internationalized domain names
- [wget2](gitlab:gnuwget/wget2) — a file downloader
- [gpsd](gitlab:gpsd/gpsd) — GPS receivers
- [NTPsec](gitlab:NTPsec/ntpsec) — network time
- [procps](gitlab:procps-ng/procps) — `ps`, `top` and friends
- [Mutt](gitlab:muttmua/mutt) — a mail client
- [GNU Mailman](gitlab:mailman/mailman) — mailing lists
- [HyperKitty](gitlab:mailman/hyperkitty) — the Mailman archive
- [Postorius](gitlab:mailman/postorius) — the Mailman web interface
- [Mailman web](gitlab:mailman/mailman-web) — HyperKitty and Postorius together
- [freedesktop-sdk](gitlab:freedesktop-sdk/freedesktop-sdk) — a runtime for Flatpak
- [BuildStream](gitlab:BuildStream/buildstream) — build integration

## Games and small engines

- [Veloren](gitlab:veloren/veloren) — a voxel role-playing game
- [Airshipper](gitlab:veloren/airshipper) — the Veloren launcher
- [Veloren site](gitlab:veloren/site) — veloren.net
- [Solarus](gitlab:solarus-games/solarus) — a Zelda-like game engine
- [Solarus quest editor](gitlab:solarus-games/solarus-quest-editor) — make Solarus games
- [Anarch](gitlab:Drummyfish/Anarch) — a tiny 3D shooter
- [raycastlib](gitlab:Drummyfish/raycastlib) — a raycasting library
- [small3dlib](gitlab:Drummyfish/small3dlib) — a software 3D library
- [tinyphysicsengine](gitlab:Drummyfish/tinyphysicsengine) — a small physics engine
- [SAF](gitlab:Drummyfish/SAF) — a tiny game library
- [Bitcoin Cash Node](gitlab:bitcoin-cash-node/bitcoin-cash-node) — a Bitcoin Cash client
