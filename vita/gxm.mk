native := $(BUILD)/native
ALICE_VITA_APP_VER := 02.04
update_core := updater/version.c updater/github_json.c updater/url_allowlist.c updater/sha256.c \
  updater/archive.c updater/vpk_install.c
update_objects := $(addprefix $(native)/,$(update_core:.c=.o) updater/network.o updater/dialog.o)
update_prefix := $(BUILD)/update-deps/arm-vita-eabi
update_libs := $(addprefix $(update_prefix)/lib/,libmbedtls.a libmbedx509.a libmbedcrypto.a) \
  -lzstd -lpthread -lSceCommonDialog_stub -lSceNet_stub -lSceNetCtl_stub -lSceRtc_stub

$(BUILD)/update-deps/ready: updater/deps.sh
	bash $< $(@D)

$(native)/updater/network.o: $(BUILD)/update-deps/ready
$(native)/updater/%.o: updater/%.c gxm.mk
	@mkdir -p $(@D)
	$(CC) $(ARCH) -std=gnu11 -O2 -Wall -Wextra -ffunction-sections -fdata-sections -MMD -MP \
	  -I$(update_prefix)/include -DALICE_VITA_APP_VER='"$(ALICE_VITA_APP_VER)"' -c $< -o $@

# Keep SDK zlib private to curl and the VPK reader. The game has its own
# 1.1.3 inflater and allocator inside qcommon/unzip.c.
$(native)/update.o: $(update_objects) gxm.mk
	$(LD) -r -o $@.tmp $(update_objects) $(update_prefix)/lib/libcurl.a $(VITASDK)/arm-vita-eabi/lib/libz.a
	$(OBJCOPY) -G Vita_UpdateStart -G Vita_UpdatePoll $@.tmp $@
-include $(update_objects:.o=.d)

shaders := paint_v world_v paint_f clip_f world_f cut_f fog_paint_f fog_clip_f fog_world_f fog_cut_f \
  paint_gamma_f clip_gamma_f world_gamma_f cut_gamma_f fog_paint_gamma_f fog_clip_gamma_f fog_world_gamma_f fog_cut_gamma_f
native_objs := $(native)/main.o $(addprefix $(BUILD)/,runtime.o fatal.o audio.o save.o combined.o) $(music_objects) \
  $(native)/adapter.o $(native)/device.o $(addprefix $(native)/,$(addsuffix .o,$(shaders)))
native_libs := -lSceAudio_stub -lSceCtrl_stub -lSceTouch_stub -lSceDisplay_stub -lSceGxm_stub -lSceKernelDmacMgr_stub \
  -lSceSysmem_stub -lSceSysmodule_stub -lSceIofilemgr_stub -lSceLibKernel_stub -lScePower_stub -lSceAppMgr_stub -lSceAppUtil_stub -lm

.PHONY: gxm
gxm: $(BUILD)/AmericanMcGeesAlice.vpk $(BUILD)/gxm.vpk
	@$(NM) $(native)/game.elf > $(native)/symbols.txt
	@grep -Eq ' sceGxmDraw$$' $(native)/symbols.txt
	@! grep -Eq ' [TtWwU] (vgl[A-Z]|gl[A-Z]|shark_)' $(native)/symbols.txt
	@! grep -Eq 'lib(vitaGL|vitashark|SceShaccCg)' $(native)/game.map

$(native)/adapter.o: gxm/adapter.c gxm.mk
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -O2 -c $< -o $@

# GXM structs (especially SceGxmBlendInfo) require the SDK's enum ABI.
$(BUILD)/hardware/device.o: device_flags := -DALICE_DEVICE_TEST
$(native)/device.o $(BUILD)/hardware/device.o: gxm/device.c gxm.mk
	@mkdir -p $(@D)
	$(CC) $(ARCH) $(device_flags) -MMD -MP -std=gnu11 -Wall -Wextra -O2 -c $< -o $@

$(native)/%.o: gxm/%.gxp gxm.mk
	@mkdir -p $(@D)
	cd gxm && $(OBJCOPY) -I binary -O elf32-littlearm -B arm \
	  --set-section-alignment .data=4 --rename-section .data=.rodata,alloc,load,readonly,data,contents \
	  --redefine-sym _binary_$*_gxp_start=$*_gxp_start $*.gxp $(abspath $@)

$(native)/game.elf: $(native_objs) $(native)/update.o gxm.mk module-gap.ld
	$(CXX) $(ARCH) $(fatal_wrap) -Wl,-q,--gc-sections,-Map=$(native)/game.map,-T,module-gap.ld -o $@ \
	  $(native_objs) $(native)/update.o -Wl,--start-group $(native_libs) $(update_libs) -Wl,--end-group
	$(PREFIX)size $@

