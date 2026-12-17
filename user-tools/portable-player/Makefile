CC ?= cc
CFLAGS ?= -O3 -std=c99 -Wall -Wextra -Werror
CORE = src/song.c src/psg.c src/player.c src/engine.c src/dac.c src/fm.c vendor/emu2413/emu2413.c build/pool.c
HEADERS = src/smdj.h src/internal.h src/psg.h vendor/emu2413/emu2413.h build/tables.h
export EM_CACHE := $(CURDIR)/build/em-cache
.PHONY: all fixtures test web sanitize browser verify
all: verify build/smdj-player web
verify:
	node tools/verify.js
build:
	mkdir -p build
build/notes.inc: ../../tools/maketables.py | build
	python3 $< $@
build/tables.h: build/notes.inc tools/tables.js ../../src/editor.asm
	node tools/tables.js
build/pool.c: tools/pool.js ../../tools/smsggdj_sample.py | build
	python3 ../../tools/smsggdj_sample.py --kits ../../samples --gain 10 -o build/pool.bin
	node tools/pool.js
build/font.bin: ../../tools/makefont.py | build
	python3 $< $@
fixtures: build/four.smdj4
build/four.smdj4: tests/fixtures.js ../../tools/smdj4.js | build
	node tests/fixtures.js
build/smdj-player: $(CORE) $(HEADERS) src/cli.c src/wav.h
	$(CC) $(CFLAGS) -Ibuild -Isrc $(CORE) src/cli.c -lm -o $@
build/player.wasm: $(CORE) $(HEADERS)
	emcc $(CFLAGS) -Ibuild -Isrc $(CORE) -o $@ --no-entry -sSTANDALONE_WASM=1 -sMALLOC=emmalloc \
	  -sEXPORTED_FUNCTIONS=_malloc,_free,_smdj_create,_smdj_destroy,_smdj_load_song,_smdj_load_bank,_smdj_set_fm,_smdj_outputs,_smdj_error,_smdj_error_offset,_smdj_warnings,_smdj_start,_smdj_set_mask,_smdj_render,_smdj_position,_smdj_set_gain,_smdj_loop_frames
web: dist/SMSGGDJ.html
dist/SMSGGDJ.html: vendor/emu2413/LICENSE web/cart.js web/zip.js ../../tools/rle.js ../../tools/smdj4.js
dist/SMSGGDJ.html: build/player.wasm build/four.smdj4 web/tracker.woff web/index.html web/styles.css web/worker.js web/output.js tools/package.js NOTICES ../../art/smsggdj-logo.png ../../src/vdp.asm
	node tools/package.js
build/check: $(CORE) $(HEADERS) tests/check.c
	$(CC) $(CFLAGS) -Ibuild -Isrc $(CORE) tests/check.c -lm -o $@
test: all fixtures build/check
	node -e "require('node:child_process').execFileSync(process.execPath,['tools/smdj4.js'],{cwd:'../..',stdio:'inherit'})"
	build/check
	node tests/parity.js
sanitize: fixtures $(CORE) $(HEADERS) tests/check.c
	$(CC) -std=c99 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -Ibuild -Isrc $(CORE) tests/check.c -lm -o build/check-ubsan
	build/check-ubsan
	emcc -std=c99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ibuild -Isrc $(CORE) tests/check.c \
	  --embed-file build/tone.smdj4 --embed-file build/sentinel.smdj4 -sINITIAL_MEMORY=67108864 -sEXIT_RUNTIME=1 -o build/check.js
	node build/check.js
browser: all fixtures
	node tests/browser.js
