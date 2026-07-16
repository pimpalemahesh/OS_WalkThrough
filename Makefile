# Ember — ESP32-C3 build (M0: Boot & Blink)
#
# Upstream RISC-V toolchain only (no vendor fork). The default prefix matches
# the Ubuntu package `gcc-riscv64-unknown-elf`; override if yours differs:
#     make CROSS=riscv-none-elf-
#
# esptool is used only to PACKAGE the ELF into an ESP32-C3 image and to move
# bytes onto the chip — it is a flashing tool, not part of the OS.

CROSS   ?= riscv64-unknown-elf-
CC       = $(CROSS)gcc
SIZE     = $(CROSS)size

# ESP32-C3 core ISA/ABI. GCC 12+ split CSR/fence into the zicsr/zifencei
# extensions, which must be named explicitly; GCC <= 11 bundles them into the
# base ISA and rejects the suffix. So choose -march to match the compiler.
GCC_MAJOR := $(shell $(CC) -dumpversion 2>/dev/null | cut -d. -f1)
NEEDS_ZICSR := $(shell [ "$(GCC_MAJOR)" -ge 12 ] 2>/dev/null && echo yes)
ifeq ($(NEEDS_ZICSR),yes)
  ARCHFLAGS = -march=rv32imc_zicsr_zifencei -mabi=ilp32
else
  ARCHFLAGS = -march=rv32imc -mabi=ilp32
endif
CFLAGS    = $(ARCHFLAGS) -Os -g -ffreestanding -nostdlib -nostartfiles \
            -Wall -Wextra -ffunction-sections -fdata-sections -Ilib -Idrivers
LDFLAGS   = $(ARCHFLAGS) -nostdlib -nostartfiles -Wl,--gc-sections \
            -Wl,-T,ld/ember.ld

OBJS = arch/riscv32/boot.o arch/riscv32/trap.o arch/riscv32/switch.o \
       kernel/main.o kernel/trap.o kernel/thread.o kernel/sync.o kernel/heap.o \
       drivers/uart.o drivers/timer.o
ELF  = ember.elf
BIN  = ember.bin

CHIP    = esp32c3
PORT   ?= /dev/ttyUSB0        # ESP32-C3-DevKitM-1 via its CP2102 USB-UART bridge
ESPTOOL ?= python3 -m esptool # how esptool is invoked (pip install has no esptool.py shim)

all: $(BIN)

%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

# ELF -> ESP32-C3 ROM image (header + segments + entry point).
$(BIN): $(ELF)
	$(ESPTOOL) --chip $(CHIP) elf2image --flash_mode dio --flash_size 4MB -o $@ $<

# Fast dev loop: load straight into RAM and run (board in download mode).
# No flash wear, no bootloader — perfect for early milestones.
run-ram: $(BIN)
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) load_ram $(BIN)

# Persist: write our image at flash offset 0 (replaces the vendor bootloader).
flash: $(BIN)
	$(ESPTOOL) --chip $(CHIP) --port $(PORT) write_flash 0x0 $(BIN)

size: $(ELF)
	$(SIZE) $(ELF)

clean:
	rm -f $(OBJS) $(ELF) $(BIN)

.PHONY: all run-ram flash size clean
