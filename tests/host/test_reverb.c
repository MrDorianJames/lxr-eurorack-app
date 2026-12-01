/* Host test: the Clouds reverb core (cloudsReverb.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "Soundengine/DSPAudio/FX/cloudsReverb.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.f
static reverb_sample_t buf[CLOUDSREVERB_BUFFER_SIZE];
static CloudsReverb rv;

static void fresh(float pre, float dif, float ton, float dec)
{
	memset(buf, 0, sizeof buf);
	CloudsReverb_init(&rv, buf, FS);
	CloudsReverb_setPredelay(&rv, pre);
	CloudsReverb_setDiffusion(&rv, dif);
	CloudsReverb_setTone(&rv, ton);
	CloudsReverb_setDecay(&rv, dec);
	CloudsReverb_reset(&rv);	/* predelay starts at its setting, no glide */
}
/* energy of the impulse response between two times (seconds) */
static double tailEnergy(float dec, float from, float to)
{
	fresh(0.f, 0.7f, 0.7f, dec);
	double e = 0;
	const int n = (int)(to * FS);
	for(int i = 0; i < n; i++)
	{
		float l, r;
		CloudsReverb_tick(&rv, i == 0 ? 1.f : 0.f, &l, &r);
		if(i >= (int)(from * FS)) e += (double)l * l + (double)r * r;
	}
	return e;
}

