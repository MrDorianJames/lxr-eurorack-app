/*
 * lofiDelay_glue.c
 *
 * Connects Lfi (lofiDelay.c) to the FX bus: the same input, dry/wet and
 * output handling as the delay (Delay_process), which calls it.
 */

#include "Soundengine/FxBus.h"
#include "Soundengine/DSPAudio/FX/lofiDelay.h"

_Static_assert(LOFIDELAY_LINE == FX_BUFFER_SIZE + 1, "Lfi uses the whole FX buffer");

/* where the writing was, every 64 samples (8 KB, in the normal RAM) */
uint32_t lofiDelay_history[LOFIDELAY_HISTORY];

void LofiDelay_process(LofiDelay* l, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet)
{
	(void)outR;
	int32_t* stereoOut = (int32_t*)outL;
	int16_t* monoOut = outL;
	for(uint16_t i = 0; i < size; i++)
	{
		const int16_t inL = fxBuffer[i*2];
		const int16_t inR = fxBuffer[i*2 + 1];

		/* both sides added, like the delay */
		const float in = (float)(int16_t)__QADD16(inL, inR) * (1.f / 32767.f);
		const int16_t wet = (int16_t)__SSAT((int32_t)(LofiDelay_tick(l, in) * 32767.f), 16);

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
