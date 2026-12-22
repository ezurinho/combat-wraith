# Research R77: a safe auto-update that installs itself

Date: 2026-12-22

The app already checked GitHub and downloaded the zip with a SHA-256 check, but
it stopped there: the user had to open the release page and copy files by hand.
This round reads how desktop updaters verify, stage, swap and roll back a new
build, then applies the parts that fit a small unsigned Windows overlay.

## Sources

1. GitHub changelog - releases now expose SHA-256 digests for every uploaded
   asset, in the UI, the REST API and the CLI.
   https://github.blog/changelog/2025-06-03-releases-now-expose-digests-for-release-assets/
2. GitHub REST API - release assets and the `digest` field.
   https://docs.github.com/en/rest/releases/assets
3. Velopack - download, apply and restart flow; a pending update can install
   on the next launch; the previous version is kept for rollback.
   https://docs.velopack.io/integrating/overview
4. Squirrel.Windows - update process: check, download and verify, install into
   a versioned folder, keep the previous version, clean up older ones.
   https://github.com/Squirrel/Squirrel.Windows/blob/develop/docs/using/update-process.md
5. OWASP / Zip Slip - a crafted archive with `../` entries can write outside
   the target folder, so entries must be checked before extraction.
   https://security.snyk.io/research/zip-slip-vulnerability
6. Microsoft Learn - `MoveFileEx` with `MOVEFILE_REPLACE_EXISTING` and
   `MOVEFILE_WRITE_THROUGH` for a same-volume replace.
   https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw

## What the references share

- **Two checks beat one.** The checksum list and the GitHub asset digest come
  from the same release but different fields. When both exist they must agree;
  a mismatch fails closed before any file is unpacked.
- **Stage first, swap later.** Unpack into a fresh folder, check the files and
  run the new exe with `--version`. Only a build that answers with the expected
  version becomes a pending update.
- **Never replace a running exe in place.** A small hidden helper waits for the
  old process to exit, keeps a backup, swaps the exe and starts the new build.
  When the new build fails its version check or exits with an error, the helper
  restores the backup.
- **Fail closed and do not loop.** A bad zip, a wrong hash, a missing file or a
  failed start leaves the old install untouched. A version that failed is
  skipped for a day so every launch does not retry the same broken build.
- **User data stays put.** The release zip never carries `offsets.json` or
  `settings.json`; the helper copies only the exe, `offsets.default.json`,
  `README.md` and `LICENSE`.

## What changed

- `src/update_apply.hpp` holds the pure rules: zip entry allowlist, digest
  parse, `--version` line check, pending and failed records, the apply plan
  and the PowerShell helper text.
- `src/update.cpp` checks the digest against `SHA256SUMS.txt`, unpacks and
  stages the zip on its own, runs the hidden helper and applies a pending
  update before the overlay starts.
- `src/menu.cpp` shows the staged state, the `Install now and restart` button
  and the `update ready` header label.
- `src/update_test.cpp` covers the pure rules and, on Windows, runs the real
  unpack, stage, apply and rollback steps against temp folders and a fake exe.
