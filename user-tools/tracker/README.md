# SMSGGDJ in the browser

[Tracker](https://little-scale.github.io/smsggdj/) ·
[Player](https://little-scale.github.io/smsggdj/player/) ·
[Tracker manual](../../MANUAL.md)

The tracker runs the unmodified release ROM locally using SMS Plus in
WebAssembly. The Player is a separate offline song renderer, not an emulator.
No account, BIOS, ROM upload or external emulation service is needed.

## Try it

1. Choose Game Gear, SMS NTSC or SMS PAL and click **Start tracker** to
   enable audio. The on-screen **Start** button is the console play/stop
   control, not the browser pause switch.
2. Press **Z** to place a chain. Hold **X** and tap **Right** to enter.
   Repeat to place and enter a phrase. Press **Z** to place C4, then
   **Enter** to play. Hold **X** and tap **Left** to go back.
3. For FM instruments, enable **OPTIONS → FM** in the ROM. Both builds
   emulate the expansion. The browser does not emulate external sync cables
   or a MIDI bridge. This is not a hardware timing reference.

Arrow keys are the D-pad; Z/X are buttons 1/2. Touch controls accept chords.
Standard gamepads use the D-pad, buttons 0/1 and Start. Backgrounding the
tab pauses the console. Use Resume when you return.

## Keep your songs

From SONG press **X + Down** to reach FILES. Choose a slot, hold **X**
and tap **Z**. Release both, select SAVE, press **Z** for SURE and **Z**
again to confirm. Wait for the saved slot count. After a reload, use the
same menu and choose LOAD. The ROM starts with a blank working song.

Only cartridge SRAM persists, not working RAM. Game Gear has its own cart;
the SMS timings share one. Switching console discards unsaved edits.
Browser storage is specific to this browser profile and origin. Avoid editing
one cartridge in multiple tabs. Keep backups with **Get .sav**, especially
in private browsing or before clearing site data. **Import** replaces the
whole cart with a current packed SMDJ4 .sav or .srm (8/16/32 KiB, optionally
gzip). It does not upload files. Load the desired slot after importing.

## Build and test

From this directory with Node, zip, Emscripten and the project's two ROMs
in ../../build: run `make test`. This builds web/core.wasm, stages build/site
and tests v0.48 input, PSG, saving, reloading and FM on/off on all three
machines. The RAM offsets are test-only. Serve build/site on localhost or
HTTPS (AudioWorklet requires a secure context). With Playwright and Chrome
available run `node browser.js` for the browser round trip. To rebuild just
the emulator core from the source archive use `make -B all`.

Pages ships the checked-in core. Rebuild and commit it when C sources change.
On a site update or published release, `node package.js --release` uses the
GitHub CLI to fetch the latest stable release, checks the named assets'
SHA-256, Sega signature and 128 KiB size, then bundles both ROMs, the
corresponding emulator source and the standalone player. If the release
format changes, staging fails before deployment. No per-visitor API calls.

## Licensing

The combined browser emulator is distributed under
[GPL version 2](vendor/smsplus/COPYING). The ROMs remain separate MIT works.
The site provides the emulator source, build instructions and notices in
[source.zip](https://little-scale.github.io/smsggdj/source.zip).

- [SMS Plus](vendor/smsplus/CREDITS): Charles MacDonald, Eke-Eke, Maxim and
  contributors. Based on Retro-Go 4ced120669750ca7228fd0414211430c1d923166
  via the [FM1 port](https://github.com/little-scale/fm1-smsggdj/tree/e4169cde30a5220c9726046f97c9172216b4e11e).
  Original FM1 contributions, ROM, font and logo: [MIT](../../LICENSE).
- [Z80 permissions](vendor/Z80-LICENSING.md) and
  [BSD notice](vendor/smsplus/cpu/LICENSE.BSD-3-Clause). The permission
  history describes the upstream FM1 project; no device platform is linked.
- [emu2413](../portable-player/vendor/emu2413/LICENSE) by Mitsutaka Okazaki
  (MIT), shared with the player.

Browser changes, 2026-12-18: removed the FM1 CPU hook and device allocation
dependencies, wired Game Gear FM ports and added the emu2413 stereo mix,
framebuffer, Web Audio host and file handling. Individual upstream notices
and permissions remain in force.
