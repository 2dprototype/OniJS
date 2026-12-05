# OniJS build.  Plain `make` builds a headless-capable binary with no external dependencies.
#   make                       -> ./oni            (headless only)
#   make SDL=1                 -> ./oni            (windowed; needs SDL3: pkg-config sdl3, or SDL3_PREFIX=/path)
#   make DEBUG=1               -> debug build with sanitizers
#   make test                  -> run the test-suite
CC      ?= gcc
BUILD   := build
OPT     ?= -O2
CFLAGS  := $(OPT) -g0 -Wall -Wno-misleading-indentation -Wno-unused-function -std=gnu11 -D_GNU_SOURCE \
           -Ithird_party/quickjs -Ithird_party/stb -Isrc -Isrc/canvas
LDFLAGS := -lm -lpthread
ifdef DEBUG
CFLAGS  := -O0 -g -fsanitize=address,undefined -Wall -Wno-misleading-indentation -Wno-unused-function -std=gnu11 -D_GNU_SOURCE \
           -Ithird_party/quickjs -Ithird_party/stb -Isrc -Isrc/canvas
LDFLAGS += -fsanitize=address,undefined
endif

ifdef SDL
CFLAGS  += -DONI_WITH_SDL
ifdef SDL3_PREFIX
CFLAGS  += -I$(SDL3_PREFIX)/include
LDFLAGS += -L$(SDL3_PREFIX)/lib -Wl,-rpath,$(SDL3_PREFIX)/lib -lSDL3
else
CFLAGS  += $(shell pkg-config --cflags sdl3 2>/dev/null)
LDFLAGS += $(shell pkg-config --libs sdl3 2>/dev/null || echo -lSDL3)
endif
endif

QJS_SRC := quickjs.c dtoa.c libregexp.c libunicode.c
SRC := src/main.c src/runtime.c src/js_canvas.c src/js_sdl.c src/js_win32.c src/js_net.c src/js_fs_os.c src/js_ffi.c src/image_io.c \
       src/canvas/path.c src/canvas/stroke.c src/canvas/raster.c src/canvas/paint.c src/canvas/context.c src/canvas/font.c \
       src/platform/platform_null.c src/platform/platform_sdl.c
GEN := $(BUILD)/gen_fonts_regular.c $(BUILD)/gen_fonts_bold.c $(BUILD)/gen_bootstrap.c
OBJ := $(patsubst %.c,$(BUILD)/%.o,$(SRC)) $(patsubst %.c,$(BUILD)/qjs_%.o,$(QJS_SRC)) $(GEN:.c=.o)

oni: $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDFLAGS)

$(BUILD)/embed: tools/embed.c
	@mkdir -p $(BUILD)
	$(CC) -O1 -o $@ $<

$(BUILD)/gen_fonts_regular.c: assets/fonts/LiberationSans-Regular.ttf $(BUILD)/embed
	$(BUILD)/embed $< $@ oni_font_regular
$(BUILD)/gen_fonts_bold.c: assets/fonts/LiberationSans-Bold.ttf $(BUILD)/embed
	$(BUILD)/embed $< $@ oni_font_bold
$(BUILD)/gen_bootstrap.c: src/js/bootstrap.js $(BUILD)/embed
	$(BUILD)/embed $< $@ oni_bootstrap_js

$(BUILD)/gen_%.o: $(BUILD)/gen_%.c
	$(CC) -O1 -c -o $@ $<

$(BUILD)/qjs_%.o: third_party/quickjs/%.c
	@mkdir -p $(BUILD)
	$(CC) $(OPT) -w -D_GNU_SOURCE -Ithird_party/quickjs -c -o $@ $<

$(BUILD)/%.o: %.c src/oni.h src/canvas/oni_canvas.h src/platform/platform.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

test: oni
	@sh tests/run.sh

clean:
	rm -rf $(BUILD) oni

.PHONY: test clean
