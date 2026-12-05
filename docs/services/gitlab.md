# GitLab

[← Services](index.md)

Enter `gitlab:group/project`, including every subgroup.
[GitLab itself](gitlab:gitlab-org/gitlab) is one.

The service strip searches projects and switches between files, issues and
merge requests. **About**, **Releases** and **Tags** work as on GitHub.
To browse a branch, tag or commit, append `/-/tree?ref=REVISION`. Encode a
slash in a revision as `%2F`.

A file at a revision is a [`git:` address](git.md).
