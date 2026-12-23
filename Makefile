CC65 ?= cc65
CL65 ?= cl65
PYTHON ?= python3

TARGET = deep-passage.nes
SOURCES = src/main.c
CHR = assets/cave.chr

.PHONY: all clean
all: $(TARGET)

$(CHR): tools/gen_chr.py
	$(PYTHON) tools/gen_chr.py $(CHR)

$(TARGET): $(SOURCES) $(CHR)
	$(CL65) -t nes -Oirs -o $@ $(SOURCES) --add-source
	@echo "Built $(TARGET)"

clean:
	rm -f $(TARGET) $(CHR) *.o
