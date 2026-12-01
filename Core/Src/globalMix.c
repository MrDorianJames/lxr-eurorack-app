/*
 * globalMix.c
 *
 * Global routing and mix settings. See globalMix.h.
 */

#include "globalMix.h"
#include "Parameters.h"
#include <string.h>

/* from PresetManager.h (not included: it pulls in the SD card headers) */
void preset_sendParameter(uint16_t idx);

GlobalMix globalMix;
static uint8_t globalMix_changed;

/* clock defaults (clockSync.h: CLOCK_SRC_OFF, CLOCK_RATE_16TH, CLOCK_BPM_DEFAULT) */
#define CLOCK_SRC_COUNT		19
#define CLOCK_RATE_COUNT	4
static void globalMix_setClockDefaults(void)
{
	globalMix.clockSrc = 0;
	globalMix.clockRate = 2;
	globalMix.clockBpm = 120;
	globalMix.clockLed = 1;
}

#define MUTATE_DEFAULT	20		/* % (VOICERANDOM_MUTATE_DEFAULT) */
#define MUTATE_MAX		100

static const uint16_t globalMix_panParams[GLOBALMIX_NUM_VOICES] =
	{ PAR_PAN1, PAR_PAN2, PAR_PAN3, PAR_PAN4, PAR_PAN5, PAR_PAN6 };

