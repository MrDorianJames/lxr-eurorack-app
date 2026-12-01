/*
 * lofiDelay.c
 *
 * Lfi, the lo-fi delay type. See lofiDelay.h.
 *
 * The memory is written at a lower rate than the output: each time an echo
 * sample is due, the input is taken as it is at that moment (no filter
 * before it, so high notes fold back down). The output reads the echo sample
 * that was written `time` ago and holds it until the next one (no filter
 * after it, so it comes out in steps).
 *
 * Every LOFIDELAY_BLOCK output samples the write position is noted down, so
 * "the sample written `time` ago" can be found even after srt changed: old
 * echoes are read back at the rate they were written at.
 */

#include <math.h>
#include "Soundengine/DSPAudio/FX/lofiDelay.h"

#define MASK			(LOFIDELAY_LINE - 1)
#define HMASK			(LOFIDELAY_HISTORY - 1)
#define RATE_GLIDE		0.002f		/* per output sample: about 11 ms */
#define TIME_GLIDE		0.0005f		/* per output sample: about 45 ms, then the slew limit */
#define FIX				65536.f		/* writePos: 16.16 fixed point */

_Static_assert((LOFIDELAY_LINE & MASK) == 0 && (LOFIDELAY_HISTORY & HMASK) == 0, "powers of 2");
/* at the module's 44140 Hz */
_Static_assert((float)LOFIDELAY_HISTORY * LOFIDELAY_BLOCK > LOFIDELAY_MAX_TIME * 44140.f + 3 * LOFIDELAY_BLOCK,
		"the notes reach back further than the longest time");
_Static_assert(LOFIDELAY_MAX_TIME * LOFIDELAY_MAX_RATE * 44140.f < LOFIDELAY_LINE - 4,
		"the longest time fits in the memory at the top srt");

static float clamp01(float p)
{
	if(!(p > 0.f)) return 0.f;	/* also NaN */
	if(p > 1.f) return 1.f;
	return p;
}

float LofiDelay_rateFor(float srt)
{
	return LOFIDELAY_MIN_RATE * powf(LOFIDELAY_MAX_RATE / LOFIDELAY_MIN_RATE, clamp01(srt));
}

float LofiDelay_timeFor(float time)
{
	return LOFIDELAY_MIN_TIME * powf(LOFIDELAY_MAX_TIME / LOFIDELAY_MIN_TIME, clamp01(time));
}

//-------------------------------------------------------------------------------------------------
void LofiDelay_init(LofiDelay* l, lofidelay_sample_t* buffer, uint32_t* history, float sampleRate)
{
	l->buffer = buffer;
	l->history = history;
	l->sampleRate = sampleRate;
	l->rateTarget = l->rate = LOFIDELAY_MAX_RATE;
	l->timeTarget = l->time = 0.25f * sampleRate;
	l->feedback = 0.5f;
	l->toneCoef = 1.f;
	LofiDelay_reset(l);
}

void LofiDelay_reset(LofiDelay* l)
{
	l->now = 0;
	l->writePos = 0;
	for(int i = 0; i < LOFIDELAY_HISTORY; i++) l->history[i] = 0;
	l->toneState = 0.f;
	l->snap = 1;
}

void LofiDelay_set(LofiDelay* l, float time, float srt, float tone, float feedback)
{
	l->rateTarget = LofiDelay_rateFor(srt);
	l->timeTarget = LofiDelay_timeFor(time) * l->sampleRate;
	/* (at a higher sample rate than the module's the memory would be full first) */
	const float most = (float)(LOFIDELAY_LINE - 4) / LOFIDELAY_MAX_RATE;
	if(l->timeTarget > most) l->timeTarget = most;
	l->feedback = clamp01(feedback) * LOFIDELAY_MAX_FB;

	/* the loop's low-pass, 100 Hz up to open */
	tone = clamp01(tone);
	if(tone >= 0.99f) l->toneCoef = 1.f;
	else l->toneCoef = 1.f - expf(-6.2831853f * 100.f * powf(200.f, tone) / l->sampleRate);

	if(l->snap)
	{
		l->snap = 0;
		l->rate = l->rateTarget;
		l->time = l->timeTarget;
	}
}

//-------------------------------------------------------------------------------------------------
/* the write position `back` output samples ago (back >= 2 blocks) */
static inline uint32_t writePosAgo(const LofiDelay* l, float back)
{
	const uint32_t whole = (uint32_t)back;
	const uint32_t u = l->now - whole - 1;			/* then 1 - frac later */
	const float within = (float)(u & (LOFIDELAY_BLOCK - 1)) + (1.f - (back - (float)whole));
	const uint32_t blk = u / LOFIDELAY_BLOCK;
	const uint32_t p0 = l->history[blk & HMASK];
	const uint32_t p1 = l->history[(blk + 1) & HMASK];
	return p0 + (uint32_t)((float)(p1 - p0) * within * (1.f / LOFIDELAY_BLOCK));
}

float LofiDelay_tick(LofiDelay* l, float in)
{
	/* note where the writing is, at the start of each block */
	if((l->now & (LOFIDELAY_BLOCK - 1)) == 0) l->history[(l->now / LOFIDELAY_BLOCK) & HMASK] = l->writePos;

	l->rate += (l->rateTarget - l->rate) * RATE_GLIDE;

	/* the time follows tim at a limited speed: the memory plays slower or
	 * faster meanwhile, so the echoes bend instead of jumping */
	const float diff = l->timeTarget - l->time;
	float step = diff * TIME_GLIDE;
	if(step > LOFIDELAY_MAX_SLEW) step = LOFIDELAY_MAX_SLEW;
	else if(step < -LOFIDELAY_MAX_SLEW) step = -LOFIDELAY_MAX_SLEW;
	else if(fabsf(step) < 0.01f)	/* the last few samples at a steady pace (a */
	{								/* float near 65000 can't take smaller steps) */
		step = (diff > 0.01f) ? 0.01f : (diff < -0.01f) ? -0.01f : diff;
	}
	l->time += step;

	/* the echo: the last sample written before `time` ago, held */
	const uint32_t pos = writePosAgo(l, l->time);
	float y = (float)l->buffer[((pos >> 16) - 1) & MASK];

	l->toneState += (y - l->toneState) * l->toneCoef;
	y = l->toneState;

	/* an echo sample due: the input as it is right now, plus the feedback,
	 * clipped like the delay */
	const uint32_t before = l->writePos;
	l->writePos += (uint32_t)(l->rate * FIX);
	if((l->writePos >> 16) != (before >> 16))
	{
		float v = in + l->feedback * y;
		if(v > 1.f) v = 1.f;
		else if(v < -1.f) v = -1.f;
		l->buffer[(before >> 16) & MASK] = (lofidelay_sample_t)v;
	}

	l->now++;
	return y;
}
