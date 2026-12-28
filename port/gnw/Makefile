# OpenBOR as a Retro-Go SD external core.
#
#   make -C port/gnw        build + pack -> port/gnw/openbor.bin + openbor.ro
#                           (both to /cores/ on the card)
#   make -C port/gnw clean
#
# The engine is third_party/openbor (rofl0r's OpenBOR 3.0, with the GNW
# edits); gnw_main.c is the firmware side and the engine's platform layer,
# ob_heap.c the allocator, gnw_libc.c what the firmware's C library lacks.
# Rules: sdk/Makefile, the SDK vendored from sylverb/game-and-watch-retro-go-sd
# external_cores (sdk/SDK_VERSION), the snapshot the TIC-80 core ships.
#
# Most of the engine runs from the flash (openbor_core.ld): its code and
# constants are linked at 0xDE000000 and shipped as openbor.ro.

CORE_NAME  := openbor
CORE_ENTRY := app_main

OB := ../../third_party/openbor
TL := ../../third_party/tlsf

ENGINE := openbor.c data.c openborscript.c \
  source/adpcmlib/adpcm.c \
  $(addprefix source/gamelib/,draw.c draw16.c draw32.c font.c anigif.c bitmap.c \
    screen.c screen16.c screen32.c loadimg.c palette.c packfile.c filecache.c \
    pixelformat.c soundmix.c spritef.c spriteq.c spritex8p16.c spritex8p32.c \
    texture.c texture16.c texture32.c commands.c models.c movie.c menus.c filters.c) \
  $(addprefix source/scriptlib/,StackedSymbolTable.c ScriptVariant.c SymbolTable.c \
    Instruction.c Interpreter.c ImportCache.c ParserSet.c Parser.c Lexer.c Stack.c \
    List.c SolidList.c) \
  source/preprocessorlib/pp_lexer.c source/preprocessorlib/pp_parser.c \
  source/randlib/rand32.c source/stringptr.c source/utils.c \
  source/stristr.c

CORE_C_SOURCES := \
gnw_main.c \
gnw_flash_ro.c \
ob_heap.c \
gnw_libc.c \
sd_onecmd/sd_onecmd.c \
gnw_dirent.c \
gnw_fastcopy.c \
gnw_text.c \
../common/gnw_image.c \
../common/gnw_pieces.c \
../common/gnw_control.c \
../common/gnw_pairs.c \
$(addprefix $(OB)/,$(ENGINE))

CORE_C_INCLUDES := -I. -Isd_onecmd -Icompat -I../include -I../common -I$(TL) -I$(OB) -I$(OB)/source \
  -I$(OB)/source/adpcmlib -I$(OB)/source/gamelib -I$(OB)/source/scriptlib \
  -I$(OB)/source/preprocessorlib -I$(OB)/source/randlib -I$(OB)/source/pnglib \
  -I$(OB)/source/gfxlib

# COVERFLOW and the cheat fields must match the release firmware's layout of
# retro_emulator_file_t (ACTIVE_FILE), as in the TIC-80 core. The heap is
# ours (ob_heap.c). The engine: no SDL, no PNG writer, no Vorbis for now
# (BOR's music is its own ADPCM; libpng/Tremor are phase 2).
# -fsigned-char: the engine was written for x86, where char is signed; on
# ARM it is not, and a -1 kept in a char (spawnplayer_count, ...) turns 255:
# the player never spawned.
CORE_C_DEFS := \
-DCOVERFLOW=1 \
-DCHEAT_CODES=1 \
-DMAX_CHEAT_CODES=13 \
-DGW_CORE_BRIDGE_DISABLE_SDK_MALLOC \
-DGW_CORE_BRIDGE_DISABLE_SDK_MEMCPY -DGNW_FASTCOPY \
-DGNW -DGNW_CONSOLE -DGNW_NO_PNG -DGNW_NO_VORBIS \
-Dstricmp=strcasecmp -Dstrnicmp=strncasecmp \
-std=gnu99 -fcommon -fpermissive -Wno-all \
-fsigned-char \
$(EXTRA_DEFS)

OPT ?= -Os

CORE_LDLIBS := -lm

# absolute: the SDK throws the objects' dependencies (*.d) away when its own
# path is not in them, and then a changed header remakes nothing
GNW_CORE_SDK := $(abspath sdk)
# arm-none-eabi-gcc 15.2 (the brief's toolchain), whatever GCC_PATH the
# environment has; `make GCC_PATH=...` still wins
GCC_PATH := $(HOME)/arm-gnu-toolchain-15.2.rel1-x86_64-arm-none-eabi/bin
BUILD_DIR := build
CORE_LDSCRIPT := openbor_core.ld

include $(GNW_CORE_SDK)/Makefile

# the objects made again when the flags change (the SDK's rules do not see
# them -- the C64/TIC-80 lesson)
FLAGS_STAMP := $(BUILD_DIR)/flags
$(shell mkdir -p $(BUILD_DIR); echo '$(CC) $(CFLAGS) $(CORE_LDSCRIPT)' | cmp -s - $(FLAGS_STAMP) || echo '$(CC) $(CFLAGS) $(CORE_LDSCRIPT)' > $(FLAGS_STAMP))
$(C_OBJECTS) $(BRIDGE_OBJECTS) $(ASM_OBJECTS): $(FLAGS_STAMP)

# memcpy, u8revcpy, u8pcpy, u8revpcpy: word-wide (gnw_fastcopy.c); its byte
# loops must not turn back into memcpy calls
$(BUILD_DIR)/gnw_fastcopy.o: CFLAGS += -fno-builtin -fno-tree-loop-distribute-patterns

RO_BIN := $(CORE_NAME).ro
$(RO_BIN): $(TARGET_ELF)
	$(V)$(ECHO) [ RO ] $(RO_BIN)
	$(V)GCC_PATH="$(GCC_PATH)" python3 ../../tools/check_cafe.py $<
	$(V)$(CP) -O binary --only-section=.ob_flash $< $@

PACKED_BIN := $(CORE_NAME).bin
PAD_LOGO := assets/pad.png
HEADER_LOGO := assets/header.png
CORE_VERSION ?= $(shell git describe --tags --dirty 2>/dev/null || echo NOTAG)

.PHONY: pack
pack: $(TARGET_BIN) $(RO_BIN) $(PAD_LOGO) $(HEADER_LOGO)
	$(V)$(ECHO) [ PACK CORE ] $(PACKED_BIN)
	$(V)python3 $(GNW_CORE_SDK)/tools/pack_core.py \
		--elf $(TARGET_ELF) --bin $(TARGET_BIN) \
		--system-name "OpenBOR" --dirname openbor \
		--extensions "pak" \
		--core-name "OpenBOR" \
		--version "$(CORE_VERSION)" \
		--pad-logo $(PAD_LOGO) \
		--header-logo $(HEADER_LOGO) \
		--out $(PACKED_BIN)

all: pack

clean::
	$(V)rm -f $(PACKED_BIN) $(RO_BIN)
