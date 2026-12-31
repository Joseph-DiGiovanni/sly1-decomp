# SPDX-License-Identifier: CC0-1.0
# Build the game from this repository, your compiler and its linker (README.md, docs/BUILDING.md).
#
#   make                build/us/SCUS_971.98, the NTSC-U version
#   make VERSION=eu     build/eu/SCES_509.17, the PAL version
#   make check          the source checks and the unit tests; not the game's compiler
#   make clean          removes build/
#
# The build needs the compilers and SN Systems' linker (SLY1_TOOLCHAIN, or a `toolchain` link at the
# root, with `wibo` or another runner for the Windows programs: docs/TOOLCHAIN.md), as of GNU
# binutils for mips (MIPS_PREFIX, default mips-linux-gnu-) and Python 3.

PYTHON ?= python3
COMPILE ?= $(PYTHON) tools/compile.py
MIPS_PREFIX ?= mips-linux-gnu-
AS := $(MIPS_PREFIX)as
VERSION ?= us

ifeq ($(VERSION),us)
TARGET := SCUS_971.98
DEFINES :=
else ifeq ($(VERSION),eu)
TARGET := SCES_509.17
DEFINES := -D VERSION_EU
else
$(error VERSION is us or eu)
endif

BUILD ?= build/$(VERSION)
# Every source file of src/, but for what only another version links.
SOURCES := $(shell $(PYTHON) tools/units.py $(VERSION))
ifeq ($(SOURCES),)
$(error tools/units.py names no source files)
endif
OBJECTS := $(SOURCES:%=$(BUILD)/%.o)
ASFLAGS := -EL -march=r5900 -mabi=eabi -G0 -no-pad-sections -I include
# What every compiled object depends on besides its source and headers: the flags, the compile's
# scripts and the toolchain. COMPILE_DEPS names the files another COMPILE is made of.
OBJECT_DEPS := config/cflags.tsv tools/compile.py tools/toolchain.py $(COMPILE_DEPS) $(BUILD)/toolchain.txt
# The same for what GNU as assembles, whose flags are in this file. It is one of the toolchain's
# programs.
ASSEMBLED_DEPS := Makefile $(BUILD)/toolchain.txt

.PHONY: all check clean FORCE
.SUFFIXES:
.DELETE_ON_ERROR:

all: $(BUILD)/$(TARGET)
	@echo "built: $<"

# The toolchain's programs, written again only when they change. A dry run writes it too (`+`), or it
# would take every object for out of date.
$(BUILD)/toolchain.txt: FORCE
	+@$(PYTHON) tools/toolchain.py --stamp $@

$(BUILD)/%.cpp.o: %.cpp $(OBJECT_DEPS)
	$(COMPILE) $< $@ $(DEFINES)

$(BUILD)/%.c.o: %.c $(OBJECT_DEPS)
	$(COMPILE) $< $@ $(DEFINES)

$(BUILD)/%.s.o: %.s $(ASSEMBLED_DEPS)
	@mkdir -p $(@D)
	$(AS) $(ASFLAGS) --MD $(@:.o=.d) $< -o $@

$(BUILD)/src/vu/section.vsm.o: $(wildcard src/vu/*.vsm) tools/vu.py $(ASSEMBLED_DEPS)
	@mkdir -p $(@D)
	$(PYTHON) tools/vu.py asm src/vu/section.vsm --version $(VERSION) -o $(@:.o=.bin) --gas $(@:.o=.s)
	$(AS) $(ASFLAGS) $(@:.o=.s) -o $@

# What the linker is given, written again only when a source file comes or goes, which links again.
$(BUILD)/objects.txt: FORCE
	+@mkdir -p $(@D)
	+@printf '%s\n' $(OBJECTS) | cmp -s - $@ || printf '%s\n' $(OBJECTS) > $@

# SN Systems' linker, as the game was linked: it leaves out the functions nothing uses (-strip-unused) and
# writes the lists of the global constructors and of the C++ frame tables (-collect2).
$(BUILD)/$(TARGET).elf: $(OBJECTS) $(BUILD)/objects.txt link/sly1.ld
	$(PYTHON) tools/link.py -collect2 -strip-unused -T link/sly1.ld \
		-Map $(BUILD)/$(TARGET).map -o $@ @$(BUILD)/objects.txt

$(BUILD)/$(TARGET): $(BUILD)/$(TARGET).elf tools/checksums.py tools/elf.py
	$(PYTHON) tools/checksums.py $< $@

check:
	$(PYTHON) tools/modern_check.py --check
	$(PYTHON) -m unittest discover -s tests
	$(PYTHON) tests/check_repository.py

clean:
	rm -rf build

-include $(OBJECTS:.o=.d)
