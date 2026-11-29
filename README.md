# pkteditor — Linux replacement for PrehKeyTec MapMyKey (pure C++)

Editor for `.pmap` mapping lists of the PrehKeyTec **MCI-3100** (MCI-128 compatible),
with native report-4 upload — no Wine, no Python, one binary.

**Machine/vendor notes (shared repo):**
- Supported keyboards: PrehKeyTec MCI128 family (incl. MCI-3100 combo) and MCI96.
  Other Preh hardware untested.
- Example paths in README/scripts/units (`/home/nonrmy/…`, `/mnt/Windows/…`) are THIS
  machine's — substitute yours (`<HOME>/<PMAP>/<CALIB>` placeholders in `runs/pktm.service`).
- The "compiler oracle" tooling is optional dev tooling and needs your OWN copy of the
  vendor DLL — the vendor binaries are NOT included in this repo.

Build (Arch): `cmake -B b -S . && cmake --build b` → `./b/pkteditor Mr.Kendrix.pmap`
Install (AUR): see `PKGBUILD` — `makepkg -si` gives `/usr/bin/pkteditor`.

- Qt6 Widgets, libusb; C++20; MIT
- GUI (LB4): one `QWidget` + one QPainter paint routine (`paint_grid`) draws the physical grid —
  rows A..H, `ROWS_N` keycaps per row, POSKey slot numbering (A=1..16 … H=113..128, checked against
  `Mr.Kendrix.pmap`). Clicking a cap selects its Map; the sidebar edits its `<LAYER>`s
  (`+ Layer` / `Set` / `Layer lösch`); `Speich` writes through `serialize_pmap()` and re-parses.
- GUI gates (headless, no display needed):
  `./b/pkteditor <pmap> --layout-hard` → structure gate (window parts, grid fraction);
  `--dlg-gate` → dialog clicktest (save/undo/icon/wizard/submenu/pairing) + live-validation
    (preview REJECTED → Save disabled; per-layer flags/web link/macro slots/two-slot macro).
    The clicktest runs on a temp copy + temp undo dir and restores the real file byte-exactly
    before exit, so it can never rewrite or pollute the vendor file;
  `--openlast-gate` → last-opened-file restore; `--shot` → offscreen renders (1920x1080/1366x768);
  `--bench` → structure gate + timing table (ctor, parse, serialize, dom round-trip, atomic save).
- IPC gate (Phase 2): `b2/fakekd & b2/ipcg` → `press=1 inject=1 reload=1 bad=0`, exit 0 —
  daemon-side bind/pump/send (`mapper_main` --live --ipc) against the same ipc library the
  GUI talks to; run with the daemon and peer in the SAME filesystem context (the GUI's
  XDG_RUNTIME_DIR), never from a sandboxed/background shell.
- Serializer (LB4): `serialize_pmap()` writes vendor tags (`<POSKeyMapper><MAPPING><LAYOUT>`,
  mixed-case `<POSKey>/<Type>/<Value>/<Name>`) and hex-cp1252 POSKeys, so save→reload round-trips.
  The old form wrote `<POSKEY>` as raw 16-bit hex, which its own parser read back as POSKey 0.
- Upload (LB5): `upload.h/cpp` = the loop — `compile_frames()` → one `device_send()` per code,
  driven by a `QProgressDialog` (Cancel aborts, `LIBUSB_ERROR_*` mapped to human reasons in the
  status line). Mountable in one line (`UploadPanel upload(&win, &pm->pm, mwx, up_arm);`), already
  inside `gui_main.cpp`; `transport.h` adds `device_present()` (probe without writing),
  `device_last_status()` and `transfer_error_message()`.
  Gate: `./b/pktup <pmap> [mwx] [--upload] [--arm-upload] [--cancel-at N] [--map-table] [--fail-text] [--shot f.png]`
  → `payload=1480 frames=182 first=04 armed=0 board=1`; unarmed run says
  `Upload NOT ARMED — 182 frames compiled, nothing sent`, cancel run says
  `upload cancelled at frame 8/182 — nothing was sent`. The board is **only** written with
  `--arm-upload` (or `PKT_UPLOAD_ARM=1`). The upload now follows the vendor protocol end to end:
  every code is one HID report `04 <code>` via `hid_write` (hidapi issues the SET_REPORT control
  request itself — no hand-rolled control transfers), blocks are the 18-code vendor frames
  (WinProg 2.5 / Mwxusb 4.6 dialect, byte-identical against the USBPcap capture — gate
  `pktup --dump-frames N` vs the python oracle), block ACKs `0x20..0x23` are counted per block
  and `EF 12` finalises only if nearly every block was accepted. udev: ship
  `/usr/share/pkteditor/99-prehkeytec.rules` or copy `99-prehkeytec.rules` to
  `/etc/udev/rules.d/` (uaccess, no group needed on Arch).
- Endpoint probe fix (LB5): `find_control_ep` walked only interface 0's altsettings, so it never
  saw iface 1 and always returned -1; it now walks all `bNumInterfaces` and falls back to the
  HID-class descriptor the kernel hands back (`0x82` = report type 2 = OUT), verified on the
  plugged MCI 3100 (`b/probe_if` → `iface=1 nEP=1 ep=0x82 attr=0x03`).`
- Gate compiler: `./b/pktxc fixtures/uploads/pos_mci128.MWF out.mwx` → `byte-equal-fixture=True` (exit 0);
  C++ port of `pkt-linux-editor/src/pktxc.py` semantics (MWF POS ids, header-derived store bytes
  0x0004/0x0135/0x0136, SOUND quad 0x0124, RATE 0x0007) — training pair `fixtures/uploads/` is self-contained

## Install (Arch/CachyOS)

```bash
curl -O https://raw.githubusercontent.com/mr-kendrix/Preh-MCI128-USB-Keyboard-under-Linux/main/PKGBUILD
makepkg -si            # → /usr/bin/pkteditor
```

## Prior art & legal

- PrehKeyTec official Linux-Utility: „on request“ only, no public package.
- `cevou/preh-keyboard` (hidapi): POSKey-Reader only — no editor/upload.
- Own RE implementation, MIT; no vendor binaries, no Windows-toolchain circumvention.
