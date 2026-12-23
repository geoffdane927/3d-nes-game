CL65 ?= cl65
PYTHON ?= python3
TARGET = deep-passage.nes
CHR_HEADER = src/cave_chr.h

.PHONY: all clean
all: $(TARGET)

$(CHR_HEADER): tools/gen_chr.py
	$(PYTHON) tools/gen_chr.py $(CHR_HEADER)

$(TARGET): src/main.c $(CHR_HEADER)
	$(CL65) -t nes -Oirs -o $@ src/main.c
	@echo "Built $(TARGET)"

clean:
	rm -f $(TARGET) $(CHR_HEADER) *.o
