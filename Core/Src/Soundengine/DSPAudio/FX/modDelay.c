/*
 * modDelay.c
 *
 * Chorus and flanger for the FX bus, see modDelay.h.
 */

#include <math.h>
#include "Soundengine/DSPAudio/FX/modDelay.h"

#define MASK			(MODDELAY_LINE - 1)
#define BASE_L			0
#define BASE_R			MODDELAY_LINE
#define GLIDE_SECONDS	0.03f
#define FLANGER_MAX_FB	0.85f
/* output levels: 1.5-2.5 dB under the plain sound on noise-like material,
 * up to about 2 dB over it where the copies line up (low notes) */
#define CHORUS_LEVEL	0.65f
#define FLANGER_LEVEL	0.6f

static float clamp01(float p)
{
	if(!(p > 0.f)) return 0.f;	/* also NaN */
	if(p > 1.f) return 1.f;
	return p;
}

static inline float wrap1(float p)
{
	return (p >= 1.f) ? p - 1.f : p;
}

/* one sine-like cycle for a phase 0..1: two parabolas, smooth all round,
 * within 6% of a sine */
static inline float psin(float p)
{
	const float x = 2.f * p - 1.f;
	return 4.f * x * (1.f - fabsf(x));
}

/* 2^x for about -3..3, within 0.011%; exactly 1 and 2 at the ends of each
 * octave, so the sweep has no step where it crosses one */
static inline float fastExp2(float x)
{
	const int32_t i = (int32_t)(x + 8.f) - 8;	/* floor */
	const float f = x - (float)i;
	const float y = 1.f + f * (0.69542018f + f * (0.22630972f + f * 0.07827010f));
	union { float f; uint32_t u; } v = { y };
	v.u += (uint32_t)i << 23;	/* times 2^i: add to the exponent */
	return v.f;
}

/* d samples back (d >= 1), linear interpolation */
static inline float readLine(const ModDelay* m, int32_t base, float d)
{
	const int32_t i = (int32_t)d;
	const float frac = d - (float)i;
	const int32_t p = m->writePtr - i;
	const float a = (float)m->buffer[base + (p & MASK)];
	const float b = (float)m->buffer[base + ((p - 1) & MASK)];
	return a + (b - a) * frac;
}

static inline void glideAll(ModDelay* m)
{
	m->delay += (m->delayTarget - m->delay) * m->glide;
	m->depth += (m->depthTarget - m->depth) * m->glide;
	m->feedback += (m->feedbackTarget - m->feedback) * m->glide;
	m->level += (m->levelTarget - m->level) * m->glide;
}

static inline void advance(ModDelay* m)
{
	m->writePtr = (m->writePtr + 1) & MASK;
	m->phase = wrap1(m->phase + m->phaseInc);
}

static void snapIfReset(ModDelay* m)
{
	if(!m->snap) return;
	m->snap = 0;
	m->delay = m->delayTarget;
	m->depth = m->depthTarget;
	m->feedback = m->feedbackTarget;
	m->level = m->levelTarget;
}

//-------------------------------------------------------------------------------------------------
void ModDelay_init(ModDelay* m, moddelay_sample_t* buffer, float sampleRate)
{
	m->buffer = buffer;
	m->sampleRate = sampleRate;
	m->glide = 1.f - expf(-1.f / (GLIDE_SECONDS * sampleRate));
	m->phaseInc = 0.f;
	m->delayTarget = m->delay = 0.01f * sampleRate;
	m->depthTarget = m->depth = 0.f;
	m->width = 0.f;
	m->feedbackTarget = m->feedback = 0.f;
	m->levelTarget = m->level = FLANGER_LEVEL;
	ModDelay_reset(m);
}

void ModDelay_reset(ModDelay* m)
{
	m->writePtr = 0;
	m->phase = 0.f;
	m->snap = 1;
}

