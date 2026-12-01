# MEGA

xanatoo opens public [MEGA](https://mega.nz) file and folder links and
decrypts them on the client, as MEGA's own web client does. It does not
log in. The feature needs a native TLS backend (OpenSSL or Mbed TLS); the
browser build has none.

## Addresses

The key in a MEGA web link is in the URL fragment (`#…`). xanatoo uses
the fragment of an address for passages, so it opens MEGA links as `mega:`
refs and puts `!` in place of `#`:

| Address | Shows |
|---------|-------|
| `mega:file/HANDLE!KEY` | a public file: name, size, Download link |
| `mega:folder/HANDLE!KEY` | the root of a public folder link |
| `mega:folder/HANDLE!KEY/folder/NODE` | a folder inside it |
| `mega:folder/HANDLE!KEY/file/NODE` | a file inside it |
| `…?download` | the decrypted file, as a download |

When you open a `https://mega.nz/file/…#…`, `…/folder/…#…`, `…/embed/…#…`
or a legacy `#!H!K` / `#F!H!K[!N]` link, xanatoo turns it into a `mega:` ref
first. Open in Web Browser and Copy Web Address give the `mega.nz` link
back.

## Pages

- **Folder:** the folder's name and its path inside the link, then the
  number of files and their total size across the whole subtree. Below
  that come the subfolders with their own counts, and the files with
  size and upload date. Entries are sorted by name.
- **File:** name, size, upload date (for files inside a folder) and a
  **Download** link.

## Downloads

A Download link first offers the file in the Downloads panel, under its
real name and size. Once you confirm, it streams to disk and is decrypted
(AES-CTR) on the way. At the end, MEGA's chunk MAC is checked; if it does
not match, the download fails. You can cancel at any time.

MEGA limits how much an IP may download without an account. Once that
transfer quota is used up, the API gives no download address or the
storage server answers 509. Either way, xanatoo reports the quota as the
cause.

## Not yet

- Thumbnails and previews (MEGA's `fa` file attributes).
- Playing audio and video in the Media panel without downloading first.
- Logging in, account files, uploads.
- The browser build (no AES there; WebCrypto would do it).
