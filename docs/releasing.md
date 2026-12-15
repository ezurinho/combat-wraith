# Publish a release as ezurinho

Only the `ezurinho` account creates a release. The Windows workflow builds the
executable, the zip, the notes and the checksums and uploads them to a release
that already exists; it never creates the release. A release created by a
workflow with `GITHUB_TOKEN` would show `github-actions[bot]`.

## Steps

1. Check the account. The login must print `ezurinho`. Set `.github\version`,
   the `CHANGELOG.md` entry, `docs/RELEASE_NOTES.md` and the README release
   line first: the README release link and the zip name must name a published
   version, and `tools/check_readme_truth.py` fails until they match.

```bash
gh auth status
gh api user --jq .login
```

2. Push the commit and the tag.

```bash
git push origin main
git tag vX.Y.Z
git push origin vX.Y.Z
```

3. Create a draft release as `ezurinho` on that tag. Write the release body in
   a local notes file. The workflow writes its own `RELEASE_NOTES.txt` asset
   with the unsigned-preview instructions; that file is not in the repository.

```bash
gh release create vX.Y.Z \
  --repo ezurinho/combat-wraith \
  --draft \
  --verify-tag \
  --target vX.Y.Z \
  --title "Combat Wraith X.Y.Z (unsigned Windows preview)" \
  --notes-file release-notes.md
```

4. Build and attach the files with the workflow. `windows-release.yml` has a
   `workflow_dispatch` trigger only, so it always runs on the ref you pass.
   It checks `--version` and `--help`, runs `ctest`, verifies the zip does not
   carry `offsets.json`, writes `dist/RELEASE_NOTES.txt` and
   `dist/SHA256SUMS.txt`, and uploads six assets with `--clobber`:
   `combat-wraith.exe`, `CombatWraith-<version>-windows-x64.zip`,
   `offsets.default.json`, `RELEASE_NOTES.txt`, `LICENSE` and
   `SHA256SUMS.txt`. If the release is missing it fails with
   `Release vX.Y.Z is missing. Create it as ezurinho before this workflow runs.`

```bash
gh workflow run windows-release.yml --repo ezurinho/combat-wraith --ref vX.Y.Z
gh run watch --repo ezurinho/combat-wraith
```

5. Check the author, the draft state and the six assets, then publish the
   draft.

```bash
gh release view vX.Y.Z --repo ezurinho/combat-wraith --json author,assets,isDraft
gh release edit vX.Y.Z --repo ezurinho/combat-wraith --draft=false
```

6. Run the window smoke against the published assets. `windows-smoke.yml` also
   has a `workflow_dispatch` trigger only; it reads `.github/version`, fails
   when the release is missing or a checksum does not match, checks `--version`
   and `--help` on the downloaded exe, and runs the window smoke. A draft is
   not visible to the read-only workflow token, so publish before this step.

```bash
gh workflow run windows-smoke.yml --repo ezurinho/combat-wraith --ref main
gh run watch --repo ezurinho/combat-wraith
```

Download the files and run `sha256sum -c SHA256SUMS.txt`.

## Workflows

- `windows.yml` (`windows`): runs on push to `main`, pull requests and manual
  dispatch. The `build` job runs the English, UI style and dark theme gates,
  configures and builds with CMake, checks README truth against the built exe,
  runs `ctest`, installs Playwright Chromium and presses the replay controls
  with `tools/replay_browser_test.js`, then checks `--help` and renders every
  menu page offscreen. The `action-pins` job on Ubuntu runs actionlint, the
  pin policy and the workflow hygiene checks.
- `linux-menu.yml` (`menu shot`): runs on push, pull requests and manual
  dispatch on Ubuntu. It builds the menu preview, its test, the replay test and
  the help CLI, checks README truth against the help CLI, renders the menu and
  runs the replay browser test.
- `windows-release.yml` (`Windows .exe release`): manual dispatch only; builds
  and uploads the six assets to the release that `ezurinho` created for the
  tag. It does not create the release.
- `windows-smoke.yml` (`Windows window smoke`): manual dispatch only; runs the
  smoke against the published release assets.
