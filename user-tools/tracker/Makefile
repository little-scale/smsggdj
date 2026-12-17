CORE = vendor/smsplus
OPLL = ../portable-player/vendor/emu2413
SRC = machine.c $(wildcard $(CORE)/*.c $(CORE)/cpu/*.c $(CORE)/sound/*.c) $(OPLL)/emu2413.c
HEADERS = $(wildcard $(CORE)/*.h $(CORE)/cpu/*.h $(CORE)/sound/*.h) $(OPLL)/emu2413.h
export EM_CACHE := $(CURDIR)/build/cache
.PHONY: all test site
all: web/core.wasm
web/core.wasm: $(SRC) $(HEADERS) Makefile
	mkdir -p build web
	emcc -O3 -DPLAT_HOST -DNDEBUG -fno-strict-aliasing -I$(CORE) $(SRC) --no-entry \
	  -sSTANDALONE_WASM=1 -sMALLOC=emmalloc \
	  -sEXPORTED_FUNCTIONS=_rom_buffer,_save_buffer,_boot,_run_frame,_pixels,_samples,_machine_ram -o $@
site: all
	node package.js
test: site
	node test.js
