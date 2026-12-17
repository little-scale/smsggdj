# SMSGGDJ portable player · PSG + FM preview

[Open the player](https://little-scale.github.io/smsggdj/player/) or
[download SMSGGDJ.html](https://github.com/little-scale/smsggdj/raw/refs/heads/main/user-tools/portable-player/dist/SMSGGDJ.html)
and open it in Chrome. Press **Play** to hear
[Afterglow](dist/Afterglow.smdj4), a four-track loop. You can copy just the
HTML file to another computer. It includes the demo, tracker font, sample bank
and the C player compiled to WebAssembly. No network, emulator, ROM or MIDI
input is needed. Files stay local.

## Play your own track

1. Drop in a **.smdj4** song or use **Open song**. For an SMDJ4 **.sav** or
   **.srm** (8, 16 or 32 KiB, raw or gzip), choose a song from **Save slot**.
   The player reads the cart without modifying it and skips damaged entries.
   For older formats, convert first with the [Save Tool](../../tools/savetool.html).
2. Choose Master System NTSC (default), Master System PAL or Game Gear.
   Set **FM sound** to **On** for YM2413 instruments and drums. To hear all
   13 outputs in sequence, open [FM-test.smdj4](dist/FM-test.smdj4).
   Leave **Video** at Match console unless the tracker used an
   override. The override changes pitch/tempo tables and the VBlank budget,
   not the physical frame rate.
3. Click a SONG row or type a hex row from 00 to 7F. The arrows beside
   SONG page through eight rows at a time. With a row focused, use Up/Down
   or Page Up/Page Down, then Enter to select. Each lane starts
   independently. A gap uses the top of the closest block above, otherwise
   the first block below. **Start at** silently plays forward from that point.
   Use the same seed (default 1) to repeat probability decisions.
4. Press **Play**. Switch to **Phrase** for the step, stored note, instrument
   and command on each lane. The centre row follows playback; surrounding
   steps wrap within that phrase. Notes are shown before transposition.
   Drag a channel slider for 0–100% volume, double-click it to reset, uncheck
   the channel to mute it, or use **Solo**. **All on** resets the mix.
   The controls act on the physical
   sound outputs. A KIT on
   T1, T2 or T3 uses that output. A KIT on NO and all WAV instruments use T3.
   There is only one shared DAC stream. A later hit can replace an earlier hit.
   Echo also uses physical outputs. Muting T1 does not stop its echoes.
5. Choose seconds or **Song loops** and press **Render WAV**. Rendering
   starts from the configured row, not the live playhead. Download the stereo mix
   or tick the stems box for separate T1, T2, T3 and NO files too. FM adds
   F1–F4 and BD, SD, TT, TC, HH. These are chip outputs, not extra song lanes.
   The mix follows volume and mute/solo; stems keep their original levels.
   **All WAVs.zip** bundles them together. Cancel keeps the previous take.
   Each render is limited to 128 MiB of WAV data.

**Loop length:** playback repeats by default. **Play once** and **Song loops**
ignore the seconds offset and start at the selected row. A cycle ends when
all active lanes return to their initial row, chain step, phrase and step
together. Effects, random notes and echo tails may differ between cycles.
If there is no shared return within the export limit (one hour for Play once),
use seconds instead. The native CLI takes individual songs and seconds only.

The **Colour** menu next to Help switches between the tracker's eight
palettes, starting with white on black. The embedded WOFF uses the original
5×7 glyphs. To regenerate it with fontTools installed, run
`make build/font.bin` then `python3 tools/webfont.py` and `make web`.

For a patched kit, choose **Open bank or ROM**. This reads a 96 KiB SMPL v1
pool or the sample bank and eight FM presets of a 128 KiB SMSGGDJ ROM.
The raw pool uses the stock presets. No ROM instructions
are executed. The selected bank persists across songs until Reset or reload.
A bad upload leaves the current song or bank in place.

**Limits:** FM defaults off. Game Gear FM models a modified handheld;
the independent GG emulator does not give us FM audio to check it against.
KIT/WAV timing, modulation, tables and command interactions are experimental.
See [STATUS](STATUS.md) for comparisons, outstanding differences and scope.

## Build locally

From this directory in the tracker checkout, use Make, a C99 compiler,
Python 3 and Node.js. For the single-file browser build also install Emscripten
with its environment active. No dependency on the GENMDDJ checkout.

```sh
make
make test
make sanitize
# Optional: installed Playwright module, Chrome and unzip
make browser
```

For native only: `make verify build/smdj-player fixtures`. The CLI uses POSIX
exclusive file creation. Only the standalone HTML and two demo songs in
`dist/` are checked in. The native binary, intermediate files, test captures
and reference logs stay local. Use an unmodified v0.48 source tree; the build
checks the tracker generators and stock pool against pinned fingerprints.
The included sounds come from the tracker's samples directory, processed by
its own generator (gain 10, default trim −48 dB, no pool override). See
[NOTICES](NOTICES). Confirm asset permissions before redistributing.

## Publishing

Run `make web` and commit updated files in `dist/` with the source.
The [player workflow](../../.github/workflows/player.yml) copies the HTML
and two examples to GitHub Pages when the distribution changes on main.
Publishing a GitHub release also attaches the HTML from its tag, without
replacing an existing asset of the same name.

## Render and validate

```sh
build/smdj-player --validate build/four.smdj4
build/smdj-player --fm on --stems fm-stems --out fm.wav build/fmAll.smdj4
build/smdj-player --system gg --seed 181 --rate 44100 --row 0 --seconds 30 \
  --out afterglow.wav --stems afterglow-stems --trace afterglow.csv build/four.smdj4
build/smdj-player --pal --start 2.5 --seconds 8 --mask 5 --out pal.wav build/four.smdj4
```

Use fresh output names. The CLI will not overwrite files or reuse a stems
directory. Default: SMS NTSC, matching video, FM off, seed 1, row 0, 48 kHz,
all outputs, 30 seconds. Options:

- `--system sms|gg`, `--pal` (SMS only), `--video match|pal|ntsc`, `--fm on|off`.
- `--row 0..127` (decimal), `--seed 1..65535`, `--start seconds`,
  `--seconds seconds`, `--rate 44100|48000|96000`. Times round to PCM frames.
- `--mask 0..8191`: add T1=1, T2=2, T3=4, NO=8. With FM enabled, bits 4–12
  select F1–F4, BD, SD, TT, TC, HH in that order. `--bank pool.bin` or
  `--rom patched.sms` selects sample data. Settings and a pool CRC32 go to
  stdout as JSON; warnings and zero-based error offsets go to stderr.
- `--replay writes.csv --out replay.wav` takes a sorted PSG/port 06 trace
  (also ports F0–F2 with `--fm on`)
  instead of a song. Supply the same machine and clock. Trace timestamps
  include preroll and are absolute master clocks from Play.

## Integration

[The C API](src/smdj.h) owns a copy of its inputs. Optionally call
`smdj_set_fm(p,1)` before starting. Allocate two samples per frame per
`smdj_outputs(p)` stem (4 or 13). Load, start and render up to
8,192 frames per call. Restart with the same row and seed and render into NULL
sinks to seek. An optional observer receives writes; do not re-enter the core
from it. Audio generation has no file I/O or allocations. The CLI observer
itself writes CSV, outside the real-time browser path.

The linear output integrates unipolar PSG levels over each sample interval,
then removes DC per stereo tap (~14 Hz, fixed gain 2800 per full-scale tap).
FM uses [emu2413](https://github.com/digital-sound-antiques/emu2413) at
master clock / 15 / 72, with mono taps doubled into both stereo channels.
The selected taps sum with signed PCM16 saturation. No normalisation or
calibrated console filter. The browser runs this same core in a worker and
feeds a three-block queue directly to an AudioWorklet. Export uses a separate
worker with a snapshot of playback settings.

[Reproduce the independent comparison](tests/REFERENCE.md) · [Test results](STATUS.md)
