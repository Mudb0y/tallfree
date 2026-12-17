# The speech engine for the SP-404MKII's Cortex-M7, with eSpeak NG as its voice.
#
# eSpeak NG is the submodule in espeak-ng/, unchanged, pinned to the commit
# this was built and tested against: git submodule update --init fetches it.
# Its English data is in espeak/data and goes into the image whole; see
# espeak/README.md. Run inside nix develop.
#
#   make device    build build/TALLFREE.BIN, for the card
#   make check     speak under QEMU and on this computer, and compare
#   make sim       run the instrument's resident service under QEMU against
#                  a scenario, sim/basic unless SIM= names another directory
#                  holding sim_say.txt and sim_draws.txt
#   make sims      every scenario in sim/, one line each: PASS or FAIL

ESPEAK  := espeak-ng
CC      := arm-none-eabi-gcc
HOSTCC  ?= $(firstword $(wildcard /usr/bin/cc) cc)
BUILD   := build

ARCH    := -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-d16
CFLAGS  := $(ARCH) -O2 -std=gnu99 -Wall -Wno-attributes -fsigned-char -ffp-contract=off \
           -ffunction-sections -fdata-sections
LDFLAGS := $(ARCH) -nostartfiles --specs=nano.specs -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
           -Wl,-Map=$(@:.elf=.map)

# eSpeak NG's own source files, less the compilers of its data, threads,
# sound cards and MBROLA. The
# multiply-add is not fused, so that the sums are the desktop's, and integers
# wrap as eSpeak takes for granted.
ES_INC  := -Iespeak/include -I$(ESPEAK)/src/include -I$(ESPEAK)/src/include/compat \
           -I$(ESPEAK)/src/ucd-tools/src/include
ES_FLAGS := -O2 -std=gnu99 -w -D_GNU_SOURCE -fsigned-char -fwrapv -ffp-contract=off \
           -ffunction-sections -fdata-sections
ES_SRC  := $(addprefix $(ESPEAK)/src/libespeak-ng/, common.c compiledict.c dictionary.c encoding.c error.c \
             espeak_api.c ieee80.c intonation.c klatt.c langopts.c mnemonics.c numbers.c \
             phoneme.c phonemelist.c readclause.c setlengths.c soundicon.c spect.c speech.c \
             ssml.c synthdata.c synthesize.c tr_languages.c translate.c translateword.c \
             voices.c wavegen.c) \
           $(addprefix $(ESPEAK)/src/ucd-tools/src/, case.c categories.c ctype.c proplist.c \
             scripts.c tostring.c)
ES_OBJ  := $(patsubst %.c,$(BUILD)/arm/%.o,$(notdir $(ES_SRC)))
ES_HOST := $(patsubst %.c,$(BUILD)/host/%.o,$(notdir $(ES_SRC)))
vpath %.c $(sort $(dir $(ES_SRC)))

ROM     := $(BUILD)/rom.S $(BUILD)/rom.c
COMMON  := sys.c romfs.c start.c say.c quick.c level.c $(ROM) $(BUILD)/lists.c
HEADERS := say.h quick.h level.h romfs.h device.h qemu.ld device.ld engine.ld
LIBS    := $(ES_OBJ) -lm -lc -lgcc

.PHONY: qemu device check levels sim sims clean
device: $(BUILD)/TALLFREE.BIN
qemu: $(BUILD)/qemu.elf

$(ESPEAK)/src/libespeak-ng/speech.c:
	@echo "eSpeak NG is not here yet: git submodule update --init espeak-ng"; exit 1

$(BUILD)/arm/%.o: %.c espeak/include/config.h espeak/include/dirent.h $(ESPEAK)/src/libespeak-ng/speech.c
	@mkdir -p $(@D)
	$(CC) $(ARCH) $(ES_FLAGS) $(ES_INC) -c $< -o $@

$(BUILD)/host/%.o: %.c espeak/include/config.h espeak/include/dirent.h $(ESPEAK)/src/libespeak-ng/speech.c
	@mkdir -p $(@D)
	$(HOSTCC) $(ES_FLAGS) $(ES_INC) -c $< -o $@

