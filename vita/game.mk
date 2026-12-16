music_objects := $(addprefix $(BUILD)/music/,player.o decode.o)
game_objects := $(addprefix $(BUILD)/,main.o runtime.o audio.o video.o save.o) $(music_objects)
game_libs := -lvitaGL -lvitashark -lSceShaccCgExt -lSceShaccCg_stub -ltaihen_stub -lmathneon \
  -lSceAudio_stub -lSceCtrl_stub -lSceTouch_stub -lSceDisplay_stub -lSceGxm_stub \
  -lSceSysmem_stub -lSceSysmodule_stub -lSceIofilemgr_stub -lSceLibKernel_stub \
  -lSceAppMgr_stub -lSceAppUtil_stub -lSceCommonDialog_stub -lSceKernelDmacMgr_stub -lm

.PHONY: game
game: $(BUILD)/engine.vpk

$(BUILD)/game.elf: $(game_objects) $(BUILD)/combined.o game.mk module-gap.ld
	$(CXX) $(ARCH) -Wl,-q,--gc-sections,-T,module-gap.ld -o $@ \
	  $(game_objects) $(BUILD)/combined.o -Wl,--start-group $(game_libs) -Wl,--end-group
	$(PREFIX)size $@

$(BUILD)/engine.vpk: $(BUILD)/game.elf ../COPYING.txt
	@mkdir -p $(BUILD)/game
	vita-elf-create $< $(BUILD)/game/game.velf
	vita-make-fself -s -c $(BUILD)/game/game.velf $(BUILD)/game/eboot.bin
	vita-mksfoex -s TITLE_ID=ALDCP0001 'Alice - Engine Development' $(BUILD)/game/param.sfo
	vita-pack-vpk -s $(BUILD)/game/param.sfo -b $(BUILD)/game/eboot.bin -a ../COPYING.txt=COPYING.txt $@

-include $(game_objects:.o=.d)
