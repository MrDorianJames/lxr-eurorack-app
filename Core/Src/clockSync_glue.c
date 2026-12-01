/*
 * clockSync_glue.c
 *
 * Connects the clock (clockSync.c) to the firmware: polls the selected
 * CV or accent input every millisecond, updates tempo-synced LFOs and
 * the Tdl delay when the tempo changes, and blinks EDIT on the beat.
 */

#include "clockSync.h"
#include "IO/adcPots.h"
#include "Soundengine/TriggerProcessor.h"
#include "Soundengine/DSPAudio/DrumVoice.h"
#include "Soundengine/DSPAudio/Snare.h"
#include "Soundengine/DSPAudio/CymbalVoice.h"
#include "Soundengine/DSPAudio/HiHat.h"
#include "Soundengine/DSPAudio/lfo.h"
#include "Soundengine/FxBus.h"
#include "globalMix.h"
#include "ledHandler.h"
#include "main.h"

#define ADC_FIRST_CV	8		/* CV 1 is adc_buf[8] (main.c, adc1_scan) */

/* ---------------------------------------------------------------------- */
/* SysTick, every millisecond */
void clockSync_poll1ms(void)
{
	const uint32_t now = HAL_GetTick();

	const int8_t cv = clockSync_polledCv();
	if(cv >= 0)
	{
		/* the CV front end is inverted: a higher voltage reads lower */
		const uint16_t raw = (uint16_t)(adc_buf[ADC_FIRST_CV + cv] >> 4);
		clockSync_cvSample((uint16_t)(4095 - raw), now);
		return;
	}

	const int8_t acc = clockSync_polledAccent();
	if(acc >= 0) clockSync_accentSample(Trigger_accentPinActive((uint8_t)acc), now);
}
/* ---------------------------------------------------------------------- */
/* a synced LFO's rate depends on the tempo: work it out again */
static void clockSync_updateLfo(Lfo *lfo)
{
	if(lfo->sync) lfo_setSync(lfo, lfo->sync);
}
/* ---------------------------------------------------------------------- */
/* EDIT blinks on each quarter note: a short flash, or a short gap while
 * it's lit. Timed here rather than with led_pulseLed(), whose slots the
 * audio interrupt also uses for the voice LEDs. */
#define BEAT_FLASH_MS	50
static uint8_t  clockSync_ledFlashing;
static uint32_t clockSync_ledFlashEnd;

static void clockSync_beatLed(void)
{
	const uint32_t now = HAL_GetTick();
	if(clockSync_ledFlashing && (int32_t)(now - clockSync_ledFlashEnd) >= 0)
	{
		const uint32_t primask = __get_PRIMASK();
		__disable_irq();	/* the LED bits are shared with the audio interrupt's flashes */
		led_reset(LED_EDIT);	/* back to what the mode says */
		__set_PRIMASK(primask);
		clockSync_ledFlashing = 0;
	}
	if(clockSync_takeBeat() && globalMix.clockLed && !clockSync_ledFlashing)
	{
		const uint32_t primask = __get_PRIMASK();
		__disable_irq();
		led_toggleTemp(LED_EDIT);
		__set_PRIMASK(primask);
		clockSync_ledFlashing = 1;
		clockSync_ledFlashEnd = now + BEAT_FLASH_MS;
	}
}
/* ---------------------------------------------------------------------- */
/* main loop */
void clockSync_mainTick(void)
{
	clockSync_beatLed();

	if(!clockSync_takeTempoChanged()) return;
	for(uint8_t i = 0; i < NUM_DRUM_VOICES; i++) clockSync_updateLfo(&voiceArray[i].lfo);
	clockSync_updateLfo(&snareVoice.lfo);
	clockSync_updateLfo(&cymbalVoice.lfo);
	clockSync_updateLfo(&hatVoice.lfo);
	FxBus_tempoChanged();	/* a Tdl delay follows the tempo too */
}
