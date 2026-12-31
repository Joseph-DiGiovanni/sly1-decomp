# SPDX-License-Identifier: CC0-1.0
# Checks that the source builds the retail executable (README.md).
#
#   make -f matching/Makefile [VERSION=eu]
#
# It links what the game's Makefile compiles, with the same linker and script, in retail's order. Only the
# files retail wrote assembly in, or the linker left something in, are assembled again: the compiler's
# output with that put back from your disc (retail.py).

match:

include Makefile

RETAIL := matching/build/$(VERSION)
TABLES := $(wildcard matching/$(VERSION)/*.tsv)
FILES := $(shell sed -n '2,$$s/\t.*//p' matching/$(VERSION)/files.tsv)
WITH_ASSEMBLY := $(shell sed -n '2,$$s/\t.*//p' matching/$(VERSION)/assembly.tsv; awk -F'\t' 'NR > 1 && $$2 $$3 != "--" { print $$1 }' matching/$(VERSION)/files.tsv)

# Sony assembled its libraries, all but the graphics library, with an assembler that moves an instruction
# into the delay slot after it, which the SDK's does not: the June-2000 build of 2.9-ee-991111-01's `as`.
# LIBRARY_AS names one; without it delay_slots.py moves them in the compiler's output.
LIBRARY_AS ?=
LIBRARIES := $(filter-out src/sdk/graph.c,$(filter src/sdk/% matching/%,$(FILES)))

AGAIN := $(sort $(filter $(FILES),$(WITH_ASSEMBLY)) $(LIBRARIES))
RETAIL_OBJECTS := $(foreach f,$(FILES),$(if $(filter $(f),$(AGAIN)),$(RETAIL)/$(f).o,$(BUILD)/$(f).o)) $(RETAIL)/vutext.o

match: $(RETAIL)/$(TARGET)
	$(PYTHON) matching/retail.py compare $(VERSION) $< $(RETAIL)/$(TARGET).map
	$(PYTHON) matching/report.py $(VERSION) $<.elf $(RETAIL)/$(TARGET).map matching/progress/$(VERSION).json

$(RETAIL)/retail.elf: matching/retail.py
	@mkdir -p $(@D)
	$(PYTHON) matching/retail.py extract $(VERSION) $@

$(BUILD)/matching/%: CC = $(SDK_CC)
$(BUILD)/matching/%: CFLAGS = $(SDK_FLAGS)
$(RETAIL)/src/game/%: CC = $(GAME_CC)
$(RETAIL)/src/runtime/%: CC = $(RUNTIME_CC)
$(RETAIL)/src/libm/%: CC = $(RUNTIME_CC)
$(RETAIL)/src/sdk/% $(RETAIL)/matching/% $(RETAIL)/original/% $(RETAIL)/vutext.o: CC = $(SDK_CC)
$(patsubst %,$(RETAIL)/%.o,$(LIBRARIES)): OWN_AS = $(LIBRARY_AS)

$(RETAIL)/original/%.s: $(RETAIL)/retail.elf $(TABLES) matching/retail.py
	@mkdir -p $(@D)
	$(PYTHON) matching/retail.py insert $(VERSION) original/$* /dev/null $@

$(RETAIL)/%.s: $(BUILD)/%.s $(RETAIL)/retail.elf $(TABLES) matching/retail.py matching/delay_slots.py
	@mkdir -p $(@D)
	$(PYTHON) matching/retail.py insert $(VERSION) $* $< $@ $(if $(filter $*,$(LIBRARIES)),$(if $(LIBRARY_AS),,--fill-delay-slots))

$(RETAIL)/%.o: $(RETAIL)/%.s
	$(if $(OWN_AS),$(OWN_AS) -G0 -O2 -mabi=eabi $< -o $@,$(CC) -c -O2 -G0 $< -o $@)

$(RETAIL)/vutext.s: $(RETAIL)/retail.elf $(TABLES) matching/retail.py
	$(PYTHON) matching/retail.py vutext $(VERSION) $@ $(RETAIL)/sly1.ld

$(RETAIL)/$(TARGET).elf: $(RETAIL_OBJECTS) $(RETAIL)/vutext.s link/sly1.ld
	@printf '%s\n' $(RETAIL_OBJECTS) > $(RETAIL)/objects.txt
	$(LD) -collect2 -strip-unused -T $(RETAIL)/sly1.ld -Map $(@:.elf=.map) -o $@ @$(RETAIL)/objects.txt

$(RETAIL)/$(TARGET): $(RETAIL)/$(TARGET).elf tools/checksums.py
	$(PYTHON) tools/checksums.py $< $@

.PHONY: match
.SECONDARY:
