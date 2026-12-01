# Host-side (PC) tests for firmware logic that doesn't need the hardware.
# Run: make -C tests/host
CORE   := ../../Core
FATFS  := ../../Middlewares/Third_Party/FatFs/src
GEN    := gen

# Ordinary warnings are left at the compiler default; the checks GCC 14+
# treats as hard errors are forced on, so older compilers catch them too.
STRICT := -Werror=implicit-function-declaration -Werror=implicit-int \
          -Werror=int-conversion -Werror=incompatible-pointer-types
CFLAGS := $(STRICT) -I$(GEN) -I$(CORE)/Inc -I$(FATFS) -Istub -include stdint.h

all: test_voice test_store test_load test_menu test_cfg test_mix test_undo test_random test_clock test_modmenu test_delaysync test_reverb test_moddelay test_lofidelay test_halfrate test_kpsdelay test_delayfx

test_voice: test_voice.c $(CORE)/Src/Preset/voicePreset.c $(CORE)/Src/menu/Cc2Text.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

# The module's own FatFs configuration, minus its hardware includes
$(GEN)/ffconf.h: ../../FATFS/Target/ffconf.h
	mkdir -p $(GEN)
	sed '/#include "main.h"/d; /#include "stm32f7xx_hal.h"/d; /#include "bsp_driver_sd.h"/d' $< > $@

test_store: test_store.c $(CORE)/Src/Preset/voiceStore.c $(FATFS)/ff.c stub/ramdisk.c $(GEN)/ffconf.h
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@
	./$@

test_load: test_load.c $(CORE)/Src/Preset/voiceLoad.c $(CORE)/Src/Preset/voicePreset.c $(CORE)/Src/menu/Cc2Text.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

test_menu: test_menu.c $(CORE)/Src/menu/lsMenu.c $(CORE)/Src/menu/knobGuard.c $(CORE)/Src/Preset/undo.c $(CORE)/Src/Preset/voiceRandom.c $(CORE)/Src/Preset/voiceLoad.c $(CORE)/Src/Preset/voiceStore.c $(CORE)/Src/Preset/voicePreset.c $(CORE)/Src/menu/Cc2Text.c $(FATFS)/ff.c stub/ramdisk.c $(GEN)/ffconf.h
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@
	./$@

test_cfg: test_cfg.c $(CORE)/Src/menu/cfgMenu.c $(CORE)/Src/menu/knobGuard.c $(CORE)/Src/globalMix.c $(CORE)/Src/clockSync.c
	$(CC) $(CFLAGS) $^ -o $@ -lm
	./$@

test_mix: test_mix.c $(CORE)/Src/menu/mixMenu.c $(CORE)/Src/globalMix.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

test_undo: test_undo.c $(CORE)/Src/Preset/undo.c $(CORE)/Src/Preset/voicePreset.c $(CORE)/Src/menu/Cc2Text.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

test_random: test_random.c $(CORE)/Src/Preset/voiceRandom.c $(CORE)/Src/Preset/voicePreset.c $(CORE)/Src/menu/Cc2Text.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

test_clock: test_clock.c $(CORE)/Src/clockSync.c $(CORE)/Src/globalMix.c
	$(CC) $(CFLAGS) $^ -o $@ -lm
	./$@

test_modmenu: test_modmenu.c $(CORE)/Src/menu/modMenu.c
	$(CC) $(CFLAGS) $^ -o $@
	./$@

test_delaysync: test_delaysync.c $(CORE)/Src/Soundengine/DSPAudio/FX/delaySync.c
	$(CC) $(CFLAGS) $^ -o $@ -lm
	./$@

test_reverb: test_reverb.c $(CORE)/Src/Soundengine/DSPAudio/FX/cloudsReverb.c
	$(CC) $(CFLAGS) -O2 $^ -o $@ -lm
	./$@

test_moddelay: test_moddelay.c $(CORE)/Src/Soundengine/DSPAudio/FX/modDelay.c
	$(CC) $(CFLAGS) -O2 $^ -o $@ -lm
	./$@

test_lofidelay: test_lofidelay.c $(CORE)/Src/Soundengine/DSPAudio/FX/lofiDelay.c
	$(CC) $(CFLAGS) -O2 $^ -o $@ -lm
	./$@

test_halfrate: test_halfrate.c $(CORE)/Src/Soundengine/DSPAudio/FX/halfRate.c
	$(CC) $(CFLAGS) -O2 $^ -o $@ -lm
	./$@

test_kpsdelay: test_kpsdelay.c $(CORE)/Src/Soundengine/DSPAudio/FX/kpsDelay.c
	$(CC) $(CFLAGS) -O2 $^ -o $@ -lm
	./$@

# the delay as the FX bus runs it: __fp16 as float, stub/stm32f7xx.h for the
# DSP instructions
FXD := $(CORE)/Src/Soundengine/DSPAudio
test_delayfx: test_delayfx.c $(FXD)/FX/Delay.c $(FXD)/FX/delayHalfRate.c $(FXD)/FX/delaySwitch.c $(FXD)/FX/halfRate.c \
		$(FXD)/FX/lofiDelay.c $(FXD)/FX/lofiDelay_glue.c $(FXD)/FX/kpsDelay.c $(FXD)/FX/kpsDelay_glue.c \
		$(FXD)/FX/FxRamBuffer.c $(FXD)/1PoleLp.c
	$(CC) $(CFLAGS) -O2 -D__fp16=float $^ -o $@ -lm
	./$@

clean:
	rm -rf test_voice test_store test_load test_menu test_cfg test_mix test_undo test_random test_clock test_modmenu test_delaysync test_reverb test_moddelay test_lofidelay test_halfrate test_kpsdelay test_delayfx $(GEN)
.PHONY: all clean
