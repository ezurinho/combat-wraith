# Publish a release as ezurinho

The Windows workflow uses `${{ github.token }}`. GitHub treats that token as
`github-actions[bot]`. The bot can upload `combat-wraith.exe`, but it cannot own
the release as `ezurinho`.

Do this to publish as `ezurinho`:

```bash
gh auth login --hostname github.com --git-protocol https
gh auth status
gh api user --jq .login        # must print ezurinho
```

The classic token needs the `repo` scope. A fine-grained token needs
`Contents: Read and write` and `Metadata: Read`.

Create the release from `main`. This command creates the tag too:

```bash
gh release create v1.2.32 \
  --repo ezurinho/combat-wraith \
  --target main \
  --title "Combat Wraith 1.2.32" \
  --notes-file RELEASE_NOTES.txt \
  combat-wraith.exe \
  CombatWraith-1.2.32-windows-x64.zip \
  LICENSE offsets.default.json SHA256SUMS.txt
```

Check the author and the hashes:

```bash
gh release view v1.2.32 --repo ezurinho/combat-wraith --json author,assets
gh release download v1.2.32 --repo ezurinho/combat-wraith --dir /tmp/combat-check
cd /tmp/combat-check && sha256sum -c SHA256SUMS.txt
```

Do not change the workflow token.
