#!make

#----------------------------------------
# Command line parameters

MACHINE ?= virt
PROFILE ?= rv32ima
TICK_MS ?= 16
HARTS ?= 2
RELEASE ?= 0

# Output device(s), see README. Tests print plain text to the serial console,
# except the "terminal" test which exercises the terminal emulation.
ifndef TEST_NAME
OUTPUT_DEV ?= 5
else ifeq ($(TEST_NAME), terminal)
OUTPUT_DEV ?= 5
else
OUTPUT_DEV ?= 3
endif

# Self-terminating tests, run by `make test` (the remaining ones are interactive)
ifeq ($(PROFILE),rv32ima)
TESTS ?= bit32 buffer math32 math64 rtc string syscall time irq context reflection scheduler scheduler_policy scheduler_block scheduler_aging scheduler_api memory hardware system_services virtio_graphics desktop calculator architecture_lab memmove kernel_stress
else
TESTS ?= bit32 buffer math32 math64 rtc string syscall time irq
endif
TEST_TIMEOUT ?= 10


#----------------------------------------
# Include machine-specific configuration

# Persistent user storage lives outside build/ so make clean preserves it.
ifneq ($(filter run-cli run-demo run-gui,$(MAKECMDGOALS)),)
ifeq ($(PROFILE),rv32ima)
BLOCK_IMAGE ?= smkos.img
endif
endif
ifneq ($(filter run-demo run-gui,$(MAKECMDGOALS)),)
DRIVE ?= apps/disc.tar
endif
include platforms/$(MACHINE).mk


#----------------------------------------
# Build / compilation / execution flags

TOOL ?= riscv64-unknown-elf
AS := $(TOOL)-as
CC := $(TOOL)-gcc
LD := $(TOOL)-ld
GDB ?= gdb-multiarch

ifeq ($(PROFILE),rv32ima)
ifneq ($(MACHINE),virt)
$(error PROFILE=rv32ima currently supports MACHINE=virt only)
endif
ARCH := rv32ima_zicsr_zifencei
ABI := ilp32
LINKER_SCRIPT := platforms/virt-rv32ima.ld
PROFILE_ASFLAG := --defsym RV32I_PROFILE=1
QEMU_EXTENSIONS := e=off,i=on,m=on,a=on,h=off,f=off,d=off,c=off,zawrs=off,sstc=off,zicntr=off,zihpm=off,zicboz=off,zicbom=off,svadu=off,zicsr=on,zifencei=on,zfa=off,zmmul=off
else ifeq ($(PROFILE),legacy)
ARCH := rv32em_zicsr
ABI := ilp32e
LINKER_SCRIPT := platforms/$(MACHINE).ld
PROFILE_ASFLAG := --defsym RV32I_PROFILE=0
QEMU_EXTENSIONS := e=on,m=on,i=off,h=off,f=off,d=off,a=off,c=off,zawrs=off,sstc=off,zicntr=off,zihpm=off,zicboz=off,zicbom=off,svadu=off,zicsr=on,zfa=off,zmmul=off
else
$(error Unknown PROFILE=$(PROFILE); use rv32ima or legacy)
endif
HEADERS := -I headers
ASFLAGS := -march=$(ARCH) -mabi=$(ABI) $(HEADERS) --defsym OUTPUT_DEV=$(OUTPUT_DEV) --defsym m_$(MACHINE)=1 --defsym SCHED_TICK_MS=$(TICK_MS) $(PROFILE_ASFLAG)
# A single RWX segment is fine for a bare-metal image, silence the linker's warning about it
CFLAGS := -march=$(ARCH) -mabi=$(ABI)  -nostdlib -static $(HEADERS) -T $(LINKER_SCRIPT) \
          -ffunction-sections -fdata-sections -DSCHED_TICK_MS=$(TICK_MS) -Wl,--no-warn-rwx-segments
LDFLAGS := -A$(ARCH) -melf32lriscv -T $(LINKER_SCRIPT) -static -nostdlib \
           --no-warn-rwx-segments

QEMU_CMD := qemu-system-riscv32 -machine $(MACHINE) -bios none \
            -cpu rv32,pmp=true,$(QEMU_EXTENSIONS) -nographic $(QEMU_MACHINE_CONFIG)

# Interactive run: serial console on the terminal, QEMU monitor on Ctrl-Q
QEMU := $(QEMU_CMD) -echr 17 -serial mon:stdio -serial file:riscv-os.log $(QEMU_TRACE)

# Non-interactive run used by the tests
QEMU_TEST := $(QEMU_CMD) -serial stdio -monitor none

ifeq ($(RELEASE),1)
    CFLAGS += -Os -Wl,--gc-sections
    LDFLAGS += --gc-sections
else
    ASFLAGS += -g
    CFLAGS += -g -O0
    LDFLAGS += -g --no-gc-sections
endif

ifdef TEST_NAME
    ELF_NAME = test_$(TEST_NAME).elf
else
    ELF_NAME = $(MACHINE).elf
endif


