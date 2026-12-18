# Firmware for the hand-solder touch key cap's CH32V003. Needs a RISC-V GCC
# (Debian/Ubuntu: gcc-riscv64-unknown-elf; set CROSS= for another prefix).
#   make            build build/keycap.elf, .bin and .hex
#   make test       build and run the host unit tests of the key logic
#   make flash      flash with minichlink (WCH-LinkE on the SWIO pads)
CROSS ?= riscv64-unknown-elf-
CC = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
SIZE = $(CROSS)size
CFLAGS = -march=rv32ec_zicsr -mabi=ilp32e -Os -g -Wall -Wextra -Werror -std=c11 \
         -ffunction-sections -fdata-sections -ffreestanding -fno-common -msmall-data-limit=8
LDFLAGS = -T ch32v003.ld -nostartfiles -nostdlib -Wl,--gc-sections -Wl,--no-warn-rwx-segments -Wl,-Map=build/keycap.map
SRC = src/startup.c src/main.c src/keylogic.c src/touch.c src/touchadc.c
OBJ = $(SRC:src/%.c=build/%.o)

all: build/keycap.bin build/keycap.hex

build/%.o: src/%.c src/*.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/keycap.elf: $(OBJ) ch32v003.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJ) -lgcc -o $@
	$(SIZE) $@

build/keycap.bin: build/keycap.elf
	$(OBJCOPY) -O binary $< $@

build/keycap.hex: build/keycap.elf
	$(OBJCOPY) -O ihex --change-addresses 0x08000000 $< $@

build:
	mkdir -p build

test: | build
	cc -std=c11 -Wall -Wextra -Werror -Isrc -o build/test_keylogic tests/test_keylogic.c src/keylogic.c src/touch.c
	./build/test_keylogic

flash: build/keycap.bin
	minichlink -w build/keycap.bin flash -b

clean:
	rm -rf build

.PHONY: all test flash clean
