# Git file download

[← Services](index.md)

Paste a `git:` address to open the download prompt. The file is streamed
directly from the host.

- [GitHub README](git:github.com/xanatoo/xanatoo?path=README.md) · `git:github.com/OWNER/REPO?path=PATH&ref=REVISION`
- [GitLab README](git:gitlab.com/gitlab-org/gitlab?path=README.md) · `git:gitlab.com/GROUP/PROJECT?path=PATH&ref=REVISION`
- [Radicle file at a commit](git:radicle/seed.radicle.dev/rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5?path=systemd/radicle-httpd.service&ref=570a7eb141b6ba001713c46345d79b6fead1ca15) · `git:radicle/SEED/rad:RID?path=PATH&ref=COMMIT`

On GitHub and GitLab, omit `ref` for the default branch, or supply a branch,
tag, or commit SHA. Radicle requires an HTTPS seed serving the repository
and a full 40-digit commit SHA. Percent-encode special characters in query
values, for example `%20` for a space and `%23` for a hash.

GitHub and GitLab also accept a full, 40-digit Git blob SHA in place of
the path and revision. The download is named after the SHA. The same bytes
can appear under different filenames and revisions.

- [GitHub blob](git:github.com/git/git?blob=665ce5f5a83647619fba9157fa9b0141ae8b228b)
- [GitLab blob](git:gitlab.com/gitlab-org/gitlab?blob=b0400317536e10b7c8895572f5b850693a113f16)

For content-addressed storage, keep the blob reachable from a branch or tag
so the host can continue serving it. Use `git hash-object FILE` in a SHA-1
repository to calculate the Git blob ID.

The repository browsers are [GitHub](github.md) and [GitLab](gitlab.md).