#----------------------------------------
# Project files

VPATH = src src/drivers src/platforms src/hal tests lib kernel arch/riscv

SRC := $(wildcard src/*.s)
SRC += $(wildcard src/hal/*.s)
SRC += $(wildcard lib/*.s)
SRC += $(DRIVERS)
SRC += src/platforms/$(MACHINE).s
SRC += $(wildcard arch/riscv/*.s)
KERNEL_C_SRC := $(wildcard kernel/*.c)

BUILD := build/$(PROFILE)$(if $(filter 1,$(RELEASE)),-release,)
# Objects depend on the machine and the output device (assembler symbols),
# so each combination gets its own directory
OBJDIR := $(BUILD)/obj-$(MACHINE)-$(OUTPUT_DEV)-tick$(TICK_MS)
OBJ := $(patsubst %.s, %.o, $(notdir $(SRC)))
OBJ += $(patsubst %.c, %.o, $(notdir $(KERNEL_C_SRC)))
OBJ_FILES := $(addprefix $(OBJDIR)/, $(OBJ))

TEST_ASM_SRC := $(wildcard tests/*.s)
TEST_ASM_OBJ := $(patsubst %.s, $(OBJDIR)/%.o, $(notdir $(TEST_ASM_SRC)))

TEST_C_SRC := $(wildcard tests/*.c)
TEST_C_OBJ := $(patsubst %.c, $(OBJDIR)/%.o, $(notdir $(TEST_C_SRC)))

TEST_SUPPORT_OBJ := $(OBJDIR)/assert.o $(OBJDIR)/helpers.o

TEST_OBJ_FILES := $(filter-out $(OBJDIR)/main.o, $(OBJ_FILES))
TEST_OBJ_FILES += $(OBJDIR)/test_$(TEST_NAME).o

#----------------------------------------

.PHONY: compile build compile-tests build-test build-tests build-all run run-cli run-demo run-gui test clean gdb debug release disasm inspect test-cli test-gui test-terminal-apps test-legacy test-block test-vm test-release test-debug test-all phase10-advanced phase10-test

default: $(BUILD)/$(MACHINE).bin

$(BUILD):
	mkdir -p $(BUILD)

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(OBJDIR)/%.o: %.s $(wildcard headers/*.s headers/platforms/*.s) | $(OBJDIR)
	$(AS) $(ASFLAGS) -o $@ $<

$(OBJDIR)/%.o: %.c $(wildcard headers/*.h headers/platforms/*.h) | $(OBJDIR)
	$(CC) $(CFLAGS) -o $@ -c $<

compile: $(OBJ_FILES)

compile-tests: $(TEST_ASM_OBJ) $(TEST_C_OBJ)

$(BUILD)/test_%.elf: $(LINKER_SCRIPT) $(TEST_SUPPORT_OBJ) $(TEST_OBJ_FILES)
	$(CC) $(CFLAGS) -o $@ $(TEST_SUPPORT_OBJ) $(TEST_OBJ_FILES)

$(BUILD)/%.elf: $(LINKER_SCRIPT) $(OBJ_FILES)
	$(CC) $(CFLAGS) -o $@ $(OBJ_FILES)

$(BUILD)/%.bin: $(LINKER_SCRIPT) $(OBJ_FILES)
	$(LD) $(LDFLAGS) -o $@ $(OBJ_FILES)
	$(TOOL)-strip --strip-all $@
	$(TOOL)-objcopy -O binary $@ $@

run: $(BUILD)/$(ELF_NAME)
	@echo "Ctrl-Q C for QEMU console, then quit to exit"
	$(QEMU) -kernel $<

# Both targets boot the same guest kernel. GTK only displays guest pixels.
ifdef DRIVE
GUI_PFLASH := -drive file=$(DRIVE),format=raw,if=pflash,unit=1
endif
ifdef BLOCK_IMAGE
GUI_BLOCK := -drive file=$(BLOCK_IMAGE),format=raw,if=none,id=smkosblk -device virtio-blk-device,drive=smkosblk
endif
.PHONY: user-disk
user-disk:
ifneq ($(strip $(BLOCK_IMAGE)),)
	@test -e "$(BLOCK_IMAGE)" || python3 -c 'import sys; open(sys.argv[1],"xb").truncate(1048576)' "$(BLOCK_IMAGE)"
endif
# Stream UART output directly to the host terminal for scrollback.
run-demo: user-disk
	@echo "Building SMKOS and the app archive for the serial console..."
	@$(MAKE) -s OUTPUT_DEV=2 $(BUILD)/$(MACHINE)-serial.elf
	@$(MAKE) -s -C apps disc TOOL=$(TOOL) CC=$(CC) >/dev/null
	@$(QEMU) -kernel $(BUILD)/$(MACHINE)-serial.elf

run-cli: user-disk
	$(MAKE) -s OUTPUT_DEV=5 $(BUILD)/$(MACHINE).elf
	$(QEMU) -kernel $(BUILD)/$(MACHINE).elf

run-gui: user-disk
ifeq ($(DRIVE),apps/disc.tar)
	@$(MAKE) -s -C apps disc TOOL=$(TOOL) CC=$(CC) >/dev/null
endif
	$(MAKE) -s OUTPUT_DEV=2 $(BUILD)/$(MACHINE)-serial.elf
	qemu-system-riscv32 -machine virt -bios none -cpu rv32,pmp=true,$(QEMU_EXTENSIONS) \
	  -m 64 -smp 1 -serial mon:stdio -display gtk \
	  -global virtio-mmio.force-legacy=false \
	  -device virtio-gpu-device -device virtio-keyboard-device \
	  -device virtio-tablet-device $(GUI_PFLASH) $(GUI_BLOCK) \
	  -kernel $(BUILD)/$(MACHINE)-serial.elf

debug: $(BUILD)/$(ELF_NAME)
	@echo "Ctrl-Q C for QEMU console, then quit to exit"
	$(QEMU) -s -S -kernel $<

release:
	$(MAKE) RELEASE=1 build/$(PROFILE)-release/$(MACHINE).elf build/$(PROFILE)-release/$(MACHINE).bin

disasm: $(BUILD)/$(MACHINE).elf
	$(TOOL)-objdump -d $<

inspect: $(BUILD)/$(MACHINE).elf
	python3 tests/inspect_elf.py --elf $< --profile $(if $(filter legacy,$(PROFILE)),legacy,primary) --tool $(TOOL)-

test-cli:
	$(MAKE) test TEST_TIMEOUT=20

test-gui:
	$(MAKE) -s OUTPUT_DEV=2 build/rv32ima/virt-serial.elf
	$(MAKE) -s -C apps disc TOOL=$(TOOL) CC=$(CC)
	$(MAKE) test TESTS=graphics_gpu GRAPHICS_DEVICES=1 TEST_TIMEOUT=20
	python3 tests/desktop_qmp.py
	python3 tests/gui_rework_qmp.py
	python3 tests/gui_apps_qmp.py
	python3 tests/architecture_qmp.py
	python3 tests/desktop_stress.py

test-terminal-apps:
	$(MAKE) -s OUTPUT_DEV=5 build/rv32ima/virt.elf
	$(MAKE) -s OUTPUT_DEV=2 build/rv32ima/virt-serial.elf
	$(MAKE) -s -C apps disc TOOL=$(TOOL) CC=$(CC)
	python3 tests/terminal_apps_qemu.py

test-legacy:
	$(MAKE) test PROFILE=legacy TEST_TIMEOUT=20

test-block: build/rv32ima/phase11-disposable.img
	$(MAKE) test TESTS=hardware_block BLOCK_IMAGE=$< TEST_TIMEOUT=20

build/rv32ima/phase11-disposable.img:
	mkdir -p build/rv32ima
	truncate -s 1048576 $@

test-vm: phase10-test

test-release:
	$(MAKE) -s RELEASE=1 OUTPUT_DEV=2 build/rv32ima-release/virt-serial.elf
	python3 tests/release_boot.py

test-debug:
	$(MAKE) -s OUTPUT_DEV=2 build/rv32ima/virt-serial.elf
	python3 tests/debug_stub.py

.PHONY: test-shell
test-shell:
	$(MAKE) -s OUTPUT_DEV=2 build/rv32ima/virt-serial.elf
	$(MAKE) -s -C apps disc TOOL=$(TOOL) CC=$(CC)
	python3 tests/cli_session.py

test-all: test-shell test-cli test-legacy test-block test-gui test-terminal-apps test-vm test-release test-debug

# Builds and runs every test from $(TESTS) in QEMU; fails on the first failing test.
# Run a subset with `make test TESTS="math64 string"`.
test:
	@for t in $(TESTS); do \
	    $(MAKE) -s TEST_NAME=$$t $(BUILD)/test_$$t.elf || exit 1; \
	    echo "=== $$t ==="; \
	    TIMEOUT=$(TEST_TIMEOUT) sh tests/run.sh $(BUILD)/test_$$t.elf $(QEMU_TEST) || exit 1; \
	done
	@echo "All tests passed: $(TESTS)"

gdb: $(BUILD)/$(ELF_NAME)
	$(GDB) -ex 'set architecture riscv:rv32' -ex 'target remote localhost:1234' $(BUILD)/$(ELF_NAME)

# Independent M/S/Sv32 profile; the default desktop and legacy kernels retain
# their existing boot and trap paths. Every supported hart count boots in QEMU.
phase10-advanced:
	$(MAKE) -C advanced TOOL=$(TOOL) HARTS=$(HARTS)

phase10-test:
	$(MAKE) -C advanced TOOL=$(TOOL) HARTS=1 test
	$(MAKE) -C advanced TOOL=$(TOOL) HARTS=2 test
	$(MAKE) -C advanced TOOL=$(TOOL) HARTS=4 test

platforms/%.dts: %.dtb
	dtc -I dtb -O dts $< > $@

clean:
	rm -rf build

include course/course.mk

