ELF := arch-lab.elf

$(OUT):
	mkdir -p $(OUT)

$(OUT)/compiler_examples.o: compiler_examples.c | $(OUT)
	$(CC) -march=rv32ima_zicsr_zifencei -mabi=ilp32 -ffreestanding -nostdlib -O1 -c -o $@ $<

$(OUT)/compiler_generated.h: $(OUT)/compiler_examples.o ../../../tools/phase9_compiler_embed.py
	python3 ../../../tools/phase9_compiler_embed.py $< $@ $(TOOL)-objdump

$(OUT)/$(ELF): arch-lab.c ../../../kernel/phase9_model.c $(OUT)/compiler_generated.h
	$(CC) $(CFLAGS) -I $(OUT) -Os -o $(OUT)/$(ELF) $(COMMON) arch-lab.c ../../../kernel/phase9_model.c

.PHONY: clean
clean:
	rm -f $(OUT)/$(ELF)
