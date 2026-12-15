# Security policy

## Supported versions

Only the latest release, `v1.2.49` and newer, gets fixes. Older releases are
snapshots with no support.

## Reporting a vulnerability

Use the **Report a vulnerability** button under the repository's Security tab.
That opens a private advisory; do not file a public issue for a security
problem.

Include the output of `combat-wraith.exe --version`, the Windows version, the
GPU and driver version, the steps that reproduce the problem and the expected
result. Remove match traces and account names.

The overlay reads another process and sends no input of its own. The update
check contacts `api.github.com` and the release download host only. A report
that shows the build reaching any other host, writing outside its data folder
or touching a process it was not pointed at is the most useful kind.

`combat-wraith.exe` is an unsigned Windows preview. Windows SmartScreen may
warn because no code-signing certificate is configured; that is expected, not a
vulnerability.

This project has no bug bounty.
