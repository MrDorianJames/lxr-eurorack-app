/*
 * delaySwitch.c
 *
 * Switching the delay type without a gap. See delaySwitch.h.
 */

#include <string.h>
#include <math.h>
#include "stm32f7xx.h"
#include "Soundengine/DSPAudio/FX/delaySwitch.h"

#define DECLICK		0.98f	/* a cut tail's last output dies away in about 2 ms */

static int16_t silenceIn[DELAYSWITCH_MAX_BLOCK * 2];	/* the tail's input */
static int16_t tailOut[DELAYSWITCH_MAX_BLOCK * 2];

void DelaySwitch_init(DelaySwitch* s)
{
	memset(s, 0, sizeof *s);
}

void DelaySwitch_reset(DelaySwitch* s)
{
	s->tailOn = 0;
	s->declick[0] = s->declick[1] = 0.f;
	s->last[0] = s->last[1] = 0;
}

void DelaySwitch_setType(DelaySwitch* s, Delay* d, uint8_t type, uint8_t running)
{
	if(type == d->delayType) return;
	uint32_t primask;

	if(!running)
	{
		primask = __get_PRIMASK();
		__disable_irq();
		s->tailOn = 0;
		d->delayType = type;
		Delay_restart(d, type == DELAY_SYNCED ? delaySyncMemory : FX_BUFFER);
		__set_PRIMASK(primask);
		return;
	}

	/* the older tail goes, with a declick: its memory is the one the new
	 * type needs. And Tdl needs delaySyncMemory: a type running there moves
	 * to FX_BUFFER first, which the tail just left. */
	primask = __get_PRIMASK();
	__disable_irq();
	if(s->tailOn)
	{
		s->tailOn = 0;
		s->declick[0] += (float)s->last[0];
		s->declick[1] += (float)s->last[1];
	}
	if(type == DELAY_SYNCED && d->mem == delaySyncMemory)
	{
		memcpy(FX_BUFFER, delaySyncMemory, (FX_BUFFER_SIZE + 1) * sizeof(__fp16));
		Delay_useMemory(d, FX_BUFFER);
	}
	__set_PRIMASK(primask);

	/* the new type's memory to silence, with the audio running: it only
	 * uses the other one now */
	__fp16* mem = (d->mem == FX_BUFFER) ? delaySyncMemory : FX_BUFFER;
	memset(mem, 0, (type == DELAY_SYNCED ? DELAY_SYNC_MEMORY_SIZE + 1 : FX_BUFFER_SIZE + 1) * sizeof(__fp16));

	/* the old type rings out as the tail, the new one starts */
	primask = __get_PRIMASK();
	__disable_irq();
	s->tail = *d;
	s->tailGain = 1.f;
	s->last[0] = s->last[1] = 0;
	s->tailOn = 1;
	d->delayType = type;
	Delay_restart(d, mem);
	__set_PRIMASK(primask);
}

void DelaySwitch_process(DelaySwitch* s, int16_t* out, uint16_t size, uint8_t channels, float dryWet)
{
	if(!s->tailOn && s->declick[0] == 0.f && s->declick[1] == 0.f) return;
	if(size > DELAYSWITCH_MAX_BLOCK) size = DELAYSWITCH_MAX_BLOCK;
	memset(tailOut, 0, (size_t)size * 2 * sizeof(int16_t));

	if(s->tailOn)
	{
		Delay* t = &s->tail;
		/* no input, so the "dry/wet" only scales the echoes */
		const float g = dryWet * s->tailGain;
		if(Delay_isPingPong(t)) Delay_processPingPong(t, silenceIn, tailOut, tailOut + 1, size, channels, g);
		else Delay_process(t, silenceIn, tailOut, tailOut + 1, size, channels, g);
		s->last[0] = tailOut[(size - 1) * 2];
		s->last[1] = tailOut[(size - 1) * 2 + 1];
		s->tailGain -= (float)size / (DELAYSWITCH_FADE * REAL_FS);
		if(s->tailGain <= 0.f) s->tailOn = 0;	/* faded right out: nothing to declick */
	}

	/* stereo: both sides of each pair; mono: every second sample only (out
	 * may point at a right side, so its odd samples aren't this output's) */
	for(uint16_t i = 0; i < size; i++)
	{
		const int32_t l = tailOut[i * 2] + (int32_t)s->declick[0];
		out[i * 2] = (int16_t)__SSAT(out[i * 2] + l, 16);
		s->declick[0] *= DECLICK;
		if(channels == 2)
		{
			const int32_t r = tailOut[i * 2 + 1] + (int32_t)s->declick[1];
			out[i * 2 + 1] = (int16_t)__SSAT(out[i * 2 + 1] + r, 16);
			s->declick[1] *= DECLICK;
		}
	}
	if(channels != 2) s->declick[1] = 0.f;
	if(fabsf(s->declick[0]) < 0.5f) s->declick[0] = 0.f;
	if(fabsf(s->declick[1]) < 0.5f) s->declick[1] = 0.f;
}
