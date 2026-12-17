# Listening review · 17 December 2026

[Standalone player](dist/SMSGGDJ.html) · [FM test song](dist/FM-test.smdj4) ·
[Playback guide](README.md) · [Comparison recipe](tests/REFERENCE.md)

Preview targeting SMSGGDJ v0.48, 00418d944dd72da601d1f4facf8c4314f87540ab.
The tracker ROMs are unchanged. FM is optional, off by default.

## ROM comparison

318 of 318 captures matched the complete ordered stream of port numbers
and data bytes from the actual ROM in Genesis Plus GX. This does **not** mean
identical event timing, audio or hardware verification. 44.1 kHz stereo,
matching video tables, same seed and Play input, no shifting or normalisation.

| Built-in demo, 30 s / seed | Writes matched | Median / worst lead |
| --- | ---: | ---: |
| SMS NTSC / 167 | 4,905 / 4,905 | 0.40 / 3.33 ms |
| SMS PAL / 174 | 4,068 / 4,068 | 0.41 / 3.36 ms |
| Game Gear / 181 | 4,905 / 4,905 | 0.42 / 3.35 ms |

- A separate local wavetest.smdj4 demo matched 5,508 writes on SMS NTSC
  and GG and 4,568 on PAL over 30 seconds. No independent user compositions
  tested yet.
- 225/225 command cases matched: 25 IDs × note/rest/table × three systems.
  One representative parameter each on a tone instrument. This includes
  no-ops, not proof of every effect or interaction.
- 24/24 FM cases matched, including user patch changes, melodic tables
  with arpeggios, pitched drums and simultaneous drums. Three more cases
  combined echo, retriggers, delay, vibrato and table changes.
- The original 14 differences in register sequences were resolved by
  adjusting startup, DAC replacement, VBlank and release timing. The
  player still groups writes within a tick and estimates CPU work. The
  largest absolute timing error in this set was 19.78 ms (rounded up).
- 42 trace replays checked for levels, silence and ramp order. SMS NTSC
  FM tone RMS 339 GX vs 382 replay; drums 1,074 vs 1,166. GG reference
  records FM writes but produces no isolated FM audio. The player's GGFM
  mix is an approximation, not a recording of a modded console.

## Local checks passed

- Tracker Save Tool tests, malformed songs and banks, retained state, patched
  FM presets, loop starts, I55/IAA/J82 over 16 visits, Z endpoints, table
  stepping, hop guards, and command smoke sweeps with FM off and on.
  Native UBSan and Wasm ASan + UBSan. Native ASan not confirmed.
- Native vs Wasm: exact PCM16 mix and all 4 or 13 stems over ten cases
  covering 44.1/48/96 kHz, mask, 250 ms seek, restart and 37/512/8192-frame
  blocks. The FM test triggers every output.
- Chrome: offline copy and localhost; navigation, arrow direction, transport,
  bad/valid songs, busy main thread, rendering, cancellation, custom bank,
  reset and WAV equality with CLI (PSG downloads and all FM export blobs).
  Checked layout at 320–1280 px, live phrase scrolling, raw and gzipped
  saves with damaged slots, play-once, loop export, ZIP integrity and
  a half-volume mix against its original stem. No manual listening or dropout measurement.

Next: user compositions with matching banks, dense DAC/command interactions,
GGFM hardware comparison and longer tests. No analogue calibration or
non-Chrome browser sign-off.
