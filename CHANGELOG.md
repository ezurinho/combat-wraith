# Changelog

## 1.2.11 - 2026-12-09

- `--preview` opens the menu in a plain window with no game process. It is the
  same overlay window and menu, so users can inspect the UI and the Windows
  smoke job can capture it.


## 1.2.10 - 2026-12-09

- The PNG preview now rasterizes the plain draw list itself with the embedded
  Poppins bytes. It creates no ImGui context and links no ImGui code, so the
  list really has two independent backends.
- Smoothing and pixel radius show whole numbers.
- Linux CI builds and runs both the shot check and the click test.


## 1.2.9 - 2026-12-09

- The menu is a plain draw list of rectangles, lines, circles and text. The
  overlay replays it into ImGui and the PNG preview rasterizes it, so no menu
  code includes ImGui, Windows or D3D11.
- A click test drives the close button, the page rail and the quit button
  without a window.
- The limits note no longer runs under its slider.

