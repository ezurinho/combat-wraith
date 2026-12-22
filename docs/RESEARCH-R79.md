# Research R79: safe writes, update exit codes and a full camera check

Date: 2026-12-22

This round fixes five small gaps that the audit and the code found. Each fix
follows a rule that other tools already use.

## Sources

1. Polytoken update docs - check mode exits 0 when current, 1 when an update
   is available and 2 when the check fails.
   https://docs.polytoken.dev/installation/updating/
2. onelf self-update guide - the same three check exit codes: 0 up to date,
   1 update available, 2 error.
   https://onelf.qaidvoid.dev/guide/self-update
3. git diff docs - `--exit-code` exits 0 when there is no difference and 1
   when there is one.
   https://git-scm.com/docs/git-diff
4. Microsoft Learn - MoveFileExW: `MOVEFILE_REPLACE_EXISTING` replaces the
   target and `MOVEFILE_WRITE_THROUGH` waits for the move to reach the disk.
   https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw
5. Microsoft Learn - How to do atomic writes in a file: write a temporary
   file, flush it, then rename it over the old file.
   https://learn.microsoft.com/en-us/archive/blogs/adioltean/how-to-do-atomic-writes-in-a-file
6. Stack Overflow - an atomic rename with overwrite on Windows uses a
   temporary file in the same folder and a replace move.
   https://stackoverflow.com/questions/167414/is-an-atomic-file-rename-with-overwrite-possible-on-windows
7. Unity docs - Camera.worldToCameraMatrix: camera space looks down -Z, so
   the view matrix rows are right, up and -forward.
   https://docs.unity3d.com/ScriptReference/Camera-worldToCameraMatrix.html
8. Unity forum - the view matrix rows are right, up and -forward, and the
   translation column is minus the camera position in that basis.
   https://discussions.unity.com/t/unity-custom-camera-view-matrix-in-shader/533800
9. 3D Game Engine Programming - Understanding the View Matrix: the three
   basis rows are unit length and orthogonal to each other.
   https://www.3dgep.com/understanding-the-view-matrix/

## What the references share

- **Check commands use three exit codes.** 0 means the answer is good, 1 means
  there is something to act on and 2 means the check itself failed. The README
  and the 1.2.47 changelog already promised 0, 1 and 2 for `--check-updates`,
  but the code always returned 0.
- **A config write should not truncate the old file.** Write the new bytes to
  a temporary file in the same folder, flush it, then replace the target in
  one move. A crash or a full disk leaves the old file whole.
- **A camera matrix needs a full basis check.** Unit-length rows are not
  enough: the rows must also be orthogonal. A skewed matrix can pass a length
  check and still produce wrong screen points.
- **Two linked writes belong together.** If yaw and pitch live behind two
  chains, resolve both chains before asking for write access. A bad chain
  should write nothing, not half of the aim.

## What changed

- `src/update.hpp` adds `checkExitCode`: 0 for current, 1 for available and 2
  for unknown. `src/main.cpp` returns it from `--check-updates`.
- `src/modes.cpp` `writeCalibration` checks that the root is a JSON object,
  replaces a block that is not an object, keeps unknown keys and writes
  through `writeFileAtomic`.
- `src/app.hpp` adds `matchVisible(players, roots)`. `main.cpp` and
  `trace.cpp` both use it, so `--trace --wait` starts on two raw roots before
  the transform offsets are calibrated.
- `src/sdk.hpp` adds `writeAngles`: both chains resolve first, the handle
  escalates once, yaw and pitch are written together and a failed pitch write
  puts the old yaw back. `gameplay.cpp` uses it for the `angle write` method.
- `src/sdk.hpp` `isOrthonormalBasis` checks the up and forward dot product
  too, and `cameraBasis` uses the full check.
- `fixture.cpp` carries a known 16-byte window in its module image so the
  tests can resolve, apply, refuse and restore a real patch through the
  fixture process.

## Limits

- No live game or real match was used. The patch, angle write and camera
  checks run against the fixture process with the real `Process` code.
- `--check-updates` still needs the network; the tests cover the exit-code
  rule, not a live GitHub call.
