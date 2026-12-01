/* Host test: Lfi, the lo-fi delay (lofiDelay.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "Soundengine/DSPAudio/FX/lofiDelay.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.f
#define PI 3.14159265f
static lofidelay_sample_t buf[LOFIDELAY_LINE];
static uint32_t hist[LOFIDELAY_HISTORY];
static LofiDelay ld;

static void fresh(float tim, float srt, float ton, float fbk)
{
	memset(buf, 0, sizeof buf);
	LofiDelay_init(&ld, buf, hist, FS);
	LofiDelay_set(&ld, tim, srt, ton, fbk);
}
static float noise(void) { return (float)rand() / (float)RAND_MAX * 2.f - 1.f; }

/* a click longer than the slowest echo sample, so it's always caught */
#define CLICK 20
#define N (3 * 44140)
static float y[N];

/* where the output first goes over a level, from sample `from` on */
static int firstOver(int from, float level)
{
	for(int i = from; i < N; i++) if(fabsf(y[i]) > level) return i;
	return -1;
}

int main(void)
{
	/* the settings' ranges */
	CHECK(fabsf(LofiDelay_rateFor(1.f) - 0.5f) < 1e-6f && fabsf(LofiDelay_rateFor(0.f) - 0.0625f) < 1e-6f, "srt: 22 kHz to 2.8 kHz");
	CHECK(LofiDelay_rateFor(0.3f) < LofiDelay_rateFor(0.6f), "srt goes up with the knob");
	CHECK(fabsf(LofiDelay_timeFor(0.f) - 0.0148f) < 1e-6f && fabsf(LofiDelay_timeFor(1.f) - 1.48f) < 1e-5f, "tim: 15 ms to 1.48 s");
	CHECK(LofiDelay_rateFor(NAN) == 0.0625f && LofiDelay_timeFor(-4.f) == 0.0148f && LofiDelay_rateFor(9.f) == 0.5f, "out of range settings clamp");
	CHECK(LofiDelay_timeFor(1.f) * LofiDelay_rateFor(1.f) * FS <= (float)(LOFIDELAY_LINE - 2), "the longest time fits at the top srt");

	/* silence in, silence out */
	fresh(0.5f, 0.5f, 1.f, 1.f);
	{
		float peak = 0;
		for(int i = 0; i < 44140; i++) peak = fmaxf(peak, fabsf(LofiDelay_tick(&ld, 0.f)));
		CHECK(peak == 0.f, "silence stays silent (%g)", peak);
	}

	/* the first echo comes at tim, the same at every srt, about as loud as
	 * the click (with ton open) */
	{
		const float srts[3] = { 1.f, 0.5f, 0.f };
		const float tims[2] = { 0.3f, 0.9f };
		for(int a = 0; a < 3; a++)
		for(int b = 0; b < 2; b++)
		{
			fresh(tims[b], srts[a], 1.f, 0.f);
			for(int i = 0; i < N; i++) y[i] = LofiDelay_tick(&ld, i < CLICK ? 0.8f : 0.f);
			const float want = LofiDelay_timeFor(tims[b]) * FS;
			const float step = 1.f / LofiDelay_rateFor(srts[a]);	/* one echo sample */
			const int at = firstOver(1, 0.1f);
			CHECK(at > 0 && fabsf((float)at - want) <= 2.f * step + 1.f, "srt %.1f tim %.1f: echo at %d, want %.0f", srts[a], tims[b], at, want);
			float peak = 0;
			for(int i = at; i < at + CLICK && i < N; i++) peak = fmaxf(peak, fabsf(y[i]));
			CHECK(peak > 0.6f && peak <= 0.8f, "srt %.1f: echo level %.2f (click 0.8)", srts[a], peak);
			const int second = firstOver(at + CLICK + 10, 0.01f);
			CHECK(second < 0, "no feedback: one echo only (another at %d)", second);
		}
	}

	/* feedback: repeats every tim, each about fbk times the one before */
	{
		fresh(0.4f, 1.f, 1.f, 0.5f);
		for(int i = 0; i < N; i++) y[i] = LofiDelay_tick(&ld, i < CLICK ? 0.8f : 0.f);
		const int t = (int)(LofiDelay_timeFor(0.4f) * FS);
		float p[3] = { 0, 0, 0 };
		for(int k = 0; k < 3; k++)
			for(int i = (k + 1) * t - 5; i < (k + 1) * t + CLICK + 5 && i < N; i++) p[k] = fmaxf(p[k], fabsf(y[i]));
		CHECK(p[0] > 0.6f && fabsf(p[1] / p[0] - 0.49f) < 0.05f && fabsf(p[2] / p[1] - 0.49f) < 0.05f,
				"repeats %.3f %.3f %.3f (ratio %.2f %.2f, want 0.49)", p[0], p[1], p[2], p[1] / p[0], p[2] / p[1]);
	}

	/* ton: a 5 kHz tone's echo, open and dark */
	{
		float lvl[2];
		const float tons[2] = { 1.f, 0.f };
		for(int k = 0; k < 2; k++)
		{
			fresh(0.2f, 1.f, tons[k], 0.f);
			float e = 0;
			for(int i = 0; i < 44140; i++)
			{
				const float in = (i < 8000) ? 0.5f * sinf(2.f * PI * 5000.f * (float)i / FS) : 0.f;
				const float o = LofiDelay_tick(&ld, in);
				e = fmaxf(e, fabsf(o));
			}
			lvl[k] = e;
		}
		CHECK(lvl[0] > 0.3f && lvl[1] < 0.05f * lvl[0], "ton: 5 kHz echo %.3f open, %.4f dark", lvl[0], lvl[1]);
	}

	/* crunch: at the bottom srt, a 2 kHz tone (above its 1.4 kHz top)
	 * comes back folded down, not at 2 kHz */
	{
		fresh(0.f, 0.f, 1.f, 0.f);
		double s = 0, c = 0, all = 0;
		int n = 0;
		for(int i = 0; i < 44140; i++)
		{
			const float in = 0.5f * sinf(2.f * PI * 2000.f * (float)i / FS);
			const float o = LofiDelay_tick(&ld, in);
			if(i > 4414) { s += o * sinf(2.f * PI * 2000.f * (float)i / FS); c += o * cosf(2.f * PI * 2000.f * (float)i / FS); all += (double)o * o; n++; }
		}
		const double at2k = 2.0 * (s * s + c * c) / ((double)n * n);
		const double total = all / n;
		CHECK(total > 0.05 && at2k < 0.5 * total, "srt 0: a 2 kHz tone folds (%.4f of %.4f left at 2 kHz)", at2k, total);
	}

	/* loud noise, full feedback, every corner: bounded, no NaN, and it dies
	 * away once the input stops */
	{
		const float set[][4] = {
			{ 0.f, 1.f, 1.f, 1.f }, { 0.f, 0.f, 1.f, 1.f }, { 0.f, 0.f, 0.f, 1.f },
			{ 0.2f, 0.5f, 0.5f, 1.f }, { 1.f, 1.f, 1.f, 0.8f },
		};
		for(unsigned k = 0; k < sizeof set / sizeof set[0]; k++)
		{
			fresh(set[k][0], set[k][1], set[k][2], set[k][3]);
			srand(5);
			float peak = 0, tail = 0;
			int bad = 0;
			const int len = (k == 4) ? 36 * 44140 : 12 * 44140;	/* 1.48 s repeats need longer to fade */
			for(int i = 0; i < len; i++)
			{
				const float in = (i < 44140) ? 2.f * noise() : 0.f;
				const float o = LofiDelay_tick(&ld, in);
				if(isnan(o)) bad = 1;
				peak = fmaxf(peak, fabsf(o));
				if(i > len - 44140) tail = fmaxf(tail, fabsf(o));
			}
			CHECK(!bad, "setting %u: no NaN", k);
			CHECK(peak <= 1.f, "setting %u: never over full scale (%g)", k, peak);
			CHECK(tail < 0.01f, "setting %u: dies away (%g)", k, tail);
		}
	}

	/* turning tim bends the echoes: the time moves by at most 0.75 samples
	 * per sample (the memory never runs backwards), then arrives */
	{
		fresh(0.f, 1.f, 1.f, 0.5f);
		float worst = 0, prev = ld.time;
		int ok1 = 0;
		for(int i = 0; i < 7 * 44140; i++)
		{
			if(i == 1000) LofiDelay_set(&ld, 1.f, 1.f, 1.f, 0.5f);			/* shortest to longest */
			if(i == 4 * 44140)
			{
				ok1 = fabsf(ld.time - LofiDelay_timeFor(1.f) * FS) < 1.f;
				LofiDelay_set(&ld, 0.f, 0.f, 1.f, 0.5f);					/* and back, srt down too */
			}
			LofiDelay_tick(&ld, 0.3f * sinf((float)i * 0.01f));
			worst = fmaxf(worst, fabsf(ld.time - prev));
			prev = ld.time;
		}
		CHECK(worst <= LOFIDELAY_MAX_SLEW + 5e-3f && worst > 0.7f, "bends at most %.2f per sample (%.4f)", LOFIDELAY_MAX_SLEW, worst);
		CHECK(ok1, "arrives at the long time");
		CHECK(fabsf(ld.time - LofiDelay_timeFor(0.f) * FS) < 1.f, "and back at the short one (%.1f)", ld.time);
	}

	/* turning srt doesn't move the echoes already in the memory: a 1 kHz
	 * burst recorded at the top srt comes back on time and in tune after srt
	 * went to the bottom */
	{
		fresh(0.6f, 1.f, 1.f, 0.f);
		const float t = LofiDelay_timeFor(0.6f) * FS;
		const int burst = 4410;
		for(int i = 0; i < N; i++)
		{
			if(i == burst + 100) LofiDelay_set(&ld, 0.6f, 0.f, 1.f, 0.f);
			const float in = (i < burst) ? 0.5f * sinf(2.f * PI * 1000.f * (float)i / FS) : 0.f;
			y[i] = LofiDelay_tick(&ld, in);
		}
		const int at = firstOver(1, 0.05f);
		CHECK(abs(at - (int)t) <= 4, "the echo is on time (%d, want %.0f)", at, t);
		/* in tune: most of the echo is at 1 kHz */
		double s1 = 0, c1 = 0, all = 0;
		const int from = (int)t + 400, to = (int)t + burst - 400;
		for(int i = from; i < to; i++)
		{
			const float ph = 2.f * PI * 1000.f * (float)i / FS;
			s1 += y[i] * sinf(ph); c1 += y[i] * cosf(ph); all += (double)y[i] * y[i];
		}
		const int m = to - from;
		const double at1k = 2.0 * (s1 * s1 + c1 * c1) / ((double)m * m);
		CHECK(at1k > 0.9 * all / m, "the echo is still at 1 kHz (%.4f of %.4f)", at1k, all / m);
		/* and after it, the new echoes are recorded at the bottom srt */
		CHECK(ld.rate < 0.07f, "new echoes at the bottom srt (%.3f)", ld.rate);
	}

	/* reset: the next settings jump */
	{
		fresh(0.f, 1.f, 1.f, 0.f);
		LofiDelay_set(&ld, 1.f, 0.f, 1.f, 0.f);
		CHECK(ld.rate > 0.4f && ld.time < 0.1f * ld.timeTarget, "a change glides");
		memset(buf, 0, sizeof buf);
		LofiDelay_reset(&ld);
		LofiDelay_set(&ld, 1.f, 0.f, 1.f, 0.f);
		CHECK(ld.rate == ld.rateTarget && ld.time == ld.timeTarget, "after reset the settings jump");
		CHECK(ld.now == 0 && ld.writePos == 0 && ld.toneState == 0.f, "and the memory starts over");
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
