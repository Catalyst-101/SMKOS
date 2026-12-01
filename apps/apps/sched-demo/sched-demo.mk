ELF := sched-demo.elf

$(OUT):
	mkdir -p $(OUT)

$(OUT)/$(ELF): sched-demo.c ../../../headers/scheduler.h
	$(CC) $(CFLAGS) -Os -o $(OUT)/$(ELF) $(COMMON) sched-demo.c

.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
