#!make

MACHINE=virt
PROFILE ?= rv32ima


TOOL := riscv64-none-elf

AS := $(TOOL)-as
CC := $(TOOL)-cc
LD := $(TOOL)-ld

export ROOT := ../..

ifeq ($(PROFILE),rv32ima)
ARCH := rv32ima_zicsr_zifencei
ABI := ilp32
RUST_APPS :=
RUST_BUILD_TARGET :=
RUST_RELEASE_TARGET :=
else ifeq ($(PROFILE),legacy)
ARCH := rv32em_zicsr
ABI := ilp32e
RUST_APPS := hello-rust clock
RUST_BUILD_TARGET := build-rust
RUST_RELEASE_TARGET := release-rust
else
$(error Unknown PROFILE=$(PROFILE); use rv32ima or legacy)
endif
HEADERS := -I ../headers
export ASFLAGS := -march=$(ARCH) -mabi=$(ABI) $(HEADERS) --defsym OUTPUT_DEV=2 --defsym m_$(MACHINE)=1
export CFLAGS := -march=$(ARCH) -mabi=$(ABI)  -nostdlib -static \
                 -I $(ROOT)/../headers -T $(ROOT)/platforms/virt.ld \
                 -ffunction-sections -fdata-sections -flto \
                 -Wl,--no-warn-rwx-segments
export LDFLAGS := -nostdlib -static

# Rust: built-in tier-3 target (rv32em, ilp32e) - no custom target spec needed.
# Toolchain is pinned in rust-toolchain.toml; build-std is configured in .cargo/config.toml
RUST_TARGET := riscv32em-unknown-none-elf
CARGO_FLAGS := --release --target $(RUST_TARGET)

# ifneq ($(filter release, $(MAKECMDGOALS)),)
    # CFLAGS += -Os -Wl,--gc-sections
    CFLAGS += -Wl,--gc-sections
    # LDFLAGS += --gc-sections
# else
    # ASFLAGS += -g
    # CFLAGS += -g -O0
    # LDFLAGS += -g --no-gc-sections
# endif

VPATH := common
OUT := build/$(PROFILE)
RELEASE = $(OUT)/release
DEBUG = $(OUT)/debug

export COMMON := $(ROOT)/$(OUT)/common.o

MAKE := OUT=$(ROOT)/$(OUT) make --warn-undefined-variables --no-print-directory

APPS := hello-asm hello-c date ls fbdump snake tetris
ifeq ($(PROFILE),rv32ima)
APPS += sched-demo sched-lab arch-lab ipc-demo spawn-a spawn-b
endif
APP_TARGETS := $(addsuffix .elf, $(addprefix $(OUT)/, $(APPS)))
APP_RELEASES := $(addprefix $(RELEASE)/, $(APPS))
APP_DEBUGS := $(addprefix $(DEBUG)/, $(APPS))


#----------------------------------------


default: build-all

$(OUT):
	mkdir -p $(OUT)

$(RELEASE):
	mkdir -p $(RELEASE)

$(DEBUG):
	mkdir -p $(DEBUG)

$(OUT)/common.o: $(OUT) ../lib/*.s common/*.s
	$(AS) $(ASFLAGS) -o $(OUT)/common.o common/*.s ../lib/*.s

$(OUT)/libcommon.a: $(OUT)/common.o
	$(TOOL)-ar -rcs $@ $<

common/riscvos-lib-rust/src/bindings.rs: ../headers/bindings.h $(OUT)
	bindgen $< -o $@ --ctypes-prefix=cty --use-core -- -Wno-incompatible-library-redeclaration

$(OUT)/%.elf: apps/%/* $(OUT)/common.o
	$(MAKE) -C ./apps/$(patsubst %.elf,%,$(@F)) -f $(patsubst %.elf,%,$(@F)).mk $(ROOT)/$@

ifeq ($(PROFILE),legacy)
build-rust: $(OUT)/libcommon.a common/riscvos-lib-rust/src/bindings.rs
	OUT=$(OUT) cargo build $(CARGO_FLAGS)
else
build-rust:
	@echo "RV32IMA Rust application target has not been validated" >&2; exit 1
endif

build-all: $(APP_TARGETS) $(RUST_BUILD_TARGET)

$(RELEASE)/%: $(OUT)/%.elf | $(RELEASE)
	$(TOOL)-strip --strip-all $<
	$(TOOL)-objcopy -O binary $< $@

release-rust: build-rust $(RELEASE)
	@for app in $(RUST_APPS); do \
		cp target/$(RUST_TARGET)/release/$$app $(OUT)/$$app.elf; \
		$(TOOL)-strip --strip-all $(OUT)/$$app.elf; \
		$(TOOL)-objcopy -O binary $(OUT)/$$app.elf $(RELEASE)/$$app; \
	done

release-all: $(APP_RELEASES) $(RUST_RELEASE_TARGET)

$(DEBUG)/%: $(OUT)/%.elf | $(DEBUG)
	cp $< $@

debug-all: $(APP_DEBUGS)

disc: release-all
	rm -f disc.tar
	cp $(OUT)/spawn-a.elf $(RELEASE)/spawn-a.elf
	cp $(OUT)/spawn-b.elf $(RELEASE)/spawn-b.elf
	touch $(OUT)/release/.system
	ls -A $(OUT)/release | xargs tar -cvf disc.tar -C $(OUT)/release
	truncate -c -s 32M disc.tar

debug-disc: debug-all
	rm -f debug-disc.tar
	touch $(DEBUG)/.system
	ls -A $(DEBUG) | xargs tar -cvf debug-disc.tar -C $(DEBUG)
	truncate -c -s 32M debug-disc.tar

clean:
	@for app in $(APPS); do \
		$(MAKE) -C ./apps/$$app -f $$app.mk clean ;\
	done
	cargo clean
	rm -rf $(OUT)

.PHONY: clean disc build-all build-rust
