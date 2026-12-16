# Round 70: event search and copy shown (1.2.60)

## Gap

The replay event list from rounds 68 and 69 had five type filters with live
counts, but finding one specific down, hit or bookmark in a long trace still
meant scanning every row. Sharing a few rows meant taking the whole manifest,
CSV roster or HTML report. Event search and a copy of the visible rows close
those two gaps without changing the trace format.

## What ships

- **Event search**: `#event-search` filters the row list by text across time,
  kind and label, on top of the active type filter (`all`, `hits`, `downs`,
  `bookmarks`, `other`). The list block carries `data-query` and
  `data-shown`; the head reads `shown of total`; the setup check reads
  `listed · shown`. No visible row shows `no events match "<query>"`.
  `/` on the focused stage focuses the field, `Escape` inside the field clears
  it, and `#event-search-clear` clears it with a click (disabled while empty).
- **Copy shown**: `#events-copy` copies the visible rows as `time<TAB>kind<TAB>label`
  lines joined by newlines, using the clipboard API with a hidden textarea
  fallback. It is disabled when zero rows show, stores `data-copied` and
  `data-rows`, and `#events-copy-status` reads `events copied · N event(s)` or
  `copy failed`. It never edits the trace or the saved bookmarks.
- **Key list and shortcuts**: the keys card and the shortcuts line name `/`.

## Tests and limits

- Portable C++ suite: 405 checks (`src/replay_test.cpp`), five new checks for
  the search controls, the initial query, the match/copy functions, the `/`
  key and the copied count.
- Headless Chromium (`tools/replay_browser_test.js`) drives search, clear,
  `/` focus, Escape, the empty state, copy with one row and with zero rows,
  filter plus search combinations and the 390/360 px layouts.
- The search matches the text already painted in each row; it does not parse
  scores or health from the trace. Copying is plain text, not a file export,
  and clipboard permission failures fall back to the textarea or report
  `copy failed`. No live Combat Master capture was used on this host.