/* ---------------------------------------------------------------------- */
void globalMix_setDefaults(void)
{
	memset(&globalMix, 0, sizeof(globalMix));
	globalMix.route[GLOBALMIX_ROUTE_FX_BUS] = 1;	/* FX return: St1, where stock starts the FX bus */
	for(uint8_t v = 0; v < GLOBALMIX_NUM_VOICES; v++)
	{
		globalMix.vol[v] = 100;
		globalMix.pan[v] = 63;
		globalMix.mutate[v] = MUTATE_DEFAULT;
	}
	globalMix_setClockDefaults();
}
/* ---------------------------------------------------------------------- */
void globalMix_markChanged(void) { globalMix_changed = 1; }
uint8_t globalMix_takeChanged(void)
{
	const uint8_t c = globalMix_changed;
	globalMix_changed = 0;
	return c;
}
/* ---------------------------------------------------------------------- */
uint16_t globalMix_volParam(uint8_t voice)  { return (uint16_t)(PAR_VOL1 + voice); }
uint16_t globalMix_panParam(uint8_t voice)  { return globalMix_panParams[voice]; }
uint16_t globalMix_routeParam(uint8_t route)
{
	return (route == GLOBALMIX_ROUTE_FX_BUS) ? (uint16_t)PAR_FX_ROUTING : (uint16_t)(PAR_AUDIO_OUT1 + route);
}
/* ---------------------------------------------------------------------- */
uint8_t globalMix_kitFxWins(uint8_t voice, uint8_t kitValue)
{
	if(voice >= GLOBALMIX_NUM_VOICES) return 0;
	const uint8_t r = globalMix.route[voice];
	return kitValue == GLOBALMIX_OUT_FX && r != GLOBALMIX_KT && r <= GLOBALMIX_NUM_OUTPUTS;
}
/* ---------------------------------------------------------------------- */
uint8_t globalMix_fxReturn(void)
{
	const uint8_t r = globalMix.route[GLOBALMIX_ROUTE_FX_BUS];
	return (r >= 1 && r <= GLOBALMIX_NUM_OUTPUTS) ? (uint8_t)(r - 1) : 0;
}
uint8_t globalMix_stepFxReturn(int16_t steps)
{
	int16_t r = (int16_t)(globalMix_fxReturn() + 1 + steps);
	if(r < 1) r = 1;
	if(r > GLOBALMIX_NUM_OUTPUTS) r = GLOBALMIX_NUM_OUTPUTS;
	if(r == globalMix.route[GLOBALMIX_ROUTE_FX_BUS]) return 0;
	globalMix.route[GLOBALMIX_ROUTE_FX_BUS] = (uint8_t)r;
	return 1;
}
/* ---------------------------------------------------------------------- */
/* returns 1 and sets *out if the parameter is replaced */
static uint8_t globalMix_lookup(uint16_t idx, uint8_t kitValue, uint8_t *out)
{
	if(idx >= PAR_AUDIO_OUT1 && idx < PAR_AUDIO_OUT1 + GLOBALMIX_NUM_VOICES)
	{
		const uint8_t voice = (uint8_t)(idx - PAR_AUDIO_OUT1);
		const uint8_t r = globalMix.route[voice];
		if(r == GLOBALMIX_KT) return 0;			/* follow the kit (which may say FX) */
		if(globalMix_kitFxWins(voice, kitValue)) return 0;	/* the kit's FX is part of the sound */
		*out = (uint8_t)(r - 1);				/* a fixed jack, or 6 = fixed to the FX */
		return 1;
	}
	if(idx == PAR_FX_ROUTING)
	{
		*out = globalMix_fxReturn();			/* always the global FX return */
		return 1;
	}
	if(idx >= PAR_VOL1 && idx < PAR_VOL1 + GLOBALMIX_NUM_VOICES)
	{
		const uint8_t v = (uint8_t)(idx - PAR_VOL1);
		if(globalMix.src[v] != GLOBALMIX_SRC_GLOBAL) return 0;
		*out = globalMix.vol[v];
		return 1;
	}
	for(uint8_t v = 0; v < GLOBALMIX_NUM_VOICES; v++)
	{
		if(idx == globalMix_panParams[v])
		{
			if(globalMix.src[v] != GLOBALMIX_SRC_GLOBAL) return 0;
			*out = globalMix.pan[v];
			return 1;
		}
	}
	return 0;
}
/* ---------------------------------------------------------------------- */
uint8_t globalMix_filter(uint16_t paramIdx, uint8_t kitValue)
{
	uint8_t out;
	return globalMix_lookup(paramIdx, kitValue, &out) ? out : kitValue;
}
/* ---------------------------------------------------------------------- */
uint8_t globalMix_isOverridden(uint16_t paramIdx, uint8_t kitValue)
{
	uint8_t out;
	if(paramIdx == PAR_FX_ROUTING) return 0;	/* the FX page shows the global one */
	return globalMix_lookup(paramIdx, kitValue, &out);
}
/* ---------------------------------------------------------------------- */
void globalMix_serialize(uint8_t *buf)
{
	buf[0]='L'; buf[1]='X'; buf[2]='R'; buf[3]='G';
	buf[4] = 1;		/* version */
	memcpy(&buf[5],  globalMix.route, GLOBALMIX_ROUTES);
	memcpy(&buf[12], globalMix.src,   GLOBALMIX_NUM_VOICES);
	memcpy(&buf[18], globalMix.vol,   GLOBALMIX_NUM_VOICES);
	memcpy(&buf[24], globalMix.pan,   GLOBALMIX_NUM_VOICES);
	memcpy(&buf[30], globalMix.mutate, GLOBALMIX_NUM_VOICES);
	buf[36] = globalMix.clockSrc;
	buf[37] = globalMix.clockRate;
	buf[38] = globalMix.clockBpm;
	buf[39] = globalMix.clockLed;
}
/* ---------------------------------------------------------------------- */
uint8_t globalMix_deserialize(const uint8_t *buf, uint16_t len)
{
	globalMix_setDefaults();
	if(!buf || len < GLOBALMIX_EXT_LEN_V1) return 0;
	if(buf[0]!='L' || buf[1]!='X' || buf[2]!='R' || buf[3]!='G' || buf[4]!=1) return 0;

	for(uint8_t i = 0; i < GLOBALMIX_ROUTES; i++)
	{
		const uint8_t maxRoute = (i == GLOBALMIX_ROUTE_FX_BUS) ? GLOBALMIX_NUM_OUTPUTS : GLOBALMIX_ROUTE_TO_FX;
		if(buf[5+i] > maxRoute) return 0;
	}
	for(uint8_t v = 0; v < GLOBALMIX_NUM_VOICES; v++)
	{
		if(buf[12+v] > GLOBALMIX_SRC_GLOBAL || buf[18+v] > 127 || buf[24+v] > 127) return 0;
	}
	memcpy(globalMix.route, &buf[5],  GLOBALMIX_ROUTES);
	/* the FX return has no "kt" any more (r24): an older file's kt is St1 */
	if(globalMix.route[GLOBALMIX_ROUTE_FX_BUS] == GLOBALMIX_KT) globalMix.route[GLOBALMIX_ROUTE_FX_BUS] = 1;
	memcpy(globalMix.src,   &buf[12], GLOBALMIX_NUM_VOICES);
	memcpy(globalMix.vol,   &buf[18], GLOBALMIX_NUM_VOICES);
	memcpy(globalMix.pan,   &buf[24], GLOBALMIX_NUM_VOICES);

	/* mutate amounts: missing in blocks written before r18 -> defaults */
	if(len >= GLOBALMIX_EXT_LEN_R18)
	{
		uint8_t ok = 1;
		for(uint8_t v = 0; v < GLOBALMIX_NUM_VOICES; v++) if(buf[30+v] > MUTATE_MAX) ok = 0;
		if(ok) memcpy(globalMix.mutate, &buf[30], GLOBALMIX_NUM_VOICES);
	}

	/* clock settings: missing before r20 -> defaults */
	if(len >= GLOBALMIX_EXT_LEN_R20
		&& buf[36] < CLOCK_SRC_COUNT && buf[37] < CLOCK_RATE_COUNT && buf[38] >= 40 && buf[38] <= 240)
	{
		globalMix.clockSrc  = buf[36];
		globalMix.clockRate = buf[37];
		globalMix.clockBpm  = buf[38];
	}
	/* the clock LED: missing before r28 -> on */
	if(len >= GLOBALMIX_EXT_LEN && buf[39] <= 1) globalMix.clockLed = buf[39];
	return 1;
}
/* ---------------------------------------------------------------------- */
void globalMix_applyAll(void)
{
	for(uint8_t r = 0; r < GLOBALMIX_ROUTES; r++) preset_sendParameter(globalMix_routeParam(r));
	for(uint8_t v = 0; v < GLOBALMIX_NUM_VOICES; v++)
	{
		preset_sendParameter(globalMix_volParam(v));
		preset_sendParameter(globalMix_panParam(v));
	}
}
