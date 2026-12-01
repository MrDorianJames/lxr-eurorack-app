/*
 * cloudsReverb.c
 *
 * The Mutable Instruments Clouds reverb, ported to C. See cloudsReverb.h
 * for what changed.
 *
 * Based on clouds/dsp/fx/reverb.h and fx_engine.h from
 * https://github.com/pichenettes/eurorack:
 *
 * Copyright 2014 Emilie Gillet.
 *
 * Author: Emilie Gillet (emilie.o.gillet@gmail.com)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 * See http://creativecommons.org/licenses/MIT/ for more information.
 */

#include "Soundengine/DSPAudio/FX/cloudsReverb.h"

#define MASK	(CLOUDSREVERB_BUFFER_SIZE - 1)

/* Clouds' delay lengths at 32 kHz, times 44140/32000 */
#define LEN_AP1		156		/* 113 */
#define LEN_AP2		223		/* 162 */
#define LEN_AP3		332		/* 241 */
#define LEN_AP4		550		/* 399 */
#define LEN_DAP1A	2280	/* 1653 */
#define LEN_DAP1B	2811	/* 2038 */
#define LEN_DEL1	4705	/* 3411 */
#define LEN_DAP2A	2639	/* 1913 */
#define LEN_DAP2B	2294	/* 1663 */
#define LEN_DEL2	6596	/* 4782 */
#define LEN_PRE		8900	/* new: predelay, 0.2 s and a bit */

/* each line starts one sample after the previous one ends, as in Clouds */
#define BASE_AP1	0
#define BASE_AP2	(BASE_AP1 + LEN_AP1 + 1)
#define BASE_AP3	(BASE_AP2 + LEN_AP2 + 1)
#define BASE_AP4	(BASE_AP3 + LEN_AP3 + 1)
#define BASE_DAP1A	(BASE_AP4 + LEN_AP4 + 1)
#define BASE_DAP1B	(BASE_DAP1A + LEN_DAP1A + 1)
#define BASE_DEL1	(BASE_DAP1B + LEN_DAP1B + 1)
#define BASE_DAP2A	(BASE_DEL1 + LEN_DEL1 + 1)
#define BASE_DAP2B	(BASE_DAP2A + LEN_DAP2A + 1)
#define BASE_DEL2	(BASE_DAP2B + LEN_DAP2B + 1)
#define BASE_PRE	(BASE_DEL2 + LEN_DEL2 + 1)
#define END_USED	(BASE_PRE + LEN_PRE + 1)

_Static_assert(END_USED <= CLOUDSREVERB_BUFFER_SIZE, "reverb delay memory full");

/* modulated reads: Clouds' 10 + 60 * lfo on AP1 and 4680 + 100 * lfo on
 * DEL2 (the LFOs run 0..1), scaled; AP1's smear is written back at 100 */
#define AP1_SMEAR_OFS	13.79f
#define AP1_SMEAR_AMP	82.76f
#define AP1_SMEAR_WRITE	138
#define DEL2_MOD_OFS	6455.48f
#define DEL2_MOD_AMP	137.94f

#define PREDELAY_MAX_S	0.2f
#define PREDELAY_GLIDE	0.0005f		/* per sample: ~45 ms to reach a new predelay */
#define CLIP			8.f			/* Clouds' 12-bit format clipped at +-8 */

static float pre_maxSamples = PREDELAY_MAX_S * 44140.f;

/* ===================================================================== */
/* stmlib's CosineOscillator, approximate mode: 0..1, one step per call */
static void lfo_init(CloudsReverb* r, uint8_t i, float frequency)
{
	float sign = 16.f;
	frequency -= 0.25f;
	if(frequency < 0.f) frequency = -frequency;
	else if(frequency > 0.5f) frequency -= 0.5f;
	else sign = -16.f;
	r->lfoCoef[i] = sign * frequency * (1.f - 2.f * frequency);
	r->lfoY1[i] = r->lfoCoef[i] * 0.25f;
	r->lfoY0[i] = 0.5f;
	r->lfoValue[i] = r->lfoY1[i] + 0.5f;
}
static float lfo_next(CloudsReverb* r, uint8_t i)
{
	const float temp = r->lfoY0[i];
	r->lfoY0[i] = r->lfoCoef[i] * r->lfoY0[i] - r->lfoY1[i];
	r->lfoY1[i] = temp;
	return temp + 0.5f;
}

/* ===================================================================== */
/* fx_engine.h's Context, unrolled */
static inline float rd(const CloudsReverb* r, int32_t base, int32_t offset)
{
	return (float)r->buffer[(r->writePtr + base + offset) & MASK];
}
static inline void wr(CloudsReverb* r, int32_t base, int32_t offset, float v)
{
	/* clip like Clouds' 12-bit format; also keeps a runaway out of the buffer */
	if(v > CLIP) v = CLIP;
	else if(v < -CLIP) v = -CLIP;
	r->buffer[(r->writePtr + base + offset) & MASK] = (reverb_sample_t)v;
}
static inline float rdInterp(const CloudsReverb* r, int32_t base, float offset)
{
	const int32_t i = (int32_t)offset;
	const float f = offset - (float)i;
	const float a = rd(r, base, i);
	const float b = rd(r, base, i + 1);
	return a + (b - a) * f;
}
/* acc += tail * k; write acc to the line's start; acc = acc * -k + tail */
static inline float allpass(CloudsReverb* r, float acc, int32_t base, int32_t len, float k)
{
	const float tail = rd(r, base, len - 1);
	acc += tail * k;
	wr(r, base, 0, acc);
	return acc * -k + tail;
}

