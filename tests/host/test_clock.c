/* Host test: tempo from a clock or a steady drum (clockSync.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "globalMix.h"
#include "clockSync.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)
#define NEAR(bpm, want, tol) CHECK(fabsf((bpm) - (want)) <= (tol), "bpm %.2f, expected %.2f +-%.2f", (double)(bpm), (double)(want), (double)(tol))

void preset_sendParameter(uint16_t idx) { (void)idx; }	/* globalMix.c links to it */

static uint32_t rngState = 1234567;
static int jitter(int maxMs) { rngState = rngState * 1103515245u + 12345u; return (int)((rngState >> 16) % (unsigned)(2 * maxMs + 1)) - maxMs; }

static void use(uint8_t src, uint8_t rate)
{
	globalMix_setDefaults();
	globalMix.clockSrc = src;
	globalMix.clockRate = rate;
	clockSync_restart();
}
/* n pulses every 'ms' (float) from t, with +-j ms jitter; returns the time after */
static double beats(double t, int n, double ms, int j)
{
	for(int i = 0; i < n; i++) { clockSync_pulse((uint32_t)(t + jitter(j) + 0.5)); t += ms; }
	return t;
}

int main(void)
{
	double t = 100000;

	/* 1. no source: the tempo set by hand, pulses ignored */
	use(CLOCK_SRC_OFF, CLOCK_RATE_4TH);
	globalMix.clockBpm = 97;
	beats(t, 10, 500, 0);
	NEAR(clockSync_bpm(), 97, 0.01f);
	CHECK(!clockSync_hasTempo() && !clockSync_pulseSeen((uint32_t)t), "nothing measured without a source");
	globalMix.clockBpm = 7;   NEAR(clockSync_bpm(), 120, 0.01f);   /* out of range -> default */

	/* 2. quarters at 120: locks after 3 equal intervals */
	use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
	t = beats(t, 3, 500, 0);
	CHECK(!clockSync_hasTempo(), "not yet after 2 intervals");
	t = beats(t, 1, 500, 0);
	CHECK(clockSync_hasTempo(), "locked after 3 intervals");
	NEAR(clockSync_bpm(), 120, 0.01f);

	/* 3. a loose clock (+-2 ms) is smoothed */
	use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
	t = beats(t + 5000, 40, 500, 2);
	NEAR(clockSync_bpm(), 120, 0.4f);

	/* 4. 16ths at 128 bpm (117.19 ms) with ms rounding */
	use(CLOCK_SRC_CV1, CLOCK_RATE_16TH);
	t = beats(t + 5000, 60, 60000.0 / 128 / 4, 1);
	NEAR(clockSync_bpm(), 128, 0.6f);

	/* 5. 24 ppqn at 100 bpm (25 ms) with +-1 ms jitter */
	use(CLOCK_SRC_CV1, CLOCK_RATE_24PPQ);
	t = beats(t + 5000, 400, 25, 1);
	NEAR(clockSync_bpm(), 100, 1.0f);

	/* 5b. a pattern with gaps from the very first hit doesn't lock on yet
	 * (it could be a kick with off-beats; locking on would guess wrong) */
	use(CLOCK_SRC_TRIG1, CLOCK_RATE_4TH);
	t += 5000;
	for(int i = 0; i < 12; i++) { if(i % 3 != 2) clockSync_triggerInput(0, (uint32_t)t); t += 500; }
	CHECK(!clockSync_hasTempo(), "uneven start: not locked yet");

	/* 6. a drum with missing hits: quarters at 120, every 3rd and 7th hit missing */
	use(CLOCK_SRC_TRIG1, CLOCK_RATE_4TH);
	t += 5000;
	for(int i = 0; i < 4; i++) { clockSync_triggerInput(0, (uint32_t)t); t += 500; }   /* a few even hits to lock on */
	for(int i = 0; i < 64; i++) { if(i % 3 != 2 && i % 7 != 6) clockSync_triggerInput(0, (uint32_t)(t + jitter(1))); t += 500; }
	NEAR(clockSync_bpm(), 120, 0.5f);

	/* 7. extra hits: an 8th off-beat and a ghost note now and then */
	use(CLOCK_SRC_TRIG1, CLOCK_RATE_4TH);
	t += 5000;
	for(int i = 0; i < 4; i++) { clockSync_triggerInput(0, (uint32_t)t); t += 500; }   /* a few even hits to lock on */
	for(int i = 0; i < 64; i++)
	{
		clockSync_triggerInput(0, (uint32_t)t);
		if(i % 2) clockSync_triggerInput(0, (uint32_t)(t + 250));
		if(i % 5 == 0) clockSync_triggerInput(0, (uint32_t)(t + 375));
		t += 500;
	}
	NEAR(clockSync_bpm(), 120, 0.5f);

	/* 8. a short 16th roll (8 hits) on a quarter source isn't a new tempo */
	t = beats(t, 8, 125, 0);                 /* two beats of 16ths, then back on the beat */
	t = beats(t, 8, 500, 0);
	NEAR(clockSync_bpm(), 120, 1.0f);

	/* 9. tempo change 120 -> 100: taken within a few beats */
	use((CLOCK_SRC_CV1 + 1), CLOCK_RATE_4TH);
	t = beats(t + 5000, 16, 500, 0);
	t = beats(t, 6, 600, 0);
	NEAR(clockSync_bpm(), 100, 1.0f);
	/* small drift 100 -> 103 is simply followed */
	t = beats(t, 30, 60000.0 / 103, 0);
	NEAR(clockSync_bpm(), 103, 0.5f);

	/* 10. tempo doubles (a real change, not a roll): takes 12 steady hits */
	use((CLOCK_SRC_CV1 + 1), CLOCK_RATE_4TH);
	t = beats(t + 5000, 16, 500, 0);
	t = beats(t, 6, 250, 0);
	NEAR(clockSync_bpm(), 120, 1.0f);
	t = beats(t, 10, 250, 0);
	NEAR(clockSync_bpm(), 240, 1.0f);

	/* 11. the clock stops: the tempo stays; it starts again at another tempo */
	use(CLOCK_SRC_CV1, CLOCK_RATE_8TH);
	t = beats(t + 5000, 20, 250, 0);
	NEAR(clockSync_bpm(), 120, 0.2f);
	t += 10000;
	NEAR(clockSync_bpm(), 120, 0.2f);
	t = beats(t, 8, 60000.0 / 90 / 2, 0);
	NEAR(clockSync_bpm(), 90, 1.0f);

	/* 12. changing source keeps the last tempo until the new one locks */
	globalMix.clockSrc = (CLOCK_SRC_CV1 + 2); clockSync_restart();
	CHECK(!clockSync_hasTempo(), "new source not measured yet");
	NEAR(clockSync_bpm(), 90, 1.0f);
	globalMix.clockSrc = CLOCK_SRC_OFF;
	NEAR(clockSync_bpm(), 120, 0.01f);   /* off: the tempo set by hand */

	/* 13. trigger inputs: only the selected one counts */
	use(CLOCK_SRC_TRIG1 + 6, CLOCK_RATE_16TH);  /* tr7, the open hat input */
	t += 5000;
	for(int i = 0; i < 20; i++) { clockSync_triggerInput(6, (uint32_t)t); clockSync_triggerInput(2, (uint32_t)(t + 30)); t += 125; }
	NEAR(clockSync_bpm(), 120, 0.2f);
	CHECK(!clockSync_isAccentClock(5), "a trigger source leaves accents alone");

	/* 14. accent input: edges every ms poll; that voice's accents are off */
	use(CLOCK_SRC_ACC1 + 1, CLOCK_RATE_4TH);  /* ac2 */
	CHECK(clockSync_polledAccent() == 1 && clockSync_polledCv() == -1, "poll accent 2");
	CHECK(clockSync_isAccentClock(1) && !clockSync_isAccentClock(0), "accent 2 is the clock");
	{
		uint32_t ms = (uint32_t)t + 5000;
		for(int i = 0; i < 6000; i++, ms++) clockSync_accentSample((i % 500) < 10, ms);   /* 10 ms pulse every 500 ms */
		NEAR(clockSync_bpm(), 120, 0.2f);
		t = ms;
	}

	/* 15. CV input: a 0..8 V-ish clock with noise; any level range works */
	use(CLOCK_SRC_CV1 + 3, CLOCK_RATE_16TH);    /* cv4 */
	CHECK(clockSync_polledCv() == 3 && clockSync_polledAccent() == -1, "poll cv4");
	{
		uint32_t ms = (uint32_t)t + 5000;
		for(int i = 0; i < 4000; i++, ms++)
		{
			const int high = (i % 125) < 15;        /* 16ths at 120 */
			clockSync_cvSample((uint16_t)((high ? 3200 : 400) + jitter(25)), ms);
		}
		NEAR(clockSync_bpm(), 120, 0.3f);
		/* a clock that sits high (5..10 V) still works */
		use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
		for(int i = 0; i < 4000; i++, ms++) clockSync_cvSample((uint16_t)(((i % 600) < 20 ? 4000 : 2200) + jitter(25)), ms);
		NEAR(clockSync_bpm(), 100, 0.3f);
		/* a slowly moving CV (an LFO, not a clock) with a small swing: no pulses */
		use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
		for(int i = 0; i < 4000; i++, ms++) clockSync_cvSample((uint16_t)(2000 + 100 * sinf(i * 0.01f) + jitter(20)), ms);
		CHECK(!clockSync_hasTempo(), "small CV wobble isn't a clock");
		t = ms;
	}

	/* 16. one pulse with contact bounce counts once */
	use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
	t += 5000;
	for(int i = 0; i < 10; i++) { clockSync_pulse((uint32_t)t); clockSync_pulse((uint32_t)t + 2); t += 500; }
	NEAR(clockSync_bpm(), 120, 0.1f);

	/* 17. pulse marker and tempo-change flag */
	CHECK(clockSync_pulseSeen((uint32_t)t - 500 + 50), "marker right after a pulse");
	CHECK(!clockSync_pulseSeen((uint32_t)t - 500 + 150), "and gone after 100 ms");
	clockSync_takeTempoChanged();
	CHECK(!clockSync_takeTempoChanged(), "no change -> no update");
	t = beats(t, 6, 600, 0);
	CHECK(clockSync_takeTempoChanged() && !clockSync_takeTempoChanged(), "changed once");

	/* 18. labels */
	CHECK(!strcmp(clockSync_srcLabel(0), "off") && !strcmp(clockSync_srcLabel(5), "cv5") && !strcmp(clockSync_srcLabel(12), "tr7")
		&& !strcmp(clockSync_srcLabel(18), "ac6") && !strcmp(clockSync_srcLabel(99), "off"), "source labels");
	CHECK(!strcmp(clockSync_rateLabel(2), "16") && !strcmp(clockSync_rateLabel(3), "24p"), "rate labels");

	/* 19. beats for the EDIT LED: one per quarter note */
	{
		/* pulses one at a time; which of them were beats, as a string of 0/1 */
		#define BEATS(n, ms, out) do { for(int i_ = 0; i_ < (n); i_++) { clockSync_pulse((uint32_t)(t + 0.5)); t += (ms); out[i_] = clockSync_takeBeat() ? '1' : '0'; } out[n] = 0; } while(0)
		char b[64];

		use(CLOCK_SRC_OFF, CLOCK_RATE_4TH);
		BEATS(8, 500, b); CHECK(!strcmp(b, "00000000"), "no source: no beats (%s)", b);

		use(CLOCK_SRC_CV1, CLOCK_RATE_4TH);
		t += 5000; BEATS(8, 500, b); CHECK(!strcmp(b, "11111111"), "quarters: every pulse (%s)", b);

		use(CLOCK_SRC_CV1, CLOCK_RATE_16TH);
		t += 5000; BEATS(16, 125, b); CHECK(!strcmp(b, "1000100010001000"), "16ths: every 4th, from the first (%s)", b);

		use(CLOCK_SRC_CV1, CLOCK_RATE_8TH);
		t += 5000; BEATS(8, 250, b); CHECK(!strcmp(b, "10101010"), "8ths: every 2nd (%s)", b);

		use(CLOCK_SRC_CV1, CLOCK_RATE_24PPQ);
		t += 5000; BEATS(48, 500.0 / 24, b);
		CHECK(b[0] == '1' && b[24] == '1' && strchr(b + 1, '1') == b + 24 && !strchr(b + 25, '1'), "24 ppqn: every 24th (%s)", b);

		/* a drum on the 16ths: a missing hit still keeps count, a fill
		 * between hits doesn't count */
		use(CLOCK_SRC_TRIG1, CLOCK_RATE_16TH);
		t += 5000; BEATS(8, 125, b);						/* locked on: beats at pulses 1 and 5 */
		CHECK(!strcmp(b, "10001000"), "drum 16ths (%s)", b);
		clockSync_pulse((uint32_t)(t + 0.5)); t += 250;	/* 9th hit, then the 10th is missing */
		CHECK(clockSync_takeBeat(), "9th hit is a beat");
		clockSync_pulse((uint32_t)(t + 0.5)); t += 125;	/* 11th */
		clockSync_pulse((uint32_t)(t + 0.5 - 60));		/* a fill halfway to the 12th */
		CHECK(!clockSync_takeBeat(), "no beat on 11th or the fill");
		clockSync_pulse((uint32_t)(t + 0.5)); t += 125;	/* 12th */
		CHECK(!clockSync_takeBeat(), "12th is no beat");
		clockSync_pulse((uint32_t)(t + 0.5)); t += 125;	/* 13th */
		CHECK(clockSync_takeBeat(), "13th is the next beat");
		/* the beat's own hit missing: no flash for that beat, the next is in time */
		BEATS(3, 125, b);									/* 14 15 16 */
		t += 125;											/* 17th missing */
		BEATS(4, 125, b); CHECK(!strcmp(b, "0001"), "missing beat hit: next beat on the 21st (%s)", b);

		/* the clock stops and starts again: the first pulse is a beat */
		use(CLOCK_SRC_CV1, CLOCK_RATE_16TH);
		t += 5000; BEATS(6, 125, b);
		t += 4000; BEATS(5, 125, b); CHECK(!strcmp(b, "10001"), "restart: counts from the first pulse (%s)", b);

		/* a new source or rate starts over too */
		BEATS(2, 125, b);
		globalMix.clockRate = CLOCK_RATE_4TH; clockSync_restart();
		BEATS(2, 500, b); CHECK(!strcmp(b, "11"), "after a rate change (%s)", b);
		CHECK(!clockSync_takeBeat(), "a beat is taken once");
		#undef BEATS
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
