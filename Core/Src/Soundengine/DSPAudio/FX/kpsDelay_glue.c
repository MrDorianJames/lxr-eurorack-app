/*
 * kpsDelay_glue.c
 *
 * Connects Kps (kpsDelay.c) to the FX bus: the pitch CV, and the same
 * input, dry/wet and output handling as the delay (Delay_process), which
 * calls it.
 */

#include "Soundengine/FxBus.h"
#include "Soundengine/DSPAudio/FX/kpsDelay.h"

/* IO/adcPots.c: the converter's readings, kept up to date by DMA; CV 1 is
 * adc_buf[8] (main.c, adc1_scan). Declared here rather than through
 * adcPots.h, so the host tests can build this file. */
extern uint16_t adc_buf[];
#define ADC_FIRST_CV	8

_Static_assert(KPS_LINE <= FX_BUFFER_SIZE + 1, "Kps fits in the FX buffer");

void KpsDelay_process(KpsDelay* k, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet)
{
	(void)outR;

	/* the pitch CV, once a block: straight from the converter, on the same
	 * 0..1 scale as adc_getCvValue (the front end is inverted), without the
	 * stock reading's dead band; KpsDelay_setCv averages it */
	if(k->cvInput)
	{
		const uint16_t raw = (uint16_t)(adc_buf[ADC_FIRST_CV + k->cvInput - 1] >> 4);
		KpsDelay_setCv(k, 1.f - (float)raw * (1.f / 4096.f), size);
	}

	int32_t* stereoOut = (int32_t*)outL;
	int16_t* monoOut = outL;
	for(uint16_t i = 0; i < size; i++)
	{
		const int16_t inL = fxBuffer[i*2];
		const int16_t inR = fxBuffer[i*2 + 1];

		/* both sides added, like the delay */
		const float in = (float)(int16_t)__QADD16(inL, inR) * (1.f / 32767.f);
		const int16_t wet = (int16_t)__SSAT((int32_t)(KpsDelay_tick(k, in) * 32767.f), 16);

		if(channels == 2)
		{
			const int32_t x = __PKHBT(
					__SSAT(inL + __SSAT((int32_t)((wet - inL) * dryWet), 16), 16),
					__SSAT(inR + __SSAT((int32_t)((wet - inR) * dryWet), 16), 16), 16);
			*stereoOut = __QADD16(*stereoOut, x);
			stereoOut++;
		}
		else
		{
			const int16_t tmp = (int16_t)__SSAT(inL + __SSAT((int32_t)((wet - inL) * dryWet), 16), 16);
			*monoOut = (int16_t)__SSAT(*monoOut + tmp, 16);
			monoOut += 2;
		}
	}
}
