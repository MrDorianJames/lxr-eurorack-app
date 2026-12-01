/*
 * delaySync.c
 *
 * Note divisions for the tempo-synced delay (Tdl). See delaySync.h.
 */

#include "Soundengine/DSPAudio/FX/delaySync.h"

/* shortest first, in quarter notes */
static const float divBeats[DELAYSYNC_NUM_DIVISIONS] =
{
	0.125f,			/* 1/32 */
	1.f/6.f,		/* 1/16 triplet */
	0.25f,			/* 1/16 */
	1.f/3.f,		/* 1/8 triplet */
	0.375f,			/* dotted 1/16 */
	0.5f,			/* 1/8 */
	2.f/3.f,		/* 1/4 triplet */
	0.75f,			/* dotted 1/8 */
	1.f,			/* 1/4 */
	1.5f,			/* dotted 1/4 */
	2.f,			/* 1/2 */
	3.f,			/* dotted 1/2 */
};
static const char* const divNames[DELAYSYNC_NUM_DIVISIONS] =
{
	"32", "24", "16", "12", "16d", "1/8", "1/6", "8d", "1/4", "4d", "1/2", "2d"
};

/* ---------------------------------------------------------------------- */
static uint8_t clampDivision(int16_t d)
{
	if(d < 0) return 0;
	if(d >= DELAYSYNC_NUM_DIVISIONS) return DELAYSYNC_NUM_DIVISIONS - 1;
	return (uint8_t)d;
}
/* ---------------------------------------------------------------------- */
uint8_t delaySync_division(uint8_t value)
{
	if(value > 127) value = 127;
	return (uint8_t)((uint16_t)value * DELAYSYNC_NUM_DIVISIONS / 128);
}
uint8_t delaySync_value(uint8_t division)
{
	division = clampDivision(division);
	return (uint8_t)(((uint16_t)division * 128 + 64) / DELAYSYNC_NUM_DIVISIONS);
}
uint8_t delaySync_step(uint8_t value, int16_t steps)
{
	return delaySync_value(clampDivision((int16_t)(delaySync_division(value) + steps)));
}
/* ---------------------------------------------------------------------- */
float delaySync_beats(uint8_t division)
{
	return divBeats[clampDivision(division)];
}
float delaySync_samples(uint8_t division, float bpm, float sampleRate, float maxSamples)
{
	if(bpm <= 0.f) bpm = 120.f;
	float samples = delaySync_beats(division) * 60.f / bpm * sampleRate;
	/* too long for the buffer: half as long keeps it on the beat */
	for(uint8_t i = 0; i < 8 && samples > maxSamples; i++) samples *= 0.5f;
	if(samples > maxSamples) samples = maxSamples;
	if(samples < 1.f) samples = 1.f;
	return samples;
}
/* ---------------------------------------------------------------------- */
const char* delaySync_name(uint8_t division)
{
	return divNames[clampDivision(division)];
}
/* ---------------------------------------------------------------------- */
uint8_t delaySync_needsHalfRate(float samples, float fullCap, uint8_t isHalf)
{
	if(isHalf) return samples > fullCap * 0.97f;
	return samples > fullCap;
}
