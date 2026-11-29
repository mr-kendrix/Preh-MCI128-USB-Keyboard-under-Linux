# GUI Review for Claude — 2026-11-28/29 (letzte 7 Commits)

Repo: `pkt-editor-cpp` (C++/Qt6, reduced-API Qt fork 6.12.1). Range: `25f6f02` (2026-11-28) … `6462b78` (2026-11-29).

## Commits (oldest first)

### `25f6f02` (2026-11-28) — Claude's gui_fixes.patch applied
- Ribbon buttons laid out (icon + text, theme icons with drawn fallbacks), real tab buttons (clickable, not labels).
- Key dialog rebuilt: POSKEY title, live preview, per-field apply, Undo/Cancel/Save at bottom.
- Red/black color fix: file stores .NET ARGB signed ints, code decoded as RGBA.
- Corrupt-file guard on load, corrupt-PDF guard, offscreen window cleanup.

### `3de31ef` (2026-11-29) — menu bar removed
- The original has no menu bar → the 5 groups became hidden QMenus parented to the window; commands reachable via ribbon buttons.
- Reconnect + Inject got their own ribbon buttons → 11/11 ribbon↔menu QAction pairing (via `setDefaultAction`).
- `--layout-hard` updated: no `menu` child, skips `menu:` QMenus.

### `c9ec7cd` (2026-11-29) — process popup per the original
- "Processes" button in the sidebar opens a QMenu of running apps (window probe + `/proc/<pid>/comm`), each with a submenu of its window titles.
- Selecting fills `proc` or `proc:title` into `grid->curproc`; gate triggers a submenu item end-to-end.

### `a0e048b` (2026-11-29) — 3-step New-file wizard
- name (`QInputDialog::getText`) → process (`getItem`, "Always" + live process list) → Create/Cancel confirm.
- Cancel-safe at every step; Create → empty model + path under `~/.local/share/pkteditor`, pushes recent, status shows the chosen process.
- Ribbon New + File-menu New use the wizard; gate keeps direct `f_newfile()`.

### `3523ea7` (2026-11-29) — Caption/Image radio + `<Icon>` roundtrip
- Key dialog Appearance: radio Caption ↔ Image; Image asks the file path.
- `Map.icon` added; `dom_view` parses `<Icon>`, `dom_apply_model` writes it (`format_hex_like` keeps hex case).
- KeyGrid paints the image centered on the cell.
- **Undo root-cause fix:** `f_backup()` ran before the `out != raw` check → no-op saves wrote orphan backups, undo-dir and in-memory stack diverged → undo restored the wrong snapshot. Backup now only for real changes; the `g_last_backup` precondition on the DOM path (chicken-and-egg → serialize fallback → lossless markers lost) removed; backup failure refuses the save.

### `76f3102` (2026-11-29) — image captions
- Tile: caption drawn in `mm->fore` on `mm->back` when set (vendor: "green MP3 on green key"), default dark-on-light otherwise.
- Appearance box: `capPrev` QLabel styled fore/back (caption text), `imgPrev` = 64px QPixmap of the icon, hint label "Optimal 143 x 143 px".
- `imgRdo` refreshes the preview right after the file pick.

### `6462b78` (2026-11-29) — wizard gate-tested
- Gate cannot drive QInputDialog popups: the popup steals the keyboard grab; key events sent before the popup exists are lost, sending after = deadlock.
- Solution: `g_ask` seam — wizard calls `ask(title, label, choices, def)`; gate overrides with canned answers, real UI path unchanged.
- Gate asserts: path ends with the chosen name, `recent[0] == path`, status shows "rules for", model empty.

## Gates (current)
- `--layout-hard`: ok=1, grid=49,1%
- `--dlg-gate`: 0 FAIL (incl. icon roundtrip, wizard 3 steps, process submenu, 11/11 pairing)
- `--openlast-gate`: ok

## Fork pitfalls learned this range (do not assume desktop-Qt6 names)
- `QToolButton`: no `setWordWrapEnabled`.
- `QPainter`: no 5-arg scaled `drawImage` → use `drawImage(QRect, QImage)`.
- `QImage`: no `convertToARGB`/`setImage`; `setPixmap` needs `QPixmap::fromImage`; `Qt::KeepAspectRatio` (no `ImageKeepAspectRatio`).
- `Qt::Key` is a scoped enum → `Qt::Key(code)` cast for `sendKeyEvent`.
- `QWidget::windowHandle()` (not `window()`); no `keyboardGrabFocus` in the fork.
- `QStyleHints::colorScheme()` getter stays platform-driven even after `setColorScheme` — setter fixes native-control rendering only, not assertable in a gate.

## What Claude should check
1. Wizard cancel path: Esc at step 2/3 must leave model + file untouched.
2. Icon save on a file WITHOUT an existing `<Icon>` tag (new-element attach path in `dom_apply_model`).
3. Undo across two consecutive real saves (stack top vs latest backup).
4. Caption colors: `fore`/`back` are signed .NET ARGB ints — decode via `argb_color()`, never raw.
