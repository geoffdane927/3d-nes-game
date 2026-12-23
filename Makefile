CL65 ?= cl65
PYTHON ?= python3
TARGET = deep-passage.nes
CHR_HEADER = src/cave_chr.h
VIEW_DATA = assets/cave_views.bin
VIEW_MANIFEST = assets/cave_views.json
CAVE_PLACES ?= 64

.PHONY: all clean prerender
all: prerender $(TARGET)

$(CHR_HEADER): tools/gen_chr.py
	$(PYTHON) tools/gen_chr.py $(CHR_HEADER)

prerender: $(VIEW_DATA) $(VIEW_MANIFEST)

$(VIEW_DATA) $(VIEW_MANIFEST): tools/prerender_cave.py
	$(PYTHON) tools/prerender_cave.py --places $(CAVE_PLACES) --out $(VIEW_DATA) --manifest $(VIEW_MANIFEST)

$(TARGET): src/main.c $(CHR_HEADER)
	$(CL65) -t nes -Oirs -o $@ src/main.c
	@echo "Built $(TARGET)"

clean:
	rm -f $(TARGET) $(CHR_HEADER) $(VIEW_DATA) $(VIEW_MANIFEST) *.o