vita_ita_tlks := $(addprefix loc/pak5_italiano/dialog/,$(shell tr -d '\r' < loc/pak5_italiano/manifest.txt))
vita_ui_srcs := ui/pack_vita_ui.py ui/scripts/vita_ui.shader loc/pak5_italiano/manifest.txt \
  $(wildcard ui/INT/*.urc ui/ui/vita/*.tga) $(vita_ita_tlks)
$(native)/pak9_vita_ui.pk3: $(vita_ui_srcs) gxm.mk
	@mkdir -p $(@D)
	python3 ui/pack_vita_ui.py -o $@

vita_livearea := sce_sys/icon0.png sce_sys/livearea/contents/bg.png \
  sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/template.xml

$(BUILD)/AmericanMcGeesAlice.vpk: $(native)/game.elf $(native)/pak9_vita_ui.pk3 $(vita_livearea) ../COPYING.txt
	vita-elf-create -s $< $(native)/game.velf
	vita-make-fself -c $(native)/game.velf $(native)/eboot.bin
	vita-mksfoex -s TITLE_ID=ALICE1001 -s APP_VER=$(ALICE_VITA_APP_VER) -d ATTRIBUTE2=12 "American McGee's Alice" $(native)/param.sfo
	vita-pack-vpk -s $(native)/param.sfo -b $(native)/eboot.bin \
	  -a ../COPYING.txt=COPYING.txt \
	  -a $(native)/pak9_vita_ui.pk3=base/pak9_vita_ui.pk3 \
	  -a sce_sys/icon0.png=sce_sys/icon0.png \
	  -a sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png \
	  -a sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png \
	  -a sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml $@

$(BUILD)/gxm.vpk: $(BUILD)/AmericanMcGeesAlice.vpk
	cp -f $< $@

-include $(native)/main.d $(native)/adapter.d $(native)/device.d $(BUILD)/save.d

# Private physical benchmark; never package the autostart entry in either VPK.
.PHONY: gxm-device
gxm-device: $(BUILD)/hardware/eboot.bin

$(BUILD)/hardware/main.o: main_flags := -DALICE_DEVICE_TEST
$(native)/main.o $(BUILD)/hardware/main.o: main.c gxm.mk
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DALICE_NATIVE_GXM $(main_flags) -c $< -o $@

$(BUILD)/hardware/runtime.o: runtime.c gxm.mk
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DALICE_DEVICE_TEST -c $< -o $@

# Wrap calls before the relocatable link resolves them inside the static
# client module. The ordinary cgame.o still exports only GetCGameAPI.
cg_trace := CG_ProcessSnapshots CG_PredictPlayerState CG_AddPacketEntities \
  CG_AddTempModels CG_AddMarks CG_AddBeams CG_Trace CG_PointContents \
  CG_ModelAnim CG_ModelAnimHinted CG_Emitter CG_Splash CG_UpdateEntity CG_Rope
$(BUILD)/hardware/cgame.o: $(cg) gxm.mk ../vs2026/cgamex86.vcxproj
	@mkdir -p $(@D)
	$(LD) -r --force-group-allocation $(addprefix --wrap=,$(cg_trace)) -o $@.tmp $(cg)
	$(OBJCOPY) -G GetCGameAPI $(addprefix -G ,$(cg_trace)) $@.tmp $@

timed := $(cg_trace) gxm_stream Com_Frame SV_Frame CL_Frame SCR_UpdateScreen RB_ExecuteRenderCommands S_Update Sys_Print FS_ReadFile \
  FS_ReadFileEx FS_FreeDiskSpaceKB Vita_SaveBegin FS_CopyGameFile Vita_SaveThumbnail Vita_SaveEnd \
  RE_RegisterModel R_FindShader S_RegisterSound FS_FOpenFileRead \
  R_RenderView R_AddWorldSurfaces RE_RenderScene R_AddBrushModelSurfaces R_AddTikiSurfaces \
  RB_SkelMesh RB_TikiMesh RB_EndSurface RB_StageIteratorSky gxm_draw \
  RB_BeginSurface R_Sphere_SetupEntity R_TransformDlights R_RotateForEntity \
  R_DrawLensFlares RB_RenderFlares RB_ShadowFinish GLimp_EndFrame \
  GLimp_FrontEndSleep GLimp_WakeRenderer \
  RE_AddRefEntityToScene RE_AddRefSpriteToScene R_MarkFragments
# Keep the engine translation units separate until the final link so ld can
# intercept calls across units. The public VPK never links timing.o.
$(BUILD)/hardware/game.elf: $(BUILD)/hardware/main.o $(BUILD)/hardware/device.o $(BUILD)/hardware/runtime.o \
  $(BUILD)/timing.o $(BUILD)/trial.o $(engine) $(platform) $(BUILD)/fgame.o $(BUILD)/hardware/cgame.o \
  $(filter-out $(BUILD)/combined.o $(native)/main.o $(native)/device.o $(BUILD)/runtime.o,$(native_objs)) gxm.mk module-gap.ld
	$(CXX) $(ARCH) $(fatal_wrap) -Wl,-q,--gc-sections,-Map=$(@D)/game.map,-T,module-gap.ld -o $@ \
	  $(foreach func,$(timed),-Wl,--wrap=$(func)) \
	  $(filter %.o,$^) -Wl,--start-group $(native_libs) -Wl,--end-group
	! grep -Eq 'lib(vitaGL|vitashark|SceShaccCg)' $(@D)/game.map

$(BUILD)/hardware/eboot.bin: $(BUILD)/hardware/game.elf
	vita-elf-create $< $(@D)/game.velf
	vita-make-fself -s -c $(@D)/game.velf $@

-include $(BUILD)/hardware/main.d $(BUILD)/hardware/device.d $(BUILD)/hardware/runtime.d $(BUILD)/timing.d $(BUILD)/trial.d
