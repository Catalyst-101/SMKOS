ELF := spawn-a.elf
$(OUT):
	mkdir -p $(OUT)
$(OUT)/$(ELF): spawn-a.c ../../../headers/scheduler.h
	$(CC) $(CFLAGS) -Os -Wl,--defsym=APP_BASE=0x81000000 -Wl,--no-relax -o $(OUT)/$(ELF) $(COMMON) spawn-a.c
.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
