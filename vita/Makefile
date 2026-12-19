VITASDK ?= $(HOME)/vitasdk
export PATH := $(VITASDK)/bin:$(PATH)
PREFIX := $(VITASDK)/bin/arm-vita-eabi-
CC := $(PREFIX)gcc
CXX := $(PREFIX)g++
LD := $(PREFIX)ld
NM := $(PREFIX)nm
OBJCOPY := $(PREFIX)objcopy
BUILD ?= build
.DELETE_ON_ERROR:

CPPFLAGS := -DNDEBUG -DALICE_VITA -include compat.h -I. -I../src \
  $(addprefix -I../src/,cgame common fgame qcommon renderer)
ARCH := -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard
COMMON := $(ARCH) -O2 -fsigned-char -fno-short-enums -fno-strict-aliasing -ffunction-sections \
  -fdata-sections -MMD -MP
CFLAGS := $(COMMON) -std=gnu99
CXXFLAGS := $(COMMON) -std=gnu++11 -fno-operator-names

# Shared files must be compiled independently with each DLL's definitions.
sources = $(shell sed -n 's/.*<ClCompile Include="[^"]*\\src\\\([^"]*\)".*/\1/p' \
  ../vs2026/$(1).vcxproj | tr '\\' '/' | grep -v '^win32/')
cg := $(addprefix $(BUILD)/cg/,$(addsuffix .o,$(call sources,cgamex86)))
fg := $(addprefix $(BUILD)/fg/,$(addsuffix .o,$(call sources,fgamex86)))
engine := $(addprefix $(BUILD)/engine/,$(addsuffix .o,$(call sources,alice)))

.PHONY: modules engine
modules: $(BUILD)/cgame.o $(BUILD)/fgame.o
engine: $(BUILD)/engine.o

$(cg): CPPFLAGS += -DCGAME_DLL
$(fg): CPPFLAGS += -DGAME_DLL
# Spend code space on the hot vertex loops. Keep strict floating point and
# the server simulation's original optimization level.
$(filter $(BUILD)/engine/renderer/%,$(engine)): CFLAGS += -O3
$(filter $(BUILD)/engine/renderer/%,$(engine)): CXXFLAGS += -O3
define compile
$(BUILD)/$(1)/%.c.o: ../src/%.c Makefile compat.h
	@mkdir -p $$(@D)
	$$(CC) $$(CPPFLAGS) $$(CFLAGS) -c $$< -o $$@
$(BUILD)/$(1)/%.cpp.o: ../src/%.cpp Makefile compat.h
	@mkdir -p $$(@D)
	$$(CXX) $$(CPPFLAGS) $$(CXXFLAGS) -c $$< -o $$@
endef
$(foreach module,cg fg engine,$(eval $(call compile,$(module))))

# Resolve COMDATs inside each DLL, never across modules with different allocators.
$(BUILD)/cgame.o: $(cg) ../vs2026/cgamex86.vcxproj
	$(LD) -r --force-group-allocation -o $@.tmp $(cg)
	$(OBJCOPY) -G GetCGameAPI $@.tmp $@
$(BUILD)/fgame.o: $(fg) ../vs2026/fgamex86.vcxproj
	$(LD) -r --force-group-allocation -o $@.tmp $(fg)
	$(OBJCOPY) -G GetGameAPI $@.tmp $@
$(BUILD)/engine.o: $(engine) ../vs2026/alice.vcxproj
	$(LD) -r -o $@ $(engine)

$(BUILD)/%.o: %.c Makefile compat.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

platform := $(BUILD)/modules.o $(BUILD)/system.o
$(BUILD)/combined.o: $(BUILD)/engine.o $(platform) $(BUILD)/fgame.o $(BUILD)/cgame.o
	$(LD) -r -o $@ $^
	$(NM) -u -C $@ > $(BUILD)/imports.txt

$(BUILD)/probe.elf: $(BUILD)/probe.o $(platform) $(BUILD)/fgame.o $(BUILD)/cgame.o \
  $(BUILD)/engine/fgame/q_math.c.o $(BUILD)/engine/qcommon/common.c.o \
  $(BUILD)/engine/qcommon/snd_mix.c.o
	$(CXX) $(ARCH) -Wl,-q,--gc-sections,-Map=$(BUILD)/probe.map -o $@ $^ \
	  -lSceIofilemgr_stub -lSceLibKernel_stub -lm

$(BUILD)/probe.vpk: $(BUILD)/probe.elf
	vita-elf-create $< $(BUILD)/probe.velf
	vita-make-fself -s -c $(BUILD)/probe.velf $(BUILD)/eboot.bin
	vita-mksfoex -s TITLE_ID=AVPROBE01 'ARM Module Probe' $(BUILD)/param.sfo
	vita-pack-vpk -s $(BUILD)/param.sfo -b $(BUILD)/eboot.bin -a ../COPYING.txt=COPYING.txt $@

.PHONY: check
check: $(BUILD)/combined.o $(BUILD)/probe.vpk
	test "$(words $(engine)) $(words $(cg)) $(words $(fg))" = "123 29 82"
	test "$$($(NM) -g --defined-only $(BUILD)/cgame.o | awk '{print $$3}')" = GetCGameAPI
	test "$$($(NM) -g --defined-only $(BUILD)/fgame.o | awk '{print $$3}')" = GetGameAPI
	$(PREFIX)size $(BUILD)/combined.o $(BUILD)/probe.elf

