# Firmware for the touch key cap's STM32F042K6. Needs arm-none-eabi-gcc.
#   make            build build/keycap.elf, .bin and .hex
#   make test       build and run the host unit tests of the key logic
#   make flash      flash with st-flash (ST-Link on the SWD pads)
CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size
CFLAGS = -mcpu=cortex-m0 -mthumb -Os -g -Wall -Wextra -Werror -std=c11 -ffunction-sections -fdata-sections -ffreestanding
LDFLAGS = -T stm32f042k6.ld -nostartfiles -nostdlib -Wl,--gc-sections -Wl,-Map=build/keycap.map
SRC = src/startup.c src/main.c src/keylogic.c src/touch.c
OBJ = $(SRC:src/%.c=build/%.o)

all: build/keycap.bin build/keycap.hex

build/%.o: src/%.c src/*.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/keycap.elf: $(OBJ) stm32f042k6.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJ) -lgcc -o $@
	$(SIZE) $@

build/keycap.bin: build/keycap.elf
	$(OBJCOPY) -O binary $< $@

build/keycap.hex: build/keycap.elf
	$(OBJCOPY) -O ihex $< $@

build:
	mkdir -p build

test: | build
	cc -std=c11 -Wall -Wextra -Werror -Isrc -o build/test_keylogic tests/test_keylogic.c src/keylogic.c src/touch.c
	./build/test_keylogic

flash: build/keycap.bin
	st-flash --reset write build/keycap.bin 0x08000000

clean:
	rm -rf build

.PHONY: all test flash clean
