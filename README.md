<p align="center">
  <img src="art/smsggdj-logo.png" alt="SMSGGDJ" width="520">
</p>

An LSDJ-inspired music tracker for the **Sega Master System** and **Game
Gear**, written in pure Z80 assembly. Make music on real hardware (via
flashcart) or in an emulator, using just the D-pad and two buttons. Sound is
the SN76489 PSG — three square channels and noise — plus 4-bit PCM samples and
drawn wavetables via the volume-register DAC trick, a built-in tempo-synced
echo, and Game Gear stereo. On a Master System with the **FM Sound Unit** — or a
Game Gear fitted with the **GGFM hardware modification** — you also get YM2413
FM: melodic voices (15 ROM patches + 8 ROM-baked custom presets, with tables and
per-note commands) and a rhythm-mode drum kit, sounding alongside the PSG (off
by default).

> 📺 **[Video tutorials](https://www.youtube.com/playlist?list=PLf0JfRVkMERq5UKv2p6lkpVskXwkyfFCt)** — a growing playlist walking through how to use SMSGGDJ.

One source tree builds two ROMs:

- **`smsggdj.sms`** — Master System (full screen).
- **`smsggdj.gg`** — Game Gear / *GGDJ* (handheld screen, real stereo).

**Prebuilt ROMs are on the [Releases](../../releases) page** — download the
version-stamped `.sms` (Master System) or `.gg` (Game Gear) ROM; flash to a cart
or open in an emulator, no toolchain needed.

## SMSGGDJ Tracker

**[Open the tracker](https://little-scale.github.io/smsggdj/)** ·
[Browser guide and emulator source](user-tools/tracker/README.md)

Make music in the actual latest stable ROM. Choose Game Gear, SMS NTSC or
SMS PAL, then click **Start tracker**. Use the arrow keys, **Z** (button 1),
**X** (button 2) and **Enter** (play/stop), or the on-screen controls.
Enable FM in **OPTIONS → FM** for either console.

**Save in FILES before leaving.** Browser storage keeps cartridge slots, not
unsaved edits. Use **Get .sav** for a backup you can also open in the Player.

## SMSGGDJ Player

**[Open the player](https://little-scale.github.io/smsggdj/player/)** ·
**[Download the offline HTML](https://github.com/little-scale/smsggdj/raw/refs/heads/main/user-tools/portable-player/dist/SMSGGDJ.html)**

Press **Play** to hear the built-in demo. Switch to **Phrase** to follow the
notes, instruments and commands as each track scrolls past the highlighted row.
The offline player is a single file you can open in Chrome. No server, ROM or
emulator needed. Your songs stay on your device.

[![SMSGGDJ Player playing the demo in Phrase view, with step 06 highlighted across four tracks and the PSG mixer below](art/smsggdj-player.png)](https://little-scale.github.io/smsggdj/player/)

- **Open your music.** Drop in a `.smdj4` song or a current `.sav` or `.srm`
  cartridge save and select a song slot.
- **Mix the outputs.** Adjust levels, mute or solo channels, and turn on
  **FM sound** for YM2413 voices and drums.
- **Export WAVs.** Choose seconds or whole loops. Download the stereo mix
  and four PSG stems (13 stems with FM on) individually or together as a ZIP.

This is a preview. KIT/WAV timing and FM playback are approximate.
[Player guide and example songs](user-tools/portable-player/README.md) ·
[Test results and limitations](user-tools/portable-player/STATUS.md)

## Game Gear sync

> **Hardware-verified Game Gear sync:** the EXT-port paddle and
> [Chipbridge](https://github.com/little-scale/chipbridge) hardware have been
> tested in several real-console setups:
>
> - SMSGGDJ on Game Gear ↔ GENMDDJ on Sega Nomad.
> - Ableton Live (or another DAW sending MIDI clock) → Chipbridge → Sega
>   9-pin-to-TRS adapter → Master Link Cable → Game Gear running SMSGGDJ in
>   `SYNC: IN24`.
> - Game Gear running `SYNC: OUT` → EXT paddle → TRS cable → EXT paddle → a
>   second Game Gear running `SYNC: IN`.

## Build & run

To build the ROMs, install Make, [WLA-DX](https://github.com/vhelin/wla-dx)
(`wla-z80` and `wlalink`) and Python 3 with Pillow (`python3 -m pip install Pillow`).

For `make run` and `make run-gg`, install Java and place your own copy of
Emulicious at `tools/emulicious/Emulicious.jar`. If Java is on your PATH
instead of at `/opt/homebrew/opt/openjdk/bin/java`, use `make run JAVA=java`
or `make run-gg JAVA=java`. Emulicious isn't included in this repository,
and you don't need it to build the ROMs.

```sh
make          # build both: build/smsggdj.sms and build/smsggdj.gg
make run      # build both, launch the SMS ROM
make run-gg   # build both, launch the Game Gear ROM
make adapter  # universal XIAO RP2040 / Pico USB-MIDI sync UF2
make clean
```

Both ROMs boot to a blank song, ready to make music (the wavetables come
preloaded with the stamp presets, so a fresh song makes sound right away).

Drop a ROM on a flashcart (Master Everdrive etc.) or open it in an emulator,
and press play.

> **Emulator note:** all manual emulator testing was done in **SMS Plus**
> (Bannister). Other emulators should work, but that's the one this project is
> exercised against.

## For musicians

- **[MANUAL.md](MANUAL.md)** — the user guide: controls, screens, writing a
  song, instruments, commands, live mode, saving, sync.
- **[SMSGGDJ Player](#smsggdj-player)** — listen to songs and export WAVs in your browser.
- **[tools/patcher.html](tools/patcher.html)** — drop a built ROM + your own
  sounds in a browser, tune them (trim, gain, tanh, fades), audition the exact
  console sound, and download a ROM with your sample bank. No toolchain.
- **[tools/savetool.html](tools/savetool.html)** — unpack songs from a `.sav`,
  assemble a cart image (pick 8/16/32 KB), or click a slot to view a song's
  notes, commands and instruments — in the browser. Raw and SMS Plus gzip
  `.sav` files are both accepted directly.
- **[tools/migrate.html](tools/migrate.html)** — carry an older (SMDJ3) `.sav`
  forward to the current compressed format: it RLE-packs every song into an
  SMDJ4 directory + heap image. Drop the old save, download the new one.
- **[tools/palette.html](tools/palette.html)** — drop a built ROM and recolour
  its 8 UI palettes (0–7): pick a background + foreground for each (the pickers
  snap to the 64 hardware colours), then download the patched ROM. No toolchain.
- **[tools/fmpatch.html](tools/fmpatch.html)** — drop a built `.sms` or `.gg`
  ROM and edit its 8 custom FM presets (the YM2413 user patches an FM instrument's
  **PRST** field selects): per-operator MUL/AR/DR/SL/RR/KSL/TL, feedback,
  waveforms and names, **audition** each through a JS port of the emu2413
  YM2413 core, then download the patched ROM. No toolchain.
- **[tools/als2smdj.html](tools/als2smdj.html)** — drop an Ableton Live Set
  (`.als`) and download a one-song SMDJ4 `.sav` for your cartridge's SRAM size.
  Session clips from the first three MIDI tracks become phrases and chains on a
  16th-note grid (highest note wins, out-of-range notes fold in, note-offs
  ignored). Open the save directly in the [player](#smsggdj-player) or an emulator.

## For developers

- **[CLAUDE.md](CLAUDE.md)** — build system, architecture, and the hard
  invariants (IRQ shadow registers, VDP write spacing, per-region tables).
- **[DESIGN.md](DESIGN.md)** — the design contract: hardware constraints, the
  song data model, the sound engine, the command set, the sample pool, sync,
  and the GGDJ build (§15). Read the relevant section before changing
  behaviour.
- **[SAVEFORMAT.md](SAVEFORMAT.md)** — the SRAM / `.sav` / `.smdj` save format.
- **[CHANGELOG.md](CHANGELOG.md)** — what changed, per version.
- **[HARDWARE.md](HARDWARE.md)** — controller-port and Game Gear EXT pinouts,
  sync cabling, and the EXT paddle-PCB notes.
- **[GG_LINK_TEST.md](GG_LINK_TEST.md)** — build and safely use the standalone
  Game Gear EXT-port diagnostic ROM during hardware bring-up.
- **[adapter/README.md](adapter/README.md)** — one RP2040 USB-MIDI sync UF2 for
  XIAO RP2040 and standard Pico, with the 5 V-safe Game Gear circuit.
- **[hardware/gg-sync-port/](hardware/gg-sync-port/README.md)** — the
  hardware-verified KiCad EXT paddle and print-ready housing, including tested
  DAW-to-GG and direct GG-to-GG configurations.
- **[ALYNXDJ_SYNC_BRIDGE.md](ALYNXDJ_SYNC_BRIDGE.md)** — deferred, untested
  design notes for translating SMSGGDJ's one-bit row toggle through Chipbridge
  into native ALYNXDJ ComLynx sync bytes; no firmware or ROM implementation yet.

### Companion projects

- **[fm1-smsggdj](https://github.com/little-scale/fm1-smsggdj)** — development
  firmware for the **M-VAVE FM-1**, running the Game Gear ROM with keyboard
  step entry through emulated RAM and a browser SRAM/song/ROM manager.
  Host and WebAssembly tests pass; physical FM1 testing is pending.
- **[smsvj](https://github.com/little-scale/smsvj)** — the **VJ visual** sibling: runs on
  a second SMS, projects its video as the visuals, and syncs to SMSGGDJ (or Ableton Link
  via the ESP32 bridge). Shares the clock vocabulary (tick / beat / bar), the SYNC contract
  on controller port 2, and the LIVE-mode launch-quantize input core. Run one SMS as the
  tracker and a second as the VJ.
- **[Chipbridge](https://github.com/little-scale/chipbridge)** — shared
  RP2040-Zero hardware and Pico-family firmware for wired USB/serial MIDI
  Clock (`SYNC: IN24`) and MIDI note takeover (`SYNC: MIDI`). It is
  hardware-verified with SMSGGDJ on Master System and Game Gear.
- **[smsggdj-link-esp32](https://github.com/little-scale/smsggdj-link-esp32)** —
  the complementary ESP32 bridge for Wi-Fi **Ableton Link** sync.
- **[ares-link-sync](https://github.com/little-scale/ares-link-sync)** — a fork
  of the **ares** emulator that joins an **Ableton Link** session and drives
  SMSGGDJ's `SYNC: IN` from *inside the emulator* (frame-PLL'd timeline,
  bar-quantized launch, HUD). The software counterpart to the ESP32 bridge —
  Link-sync the tracker with no hardware.

### Source layout

```
src/        Z80 assembly (main, vdp, input, psg, engine, sample, editor)
adapter/    universal XIAO RP2040 / Pico USB-MIDI sync firmware + wiring
user-tools/portable-player/   standalone HTML player, C99 engine, CLI and tests
tools/      Python build tools + the browser apps:
              makefont / maketables / makelogo  (build inputs)
              smsggdj_sample.py   WAV/pool -> sample bank
              patcher.html      browser sample patcher
              savetool.html     browser song/save manager
              migrate.html      SMDJ3 -> SMDJ4 save migrator
              palette.html      browser UI-palette recolourer
              fmpatch.html      browser FM custom-preset editor
samples/    sample sources: one subfolder per kit (up to 8 kits x 8 WAVs);
            samples/pool.bin (if present) overrides as a pre-baked bank
art/        logo, cartridge labels and player screenshot
```

## Sample bank

The pool is built from **kit folders** under `samples/` — up to **8 kits of 8
samples**, taken in alphanumeric order (one subfolder per kit, WAVs inside). A
KIT instrument's **KIT** field picks the kit and the note maps chromatically to
the 8 slots, so one instrument is a whole drum kit. `make` trims each sample's
trailing silence and applies a gain (`make SAMPLE_GAIN=N`, default 10) for a
punchier 4-bit DAC. A committed `samples/pool.bin` (tuned in the patcher) still
overrides as a pre-baked bank if present. The pool is identical in both
flavours, so one bank serves `.sms` and `.gg`.

A KIT note on **T1**, **T2** or **T3** uses that track's PSG tone channel as
its DAC output and occupies it until the sample ends. A KIT note on **NO** keeps
the legacy T3 fallback. Only one PCM sample can play at a time (the newest
trigger wins), and WAV instruments remain fixed to T3.

## License

The tracker ROMs are MIT — see [LICENSE](LICENSE). The separate
[browser emulator](user-tools/tracker/README.md#licensing) is distributed
under GPL-2.0 with its component notices and source.

The player includes [third-party notices](user-tools/portable-player/NOTICES)
and the [emu2413 license](user-tools/portable-player/vendor/emu2413/LICENSE).

Emulicious is distributed separately under its own license.

---

Made by **little-scale**.