int main(void)
{
	/* ================= reverb ================= */
	/* silence in, silence out */
	fresh(0.f, 0.7f, 0.7f, 0.5f);
	{
		float peak = 0;
		for(int i = 0; i < 44140; i++) { float l, r; CloudsReverb_tick(&rv, 0.f, &l, &r); peak = fmaxf(peak, fmaxf(fabsf(l), fabsf(r))); }
		CHECK(peak == 0.f, "silence stays silent (%g)", peak);
	}

	/* an impulse rings, then dies away */
	{
		const double early = tailEnergy(0.5f, 0.0f, 0.3f);
		const double late  = tailEnergy(0.5f, 1.5f, 2.0f);
		CHECK(early > 1e-4, "impulse gives a reverb (%g)", early);
		CHECK(late < early * 0.01, "and decays (early %g, late %g)", early, late);
	}
	/* decay: longer tail at higher settings */
	{
		const double shortTail = tailEnergy(0.f, 0.8f, 1.3f);
		const double midTail   = tailEnergy(0.5f, 0.8f, 1.3f);
		const double longTail  = tailEnergy(1.f, 0.8f, 1.3f);
		CHECK(longTail > midTail * 3 && midTail > shortTail * 3, "decay knob (short %g mid %g long %g)", shortTail, midTail, longTail);
		/* even the longest decay dies away */
		const double veryLate = tailEnergy(1.f, 9.f, 10.f);
		CHECK(veryLate < longTail * 0.01, "long decay still dies away (%g)", veryLate);
	}

	/* predelay: nothing comes out until it has passed */
	{
		fresh(1.f, 0.7f, 0.7f, 0.5f);	/* 0.2 s */
		int first = -1;
		for(int i = 0; i < 20000; i++)
		{
			float l, r;
			CloudsReverb_tick(&rv, i == 0 ? 1.f : 0.f, &l, &r);
			if(first < 0 && (fabsf(l) > 1e-6f || fabsf(r) > 1e-6f)) first = i;
		}
		CHECK(first >= (int)(0.2f * FS) - 2 && first <= (int)(0.2f * FS) + 2, "0.2 s predelay: first output at %d samples (expected %d)", first, (int)(0.2f * FS));
		fresh(0.f, 0.7f, 0.7f, 0.5f);
		first = -1;
		for(int i = 0; i < 100; i++) { float l, r; CloudsReverb_tick(&rv, i == 0 ? 1.f : 0.f, &l, &r); if(first < 0 && (l != 0.f || r != 0.f)) first = i; }
		CHECK(first == 0, "no predelay: output straight away (%d)", first);
	}

	/* stereo: the two sides are different */
	{
		fresh(0.f, 0.7f, 0.7f, 0.7f);
		double ll = 0, rr = 0, lr = 0;
		srand(1);
		for(int i = 0; i < 88280; i++)
		{
			float l, r;
			const float in = (i < 2000) ? ((float)rand() / RAND_MAX * 2.f - 1.f) : 0.f;
			CloudsReverb_tick(&rv, in, &l, &r);
			if(i > 4000) { ll += (double)l * l; rr += (double)r * r; lr += (double)l * r; }
		}
		const double corr = lr / sqrt(ll * rr);
		CHECK(fabs(corr) < 0.5, "left and right are decorrelated (%f)", corr);
	}

	/* tone: dark keeps less of the highs than bright */
	{
		double hf[2], all[2];
		for(int t = 0; t < 2; t++)
		{
			fresh(0.f, 0.7f, t ? 1.f : 0.f, 0.6f);
			float prev = 0; hf[t] = all[t] = 0;
			for(int i = 0; i < 44140; i++)
			{
				float l, r;
				CloudsReverb_tick(&rv, i == 0 ? 1.f : 0.f, &l, &r);
				if(i > 2000) { hf[t] += (double)(l - prev) * (l - prev); all[t] += (double)l * l; }
				prev = l;
			}
		}
		CHECK(hf[0] / all[0] < hf[1] / all[1] * 0.7, "dark tail has less highs (%f vs %f)", hf[0] / all[0], hf[1] / all[1]);
	}

	/* stays bounded with loud noise and every setting at maximum */
	{
		fresh(1.f, 1.f, 1.f, 1.f);
		srand(2);
		float peak = 0; int finite = 1;
		for(int i = 0; i < (int)(10 * FS); i++)
		{
			float l, r;
			CloudsReverb_tick(&rv, (float)rand() / RAND_MAX * 4.f - 2.f, &l, &r);
			if(!isfinite(l) || !isfinite(r)) finite = 0;
			peak = fmaxf(peak, fmaxf(fabsf(l), fabsf(r)));
		}
		CHECK(finite, "output stays finite");
		CHECK(peak <= 16.01f, "output bounded (peak %f)", peak);
		/* and comes back down once the input stops (about 13 s for 60 dB) */
		double first = 0, last = 0;
		for(int i = 0; i < (int)(14 * FS); i++)
		{
			float l, r; CloudsReverb_tick(&rv, 0.f, &l, &r);
			if(i < (int)FS) first += (double)l * l;
			if(i > (int)(13 * FS)) last += (double)l * l;
		}
		CHECK(last < first * 1e-4, "loud input dies away afterwards (first second %g, 14th %g)", first, last);
	}

	/* the LFOs stay in 0..1 (Clouds' cosine oscillator) */
	{
		fresh(0.f, 0.7f, 0.7f, 0.5f);
		float lo = 1, hi = 0;
		for(int i = 0; i < (int)(20 * FS); i++)
		{
			float l, r; CloudsReverb_tick(&rv, 0.f, &l, &r);
			for(int k = 0; k < 2; k++) { lo = fminf(lo, rv.lfoValue[k]); hi = fmaxf(hi, rv.lfoValue[k]); }
		}
		CHECK(lo >= -0.01f && hi <= 1.01f && hi - lo > 0.9f, "LFO range %f..%f", lo, hi);
	}

	/* reset: quiet again */
	{
		fresh(0.f, 0.7f, 0.7f, 1.f);
		for(int i = 0; i < 1000; i++) { float l, r; CloudsReverb_tick(&rv, 1.f, &l, &r); }
		memset(buf, 0, sizeof buf);
		CloudsReverb_reset(&rv);
		float peak = 0;
		for(int i = 0; i < 1000; i++) { float l, r; CloudsReverb_tick(&rv, 0.f, &l, &r); peak = fmaxf(peak, fabsf(l) + fabsf(r)); }
		CHECK(peak == 0.f, "cleared buffer + reset is silent (%g)", peak);
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails ? 1 : 0;
}
