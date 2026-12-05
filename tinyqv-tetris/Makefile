RISCV_TOOLCHAIN ?= /opt/tinyQV
TINYQV_SDK ?= $(HOME)/riscv/tinyQV-sdk

CC = $(RISCV_TOOLCHAIN)/bin/riscv32-unknown-elf-gcc
OBJCOPY = $(RISCV_TOOLCHAIN)/bin/riscv32-unknown-elf-objcopy
ARCH_FLAGS = -march=rv32ec_zicsr_zcb_zicond_zilsd -mabi=ilp32e
CFLAGS = $(ARCH_FLAGS) -O2 -I$(TINYQV_SDK) -mno-strict-align -ffreestanding \
         -ffunction-sections -fdata-sections -Wall -Werror -MMD -MP $(EXTRA_CFLAGS)

OBJECTS = stack_shift.o game.o pwl_synth.o
SDK_OBJECTS = $(TINYQV_SDK)/start.o $(TINYQV_SDK)/tinyQV.a $(TINYQV_SDK)/tinyQV-asteroids.a

all: tinyqv-tetris.bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Some WS01 SDK revisions ship the synth source outside the peripheral archive.
pwl_synth.o: $(TINYQV_SDK)/peripherals/pwl_synth.c
	$(CC) $(CFLAGS) -c $< -o $@

tinyqv-tetris.elf: $(OBJECTS) $(SDK_OBJECTS) $(TINYQV_SDK)/memmap
	$(CC) $(ARCH_FLAGS) -nostdlib -Wl,-T,$(TINYQV_SDK)/memmap,--gc-sections \
	  $(OBJECTS) -Wl,--start-group $(SDK_OBJECTS) -lc -lgcc -Wl,--end-group -o $@

tinyqv-tetris.bin: tinyqv-tetris.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(OBJECTS) $(OBJECTS:.o=.d) tinyqv-tetris.elf tinyqv-tetris.bin

-include $(OBJECTS:.o=.d)

.PHONY: all clean