-include $(cg:.o=.d) $(fg:.o=.d) $(engine:.o=.d) $(BUILD)/probe.d $(platform:.o=.d)

include game.mk
include gxm.mk

# Linux compiler, with the VitaSDK's GL tokens and no GL or Vita libraries.
.PHONY: host-renderer-check
host-renderer-check:
	@mkdir -p $(BUILD)/host
	$(HOST_CC) -std=gnu99 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
	  $(filter-out -DNDEBUG,$(CPPFLAGS)) -idirafter $(VITASDK)/arm-vita-eabi/include \
	  renderer_test.c -lm -o $(BUILD)/host/renderer_test
	$(BUILD)/host/renderer_test

# These are native Linux checks, independent of the Vita link and game data.
HOST_CC ?= cc
HOST_CXX ?= c++
HOST_FLAGS = -O3 -ffp-contract=off -Wall -Wextra -Werror
.PHONY: host-check
host-check:
	@mkdir -p $(BUILD)/host
	$(HOST_CC) $(HOST_FLAGS) -std=gnu11 updater_test.c $(update_core) -lz -o $(BUILD)/host/updater_test
	python3 updater_test.py $(BUILD)/host/updater_test
	@set -e; for src in angle_test audio_test thumbnail_test log_test loc_test levelselect_test pcm_window_test scissor2d_test vita_controls_test gxm/bounds_test gxm/face_cache_test gxm/gamma_test gxm/mip_test gxm/p1_cgame_front_test gxm/pages_test gxm/pacing_test gxm/portal_test gxm/stream_test gxm/submit_test; do \
	  out=$(BUILD)/host/$$(basename $$src); \
	  $(HOST_CC) $(HOST_FLAGS) -std=c11 -pthread $$src.c -lm -o $$out; \
	  $$out; \
	done
	@set -e; for src in fs_negcache_test late_files_test snd_vita_window_test snd_vita_preload_test; do \
	  out=$(BUILD)/host/$$src; \
	  $(HOST_CC) $(HOST_FLAGS) -std=c11 -I../src/qcommon $$src.c -lm -o $$out; \
	  $$out; \
	done
	$(HOST_CXX) $(HOST_FLAGS) -std=c++11 save_slots_test.cpp -o $(BUILD)/host/save_slots_test
	$(BUILD)/host/save_slots_test
	python3 -B save_menu_test.py
	$(HOST_CXX) $(HOST_FLAGS) -std=c++11 archive_test.cpp -o $(BUILD)/host/archive_test
	$(BUILD)/host/archive_test
	$(HOST_CXX) $(HOST_FLAGS) -std=c++11 event_owners_test.cpp -o $(BUILD)/host/event_owners_test
	$(BUILD)/host/event_owners_test
	$(HOST_CXX) $(HOST_FLAGS) -std=c++11 queue_hints_test.cpp -o $(BUILD)/host/queue_hints_test
	$(BUILD)/host/queue_hints_test
	$(HOST_CXX) $(HOST_FLAGS) -std=c++11 -I../src/qcommon joint_test.cpp -o $(BUILD)/host/joint_test
	$(BUILD)/host/joint_test
	$(HOST_CC) $(HOST_FLAGS) -std=gnu99 -I../src -I../src/qcommon -ffunction-sections \
	  -fdata-sections -Wl,--gc-sections light_trace_test.c -lm -o $(BUILD)/host/light_trace_test
	$(BUILD)/host/light_trace_test
	$(HOST_CC) $(HOST_FLAGS) -std=gnu99 -I../src -I../src/qcommon -ffunction-sections \
	  -fdata-sections -Wl,--gc-sections point_mask_test.c -lm -o $(BUILD)/host/point_mask_test
	$(BUILD)/host/point_mask_test
	$(HOST_CC) $(HOST_FLAGS) -std=gnu99 -I../src -I../src/qcommon -ffunction-sections \
	  -fdata-sections -Wl,--gc-sections patch_trace_test.c -lm -o $(BUILD)/host/patch_trace_test
	$(BUILD)/host/patch_trace_test
	$(HOST_CC) $(HOST_FLAGS) -std=gnu99 -I../src -I../src/qcommon lip_test.c -o $(BUILD)/host/lip_test
	$(BUILD)/host/lip_test
	$(HOST_CC) -std=gnu99 -O2 -DALICE_VITA -include compat.h -I. -I../src -I../src/qcommon -c ../src/qcommon/unzip.c -o $(BUILD)/host/unzip.o
	$(HOST_CC) $(HOST_FLAGS) -std=gnu99 -DALICE_VITA -include compat.h -I. -I../src -I../src/qcommon loc_archive_test.c $(BUILD)/host/unzip.o -o $(BUILD)/host/loc_archive_test
	python3 ui/pack_vita_ui.py -o $(BUILD)/host/pak9_vita_ui.pk3 >/dev/null
	$(BUILD)/host/loc_archive_test $(BUILD)/host/pak9_vita_ui.pk3
