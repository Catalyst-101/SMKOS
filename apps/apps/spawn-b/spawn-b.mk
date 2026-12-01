ELF := spawn-b.elf
$(OUT):
	mkdir -p $(OUT)
$(OUT)/$(ELF): spawn-b.c ../../../headers/scheduler.h
	$(CC) $(CFLAGS) -Os -Wl,--defsym=APP_BASE=0x81040000 -Wl,--no-relax -o $(OUT)/$(ELF) $(COMMON) spawn-b.c
.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