# These load eSpeak's data, and are given it where it lies; see borrow.h.
$(addprefix $(BUILD)/arm/, synthdata.o dictionary.o translate.o): ES_FLAGS += -include espeak/include/borrow.h
$(addprefix $(BUILD)/arm/, synthdata.o dictionary.o translate.o): espeak/include/borrow.h

# One run writes both: the second only waits for the first.
$(BUILD)/rom.c: espeak/mkrom.py espeak/voices.txt espeak/accents.txt espeak/levels.txt $(shell find espeak/data -not -name '* *')
	@mkdir -p $(BUILD)
	python3 espeak/mkrom.py espeak $(BUILD)/rom.S $(BUILD)/rom.c
$(BUILD)/rom.S $(BUILD)/lists.c: $(BUILD)/rom.c ;

INC := -I. $(ES_INC)

$(BUILD)/qemu.elf: $(COMMON) $(HEADERS) qemu.c qemuboot.c $(ES_OBJ)
	$(CC) $(CFLAGS) $(INC) -DSEMIHOST $(LDFLAGS) -T qemu.ld $(COMMON) qemu.c qemuboot.c $(LIBS) -o $@

SERVICE := service.c screen.c menu.c

$(BUILD)/sim.elf: $(COMMON) $(HEADERS) $(SERVICE) pagestubs.h sim.c qemuboot.c $(ES_OBJ)
	$(CC) $(CFLAGS) $(INC) -DSEMIHOST -DSIM $(LDFLAGS) -T qemu.ld $(COMMON) $(SERVICE) sim.c \
	  qemuboot.c $(LIBS) -o $@

$(BUILD)/device.elf: $(COMMON) $(HEADERS) $(SERVICE) pagestubs.h device.c diag.c kernel.c kernel.h $(ES_OBJ)
	$(CC) $(CFLAGS) $(INC) -fno-delete-null-pointer-checks $(LDFLAGS) -T device.ld $(COMMON) \
	  device.c $(SERVICE) diag.c kernel.c $(LIBS) -o $@

$(BUILD)/TALLFREE.BIN: $(BUILD)/device.elf mkimage.py
	python3 mkimage.py $< $@

# The same speaker built for this computer, reading the data as files.
$(BUILD)/desktop: say.c say.h quick.c quick.h level.c level.h romfs.h qemu.c desktop.c $(BUILD)/lists.c $(ES_HOST)
	$(HOSTCC) -O2 -std=gnu99 -Wall -ffp-contract=off $(INC) -DSPEECH_DATA='"$(CURDIR)/espeak/data"' \
	  say.c quick.c level.c qemu.c desktop.c $(BUILD)/lists.c $(ES_HOST) -lm -o $@

check: $(BUILD)/qemu.elf $(BUILD)/desktop
	python3 check.py $(BUILD)/qemu.elf $(BUILD)/desktop

# Measures how loud each voice is and writes espeak/levels.txt: for after a
# voice is added or changed.
levels: $(BUILD)/desktop
	python3 espeak/levels.py $(BUILD)/desktop

SIM ?= sim/basic
run_sim = cd "$(SIM)" && rm -f sim.raw sim_*.TXT sim_*.CFG && \
          qemu-system-arm -M mps2-an500 -nographic -monitor none -serial none \
          -semihosting-config enable=on,target=native -kernel "$(CURDIR)/$(BUILD)/sim.elf"
sim: $(BUILD)/sim.elf
	$(run_sim)

# Each run owns its directory, so make -j can run them in parallel.
# Keep QEMU's exit status and show the mismatched batches on failure.
sims: $(patsubst sim/%/,run-sim-%,$(wildcard sim/*/))
run-sim-%: SIM = sim/$*
run-sim-%: $(BUILD)/sim.elf
	@if ! result=$$( ( $(run_sim) ) 2>&1 ); then \
	  echo "$* FAIL"; printf '%s\n' "$$result" | tail -20; exit 1; \
	elif test -f "$(SIM)/sim_expect.txt"; then \
	  printf '%s\n' "$$result" | grep -q '^PASS' || { echo "$* FAIL: no result"; exit 1; }; \
	  echo "$* PASS"; \
	else echo "$* no expectations"; fi

clean:
	rm -rf $(BUILD)
