# Builds holdfast.gba with devkitARM (devkitPro). Run `make`.
# Optional, on your computer: `make test` runs the rules tests, `make balance` shows how far test bots get.
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
PREFIX    := $(DEVKITARM)/bin/arm-none-eabi-
CC        := $(PREFIX)gcc
OBJCOPY   := $(PREFIX)objcopy
GBAFIX    := $(DEVKITPRO)/tools/bin/gbafix

ARCH    := -mthumb -mthumb-interwork -mcpu=arm7tdmi -mtune=arm7tdmi
CFLAGS  := -O2 -Wall -std=c99 $(ARCH) -fomit-frame-pointer -ffast-math -Isource
LDFLAGS := $(ARCH) -specs=gba.specs

SRC := $(wildcard source/*.c)
OBJ := $(patsubst source/%.c,build/%.o,$(SRC))

all: holdfast.gba

build:
	mkdir -p build

build/%.o: source/%.c source/*.h | build
	$(CC) $(CFLAGS) -c $< -o $@

holdfast.elf: $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@

holdfast.gba: holdfast.elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@ -tHOLDFAST -cHLDF -mHF

test:
	cc -std=c99 -O2 -Isource source/game.c tests/test_game.c -o build/test_game && ./build/test_game

balance:
	cc -std=c99 -O2 -Isource tests/balance.c -o build/balance && ./build/balance 200

# A separate stress-test ROM (see STRESS in main.c); the shipped ROM is unaffected.
stress: $(SRC) source/*.h
	mkdir -p build/stress
	for f in $(SRC); do $(CC) $(CFLAGS) -DSTRESS -c $$f -o build/stress/$$(basename $$f .c).o || exit 1; done
	$(CC) $(LDFLAGS) build/stress/*.o -o build/stress/holdfast_stress.elf
	$(OBJCOPY) -O binary build/stress/holdfast_stress.elf build/stress/holdfast_stress.gba
	$(GBAFIX) build/stress/holdfast_stress.gba -tHFSTRESS -cHLDS -mHF

# Regenerates source/assets.c and assets.h from tools/asset-generator (macOS, Swift 5.9+).
assets:
	cd tools/asset-generator && swift build -c release --product GBAAssets && SWIFT_DETERMINISTIC_HASHING=1 .build/release/GBAAssets ../../source

clean:
	rm -rf build holdfast.elf holdfast.gba

.PHONY: all test balance stress assets clean
