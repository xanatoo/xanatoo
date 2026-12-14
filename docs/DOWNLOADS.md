# Web downloads (experimental)

Following an HTTP or HTTPS link now uses the response's MIME type and
`Content-Disposition`, rather than excluding `.pdf`, `.zip`, and similar
extensions before the request. HTML, Markdown, Gemtext, plain text, JSON and
feeds are still rendered as documents. Other types, or any response declared
`Content-Disposition: attachment`, are downloaded without replacing the
current page. Known image links retain the existing image-viewer route.

PDF, DjVu and comic archives (CBZ / CBR / CB7 / CBT) are the exception: they
open in xanatoo as pages ([FIXED_LAYOUT.md](FIXED_LAYOUT.md)), even when sent
as `attachment`, provided this build can show them. The answer streams into
`cache_dir()/documents/` (one file per URL, pruned to 1 GiB at startup), not
into Downloads. To save such a file, or any link, right-click it and choose
**Download Link**: every 200 answer then goes to Downloads, whatever its type,
and the current page stays. The same menu has **Open Link in New Tab**,
**Open Link in Trail View** and **Copy Link Address**.

The toolbar's down-arrow button or **Panels → Downloads** opens a panel
showing active transfers and recently finished files:

- Received bytes and total bytes/percentage when the server supplies
  `Content-Length`; an indeterminate segment when the total is unknown.
- `×` cancels an active transfer, removes its partial file and keeps a
  cancelled entry in the list.
- `Open`, or a click anywhere else on a finished row, reads the file in
  xanatoo. A PDF, DjVu or comic opens as pages, so a document can be saved
  first and viewed afterwards. The transfer does not open the file on its
  own when it finishes.
- `Dir` asks the platform to open the containing folder. Right-click a row
  to open it in a new tab, hand it to another application, or copy its path
  or link.
- Failed transfers report their error. Up to 100 successful downloads are
  remembered in `state_dir()/downloads.conf` and shown next session if their
  files still exist. In-progress/failed transfers do not resume after restart.

Downloads stream to a temporary `.part` file in the same directory as the
destination, so interrupted transfers do not appear as complete files. At
completion, the final name is assigned without overwriting an existing file
(`archive (1).zip`, etc). An untrusted server-provided filename is sanitized
to a local basename. Files are saved in the XDG `Downloads` directory, falling
back to `~/Downloads` on Linux. Portable builds save under their user-data
directory's `downloads/` subdirectory.

On Android 5.1 and later the transfer still streams into that private
directory. When it finishes, xanatoo copies the file into the device
Downloads collection. Android 5.1 through 9 register it with
`DownloadManager`, which shows the system download notification and lists
the file in the Downloads app; this needs the storage permission (granted
at install on Android 5.1, and a prompt on Android 6 through 9). Android 10
and later insert the file through MediaStore Downloads and post a download
notification. A second notification shows progress while bytes are still
arriving. `Open` reads the public file when this app can read that path,
and the private copy otherwise. If storage access is refused, the private
file remains and `Open` still reads it.

Unlike regular web downloads, ebook imports and remote thumbnails still use
xanatoo's internal cache. All of these HTTPS paths require certificate-chain
and hostname verification. Plain HTTP downloads remain explicitly unencrypted;
see [TLS notes](TLS.md).
