PYTHON ?= python
CL65 ?= cl65

TARGET = deep-passage.nes
BASE_ROM = build/deep-passage-base.nes
CHR_HEADER = src/cave_chr.h
VIEW_DATA = assets/cave_views.bin
VIEW_MANIFEST = assets/cave_views.json

.PHONY: all clean prerender
all: $(TARGET)

# The generator writes both the binary archive and its human-readable manifest.
prerender:
	$(PYTHON) tools/prerender_cave.py --routes 10 --frames 1200 --out $(VIEW_DATA) --manifest $(VIEW_MANIFEST)

$(VIEW_DATA): prerender

$(CHR_HEADER): tools/gen_chr.py
	$(PYTHON) tools/gen_chr.py $(CHR_HEADER)

$(BASE_ROM): src/main.c $(CHR_HEADER) cfg/nes_uxrom.cfg
	$(PYTHON) -c "from pathlib import Path; Path('build').mkdir(exist_ok=True)"
	$(CL65) -t nes -C cfg/nes_uxrom.cfg -Oirs -o $@ src/main.c

$(TARGET): $(BASE_ROM) $(VIEW_DATA) tools/pack_uxrom.py
	$(PYTHON) tools/pack_uxrom.py --base $(BASE_ROM) --archive $(VIEW_DATA) --out $(TARGET)
	@echo "Built emulator ROM: $(TARGET)"

clean:
	$(PYTHON) -c "from pathlib import Path; [Path(p).unlink(missing_ok=True) for p in ['$(TARGET)', '$(BASE_ROM)', '$(CHR_HEADER)', '$(VIEW_DATA)', '$(VIEW_MANIFEST)']]"
