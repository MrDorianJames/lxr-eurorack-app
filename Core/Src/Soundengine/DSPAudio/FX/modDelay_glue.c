/*
 * modDelay_glue.c
 *
 * Connects the chorus and flanger (modDelay.c) to the FX bus: the same
 * input, dry/wet and output handling as the delay (Delay_process).
 */

#include "Soundengine/FxBus.h"
#include "Soundengine/DSPAudio/FX/modDelay.h"

_Static_assert(MODDELAY_BUFFER_SIZE <= FX_BUFFER_SIZE + 1, "the chorus/flanger lines fit in the FX buffer");

static inline int16_t toS16(float v)
{
	int32_t i = (int32_t)(v * 32767.f);
	return (int16_t)__SSAT(i, 16);
}

void ModDelay_process(ModDelay* m, uint8_t flanger, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet)
{
	(void)outR;
	int32_t* stereoOut = (int32_t*)outL;
	int16_t* monoOut = outL;
	for(uint16_t i = 0; i < size; i++)
	{
		const int16_t inL = fxBuffer[i*2];
		const int16_t inR = fxBuffer[i*2 + 1];
		float wetL, wetR;

		if(channels == 2)
		{
			const float l = (float)inL * (1.f / 32768.f);
			const float r = (float)inR * (1.f / 32768.f);
			if(flanger)	ModDelay_tickFlanger(m, l, r, &wetL, &wetR);
			else		ModDelay_tickChorus(m, l, r, &wetL, &wetR);

			const int16_t wl = toS16(wetL);
			const int16_t wr = toS16(wetR);
			const int32_t x = __PKHBT(
					__SSAT(inL + __SSAT((int32_t)((wl - inL) * dryWet), 16), 16),
					__SSAT(inR + __SSAT((int32_t)((wr - inR) * dryWet), 16), 16), 16);
			*stereoOut = __QADD16(*stereoOut, x);
			stereoOut++;
		}
		else
		{
			/* one output: the left input, like the delay's dry signal */
			const float l = (float)inL * (1.f / 32768.f);
			if(flanger)	ModDelay_tickFlanger(m, l, l, &wetL, &wetR);
			else		ModDelay_tickChorus(m, l, l, &wetL, &wetR);

			const int16_t w = toS16((wetL + wetR) * 0.5f);
			const int16_t tmp = (int16_t)__SSAT(inL + __SSAT((int32_t)((w - inL) * dryWet), 16), 16);
			*monoOut = (int16_t)__SSAT(*monoOut + tmp, 16);
			monoOut += 2;
		}
	}
}
