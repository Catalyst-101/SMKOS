# CS-339, single-hart RV32IMA QEMU virt profile.
COURSE_PREFIX ?= $(shell command -v riscv64-unknown-elf-gcc >/dev/null && echo riscv64-unknown-elf || echo riscv64-none-elf)
COUT := build/course
CGCC := $(COURSE_PREFIX)-gcc
CARCH := -march=rv32ima_zicsr_zifencei -mabi=ilp32 -mcmodel=medany -msmall-data-limit=0 -mno-relax
COPT := $(CARCH) -g -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Wextra
CAS := --defsym m_virt=1 --defsym OUTPUT_DEV=5 --defsym COURSE=1 -I headers
CSRC := $(wildcard course/*.c) course/entry.S
CLEGACY := $(filter-out src/startup.s src/irq.s src/main.s,$(wildcard src/*.s)) $(wildcard src/hal/*.s lib/*.s) $(addprefix src/drivers/,plic.s rtc_goldfish.s uart_ns16550a.s video_terminal.s fs_tarfs.s) src/platforms/virt.s
COBJ := $(addprefix $(COUT)/,$(addsuffix .o,$(CSRC) $(CLEGACY)))
CHDR := $(wildcard headers/*.s headers/platforms/*.s course/*.h)
$(COUT)/%.c.o: %.c $(CHDR)
	@mkdir -p $(@D)
	$(CGCC) $(COPT) -c $< -o $@
$(COUT)/%.S.o: %.S $(CHDR)
	@mkdir -p $(@D)
	$(CGCC) $(CARCH) -g -c $< -o $@
$(COUT)/%.s.o: %.s $(CHDR)
	@mkdir -p $(@D)
	$(COURSE_PREFIX)-as -march=rv32ima_zicsr -mabi=ilp32 -mno-relax $(CAS) -o $@ $<
$(COUT)/os.elf: $(COBJ) course/virt.ld
	$(CGCC) $(COPT) -T course/virt.ld -Wl,-Map,$(COUT)/os.map -o $@ $(COBJ) -lgcc

GAME_NAMES := snake tetris hello-c hello-asm date ls fbdump
$(COUT)/app-common.o: $(wildcard apps/common/*.s lib/*.s) $(CHDR)
	@mkdir -p $(@D)
	$(COURSE_PREFIX)-as -march=rv32ima_zicsr -mabi=ilp32 -mno-relax $(CAS) -o $@ $(wildcard apps/common/*.s lib/*.s)
define course_app
$(COUT)/apps/$(1): $(wildcard apps/apps/$(1)/*.c apps/apps/$(1)/*.s) $(COUT)/app-common.o apps/platforms/virt.ld $(wildcard headers/*.h apps/apps/$(1)/*.h)
	@mkdir -p $$(@D)
	$(CGCC) $(COPT) -Iheaders -T apps/platforms/virt.ld -Wl,--no-warn-rwx-segments -o $$@.elf $(COUT)/app-common.o $(wildcard apps/apps/$(1)/*.c apps/apps/$(1)/*.s) -lgcc
	$(COURSE_PREFIX)-objcopy -O binary $$@.elf $$@
endef
$(foreach app,$(GAME_NAMES),$(eval $(call course_app,$(app))))
$(COUT)/disc.tar: $(addprefix $(COUT)/apps/,$(GAME_NAMES))
	touch $(COUT)/apps/.system
	tar --format=ustar --mode=0755 -cf $@ -C $(COUT)/apps .system $(GAME_NAMES)
	truncate -s 32M $@
$(COUT)/sector.img:
	@mkdir -p $(@D)
	python3 -c "from pathlib import Path; Path('$@').write_bytes(bytes(range(256))*2)"
COURSE_QEMU = qemu-system-riscv32 -machine virt -cpu rv32 -m 16M -smp 1 -bios none -kernel $(COUT)/os.elf -drive if=pflash,unit=1,format=raw,readonly=on,file=$(COUT)/disc.tar -global virtio-mmio.force-legacy=false -drive if=none,id=lab,format=raw,readonly=on,file=$(COUT)/sector.img -device virtio-blk-device,drive=lab,bus=virtio-mmio-bus.0 -device ramfb
.PHONY: course course-run course-gui course-test course-disasm
course: $(COUT)/os.elf $(COUT)/disc.tar $(COUT)/sector.img
course-run: course
	$(COURSE_QEMU) -display none -serial mon:stdio
course-gui: course
	$(COURSE_QEMU) -display sdl -serial mon:stdio
course-test: course
	python3 tests/course_demo.py $(COURSE_QEMU)
course-disasm: course
	$(COURSE_PREFIX)-objdump -dS $(COUT)/os.elf > $(COUT)/os.lst
