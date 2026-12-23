TOOL ?= riscv64-unknown-elf
CC := $(TOOL)-gcc
OBJDUMP := $(TOOL)-objdump
ARCH := rv32ima_zicsr_zifencei
ABI := ilp32
HARTS ?= 2

ifeq ($(filter $(HARTS),1 2 4),)
$(error HARTS must be 1, 2, or 4)
endif

.PHONY: all test clean
all: build/phase10-h$(HARTS).elf

build:
	mkdir -p build

build/phase10-h$(HARTS).elf: supervisor_boot.S link.ld | build
	$(CC) -march=$(ARCH) -mabi=$(ABI) -nostdlib -static \
	  -Wl,-T,link.ld -Wl,--build-id=none -Wl,--no-warn-rwx-segments \
	  -g -DEXPECTED_HARTS=$(HARTS) -o $@ supervisor_boot.S

test: all
	python3 ../tests/supervisor_qemu.py --elf build/phase10-h$(HARTS).elf --harts $(HARTS)

clean:
	rm -rf build
