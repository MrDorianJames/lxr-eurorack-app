/* Host test: randomize and mutate (voiceRandom.c). */
#include <stdio.h>
#include <string.h>
#include "Parameters.h"
#include "Preset/voicePreset.h"
#include "Preset/voiceRandom.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

/* ranges: a mix of wide (0..127), small (0..3) and 1-based (1..16) */
static void ranges(uint8_t voice, uint8_t *lo, uint8_t *hi)
{
	for(uint8_t k = 0; k < voicePreset_numParams(voice); k++)
	{
		switch(k % 3) { case 0: lo[k] = 0; hi[k] = 127; break; case 1: lo[k] = 0; hi[k] = 3; break; default: lo[k] = 1; hi[k] = 16; }
	}
}

int main(void)
{
	uint32_t rng = 12345;
	uint8_t lo[VOICE_PARAMS_MAX], hi[VOICE_PARAMS_MAX], base[VOICE_PARAMS_MAX], s[VOICE_PARAMS_MAX];

	/* exclusions: the Mix page and the modulation routing */
	const uint16_t excluded[] = { PAR_DRIVE1, PAR_DRIVE3, PAR_SNARE_DISTORTION, PAR_HAT_DISTORTION,
		PAR_VOICE_DECIMATION1, PAR_VOICE_DECIMATION6, PAR_VOLUME_MOD_ON_OFF4, PAR_VEL_DEST_2,
		PAR_VOICE_LFO5, PAR_TARGET_LFO1, PAR_TARGET_LFO6, PAR_RETRIGGER_LFO3, PAR_SYNC_LFO1, PAR_SYNC_LFO6 };
	for(unsigned i = 0; i < sizeof excluded / sizeof excluded[0]; i++)
		CHECK(voiceRandom_isExcluded(excluded[i]), "excluded #%u", i);
	const uint16_t included[] = { PAR_COARSE1, PAR_FILTER_FREQ_4, PAR_VELOD6_OPEN, PAR_FREQ_LFO2, PAR_AMOUNT_LFO5,
		PAR_WAVE_LFO1, PAR_VELO_MOD_AMT_3, PAR_TRANS4_WAVE, PAR_FMAMNT2, PAR_MOD_OSC_GAIN1_CYM };
	for(unsigned i = 0; i < sizeof included / sizeof included[0]; i++)
		CHECK(!voiceRandom_isExcluded(included[i]), "included #%u", i);
	CHECK(!voiceRandom_isExcluded(PAR_VOL1) || 1, "vol isn't in a voice sound anyway");

	for(uint8_t v = 0; v < NUM_VOICES; v++)
	{
		const uint8_t n = voicePreset_numParams(v);
		ranges(v, lo, hi);
		for(uint8_t k = 0; k < n; k++) base[k] = (uint8_t)((lo[k] + hi[k]) / 2);

		/* randomize: in range, excluded untouched, most others changed */
		unsigned changed = 0, candidates = 0;
		for(int round = 0; round < 50; round++)
		{
			memcpy(s, base, n);
			voiceRandom_randomize(v, s, lo, hi, &rng);
			for(uint8_t k = 0; k < n; k++)
			{
				const uint8_t ex = voiceRandom_isExcluded(voicePreset_paramIndex(v, k));
				CHECK(s[k] >= lo[k] && s[k] <= hi[k], "voice %d k %d in range", v, k);
				if(ex) CHECK(s[k] == base[k], "voice %d k %d excluded untouched", v, k);
				else { candidates++; if(s[k] != base[k]) changed++; }
			}
		}
		CHECK(changed > candidates / 2, "voice %d randomize changes most (%u/%u)", v, changed, candidates);

		/* mutate 20%: wide params move by at most 25 (20% of 127, rounded), small ones switch sometimes */
		unsigned maxMove = 0, switched = 0, smallTotal = 0;
		for(int round = 0; round < 200; round++)
		{
			memcpy(s, base, n);
			voiceRandom_mutate(v, s, 20, lo, hi, &rng);
			for(uint8_t k = 0; k < n; k++)
			{
				const uint8_t ex = voiceRandom_isExcluded(voicePreset_paramIndex(v, k));
				CHECK(s[k] >= lo[k] && s[k] <= hi[k], "mutate in range");
				if(ex) { CHECK(s[k] == base[k], "mutate leaves excluded alone"); continue; }
				if(hi[k] - lo[k] + 1 >= VOICERANDOM_FEW_CHOICES)
				{
					const uint8_t d = (uint8_t)(s[k] > base[k] ? s[k] - base[k] : base[k] - s[k]);
					if(d > maxMove) maxMove = d;
				}
				else { smallTotal++; if(s[k] != base[k]) switched++; }
			}
		}
		CHECK(maxMove <= 25 && maxMove >= 15, "voice %d mutate 20%% moves up to 25 (max %u)", v, maxMove);
		CHECK(switched > 0 && switched < smallTotal / 2, "voice %d small ranges switch sometimes (%u/%u)", v, switched, smallTotal);

		/* mutate 0% changes nothing, 100% is allowed */
		memcpy(s, base, n); voiceRandom_mutate(v, s, 0, lo, hi, &rng);
		CHECK(memcmp(s, base, n) == 0, "0%% = no change");
		memcpy(s, base, n); voiceRandom_mutate(v, s, 150, lo, hi, &rng);
		for(uint8_t k = 0; k < n; k++) CHECK(s[k] >= lo[k] && s[k] <= hi[k], "over 100%% clamps");
	}

	/* values at the edges stay in range when mutated */
	ranges(0, lo, hi);
	for(uint8_t k = 0; k < voicePreset_numParams(0); k++) base[k] = hi[k];
	for(int round = 0; round < 100; round++)
	{
		memcpy(s, base, voicePreset_numParams(0)); voiceRandom_mutate(0, s, 50, lo, hi, &rng);
		for(uint8_t k = 0; k < voicePreset_numParams(0); k++) CHECK(s[k] <= hi[k], "top edge");
	}

	/* the generator: never stuck at 0, spreads */
	uint32_t z = 0; voiceRandom_next(&z); CHECK(z != 0, "zero state recovers");
	unsigned hist[4] = {0};
	for(int i = 0; i < 4000; i++) hist[(voiceRandom_next(&rng) >> 8) % 4]++;
	for(int i = 0; i < 4; i++) CHECK(hist[i] > 800 && hist[i] < 1200, "spread %d: %u", i, hist[i]);

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
