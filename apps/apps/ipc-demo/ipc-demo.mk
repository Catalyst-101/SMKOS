ELF := ipc-demo.elf

$(OUT):
	mkdir -p $(OUT)

$(OUT)/$(ELF): ipc-demo.c ../../../headers/user_services.h
	$(CC) $(CFLAGS) -Os -o $(OUT)/$(ELF) $(COMMON) ipc-demo.c

.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
