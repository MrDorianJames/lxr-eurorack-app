/* Host test: note divisions for the tempo-synced delay (delaySync.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "Soundengine/DSPAudio/FX/delaySync.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS		44140.f			/* REAL_FS */
#define MAXS	(0x7FFF - 2)	/* FX_BUFFER_SIZE - 2 */

int main(void)
{
	/* ---- the knob range covers every division, in order, none skipped */
	uint8_t prev = 0;
	int count[DELAYSYNC_NUM_DIVISIONS] = {0};
	for(int v = 0; v <= 127; v++)
	{
		const uint8_t d = delaySync_division((uint8_t)v);
		CHECK(d < DELAYSYNC_NUM_DIVISIONS, "value %d: division %u", v, d);
		CHECK(d == prev || d == prev + 1, "value %d jumps from %u to %u", v, prev, d);
		prev = d; count[d]++;
	}
	CHECK(delaySync_division(0) == 0 && delaySync_division(127) == DELAYSYNC_NUM_DIVISIONS - 1, "ends");
	for(int d = 0; d < DELAYSYNC_NUM_DIVISIONS; d++)
	{
		CHECK(count[d] >= 128 / DELAYSYNC_NUM_DIVISIONS && count[d] <= 128 / DELAYSYNC_NUM_DIVISIONS + 1, "division %d gets %d knob values", d, count[d]);
		CHECK(delaySync_division(delaySync_value((uint8_t)d)) == d, "division %d round trip", d);
		CHECK(delaySync_value((uint8_t)d) <= 127, "value in range");
	}
	CHECK(delaySync_division(200) == DELAYSYNC_NUM_DIVISIONS - 1, "out of range value");

	/* ---- the encoder steps one division at a time, stopping at the ends */
	CHECK(delaySync_division(delaySync_step(0, 1)) == 1, "step up");
	CHECK(delaySync_division(delaySync_step(delaySync_value(5), -1)) == 4, "step down");
	CHECK(delaySync_division(delaySync_step(127, 1)) == DELAYSYNC_NUM_DIVISIONS - 1, "stops at 2d");
	CHECK(delaySync_division(delaySync_step(3, -5)) == 0, "stops at 1/32");
	for(int v = 0; v <= 127; v++)
	{
		const uint8_t d = delaySync_division((uint8_t)v);
		const uint8_t up = delaySync_division(delaySync_step((uint8_t)v, 1));
		CHECK(up == (d + 1 < DELAYSYNC_NUM_DIVISIONS ? d + 1 : d), "value %d: step up from %u gives %u", v, d, up);
	}

	/* ---- lengths: shortest first, the right note values */
	for(int d = 1; d < DELAYSYNC_NUM_DIVISIONS; d++)
		CHECK(delaySync_beats((uint8_t)d) > delaySync_beats((uint8_t)(d - 1)), "division %d longer than %d", d, d - 1);
	CHECK(fabsf(delaySync_beats(5) - 0.5f) < 1e-6f && fabsf(delaySync_beats(8) - 1.f) < 1e-6f, "1/8 and 1/4");
	CHECK(fabsf(delaySync_beats(7) - 0.75f) < 1e-6f && fabsf(delaySync_beats(1) - 1.f/6.f) < 1e-6f, "dotted 1/8 and 1/16 triplet");
	CHECK(fabsf(delaySync_beats(9) - 1.5f) < 1e-6f && fabsf(delaySync_beats(10) - 2.f) < 1e-6f && fabsf(delaySync_beats(11) - 3.f) < 1e-6f, "dotted 1/4, 1/2 and dotted 1/2");

	/* ---- samples at a tempo */
	float s = delaySync_samples(5, 120.f, FS, MAXS);		/* 1/8 at 120: 0.25 s */
	CHECK(fabsf(s - 0.25f * FS) < 0.5f, "1/8 at 120 BPM: %.1f samples", s);
	s = delaySync_samples(8, 120.f, FS, MAXS);				/* 1/4 at 120: 0.5 s, fits */
	CHECK(fabsf(s - 0.5f * FS) < 0.5f, "1/4 at 120 BPM fits: %.1f", s);
	s = delaySync_samples(8, 82.f, FS, MAXS);				/* 0.732 s still fits */
	CHECK(fabsf(s - 60.f / 82.f * FS) < 0.5f, "1/4 at 82 BPM fits: %.1f", s);
	s = delaySync_samples(8, 80.f, FS, MAXS);				/* 0.75 s doesn't: 1/8 */
	CHECK(fabsf(s - 0.375f * FS) < 0.5f, "1/4 at 80 BPM plays as 1/8: %.1f", s);
	s = delaySync_samples(8, 40.f, FS, MAXS);				/* 1.5 s: 1/16 */
	CHECK(fabsf(s - 0.375f * FS) < 0.5f && s <= MAXS, "1/4 at 40 BPM plays as 1/16: %.1f", s);
	s = delaySync_samples(7, 60.f, FS, MAXS);				/* dotted 1/8 at 60: 0.75 s -> 0.375 */
	CHECK(fabsf(s - 0.375f * FS) < 0.5f, "dotted 1/8 at 60 BPM halves: %.1f", s);
	s = delaySync_samples(0, 240.f, FS, MAXS);				/* 1/32 at 240: 31 ms */
	CHECK(fabsf(s - 0.03125f * FS) < 0.5f, "1/32 at 240 BPM: %.1f", s);
	for(int d = 0; d < DELAYSYNC_NUM_DIVISIONS; d++)
		for(int bpm = 40; bpm <= 240; bpm++)
		{
			s = delaySync_samples((uint8_t)d, (float)bpm, FS, MAXS);
			CHECK(s >= 1.f && s <= MAXS, "division %d at %d BPM: %.1f samples", d, bpm, s);
		}
	CHECK(delaySync_samples(5, 0.f, FS, MAXS) > 0.f, "no tempo: still a delay");

	/* ---- names: up to 3 chars, the LFO page's style */
	const char *expect[DELAYSYNC_NUM_DIVISIONS] = { "32", "24", "16", "12", "16d", "1/8", "1/6", "8d", "1/4", "4d", "1/2", "2d" };
	for(int d = 0; d < DELAYSYNC_NUM_DIVISIONS; d++)
	{
		CHECK(!strcmp(delaySync_name((uint8_t)d), expect[d]), "name %d: %s", d, delaySync_name((uint8_t)d));
		CHECK(strlen(delaySync_name((uint8_t)d)) <= 3, "name %d fits", d);
	}

	/* ---- half rate (r29): the memory holds twice as long, so a division
	 * plays its real length down to about 41 BPM */
	{
		const float half = 2.f * MAXS;
		float t = delaySync_samples(8, 80.f, FS, half);
		CHECK(fabsf(t - 0.75f * FS) < 0.5f, "1/4 at 80 BPM: real length at half rate (%.1f)", t);
		CHECK(delaySync_needsHalfRate(t, MAXS, 0), "1/4 at 80 BPM needs the half rate");
		t = delaySync_samples(8, 41.f, FS, half);
		CHECK(fabsf(t - 60.f / 41.f * FS) < 0.5f && delaySync_needsHalfRate(t, MAXS, 0), "1/4 at 41 BPM: real length (%.1f)", t);
		t = delaySync_samples(8, 40.f, FS, half);
		CHECK(fabsf(t - 0.75f * FS) < 0.5f && delaySync_needsHalfRate(t, MAXS, 0), "1/4 at 40 BPM: halves to 1/8, at half rate (%.1f)", t);
		t = delaySync_samples(8, 120.f, FS, half);
		CHECK(!delaySync_needsHalfRate(t, MAXS, 0), "1/4 at 120 BPM: full rate");
		t = delaySync_samples(5, 50.f, FS, half);
		CHECK(!delaySync_needsHalfRate(t, MAXS, 0), "1/8 at 50 BPM fits at full rate (%.1f)", t);
		t = delaySync_samples(7, 55.f, FS, half);
		CHECK(fabsf(t - 0.75f * 60.f / 55.f * FS) < 0.5f && delaySync_needsHalfRate(t, MAXS, 0), "dotted 1/8 at 55 BPM: real length at half rate");

		/* 3% hysteresis: a wobbly clock round 81 BPM doesn't keep switching */
		t = delaySync_samples(8, 82.f, FS, half);
		CHECK(!delaySync_needsHalfRate(t, MAXS, 0), "82 BPM from full rate: stays full");
		CHECK(delaySync_needsHalfRate(t, MAXS, 1), "82 BPM from half rate: stays half");
		t = delaySync_samples(8, 84.f, FS, half);
		CHECK(!delaySync_needsHalfRate(t, MAXS, 1), "84 BPM: back to full rate");
		t = delaySync_samples(8, 80.7f, FS, half);	/* the limit is 80.8 BPM */
		CHECK(delaySync_needsHalfRate(t, MAXS, 0), "80.7 BPM from full: half");
	}

	/* ---- r34: Tdl's own memory holds 65534 samples at full rate (1.48 s),
	 * twice that at half rate */
	{
		const float cap = 65534.f, half = 2.f * cap;
		float t = delaySync_samples(11, 122.f, FS, half);
		CHECK(fabsf(t - 3.f * 60.f / 122.f * FS) < 0.5f && !delaySync_needsHalfRate(t, cap, 0), "2d at 122 BPM: full rate (%.1f)", t);
		t = delaySync_samples(11, 121.f, FS, half);
		CHECK(fabsf(t - 3.f * 60.f / 121.f * FS) < 0.5f && delaySync_needsHalfRate(t, cap, 0), "2d at 121 BPM: half rate (%.1f)", t);
		t = delaySync_samples(11, 61.f, FS, half);
		CHECK(fabsf(t - 3.f * 60.f / 61.f * FS) < 0.5f, "2d at 61 BPM: real length at half rate (%.1f)", t);
		t = delaySync_samples(11, 60.f, FS, half);
		CHECK(fabsf(t - 1.5f * FS) < 0.5f, "2d at 60 BPM: plays half as long, on the beat (%.1f)", t);
		t = delaySync_samples(10, 81.f, FS, half);
		CHECK(fabsf(t - 2.f * 60.f / 81.f * FS) < 0.5f && !delaySync_needsHalfRate(t, cap, 0), "1/2 at 81 BPM: full rate (%.1f)", t);
		t = delaySync_samples(10, 41.f, FS, half);
		CHECK(fabsf(t - 2.f * 60.f / 41.f * FS) < 0.5f && delaySync_needsHalfRate(t, cap, 0), "1/2 at 41 BPM: half rate (%.1f)", t);
		t = delaySync_samples(9, 61.f, FS, half);
		CHECK(fabsf(t - 1.5f * 60.f / 61.f * FS) < 0.5f && !delaySync_needsHalfRate(t, cap, 0), "4d at 61 BPM: full rate (%.1f)", t);
		t = delaySync_samples(8, 41.f, FS, half);
		CHECK(!delaySync_needsHalfRate(t, cap, 0), "1/4 at 41 BPM: full rate now (%.1f)", t);
		for(int d = 0; d < DELAYSYNC_NUM_DIVISIONS; d++)
			for(int bpm = 20; bpm <= 300; bpm++)
			{
				t = delaySync_samples((uint8_t)d, (float)bpm, FS, half);
				CHECK(t >= 1.f && t <= half, "division %d at %d BPM: %.1f samples", d, bpm, t);
			}
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails ? 1 : 0;
}
