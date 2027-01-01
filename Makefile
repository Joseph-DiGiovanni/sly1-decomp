# SPDX-License-Identifier: CC0-1.0
# Sly Cooper and the Thievius Raccoonus.
#
#   make                build/us/SCUS_971.98, the NTSC-U version
#   make VERSION=eu     build/eu/SCES_509.17, the PAL version
#   make check          the source checks; needs no compiler
#   make clean          removes build/
#
# TOOLCHAIN is the ee/gcc folder of Sony's PlayStation 2 SDK 2.4, or a folder that holds it. Its programs
# are Windows ones, which RUN runs (wibo or Wine). docs/TOOLCHAIN.md says where each comes from.

VERSION ?= us
ifeq ($(VERSION),us)
TARGET := SCUS_971.98
else ifeq ($(VERSION),eu)
TARGET := SCES_509.17
DEFINES := -DVERSION_EU
else
$(error VERSION is us or eu)
endif
BUILD ?= build/$(VERSION)

TOOLCHAIN ?= toolchain
SDK ?= $(patsubst %/bin/ps2ld.exe,%,$(firstword $(wildcard $(addsuffix /bin/ps2ld.exe,$(TOOLCHAIN) $(TOOLCHAIN)/*))))
RUNTIME_GCC ?= $(firstword $(wildcard $(addsuffix /ee-gcc-2.9-991111-01/bin/ee-gcc,$(TOOLCHAIN) $(TOOLCHAIN)/*)))
RUN ?= $(firstword $(wildcard ./wibo) $(shell command -v wibo || command -v wine))
PYTHON ?= python3

# The game: SN Systems' GCC 2.95.3.
GAME_CC ?= $(RUN) $(SDK)/bin/ee-gcc2953.exe
GAME_FLAGS := -O2 -G0 -fno-exceptions -fno-rtti -mvu0-use-vf0-vf30
# Sony's libraries: Sony's GCC 2.9-ee-991111, whose assembler also assembles the .s files.
SDK_CC ?= $(RUN) $(SDK)/bin/ee-gcc.exe
SDK_FLAGS := -O2 -G0 -fno-exceptions
# Sony assembled its libraries, all but the graphics library, with an assembler the SDK does not have: the
# June-2000 build of 2.9-ee-991111-01's `as`, which moves more instructions into delay slots. LIBRARY_AS names
# it; without it the SDK's assembler leaves a `nop` or more in 20 of their functions.
LIBRARY_AS ?=
LIBRARY_AS_FLAGS := -O2 -G0 -mabi=eabi
# The C and C++ runtime and the math library: its Linux build, 2.9-ee-991111-01.
RUNTIME_CC ?= $(RUNTIME_GCC)
RUNTIME_FLAGS := -O2 -G0
# The VU microprograms, and the linker.
VU_AS ?= $(RUN) $(SDK)/bin/ee-dvp-as.exe
LD := $(PYTHON) tools/link.py $(RUN) $(SDK)/bin/ps2ld.exe

SOURCES := $(sort $(shell find src -name '*.cpp' -o -name '*.c' -o -name '*.s'))
OBJECTS := $(SOURCES:%=$(BUILD)/%.o) $(BUILD)/src/vu/microprograms.dsm.o
ASSEMBLY := $(patsubst %,$(BUILD)/%.s,$(filter-out %.s,$(SOURCES)))

all: $(BUILD)/$(TARGET)
	@echo "built: $<"

# Each folder has its compiler.
$(BUILD)/src/game/%: CC = $(GAME_CC)
$(BUILD)/src/game/%: CFLAGS = $(GAME_FLAGS)
$(BUILD)/src/sdk/%: CC = $(SDK_CC)
$(BUILD)/src/sdk/%: CFLAGS = $(SDK_FLAGS)
$(BUILD)/src/sdk/%: ASSEMBLER = $(LIBRARY_AS)
$(BUILD)/src/sdk/graph.c.%: ASSEMBLER =
$(BUILD)/src/runtime/%: CC = $(RUNTIME_CC)
$(BUILD)/src/runtime/%: CFLAGS = $(RUNTIME_FLAGS)
$(BUILD)/src/libm/%: CC = $(RUNTIME_CC)
$(BUILD)/src/libm/%: CFLAGS = $(RUNTIME_FLAGS)
# Exceptions pass through the function that throws them.
$(BUILD)/src/runtime/throw.c.%: CFLAGS += -fexceptions
# Their zeroed globals are common symbols.
$(BUILD)/src/game/system/linked_list.cpp.%: CFLAGS += -fconserve-space
$(BUILD)/src/game/script/script_memory.cpp.%: CFLAGS += -fconserve-space

COMPILE = $(CC) $(CFLAGS) $(DEFINES) -Iinclude -Isrc

# The compiler assembles its own output, or ASSEMBLER does. It names the object without its folder in what it
# writes for make.
define COMPILE_RULE
$(BUILD)/%.$(1).o: %.$(1) Makefile | toolchain-check
	@mkdir -p $$(@D)
	$$(COMPILE) $$(if $$(ASSEMBLER),-S,-c) -Wp,-MD,$$(@:.o=.dep) $$< -o $$(if $$(ASSEMBLER),$$(@:.o=.s),$$@)
	$$(if $$(ASSEMBLER),$$(ASSEMBLER) $$(LIBRARY_AS_FLAGS) $$(@:.o=.s) -o $$@)
	@sed -e 's|^[^ :]*\.o:|$$@:|' $$(@:.o=.dep) > $$(@:.o=.d)
	@sed -e 's|^[^:]*\.o:||' -e 's| \\$$$$||' $$(@:.o=.dep) | tr -s ' ' '\n' | sed -n 's|..*|&:|p' >> $$(@:.o=.d)
	@rm -f $$(@:.o=.dep)

$(BUILD)/%.$(1).s: %.$(1) $(BUILD)/%.$(1).o
	$$(COMPILE) -S $$< -o $$@
endef
$(eval $(call COMPILE_RULE,cpp))
$(eval $(call COMPILE_RULE,c))

$(BUILD)/%.s.o: %.s include/sdk/syscall_stub.inc Makefile | toolchain-check
	@mkdir -p $(@D)
	$(CC) -c -G0 -Wa,-I,include $< -o $@

$(BUILD)/%.dsm.o: %.dsm $(wildcard src/vu/*.vsm) Makefile | toolchain-check
	@mkdir -p $(@D)
	$(SDK_CC) -E -P -x c++ $(DEFINES) $< -o $(@:.o=.i)
	$(VU_AS) $(@:.o=.i) -o $@

# The libraries are compiled again when LIBRARY_AS changes.
$(BUILD)/library_as.txt: FORCE
	+@mkdir -p $(@D)
	+@echo '$(LIBRARY_AS)' | cmp -s - $@ || echo '$(LIBRARY_AS)' > $@
$(patsubst %,$(BUILD)/%.o,$(filter src/sdk/%.c src/sdk/%.cpp,$(SOURCES))): $(BUILD)/library_as.txt

# What the linker is given, written again only when a source file comes or goes.
$(BUILD)/objects.txt: FORCE
	+@mkdir -p $(@D)
	+@printf '%s\n' $(OBJECTS) | cmp -s - $@ || printf '%s\n' $(OBJECTS) > $@

# -strip-unused leaves out the functions nothing uses; -collect2 writes the lists of the static
# constructors and of the exception frame tables.
$(BUILD)/$(TARGET).elf: $(OBJECTS) $(BUILD)/objects.txt link/sly1.ld
	$(LD) -collect2 -strip-unused -T link/sly1.ld -Map $(@:.elf=.map) -o $@ @$(BUILD)/objects.txt

# The game checks its own code: the words that make the checks pass.
$(BUILD)/$(TARGET): $(BUILD)/$(TARGET).elf tools/checksums.py
	$(PYTHON) tools/checksums.py $< $@

# The compiler's assembly of every C and C++ file.
assembly: $(ASSEMBLY)

toolchain-check:
	@test -n "$(RUN)" || { echo "error: no wibo or wine (docs/TOOLCHAIN.md)"; exit 1; }
	@test -n "$(SDK)" || { echo "error: no SDK in $(TOOLCHAIN)/ (docs/TOOLCHAIN.md)"; exit 1; }
	@test -z "$(LIBRARY_AS)" || command -v "$(LIBRARY_AS)" > /dev/null || { echo "error: LIBRARY_AS=$(LIBRARY_AS) is not a program (docs/TOOLCHAIN.md)"; exit 1; }
	@test -n "$(RUNTIME_CC)" || { echo "error: no ee-gcc-2.9-991111-01 in $(TOOLCHAIN)/ (docs/TOOLCHAIN.md)"; exit 1; }

check:
	$(PYTHON) tools/modern_check.py --check
	$(PYTHON) -m unittest discover -s tests
	$(PYTHON) tests/check_repository.py

clean:
	rm -rf build

-include $(OBJECTS:.o=.d)

.PHONY: all assembly check clean toolchain-check FORCE
.SUFFIXES:
.DELETE_ON_ERROR:
