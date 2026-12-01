/* Host test: the chorus and flanger core (modDelay.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "Soundengine/DSPAudio/FX/modDelay.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.f
static moddelay_sample_t buf[MODDELAY_BUFFER_SIZE];
static ModDelay md;

static void freshChorus(float rat, float dep, float tim, float wid)
{
	memset(buf, 0, sizeof buf);
	ModDelay_init(&md, buf, FS);
	ModDelay_setChorus(&md, rat, dep, tim, wid);
}
static void freshFlanger(float rat, float dep, float man, float fbk)
{
	memset(buf, 0, sizeof buf);
	ModDelay_init(&md, buf, FS);
	ModDelay_setFlanger(&md, rat, dep, man, fbk);
}
static void tick(uint8_t flanger, float inL, float inR, float* l, float* r)
{
	if(flanger) ModDelay_tickFlanger(&md, inL, inR, l, r);
	else ModDelay_tickChorus(&md, inL, inR, l, r);
}
/* the sample after n where the left output is largest */
static int peakAfter(const float* y, int from, int to)
{
	int best = from;
	for(int i = from; i < to; i++) if(fabsf(y[i]) > fabsf(y[best])) best = i;
	return best;
}
static float noise(void) { return (float)rand() / (float)RAND_MAX * 2.f - 1.f; }

#define N 8192
static float yl[N], yr[N];

int main(void)
{
	/* silence in, silence out */
	for(uint8_t f = 0; f < 2; f++)
	{
		if(f) freshFlanger(0.7f, 1.f, 0.5f, 1.f); else freshChorus(0.7f, 1.f, 0.5f, 1.f);
		float peak = 0;
		for(int i = 0; i < 44140; i++) { float l, r; tick(f, 0.f, 0.f, &l, &r); peak = fmaxf(peak, fmaxf(fabsf(l), fabsf(r))); }
		CHECK(peak == 0.f, "%s: silence stays silent (%g)", f ? "flg" : "cho", peak);
	}

	/* chorus, no depth: the plain sound plus one copy at the delay time */
	{
		const float tim[2] = { 0.f, 1.f };
		const float ms[2] = { 2.f, 30.f };
		for(int k = 0; k < 2; k++)
		{
			freshChorus(0.5f, 0.f, tim[k], 0.f);
			for(int i = 0; i < N; i++) tick(0, i == 0 ? 1.f : 0.f, i == 0 ? 1.f : 0.f, &yl[i], &yr[i]);
			const int d = (int)(ms[k] * 0.001f * FS);
			CHECK(fabsf(yl[0] - 0.65f) < 1e-6f, "cho: the plain sound at 0.65 (%g)", yl[0]);
			const int p = peakAfter(yl, 1, N);
			CHECK(abs(p - d) <= 1, "cho tim %g: copy at %d ms (%d, want %d)", tim[k], (int)ms[k], p, d);
			CHECK(fabsf(yl[p] + yl[p + 1] - yl[0]) < 0.02f, "cho: the copy as loud as the plain sound (%g)", yl[p] + yl[p + 1]);
		}
	}

	/* chorus rate: 0.05 Hz to 6.4 Hz */
	freshChorus(0.f, 1.f, 0.5f, 0.f);
	CHECK(fabsf(md.phaseInc * FS - 0.05f) < 1e-4f, "cho slowest rate (%g Hz)", md.phaseInc * FS);
	freshChorus(1.f, 1.f, 0.5f, 0.f);
	CHECK(fabsf(md.phaseInc * FS - 6.4f) < 1e-3f, "cho fastest rate (%g Hz)", md.phaseInc * FS);

	/* chorus depth: the copies move between half and one and a half times the
	 * delay time. Clicks spaced out, the copies' arrival times are measured. */
	{
		freshChorus(1.f, 1.f, 0.6f, 0.f);
		const float c = 0.002f * powf(15.f, 0.6f) * FS;
		int minD = 1 << 30, maxD = 0;
		static float hist[44140];
		for(int i = 0; i < 44140; i++)
		{
			float l, r;
			const int click = (i % 4000) == 0;
			tick(0, click ? 1.f : 0.f, 0.f, &l, &r);
			hist[i] = l;
		}
		for(int start = 0; start + 4000 <= 44140; start += 4000)
		{
			/* the two copies of each click */
			for(int i = start + 1; i < start + 4000; i++)
			{
				if(fabsf(hist[i]) > 0.05f)
				{
					const int d = i - start;
					if(d < minD) minD = d;
					if(d > maxD) maxD = d;
				}
			}
		}
		CHECK(minD >= (int)(0.5f * c) - 2 && minD <= (int)(0.6f * c), "cho depth: shortest %d (time %g)", minD, c);
		CHECK(maxD <= (int)(1.5f * c) + 2 && maxD >= (int)(1.4f * c), "cho depth: longest %d (time %g)", maxD, c);
	}

	/* chorus width: 0 = both sides alike, 1 = they differ */
	{
		float diff0 = 0, diff1 = 0;
		srand(1);
		freshChorus(0.6f, 0.8f, 0.5f, 0.f);
		for(int i = 0; i < 20000; i++) { const float x = noise() * 0.5f; float l, r; tick(0, x, x, &l, &r); diff0 = fmaxf(diff0, fabsf(l - r)); }
		srand(1);
		freshChorus(0.6f, 0.8f, 0.5f, 1.f);
		for(int i = 0; i < 20000; i++) { const float x = noise() * 0.5f; float l, r; tick(0, x, x, &l, &r); diff1 = fmaxf(diff1, fabsf(l - r)); }
		CHECK(diff0 < 1e-6f, "cho wid 0: same both sides (%g)", diff0);
		CHECK(diff1 > 0.05f, "cho wid 1: the sides differ (%g)", diff1);
	}

	/* flanger feedback mapping: none at 63, +-0.85 at the ends */
	CHECK(ModDelay_flangerFeedback(63.f / 127.f) == 0.f, "flg fbk 63 is none (%g)", ModDelay_flangerFeedback(63.f / 127.f));
	CHECK(fabsf(ModDelay_flangerFeedback(1.f) - 0.85f) < 1e-6f, "flg fbk top (%g)", ModDelay_flangerFeedback(1.f));
	CHECK(fabsf(ModDelay_flangerFeedback(0.f) + 0.85f) < 1e-6f, "flg fbk bottom (%g)", ModDelay_flangerFeedback(0.f));
	CHECK(ModDelay_flangerFeedback(NAN) == -0.85f, "flg fbk NaN stays in range");

	/* flanger, no depth, no feedback: the plain sound plus one copy at the
	 * manual delay, each at half level */
	{
		const float man[2] = { 0.f, 1.f };
		const float ms[2] = { 0.25f, 10.f };
		for(int k = 0; k < 2; k++)
		{
			freshFlanger(0.5f, 0.f, man[k], 63.f / 127.f);
			for(int i = 0; i < N; i++) tick(1, i == 0 ? 1.f : 0.f, 0.f, &yl[i], &yr[i]);
			const float d = ms[k] * 0.001f * FS;
			const int p = peakAfter(yl, 1, N);
			CHECK(fabsf(yl[0] - 0.6f) < 1e-6f, "flg: the plain sound at 0.6 (%g)", yl[0]);
			CHECK(fabsf((float)p - d) <= 1.f, "flg man %g: copy at %g ms (%d, want %g)", man[k], ms[k], p, d);
			CHECK(fabsf(yl[p] + yl[p + 1] - yl[0]) < 0.01f, "flg: the copy as loud as the plain sound (%g)", yl[p] + yl[p + 1]);
		}
	}

	/* flanger depth: the sweep goes 2 octaves either side of the manual
	 * delay (a quarter to 4 times it) */
	{
		freshFlanger(0.6f, 1.f, 0.5f, 63.f / 127.f);
		const float man = 0.00025f * powf(40.f, 0.5f) * FS;
		static float hist[2 * 44140];
		for(int i = 0; i < 2 * 44140; i++)
		{
			float l, r;
			tick(1, (i % 1000) == 0 ? 1.f : 0.f, 0.f, &l, &r);
			hist[i] = l;
		}
		int minD = 1 << 30, maxD = 0;
		for(int start = 0; start + 1000 <= 2 * 44140; start += 1000)
			for(int i = start + 1; i < start + 1000; i++)
				if(fabsf(hist[i]) > 0.1f) { const int d = i - start; if(d < minD) minD = d; if(d > maxD) maxD = d; }
		CHECK(minD >= (int)(man / 4.f) - 1 && minD <= (int)(man / 3.5f), "flg depth: shortest %d (manual %g)", minD, man);
		CHECK(maxD <= (int)(man * 4.f) + 2 && maxD >= (int)(man * 3.7f), "flg depth: longest %d (manual %g)", maxD, man);
	}

	/* flanger feedback: repeats every delay, positive keeps the sign,
	 * negative flips it */
	{
		const float fb[2] = { 1.f, 0.f };
		for(int k = 0; k < 2; k++)
		{
			freshFlanger(0.5f, 0.f, 0.5f, fb[k]);
			for(int i = 0; i < N; i++) tick(1, i == 0 ? 1.f : 0.f, 0.f, &yl[i], &yr[i]);
			const float d = 0.00025f * powf(40.f, 0.5f) * FS;
			const int i1 = (int)d, i2 = (int)(2.f * d), i3 = (int)(3.f * d);
			const float e1 = yl[i1] + yl[i1 + 1];
			const float e2 = yl[i2] + yl[i2 + 1] + yl[i2 + 2];
			const float e3 = yl[i3] + yl[i3 + 1] + yl[i3 + 2];
			if(k == 0)
			{
				CHECK(e1 > 0.f && e2 > 0.f && e3 > 0.f, "flg +fbk: repeats keep the sign (%g %g %g)", e1, e2, e3);
				CHECK(e2 < e1 && e3 < e2, "flg +fbk: repeats get quieter (%g %g %g)", e1, e2, e3);
			}
			else
			{
				CHECK(e1 > 0.f && e2 < 0.f && e3 > 0.f, "flg -fbk: repeats flip sign (%g %g %g)", e1, e2, e3);
			}
		}
	}

	/* about as loud as the plain sound on noise, whatever the feedback
	 * (within 4 dB at 100%) */
	{
		const float fbs[3] = { 0.f, 63.f / 127.f, 1.f };
		for(uint8_t f = 0; f < 2; f++)
		for(int k = 0; k < 3; k++)
		{
			if(f) freshFlanger(0.5f, 0.5f, 0.5f, fbs[k]); else freshChorus(0.5f, 0.5f, 0.5f, fbs[k]);
			double ein = 0, eout = 0;
			srand(3);
			for(int i = 0; i < 2 * 44140; i++)
			{
				const float x = 0.5f * noise();
				float l, r;
				tick(f, x, x, &l, &r);
				if(i > 4410) { ein += (double)x * x; eout += (double)l * l; }
			}
			const double db = 10.0 * log10(eout / ein);
			CHECK(db > -4.0 && db < 1.0, "%s %d: level %.1f dB", f ? "flg" : "cho", k, db);
		}
	}

	/* loud noise at the extremes: bounded, no NaN, and quiet again once the
	 * input stops */
	{
		const float settings[][4] = {
			{ 1.f, 1.f, 0.f, 1.f }, { 1.f, 1.f, 0.f, 0.f }, { 0.f, 1.f, 1.f, 1.f },
			{ 0.f, 1.f, 1.f, 0.f }, { 0.5f, 0.5f, 0.5f, 1.f }, { 1.f, 0.f, 0.f, 1.f },
		};
		for(uint8_t f = 0; f < 2; f++)
		for(unsigned s = 0; s < sizeof settings / sizeof settings[0]; s++)
		{
			const float* p = settings[s];
			if(f) freshFlanger(p[0], p[1], p[2], p[3]); else freshChorus(p[0], p[1], p[2], p[3]);
			float peak = 0, tail = 0;
			int bad = 0;
			srand(7);
			for(int i = 0; i < 3 * 44140; i++)
			{
				const float in = (i < 2 * 44140) ? noise() : 0.f;
				float l, r;
				tick(f, in, -in, &l, &r);
				if(isnan(l) || isnan(r)) bad = 1;
				if(i < 2 * 44140) peak = fmaxf(peak, fmaxf(fabsf(l), fabsf(r)));
				else if(i > 2 * 44140 + 22070) tail = fmaxf(tail, fmaxf(fabsf(l), fabsf(r)));
			}
			CHECK(!bad, "%s %u: no NaN", f ? "flg" : "cho", s);
			CHECK(peak < 3.f, "%s %u: bounded (peak %g)", f ? "flg" : "cho", s, peak);
			CHECK(tail < 1e-3f, "%s %u: dies away (tail %g)", f ? "flg" : "cho", s, tail);
		}
	}

	/* settings glide: jumping the manual delay end to end with a tone playing
	 * bends it, with no step anywhere near a click */
	{
		freshFlanger(0.3f, 0.f, 0.f, 0.7f);
		float maxStep = 0, prev = 0, inStep = 0, prevIn = 0;
		for(int i = 0; i < 44140; i++)
		{
			if(i == 11035) ModDelay_setFlanger(&md, 0.3f, 0.f, 1.f, 0.7f);
			if(i == 22070) ModDelay_setFlanger(&md, 0.3f, 0.f, 0.f, 0.15f);
			const float in = 0.5f * sinf(2.f * 3.14159265f * 200.f * (float)i / FS);
			float l, r;
			tick(1, in, in, &l, &r);
			if(i > 0) { maxStep = fmaxf(maxStep, fabsf(l - prev)); inStep = fmaxf(inStep, fabsf(in - prevIn)); }
			prev = l; prevIn = in;
		}
		CHECK(maxStep < 4.f * inStep, "flg: settings glide (largest step %g, the tone's %g)", maxStep, inStep);
	}

	/* reset: the next settings jump instead of gliding */
	{
		freshChorus(0.5f, 0.5f, 0.f, 0.f);
		ModDelay_setChorus(&md, 0.5f, 0.5f, 1.f, 0.f);
		CHECK(md.delay < md.delayTarget * 0.5f, "cho: a change glides (%g -> %g)", md.delay, md.delayTarget);
		memset(buf, 0, sizeof buf);
		ModDelay_reset(&md);
		ModDelay_setFlanger(&md, 0.5f, 0.5f, 1.f, 1.f);
		CHECK(md.delay == md.delayTarget && md.feedback == md.feedbackTarget, "after reset the settings jump");
		CHECK(md.writePtr == 0 && md.phase == 0.f, "reset starts the line and LFO over");
	}

	/* settings out of range (modulation) stay in range */
	{
		freshFlanger(5.f, -3.f, 9.f, -1.f);
		CHECK(md.delayTarget <= 0.0101f * FS && md.depthTarget >= 0.f && md.phaseInc * FS <= 5.2f, "flg: clamped settings");
		freshChorus(-1.f, 4.f, -2.f, 7.f);
		CHECK(md.depthTarget <= 0.5f && md.width <= 0.25f && md.delayTarget >= 0.0019f * FS, "cho: clamped settings");
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
