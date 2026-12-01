/*
 * delayHalfRate.c
 *
 * Tdl's own memory, and Tdl at half the sample rate.
 *
 * Tdl keeps its echoes in a memory of its own in the main RAM (64k half
 * floats, 128 KB), not the FX buffer the other delay types share (32k, in
 * the fast DTCM, which has no room for more): 1.48 s at the full rate.
 *
 * For a note division longer than that, it runs at half the sample rate,
 * where the same memory holds 2.97 s. Delay_process calls this while
 * d->halfRate is set (FxBus_syncDelayTime).
 *
 * It is the stock delay's normal mode (Delay_process) run on every second
 * sample, with halfRate.h's filter before it (so nothing above the half
 * rate's top folds back down) and after it (to smooth its output back to the
 * full rate). The echoes go up to about 9.5 kHz.
 */

#include <string.h>
#include "Soundengine/DSPAudio/FX/Delay.h"
#include "Soundengine/DSPAudio/FX/halfRate.h"

/* in the main RAM: no section attribute (FX_BUFFER's INDTCMZ puts it in DTCM) */
__fp16 delaySyncMemory[DELAY_SYNC_MEMORY_SIZE + 1];

void Delay_useMemory(Delay* d, __fp16* mem)
{
	if(d->delayType == DELAY_SYNCED)
	{
		d->mem = delaySyncMemory;		/* only ever here: it needs all 64k */
		d->mask = DELAY_SYNC_MEMORY_SIZE;
	}
	else
	{
		d->mem = (mem == delaySyncMemory) ? delaySyncMemory : FX_BUFFER;
		d->mask = FX_BUFFER_SIZE;		/* 32k samples, in either memory */
	}
	d->lofi.buffer = (lofidelay_sample_t*)d->mem;
	d->kps.buffer = (kps_sample_t*)d->mem;
	/* the pointers inside the part the type uses (ping-pong: two halves of
	 * the first 32k) */
	const uint32_t m = Delay_isPingPong(d) ? (FX_BUFFER_SIZE >> 1) : d->mask;
	d->write &= m;
	d->oldRead &= m;
	d->newRead &= m;
}

void Delay_selectMemory(Delay* d)
{
	Delay_useMemory(d, d->delayType == DELAY_SYNCED ? delaySyncMemory : FX_BUFFER);
}

void Delay_restart(Delay* d, __fp16* mem)
{
	d->oldRead = d->newRead = 0;
	d->fracReadNew = d->fracReadOld = 0.f;
	d->write = FX_BUFFER_SIZE / 20 - 10;	/* as Delay_init */
	d->interpValue = d->interpStep = 0.f;
	d->timePending = 0;
	d->tone.b = d->tone2.b = 0.0;
	d->halfRate = 0;
	d->halfPhase = 0;
	HalfRate_reset(&d->halfIn);
	HalfRate_reset(&d->halfOut);
	Delay_useMemory(d, mem);
	if(d->delayType == DELAY_LOFI) LofiDelay_reset(&d->lofi);
	if(d->delayType == DELAY_KPS) KpsDelay_reset(&d->kps);
}

void Delay_clearSyncMemory(void)
{
	memset(delaySyncMemory, 0, sizeof delaySyncMemory);
}

/* one step of the stock delay at the half rate: the echo, as an int16 */
static int16_t Delay_halfStep(Delay* d)
{
	int16_t out;
	if(d->interpValue <= 0.f) //no time change in progress -> no crossfade
	{
		Delay_calcBuffer(d, 0);
		out = d->tmpBuffer[0];
		if(d->timePending)
		{
			d->timePending = 0;
			Delay_setDelayTime(d, d->pendingDelayTime);
		}
	}
	else
	{
		Delay_calcBuffer(d, 0);
		Delay_calcBuffer(d, 1);
		out = (int16_t)(d->tmpBuffer[0] * d->interpValue + d->tmpBuffer[1] * (1.0f - d->interpValue));
		d->interpValue -= d->interpStep;
		if(d->interpValue <= 0.0f)
		{
			d->oldRead = d->newRead;
			d->fracReadOld = d->fracReadNew;
		}
	}

	/* the stock tone filter, with its coefficient converted so it sounds the
	 * same at the half rate as at the full rate (two full-rate steps in one) */
	const float keep = 1.f - (float)d->tone.r;
	const float r = 1.f - keep * keep;
	d->tone.b += r * ((float)out - d->tone.b);
	return (int16_t)d->tone.b;
}

void Delay_processHalfRate(Delay* d, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet)
{
	(void)outR;
	int32_t* stereoOut = (int32_t*)outL;
	int16_t* monoOut = outL;
	for(uint16_t i = 0; i < size; i++)
	{
		const int16_t inL = fxBuffer[i*2];
		const int16_t inR = fxBuffer[i*2 + 1];

		/* both sides added, like the delay, then filtered at the full rate */
		const float in = HalfRate_process(&d->halfIn, (float)(int16_t)__QADD16(inL, inR) * (1.f / 32767.f));

		float up = 0.f;		/* zero between the half-rate samples */
		if(d->halfPhase)
		{
			const int16_t out = Delay_halfStep(d);
			float val = in + (float)out * d->feedback * (1.f / 32767.f);
			if(val > 1.f) val = 1.f;
			else if(val < -1.f) val = -1.f;
			d->write &= d->mask;
			d->mem[d->write++] = (__fp16)val;
			d->write &= d->mask;
			up = 2.f * (float)out;	/* twice: every other sample is zero */
		}
		d->halfPhase ^= 1;

		const int16_t wet = (int16_t)__SSAT((int32_t)HalfRate_process(&d->halfOut, up), 16);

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
