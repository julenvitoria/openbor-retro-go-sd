# Headless PC build of the OpenBOR engine with the port's platform layer.
# Run from the repo root: make -f port/pc/Makefile
OB      := third_party/openbor
# VARIANT=name builds into obj-name / openbor_pc-name, with EXTRA_DEFS added
# (no flags stamp: a variant gets its own objects instead)
OUT     := build/run/pc/obj$(if $(VARIANT),-$(VARIANT))
BIN     := build/run/pc/openbor_pc$(if $(VARIANT),-$(VARIANT))
ENGINE  := openbor.c data.c openborscript.c \
  source/adpcmlib/adpcm.c \
  $(addprefix source/gamelib/,draw.c draw16.c draw32.c font.c anigif.c bitmap.c \
    screen.c screen16.c screen32.c loadimg.c palette.c packfile.c filecache.c \
    pixelformat.c soundmix.c spritef.c spriteq.c spritex8p16.c spritex8p32.c \
    texture.c texture16.c texture32.c commands.c models.c movie.c menus.c filters.c) \
  $(addprefix source/scriptlib/,StackedSymbolTable.c ScriptVariant.c SymbolTable.c \
    Instruction.c Interpreter.c ImportCache.c ParserSet.c Parser.c Lexer.c Stack.c \
    List.c SolidList.c) \
  source/preprocessorlib/pp_lexer.c source/preprocessorlib/pp_parser.c \
  source/randlib/rand32.c source/pnglib/pngdec.c source/stringptr.c source/utils.c \
  source/stristr.c
SRCS    := $(addprefix $(OB)/,$(ENGINE)) port/common/gnw_image.c port/common/gnw_pieces.c port/common/gnw_control.c port/common/gnw_pairs.c port/pc/pc_platform.c
OBJS    := $(patsubst %.c,$(OUT)/%.o,$(SRCS))
INCDIRS := port/include port/common $(OB) $(OB)/source $(OB)/source/adpcmlib $(OB)/source/gamelib \
  $(OB)/source/scriptlib $(OB)/source/preprocessorlib $(OB)/source/randlib \
  $(OB)/source/pnglib $(OB)/source/gfxlib
CFLAGS  ?= -O2 -g
CFLAGS  += $(EXTRA_DEFS) -std=gnu99 -fcommon -DGNW -DLINUX $(addprefix -I,$(INCDIRS)) \
  $(shell pkg-config --cflags vorbisfile libpng zlib) -ffile-prefix-map=$(CURDIR)=.
LIBS    := $(shell pkg-config --libs vorbisfile libpng zlib) -lm

ifdef HEAPPROF
SRCS    += port/pc/heapprof.c
CFLAGS  += -DHEAPPROF -fno-omit-frame-pointer -no-pie -fno-pie
LIBS    += -no-pie -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free
OUT     := build/run/pc/obj-heapprof
BIN     := build/run/pc/openbor_pc_heapprof
OBJS    := $(patsubst %.c,$(OUT)/%.o,$(SRCS))
endif

ifdef WDOGMETER
SRCS    += port/pc/wdogmeter.c
CFLAGS  += -DWDOG_METER -fno-omit-frame-pointer -no-pie -fno-pie
LIBS    += -no-pie -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc
OUT     := build/run/pc/obj-wdogmeter
BIN     := build/run/pc/openbor_pc_wdogmeter
OBJS    := $(patsubst %.c,$(OUT)/%.o,$(SRCS))
endif

$(BIN): $(OBJS)
	$(CC) -o $@ $^ $(LIBS)

# the sprite image tool: the engine without the runner's main()
MKIMAGE := build/run/pc/openbor_mkimage
MKOBJS  := $(filter-out $(OUT)/port/pc/pc_platform.o,$(OBJS)) $(OUT)/port/pc/pc_platform_nomain.o $(OUT)/port/pc/mkimage.o
$(MKIMAGE): $(MKOBJS)
	$(CC) -Wl,--wrap=malloc -o $@ $^ $(LIBS)
$(OUT)/port/pc/pc_platform_nomain.o: port/pc/pc_platform.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -DGNW_NO_MAIN -c $< -o $@
mkimage: $(MKIMAGE)

# Ogg music of a pack -> the engine's own format, which the console plays
PAKMUSIC := build/run/pc/openbor_pakmusic
$(PAKMUSIC): port/pc/pakmusic.c third_party/openbor/source/adpcmlib/adpcm.c
	@mkdir -p $(dir $@)
	$(CC) -std=gnu11 -O3 -ffast-math -Wall -Ithird_party/openbor/source/adpcmlib -o $@ $^ -lvorbisfile -lvorbis -lm
pakmusic: $(PAKMUSIC)
all: $(BIN) $(MKIMAGE) $(PAKMUSIC)

$(OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(patsubst %.o,%.d,$(OBJS) $(MKOBJS))

clean:
	rm -rf $(OUT) $(BIN) $(PAKMUSIC)
.PHONY: clean mkimage pakmusic all
