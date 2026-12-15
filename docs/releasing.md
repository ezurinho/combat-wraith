# Publish a release as ezurinho

The Windows workflow builds the executable and uploads the files. It does not
create the release. A workflow release would show `github-actions[bot]`. The
release must exist first and must be created by the `ezurinho` account.

## Steps

1. Check the account. The login must print `ezurinho`. Bump `.github\version` and the notes first; the README release link and the zip name must name a real published version.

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

3. Create a draft release as `ezurinho`. Use the real version and notes.

```bash
gh release create vX.Y.Z \
  --repo ezurinho/combat-wraith \
  --draft \
  --target vX.Y.Z \
  --title "Combat Wraith X.Y.Z (unsigned Windows preview)" \
  --notes-file RELEASE_NOTES.txt
```

4. Build and upload with the workflow. The workflow only attaches files.

```bash
gh workflow run windows-release.yml --repo ezurinho/combat-wraith --ref vX.Y.Z
gh run watch --repo ezurinho/combat-wraith
```

5. Check the author and the files. Publish the draft only when the build and asset checks pass. Then run the window smoke against the published files; a draft is not visible to the read-only workflow token.

```bash
gh release edit vX.Y.Z --repo ezurinho/combat-wraith --draft=false
gh workflow run windows-smoke.yml --repo ezurinho/combat-wraith --ref main
gh run watch --repo ezurinho/combat-wraith
```

```bash
gh release view vX.Y.Z --repo ezurinho/combat-wraith --json author,assets,isDraft
gh release edit vX.Y.Z --repo ezurinho/combat-wraith --draft=false
```

Download the files and run `sha256sum -c SHA256SUMS.txt`.

Do not let a workflow create a release.

## Workflows

- `windows.yml` (`windows`): runs every gate on push to `main` and on pull requests — English copy, UI style, dark theme default, Release build, README truth, `ctest`, the replay browser test and the docs renders.
- `linux-menu.yml` (`menu shot`): builds the Linux menu preview, its test, the replay test and the help CLI, checks the README against the help CLI and runs the replay browser test.
- `windows-release.yml` (`Windows .exe release`): builds the exe and the zip and attaches `combat-wraith.exe`, `CombatWraith-<version>-windows-x64.zip`, `offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt` to the release that already exists for the pushed tag. It does not create the release.
- `windows-smoke.yml` (`Windows window smoke`): runs the window smoke against the published release assets.

## Release ownership

Only `ezurinho` creates a release. Run this step from a local shell with the
owner token. A workflow may build files and attach them to a release that
already exists. A workflow must not create a release with `GITHUB_TOKEN`,
because that author is `github-actions[bot]`.

```bash
gh release create vX.Y.Z --verify-tag --title "PRODUCT X.Y.Z" \
  --notes-file RELEASE_NOTES.txt
```

Then upload the checked assets with `gh release upload`. Verify the author and
every file before you announce the release.
