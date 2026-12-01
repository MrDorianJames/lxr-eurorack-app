/*
 * kpsDelay.c
 *
 * Kps, the resonator delay type: a Karplus-Strong string. See kpsDelay.h.
 *
 *   y[n] = k * lp(hp(x[n])) + g * limit(dc(fir(y[n - D])))
 *
 * D is one period of the note, read with 4-point Lagrange interpolation.
 * The loop's tone filter is a 3-tap symmetric FIR, [t, 1-2t, t]: it delays
 * every frequency by exactly one sample, so the string stays harmonic and
 * in tune whatever the tone, and it loses next to nothing at the
 * fundamental (classic Karplus-Strong damping: the higher the harmonic, the
 * faster it fades). t goes from 0 (bright) to 0.25 (dull). The input's
 * low-pass sets how hard the string is struck, its high-pass and the loop's
 * very slow DC blocker keep offsets out. g sets the decay of the
 * fundamental; k keeps the level about the same as the decay changes.
 */

#include <math.h>
#include "Soundengine/DSPAudio/FX/kpsDelay.h"

#define MASK			(KPS_LINE - 1)
#define GLIDE			0.007f		/* per sample: about 3 ms */
#define DC_R			0.9999715f	/* the loop's DC blocker, 0.2 Hz: hardly moves the harmonics */
#define IN_HP_R			0.99858f	/* the input's high-pass, 10 Hz */
#define TWO_PI			6.2831853f

//-------------------------------------------------------------------------------------------------
// the knob columns

uint8_t kps_note(uint8_t value)			{ return (uint8_t)((uint16_t)value * KPS_NOTES / 128); }
uint8_t kps_noteValue(uint8_t note)		{ return (uint8_t)(((uint16_t)note * 128 + KPS_NOTES - 1) / KPS_NOTES); }	/* the lowest value of the note */
uint8_t kps_cvInput(uint8_t value)		{ return (uint8_t)((uint16_t)value * KPS_CV_OPTIONS / 128); }
uint8_t kps_cvValue(uint8_t option)		{ return (uint8_t)(((uint16_t)option * 128 + 64) / KPS_CV_OPTIONS); }

