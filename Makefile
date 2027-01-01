# PATCH - macOS (tests) and TrimUI Brick Pro (aarch64, glibc 2.33)
.DEFAULT_GOAL := build/patch
SRC   = src/main.c src/dsp.c src/aout.c src/midi.c
# your console: put HOST / SSH in local.mk (not committed), or pass them on the command line
-include local.mk
HOST ?= root@trimui.local
SSH  ?= ssh
PAK   = /mnt/SDCARD/Tools/tg5040/PATCH.pak

build/patch: $(SRC) src/aout.h src/dsp.h src/midi.h src/intro.h
	@mkdir -p build
	cc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation $$(sdl2-config --cflags) -o $@ $(SRC) $$(sdl2-config --libs) -lSDL2_ttf -lm -lpthread -ldl
test: build/patch
	PATCH_SAVE=/tmp/patch-test.dat build/patch --test build/test.wav
shots: build/patch
	@mkdir -p shots && SDL_RENDER_DRIVER=software PATCH_SAVE=/tmp/patch-shots.dat build/patch --shots shots && for f in shots/*.bmp; do sips -s format png $$f --out $${f%.bmp}.png >/dev/null 2>&1; done; ls shots
arm64:
	@mkdir -p build-arm64
	COPYFILE_DISABLE=1 tar c src | docker run -i --rm --platform linux/arm64 ubuntu:20.04 sh -c \
	 "mkdir /w && cd /w && tar x && (apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq build-essential libsdl2-dev libsdl2-ttf-dev libasound2-dev) >&2 && \
	  cc -O2 -std=gnu11 -DHAVE_ALSA -Wall -Wno-unused-parameter -Wno-misleading-indentation \$$(sdl2-config --cflags) -o patch.elf $(SRC) \$$(sdl2-config --libs) -lSDL2_ttf -lasound -lpthread -ldl -lm >&2 && tar c patch.elf" | tar x -C build-arm64
deploy: arm64
	test -f build-arm64/patch.elf
	$(SSH) $(HOST) 'mkdir -p $(PAK)'
	COPYFILE_DISABLE=1 tar c launch.sh font.ttf -C build-arm64 patch.elf | $(SSH) $(HOST) 'tar x -o -C $(PAK) && sync'
	@md5 -q build-arm64/patch.elf; $(SSH) $(HOST) 'md5sum $(PAK)/patch.elf'

.PHONY: test shots arm64 deploy
