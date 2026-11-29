SDCC ?= sdcc
SDAS ?= sdasz80
PYTHON ?= python3
CFLAGS = -mz80 --sdcccall 1 --opt-code-speed --no-std-crt0 --code-loc 0x4040 --data-loc 0xC000 -Ibuild

.PHONY: all debug clean
all: build/lineboy.rom
debug: build/lineboy-debug.rom

build:
	mkdir -p $@
build/data.h: tools/assets.py | build
	$(PYTHON) $< > $@
build/start.rel: src/start.asm | build
	$(SDAS) -o $@ $<
build/game.rel: src/game.c src/video.h src/audio.h build/data.h
	$(SDCC) $(CFLAGS) -c -o $@ $<
build/debug.rel: src/game.c src/video.h src/audio.h build/data.h
	$(SDCC) $(CFLAGS) -DTEST_ROM -c -o $@ $<
build/lineboy.ihx: build/start.rel build/game.rel
	$(SDCC) $(CFLAGS) -o $@ $^
build/lineboy-debug.ihx: build/start.rel build/debug.rel
	$(SDCC) $(CFLAGS) -o $@ $^
build/%.rom: build/%.ihx tools/pack.py
	$(PYTHON) tools/pack.py $< build/$*.map $@
clean:
	rm -rf build