static int16_t clampTo(int16_t v, int16_t lo, int16_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

uint8_t kps_noteStep(uint8_t value, int16_t steps)
{
	return kps_noteValue((uint8_t)clampTo((int16_t)(kps_note(value) + steps), 0, KPS_NOTES - 1));
}
uint8_t kps_cvStep(uint8_t value, int16_t steps)
{
	return kps_cvValue((uint8_t)clampTo((int16_t)(kps_cvInput(value) + steps), 0, KPS_CV_OPTIONS - 1));
}

const char* kps_cvName(uint8_t option)
{
	static const char* const names[KPS_CV_OPTIONS] = { "off", "cv1", "cv2", "cv3", "cv4", "cv5" };
	return names[option < KPS_CV_OPTIONS ? option : 0];
}

/* the CV inputs' calibration (kpsDelay.h): the 0..1 reading at 0, 1, ...
 * 5 V, from r32's readout at every C and F# from C0 to F#4: 0.49812 plus
 * 0.10016 a volt. */
static const float cvPoints[6] = { 0.49812f, 0.59828f, 0.69844f, 0.79860f, 0.89876f, 0.99892f };

/* a CV input reads -5..+5 V as 0..1: semitones from 0 V, as a float. Below
 * 0 V and above 5 V the end octaves carry on. */
float kps_cvSemitonesF(float cv)
{
	if(!(cv >= 0.f)) cv = 0.f;	/* also NaN */
	if(cv > 1.f) cv = 1.f;
	int o = 0;
	while(o < 4 && cv >= cvPoints[o + 1]) o++;
	float s = 12.f * ((float)o + (cv - cvPoints[o]) / (cvPoints[o + 1] - cvPoints[o]));
	if(s < -60.f) s = -60.f;
	if(s > 60.f) s = 60.f;
	return s;
}

int16_t kps_cvSemitones(float cv)
{
	return (int16_t)floorf(kps_cvSemitonesF(cv) + 0.5f);
}

float kps_cvReading(float volts)
{
	int o = (int)floorf(volts);
	if(o < 0) o = 0;
	if(o > 4) o = 4;
	return cvPoints[o] + (volts - (float)o) * (cvPoints[o + 1] - cvPoints[o]);
}

//-------------------------------------------------------------------------------------------------
uint8_t KpsDelay_midiNote(const KpsDelay* k)
{
	int16_t n = (int16_t)(KPS_LOW_NOTE + k->note);
	if(k->cvInput && k->cvValid) n = (int16_t)(n + k->cvNote);
	return (uint8_t)clampTo(n, KPS_LOW_NOTE, KPS_TOP_NOTE);
}

float KpsDelay_frequency(const KpsDelay* k)
{
	return 440.f * powf(2.f, ((float)KpsDelay_midiNote(k) - 69.f) / 12.f);
}

/* the note, tone or decay changed: work out the loop again */
static void update(KpsDelay* k)
{
	const float f0 = KpsDelay_frequency(k);
	const float w = TWO_PI * f0 / k->sampleRate;
	const float sw = sinf(w), cw = cosf(w);

	/* the loop's damping: t from 0.25 (dull) to 0 (bright), and how hard the
	 * string is struck: the input's low-pass from 400 Hz up to open */
	k->fir = 0.25f * (1.f - k->tone);
	k->lpCoef = (k->tone >= 0.99f) ? 1.f
			: 1.f - expf(-TWO_PI * (400.f * powf(50.f, k->tone) + 2.f * f0) / k->sampleRate);	/* (high notes still get struck) */

	/* the FIR delays by one sample and costs 2t(1 - cos w) at the
	 * fundamental; the DC blocker leads its phase a little */
	const float firGain = 1.f - 2.f * k->fir * (1.f - cw);
	const float dcPhase = 0.5f * (3.14159265f - w) - atan2f(DC_R * sw, 1.f - DC_R * cw);

	/* one period in all */
	float d = (TWO_PI + dcPhase) / w - 1.f;
	if(d < 4.f) d = 4.f;
	if(d > (float)(KPS_LINE - 4)) d = (float)(KPS_LINE - 4);
	k->delayTarget = d;

	/* the fundamental loses 60 dB in `decay` seconds: per period, 10^(-3 / (decay * f0)) */
	const float perPass = powf(10.f, -3.f / (k->decay * f0));
	float g = perPass / firGain;
	if(g > KPS_MAX_FB) g = KPS_MAX_FB;
	k->feedback = g;

	/* a longer ring starts a little quieter, so drums come out at about the
	 * same level whatever the decay */
	k->inGain = 0.9f * powf(1.f - perPass * perPass, 0.25f) + 0.1f;

	if(k->snap)
	{
		k->snap = 0;
		k->delay = k->delayTarget;
	}
}

//-------------------------------------------------------------------------------------------------
void KpsDelay_init(KpsDelay* k, kps_sample_t* buffer, float sampleRate)
{
	k->buffer = buffer;
	k->sampleRate = sampleRate;
	k->note = 36;			/* C3 */
	k->cvInput = 0;
	k->cvNote = 0;
	k->cvValid = 0;
	k->cvJump = 0;
	k->cvAvg = k->cvLast = k->cvShow = 0.5f;
	k->tone = 0.6f;
	k->decay = 1.f;
	KpsDelay_reset(k);
}

void KpsDelay_reset(KpsDelay* k)
{
	k->writePtr = 0;
	k->lpState = 0.f;
	k->inHp = k->inPrev = 0.f;
	k->r1 = k->r2 = 0.f;
	k->dcState = k->dcPrev = 0.f;
	k->snap = 1;
	update(k);
}

static float clamp01(float p)
{
	if(!(p > 0.f)) return 0.f;
	if(p > 1.f) return 1.f;
	return p;
}

void KpsDelay_set(KpsDelay* k, float note, float cv, float tone, float decay)
{
	k->note = kps_note((uint8_t)(clamp01(note) * 127.f + 0.5f));
	const uint8_t in = kps_cvInput((uint8_t)(clamp01(cv) * 127.f + 0.5f));
	if(in != k->cvInput) k->cvValid = 0;	/* read the new input afresh */
	k->cvInput = in;
	k->tone = clamp01(tone);
	k->decay = KPS_MIN_DECAY * powf(KPS_MAX_DECAY / KPS_MIN_DECAY, clamp01(decay));
	update(k);
}

void KpsDelay_setCv(KpsDelay* k, float cv, uint16_t samples)
{
	if(!k->cvInput) return;
	if(!(cv >= 0.f)) cv = 0.f;	/* also NaN */
	if(cv > 1.f) cv = 1.f;

	/* average the readings; a jump of more than half a semitone is a new
	 * note, taken at once when the next reading agrees, so one stray
	 * reading can't move the note */
	if(!k->cvValid)
	{
		k->cvAvg = k->cvShow = cv;
		k->cvJump = 0;
	}
	else if(fabsf(cv - k->cvAvg) > KPS_CV_JUMP)
	{
		if(k->cvJump && fabsf(cv - k->cvLast) <= KPS_CV_JUMP)
		{
			k->cvAvg = k->cvShow = cv;
			k->cvJump = 0;
		}
		else k->cvJump = 1;
	}
	else
	{
		k->cvJump = 0;
		k->cvAvg += (float)samples / (KPS_CV_SMOOTH * k->sampleRate + (float)samples) * (cv - k->cvAvg);
		k->cvShow += (float)samples / (KPS_CV_SHOW * k->sampleRate + (float)samples) * (cv - k->cvShow);
	}
	k->cvLast = cv;

	const float s = kps_cvSemitonesF(k->cvAvg);
	const int16_t n = (int16_t)floorf(s + 0.5f);
	if(k->cvValid)
	{
		if(n == k->cvNote) return;
		/* a tenth of a semitone past the halfway point before it moves, so
		 * a CV right between two notes doesn't flicker */
		if(fabsf(s - (float)k->cvNote) < 0.6f) return;
	}
	k->cvValid = 1;
	k->cvNote = n;
	update(k);
}

uint8_t KpsDelay_cvReadout(const KpsDelay* k, float* semis)
{
	if(!k->cvInput || !k->cvValid) return 0;
	*semis = kps_cvSemitonesF(k->cvShow);
	return 1;
}

//-------------------------------------------------------------------------------------------------
/* untouched up to full scale, then it bends over smoothly toward 2 */
static inline float softLimit(float x)
{
	const float a = fabsf(x);
	if(a <= 1.f) return x;
	const float y = 2.f - 1.f / a;
	return (x < 0.f) ? -y : y;
}

/* the output: untouched up to 0.7, then it rounds off toward full scale,
 * so a string driven hard saturates softly instead of clipping */
static inline float softOut(float x)
{
	const float a = fabsf(x);
	if(a <= 0.7f) return x;
	const float y = 1.f - 0.3f * expf(-(a - 0.7f) / 0.3f);
	return (x < 0.f) ? -y : y;
}

float KpsDelay_tick(KpsDelay* k, float in)
{
	k->delay += (k->delayTarget - k->delay) * GLIDE;

	/* 4-point Lagrange: the taps one before to two after the delay's whole part */
	const float d = k->delay;
	const int32_t i = (int32_t)d;
	const float t = d - (float)i + 1.f;		/* 1..2, from the first tap */
	const int32_t p = k->writePtr - (i - 1);
	const float x0 = (float)k->buffer[p & MASK];
	const float x1 = (float)k->buffer[(p - 1) & MASK];
	const float x2 = (float)k->buffer[(p - 2) & MASK];
	const float x3 = (float)k->buffer[(p - 3) & MASK];
	const float tm1 = t - 1.f, tm2 = t - 2.f, tm3 = t - 3.f;
	float r = -x0 * tm1 * tm2 * tm3 * (1.f / 6.f)
			+ x1 * t * tm2 * tm3 * 0.5f
			- x2 * t * tm1 * tm3 * 0.5f
			+ x3 * t * tm1 * tm2 * (1.f / 6.f);

	/* the tone FIR, centred one sample back */
	const float f = k->fir * (r + k->r2) + (1.f - 2.f * k->fir) * k->r1;
	k->r2 = k->r1;
	k->r1 = r;
	k->dcState = f - k->dcPrev + DC_R * k->dcState;
	k->dcPrev = f;
	r = softLimit(k->dcState);

	/* the strike: the input without offset, softened by the tone */
	k->inHp = in - k->inPrev + IN_HP_R * k->inHp;
	k->inPrev = in;
	k->lpState += (k->inHp - k->lpState) * k->lpCoef;

	const float y = k->inGain * k->lpState + k->feedback * r;
	k->buffer[k->writePtr] = (kps_sample_t)y;
	k->writePtr = (k->writePtr + 1) & MASK;
	return softOut(y);
}
