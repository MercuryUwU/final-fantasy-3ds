# Final Fantasy (NES) for New 3DS.  Needs devkitARM with citro2d, makerom and bannertool.
#   make FF1=<ff1-recomp checkout> [MAKEROM=..] [BANNERTOOL=..]
export DEVKITPRO ?= /opt/devkitpro
export DEVKITARM ?= $(DEVKITPRO)/devkitARM
FF1 ?= ../ff1-recomp
MAKEROM ?= makerom
BANNERTOOL ?= bannertool
VERSION := v1.1
# In save states, with the hash of the game code (game.o): slots load in any version whose
# game code is the same.  Change it only when old slots must stop loading anyway.
STATE_ID := v0.1
OUT := build
NAME := $(OUT)/FinalFantasy

CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
OBJCOPY := $(DEVKITARM)/bin/arm-none-eabi-objcopy
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := $(ARCH) -std=gnu99 -O2 -fno-common -fno-strict-aliasing -mword-relocations -D__3DS__ -Wall \
	-I$(FF1)/src -I$(FF1)/data/generated -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include

# The game's modules, joined into one object (game.o) between state_begin.o and
# state_end.o: that puts all their memory in one block, which is a save state.
# Left out: the tables read from the ROM, the file code, and what src/ here replaces.
GAME_SRC := $(filter-out $(addprefix $(FF1)/src/,main.c audio.c input.c ff1core.c view3d_world.c view3d_battle.c \
	apu.c rom.c romdata.c romdata_storage.c save.c),$(wildcard $(FF1)/src/*.c))
GAME_OBJ := $(OUT)/state_begin.o $(patsubst $(FF1)/src/%.c,$(OUT)/ff1_%.o,$(GAME_SRC)) \
	$(OUT)/apu_fast.o $(OUT)/context.o $(OUT)/state_end.o
OTHER := $(OUT)/ff1_rom.o $(OUT)/ff1_romdata.o $(OUT)/ff1_romdata_storage.o $(OUT)/ff1_save.o $(OUT)/state.o $(OUT)/video.o $(OUT)/panel.o \
	$(OUT)/guide.o $(OUT)/skip.o $(OUT)/draw.o $(OUT)/rpg.o $(OUT)/font.o

all: $(NAME).cia $(NAME).3dsx

$(OUT):
	mkdir -p $@
$(OUT)/ff1_%.o: $(FF1)/src/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/game.o: $(GAME_OBJ)
	$(CC) $(ARCH) -nostdlib -r $(GAME_OBJ) -o $@
# The pointers a loaded state needs moved (state.c) are in static variables: the same
# game code, with those names visible.
$(OUT)/game_named.o: $(OUT)/game.o
	$(OBJCOPY) --redefine-sym M=ff_menu --redefine-sym S=ff_shop $< $@
$(OUT)/game_pub.o: $(OUT)/game_named.o
	$(OBJCOPY) $(foreach s,ff_menu ff_shop g_chr g_save g_bank00 g_bank_maps,--globalize-symbol=$(s)) $< $@
$(OUT)/panel.o $(OUT)/draw.o $(OUT)/rpg.o $(OUT)/guide.o $(OUT)/main_3ds.o $(OUT)/skip.o: $(wildcard src/*.h) Makefile
$(OUT)/build_id.h: $(OUT)/game.o
	echo "#define BUILD_ID \"$(STATE_ID)-$$(sha1sum $< | cut -c1-12)\"" > $@
$(OUT)/state.o $(OUT)/main_3ds.o: CFLAGS += -include $(OUT)/build_id.h -DVERSION=\"$(VERSION)\"
$(OUT)/state.o $(OUT)/main_3ds.o: $(OUT)/build_id.h
$(NAME).elf: $(OUT)/game_pub.o $(OTHER) $(OUT)/main_3ds.o
	$(CC) $(ARCH) -specs=3dsx.specs $^ -L$(DEVKITPRO)/libctru/lib -L$(DEVKITPRO)/portlibs/3ds/lib \
		-lcitro2d -lcitro3d -lctru -lm -Wl,-Map,$(NAME).map -o $@
$(NAME).smdh: meta/icon.png
	$(BANNERTOOL) makesmdh -s "Final Fantasy" -l "Final Fantasy for 3DS $(VERSION) - native port" -p "$(VERSION)" \
		-i $< -f visible,allow3d,recordusage -o $@
$(NAME).bnr: meta/banner.png meta/banner.wav
	$(BANNERTOOL) makebanner -i meta/banner.png -a meta/banner.wav -o $@
$(NAME).cia: $(NAME).elf $(NAME).smdh $(NAME).bnr meta/app.rsf
	$(MAKEROM) -f cia -o $@ -elf $(NAME).elf -rsf meta/app.rsf -icon $(NAME).smdh -banner $(NAME).bnr -exefslogo -target t
$(NAME).3dsx: $(NAME).elf $(NAME).smdh
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@ --smdh=$(NAME).smdh
clean:
	rm -rf $(OUT)
.PHONY: all clean
