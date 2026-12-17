# Independent comparison recipe

The normal player does not include a CPU emulator. This optional local test
uses a separate Genesis Plus GX libretro build. Paths below use a fresh
scratch directory named by GX. Never point it at your working tracker, cart
or release folder. No changes are needed in the sibling checkout.

## Pin the inputs

Tracker v0.48 `00418d944dd72da601d1f4facf8c4314f87540ab`. On the review
machine: WLA-Z80 10.6, WLALINK 5.21, Python 3 with Pillow, Apple Clang 17
(arm64 macOS), Node 26.7.0, Emscripten 6.0.6. Stock gain 10, default trim
−48 dB, no external pool. SHA-256:

```text
a1fb6db45655afaf498b184efb046e91e84e8971084b57c657c9884e69068977  smsggdj.sms
f4c8f53eda77f4c2c89a96c48db6f460d167e4c1c2218db52924db36ffd8f71e  smsggdj.gg
e1f8d6569b7a67fb05736437ca0070bd88c4840078a73bce82b461df311c8591  pool.bin
5488568bbebd6af380f3a9af035c202b815799a35fe79392a258cf10195b3600  verify-sms.sym
e16e0bab2bbf80c8bfcec45e215cba336691f8189f2058da9ca0328128e782bf  smsggdj.sym (GG)
d535e62ac4bdd95e397ba10523596490cf43ec39aa669c657a6bed6e96765a08  Genesis-Plus-GX-27426f0.tar.gz
```

From the tracker root, set ARCHIVE to that verified local archive of
Genesis Plus GX `27426f00aa68f9f358c86919e8a40985326fa05b`:

```sh
GX=$(mktemp -d)
tar -xzf "$ARCHIVE" --strip-components=1 -C "$GX"
mkdir "$GX/tracker"
git archive 00418d9 Makefile src art samples tools help.txt | tar -xf - -C "$GX/tracker"
make -C "$GX/tracker" BUILDID=00418D9 GITHASH=00418d9 LINK='wlalink -S' all
(cd "$GX/tracker" && wlalink -S build/linkfile build/verify-sms.sms)
```

Only in the temporary GX copy, in core/memz80.c add `#undef fprintf`
after the shared.h include. At the start of z80_gg_port_w insert the two
lines below. Do the same in z80_ms_port_w with **ms** instead of **gg**.
This records master clocks before dispatch, without modifying the Z80 code.

```c
if ((port & 255) == 127 || (port & 255) == 6 || ((port & 255) >= 240 && (port & 255) <= 242))
  fprintf(stderr,"io gg %u %u %u\n", Z80.cycles, port & 255, data);
```

From the player directory:

```sh
make
make -C "$GX" -f Makefile.libretro -j6 platform=osx HAVE_CHD=0
cc -I"$GX/libretro/libretro-common/include" tests/oracle.c "$GX/genesis_plus_gx_libretro.dylib" -o "$GX/oracle"
node tests/capture.js "$GX"
node tests/replay.js
node tests/compare.js
```

For an additional current export, run `node tests/fixtures.js path/to/song.smdj4`
and repeat the capture and comparison commands with `COMPARE_EXTERNAL=1`.
Use a copy you are comfortable keeping in ignored local test outputs. The
external test runs for 30 seconds with FM off and the stock sample bank.

Capture regenerates the named files in reference/ and ramp copies in build/.
Each comparison creates a new take directory. The JSON includes command
arguments, ROM hashes, settings, matching prefix, first differing event pair
(reference then candidate; null means end), timing min/median/max in ms
(candidate minus reference), and four-second [RMS,peak] windows. Rerunning
comparison produces new links; the ones in STATUS are local review outputs.

## Measurement boundaries

The host cold-boots a fresh process with a generated 16 KiB SRAM image.
It loads via controller inputs, validates the song and settings at frame 305
and presses Play at frame 310. VIDEO is set explicitly because AUTO may not
match the requested console. The comparison uses the observed seed before
Play. Dry libretro stereo 44.1 kHz, PSG preamp 100, audio filter disabled.
Only fm-prefixed cases enable FM in the tracker and force YM2413 on in GX
with FM preamp 100. GG logs the port writes but does not synthesise FM.
Raw boot and state logs remain beside the WAVs.

Reference CSV: frame relative to Play, absolute master clock, decimal port
and value, line and T-state within frame, sequence. Physical clocks:
53,693,175 Hz / 262 lines (NTSC and GG), 53,203,424 Hz / 313 lines (PAL),
3,420 master clocks per line. No trimming or event realignment.
Only ramp and speed vectors change ROM data, replacing slot 0 sample bytes
in a copy with repeating 01 35 79 BC EF. No code or bank directory changes.
No reference emulator code, binaries or private songs belong in the player.
