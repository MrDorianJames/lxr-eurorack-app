/*
 * voiceRandom.c
 *
 * Randomize and mutate one voice's sound. See voiceRandom.h.
 */

#include "Preset/voiceRandom.h"
#include "Parameters.h"

/* ---------------------------------------------------------------------- */
static uint8_t inBlock(uint16_t idx, uint16_t first)
{
	return idx >= first && idx < first + NUM_VOICES;
}
/* ---------------------------------------------------------------------- */
uint8_t voiceRandom_isExcluded(uint16_t idx)
{
	/* the Mix page: drive/distortion and sample rate (volume, pan and
	 * output aren't part of a voice sound anyway) */
	if(inBlock(idx, PAR_DRIVE1))				return 1;	/* DRIVE1-3, snare/cymbal/hat distortion */
	if(inBlock(idx, PAR_VOICE_DECIMATION1))		return 1;
	/* modulation routing */
	if(inBlock(idx, PAR_VOLUME_MOD_ON_OFF1))	return 1;
	if(inBlock(idx, PAR_VEL_DEST_1))			return 1;
	if(inBlock(idx, PAR_VOICE_LFO1))			return 1;
	if(inBlock(idx, PAR_TARGET_LFO1))			return 1;
	if(inBlock(idx, PAR_RETRIGGER_LFO1))		return 1;
	/* tempo sync: on or off is a deliberate choice, and when on, the LFO's
	 * rate setting does nothing */
	if(inBlock(idx, PAR_SYNC_LFO1))				return 1;
	return 0;
}
/* ---------------------------------------------------------------------- */
uint32_t voiceRandom_next(uint32_t *rng)
{
	uint32_t x = *rng ? *rng : 0x9E3779B9u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*rng = x;
	return x;
}
/* ---------------------------------------------------------------------- */
/* uniform-enough value in lo..hi */
static uint8_t randomIn(uint8_t lo, uint8_t hi, uint32_t *rng)
{
	if(hi <= lo) return lo;
	const uint32_t span = (uint32_t)(hi - lo) + 1;
	return (uint8_t)(lo + (voiceRandom_next(rng) >> 8) % span);
}
/* ---------------------------------------------------------------------- */
void voiceRandom_randomize(uint8_t voice, uint8_t *sound,
						   const uint8_t *lo, const uint8_t *hi, uint32_t *rng)
{
	const uint8_t n = voicePreset_numParams(voice);
	for(uint8_t k = 0; k < n; k++)
	{
		if(voiceRandom_isExcluded(voicePreset_paramIndex(voice, k))) continue;
		sound[k] = randomIn(lo[k], hi[k], rng);
	}
}
/* ---------------------------------------------------------------------- */
void voiceRandom_mutate(uint8_t voice, uint8_t *sound, uint8_t percent,
						const uint8_t *lo, const uint8_t *hi, uint32_t *rng)
{
	if(percent > VOICERANDOM_MUTATE_MAX) percent = VOICERANDOM_MUTATE_MAX;
	if(percent == 0) return;

	const uint8_t n = voicePreset_numParams(voice);
	for(uint8_t k = 0; k < n; k++)
	{
		if(voiceRandom_isExcluded(voicePreset_paramIndex(voice, k))) continue;
		if(hi[k] <= lo[k]) continue;

		const uint16_t range = (uint16_t)(hi[k] - lo[k]);
		if(range + 1 < VOICERANDOM_FEW_CHOICES)
		{
			/* waveforms, filter type, on/off...: switch with p % probability */
			if((voiceRandom_next(rng) >> 8) % 100 < percent)
				sound[k] = randomIn(lo[k], hi[k], rng);
			continue;
		}

		/* move by up to p % of the range, at least 1 step */
		int16_t maxStep = (int16_t)((range * percent + 50) / 100);
		if(maxStep < 1) maxStep = 1;
		const int16_t step = (int16_t)((int32_t)((voiceRandom_next(rng) >> 8) % (uint32_t)(2 * maxStep + 1)) - maxStep);
		int16_t v = (int16_t)(sound[k] + step);
		if(v < lo[k]) v = lo[k];
		if(v > hi[k]) v = hi[k];
		sound[k] = (uint8_t)v;
	}
}
