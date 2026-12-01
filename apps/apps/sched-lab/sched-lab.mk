ELF := sched-lab.elf

$(OUT):
	mkdir -p $(OUT)

$(OUT)/$(ELF): sched-lab.c
	$(CC) $(CFLAGS) -Os -o $(OUT)/$(ELF) $(COMMON) sched-lab.c

.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