//-------------------------------------------------------------------------------------------------
void ModDelay_setChorus(ModDelay* m, float rate, float depth, float time, float width)
{
	rate = clamp01(rate); depth = clamp01(depth); time = clamp01(time); width = clamp01(width);
	m->phaseInc = 0.05f * exp2f(7.f * rate) / m->sampleRate;			/* 0.05 - 6.4 Hz */
	m->delayTarget = 0.002f * powf(15.f, time) * m->sampleRate;		/* 2 - 30 ms */
	m->depthTarget = 0.5f * depth;									/* +-half the time */
	m->width = 0.25f * width;										/* up to a quarter cycle */
	m->feedbackTarget = 0.f;
	snapIfReset(m);
}

float ModDelay_flangerFeedback(float p)
{
	float g = (clamp01(p) * 127.f - 63.f) / 63.f;
	if(g > 1.f) g = 1.f;
	return g * FLANGER_MAX_FB;
}

void ModDelay_setFlanger(ModDelay* m, float rate, float depth, float manual, float feedback)
{
	rate = clamp01(rate); depth = clamp01(depth); manual = clamp01(manual);
	m->phaseInc = 0.02f * exp2f(8.f * rate) / m->sampleRate;			/* 0.02 - 5.1 Hz */
	m->delayTarget = 0.00025f * powf(40.f, manual) * m->sampleRate;	/* 0.25 - 10 ms */
	m->depthTarget = 2.f * depth;									/* octaves either side */
	m->width = 0.25f;
	const float g = ModDelay_flangerFeedback(feedback);
	m->feedbackTarget = g;
	/* noise through the comb gains 1 + k/(1 - k g^2) in power, k = 2/3 being
	 * what the moving tap's interpolation keeps on average: keep it level */
	const float k = 2.f / 3.f;
	m->levelTarget = FLANGER_LEVEL * sqrtf((1.f + k) / (1.f + k / (1.f - k * g * g)));
	snapIfReset(m);
}

//-------------------------------------------------------------------------------------------------
void ModDelay_tickChorus(ModDelay* m, float inL, float inR, float* outL, float* outR)
{
	glideAll(m);
	const float c = m->delay;
	const float a = m->depth * c;
	const float pL0 = m->phase;
	const float pL1 = wrap1(pL0 + 0.5f);
	const float pR0 = wrap1(pL0 + m->width);
	const float pR1 = wrap1(pR0 + 0.5f);

	const float tapL = 0.5f * (readLine(m, BASE_L, c + a * psin(pL0)) + readLine(m, BASE_L, c + a * psin(pL1)));
	const float tapR = 0.5f * (readLine(m, BASE_R, c + a * psin(pR0)) + readLine(m, BASE_R, c + a * psin(pR1)));

	m->buffer[BASE_L + m->writePtr] = (moddelay_sample_t)inL;
	m->buffer[BASE_R + m->writePtr] = (moddelay_sample_t)inR;
	advance(m);

	*outL = CHORUS_LEVEL * (inL + tapL);
	*outR = CHORUS_LEVEL * (inR + tapR);
}

//-------------------------------------------------------------------------------------------------
/* the feedback path: untouched up to full scale, then it bends over
 * smoothly toward 2, so a resonating flanger stays bounded */
static inline float softLimit(float x)
{
	const float a = fabsf(x);
	if(a <= 1.f) return x;
	const float y = 2.f - 1.f / a;
	return (x < 0.f) ? -y : y;
}

static inline float clampDelay(float d)
{
	if(d < 1.f) return 1.f;
	if(d > (float)(MODDELAY_LINE - 2)) return (float)(MODDELAY_LINE - 2);
	return d;
}

void ModDelay_tickFlanger(ModDelay* m, float inL, float inR, float* outL, float* outR)
{
	glideAll(m);
	const float man = m->delay;
	const float oct = m->depth;
	const float g = m->feedback;

	const float dL = clampDelay(man * fastExp2(oct * psin(m->phase)));
	const float dR = clampDelay(man * fastExp2(oct * psin(wrap1(m->phase + m->width))));
	const float tapL = readLine(m, BASE_L, dL);
	const float tapR = readLine(m, BASE_R, dR);

	m->buffer[BASE_L + m->writePtr] = (moddelay_sample_t)(inL + g * softLimit(tapL));
	m->buffer[BASE_R + m->writePtr] = (moddelay_sample_t)(inR + g * softLimit(tapR));
	advance(m);

	*outL = (inL + tapL) * m->level;
	*outR = (inR + tapR) * m->level;
}
