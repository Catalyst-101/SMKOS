DRIVERS := plic.s rtc_goldfish.s uart_ns16550a.s video_terminal.s fs_tarfs.s

ifeq ($(PROFILE),rv32ima)
QEMU_MACHINE_CONFIG := -m 64 -smp 1
else
QEMU_MACHINE_CONFIG := -m 4 -smp 1
endif

ifdef DRIVE
    QEMU_MACHINE_CONFIG += -drive file=$(DRIVE),format=raw,if=pflash,unit=1
endif