/* ===================================================================== */
void CloudsReverb_init(CloudsReverb* r, reverb_sample_t* buffer, float sampleRate)
{
	r->buffer = buffer;
	pre_maxSamples = PREDELAY_MAX_S * sampleRate;
	if(pre_maxSamples > (float)(LEN_PRE - 2)) pre_maxSamples = (float)(LEN_PRE - 2);
	/* Clouds: 0.5 Hz and 0.3 Hz, stepped every 32 samples */
	lfo_init(r, 0, 0.5f / sampleRate * 32.f);
	lfo_init(r, 1, 0.3f / sampleRate * 32.f);
	/* Clouds' settings when its reverb knob is at noon */
	r->inputGain = 0.2f;
	CloudsReverb_setPredelay(r, 0.f);
	CloudsReverb_setDiffusion(r, 0.7f);
	CloudsReverb_setTone(r, 0.7f);
	CloudsReverb_setDecay(r, 0.5f);
	CloudsReverb_reset(r);
}
void CloudsReverb_reset(CloudsReverb* r)
{
	r->writePtr = 0;
	r->lp1 = r->lp2 = 0.f;
	r->predelay = r->predelayTarget;
}
/* ---------------------------------------------------------------------- */
static float clamp01(float p) { return p < 0.f ? 0.f : (p > 1.f ? 1.f : p); }

void CloudsReverb_setPredelay(CloudsReverb* r, float p)
{
	r->predelayTarget = clamp01(p) * pre_maxSamples;
}
void CloudsReverb_setDiffusion(CloudsReverb* r, float p)
{
	r->diffusion = 0.35f + 0.4f * clamp01(p);		/* Clouds uses 0.625-0.7 */
}
void CloudsReverb_setTone(CloudsReverb* r, float p)
{
	r->damping = 0.2f + 0.77f * clamp01(p);			/* Clouds 0.6-0.97, Rings 0.3-0.9 */
}
/* The loop takes about 0.48 s to go round and loses krt^2 each time.
 * Measured (diffusion 0.7): 0 -> ~0.9 s, 0.5 -> ~3 s, 1 -> ~18 s. Clouds
 * goes up to 0.98, over a minute, which is a freeze for drums. */
void CloudsReverb_setDecay(CloudsReverb* r, float p)
{
	r->time = 0.88f * clamp01(p);
}

/* ===================================================================== */
void CloudsReverb_tick(CloudsReverb* r, float in, float* outL, float* outR)
{
	const float kap = r->diffusion;
	const float klp = r->damping;
	const float krt = r->time;

	/* engine_.Start() */
	if(--r->writePtr < 0) r->writePtr += CLOUDSREVERB_BUFFER_SIZE;
	if((r->writePtr & 31) == 0)
	{
		r->lfoValue[0] = lfo_next(r, 0);
		r->lfoValue[1] = lfo_next(r, 1);
	}

	/* predelay (new) */
	r->predelay += (r->predelayTarget - r->predelay) * PREDELAY_GLIDE;
	wr(r, BASE_PRE, 0, in);
	const float dry = rdInterp(r, BASE_PRE, r->predelay);

	/* smear AP1 inside the loop */
	wr(r, BASE_AP1, AP1_SMEAR_WRITE, rdInterp(r, BASE_AP1, AP1_SMEAR_OFS + AP1_SMEAR_AMP * r->lfoValue[0]));

	/* diffuse through 4 allpasses */
	float acc = dry * r->inputGain;
	acc = allpass(r, acc, BASE_AP1, LEN_AP1, kap);
	acc = allpass(r, acc, BASE_AP2, LEN_AP2, kap);
	acc = allpass(r, acc, BASE_AP3, LEN_AP3, kap);
	acc = allpass(r, acc, BASE_AP4, LEN_AP4, kap);
	const float apout = acc;

	/* main reverb loop, left */
	acc = apout + rdInterp(r, BASE_DEL2, DEL2_MOD_OFS + DEL2_MOD_AMP * r->lfoValue[1]) * krt;
	r->lp1 += klp * (acc - r->lp1);
	acc = r->lp1;
	acc = allpass(r, acc, BASE_DAP1A, LEN_DAP1A, -kap);
	acc = allpass(r, acc, BASE_DAP1B, LEN_DAP1B, kap);
	wr(r, BASE_DEL1, 0, acc);
	*outL = acc * 2.f;

	/* right */
	acc = apout + rd(r, BASE_DEL1, LEN_DEL1 - 1) * krt;
	r->lp2 += klp * (acc - r->lp2);
	acc = r->lp2;
	acc = allpass(r, acc, BASE_DAP2A, LEN_DAP2A, kap);
	acc = allpass(r, acc, BASE_DAP2B, LEN_DAP2B, -kap);
	wr(r, BASE_DEL2, 0, acc);
	*outR = acc * 2.f;
}
