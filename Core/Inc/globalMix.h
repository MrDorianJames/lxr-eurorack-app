/*
 * globalMix.h
 *
 * Global routing and mix settings (config menu: rtg and mix pages).
 *
 * Routing: the global settings own the jacks (that's the patch), the kit
 * owns whether a voice goes through the FX (that's part of the sound).
 * - A voice is "kt" (follow the kit, stock behaviour) or fixed to a jack.
 *   A fixed jack replaces the kit's jack, but a kit that sends the voice
 *   through the FX keeps doing so (r24); the next kit without FX puts it
 *   back on the fixed jack. A voice can also be fixed to the FX for every
 *   kit.
 * - The FX return is always the global setting (St1..R2, no "kt", r24),
 *   St1 by default, which is where stock firmware starts the FX bus. Kits
 *   keep their own FX return value for stock firmware.
 *
 * Mix: per voice, volume and pan come from the kit (stock) or from fixed
 * global values that kit loads and morph leave alone.
 *
 * The override is applied in midiParser_ccHandler, the one place every
 * real parameter change passes through (kit loads, morph, menu edits).
 * Modulation is centred on the overridden value.
 *
 * Also kept here: the mutate amount of each voice (mut on the voice Mix
 * page, see voiceRandom.h) and the clock settings (clk page, clockSync.h).
 *
 * Stored after the stock block in glo.cfg. Stock firmware reads exactly
 * its own block and ignores the rest, so the file stays loadable on both.
 * The block grew from 30 to 36 bytes (r18: mutate amounts) and to 39 (r20:
 * clock source, rate and tempo); earlier bytes never move, so older custom
 * firmware still reads its part, and a shorter block from older firmware
 * gives defaults for the rest.
 */

#ifndef INC_GLOBALMIX_H_
#define INC_GLOBALMIX_H_

#include <stdint.h>

#define GLOBALMIX_NUM_VOICES	6
#define GLOBALMIX_ROUTES		7		/* 6 voices + FX bus */
#define GLOBALMIX_ROUTE_FX_BUS	6		/* index of the FX bus in route[] */

#define GLOBALMIX_KT			0		/* route: follow the kit */
#define GLOBALMIX_NUM_OUTPUTS	6		/* St1 St2 L1 R1 L2 R2 */
#define GLOBALMIX_OUT_FX		6		/* kit routing value "FX" */
#define GLOBALMIX_ROUTE_TO_FX	7		/* route[] value: voice fixed to the FX bus */

#define GLOBALMIX_SRC_KIT		0
#define GLOBALMIX_SRC_GLOBAL	1

/* the small mark after a value the global settings replace on the voice
 * pages, or a fixed voice the kit sends through the FX on the routing page */
#define GLOBALMIX_MARK			'.'

#define GLOBALMIX_EXT_LEN		40		/* bytes appended to glo.cfg */
#define GLOBALMIX_EXT_LEN_V1	30		/* the block before the mutate amounts */
#define GLOBALMIX_EXT_LEN_R18	36		/* ...and before the clock settings */
#define GLOBALMIX_EXT_LEN_R20	39		/* ...and before the clock LED setting */

typedef struct
{
	uint8_t route[GLOBALMIX_ROUTES];	/* 0 = kt, 1..6 = output St1..R2, 7 = FX (voices only) */
	uint8_t src[GLOBALMIX_NUM_VOICES];	/* volume/pan source */
	uint8_t vol[GLOBALMIX_NUM_VOICES];	/* 0..127 */
	uint8_t pan[GLOBALMIX_NUM_VOICES];	/* 0..127, 63 = centre */
	uint8_t mutate[GLOBALMIX_NUM_VOICES];	/* mutate amount, 0..100 % */
	uint8_t clockSrc;		/* CLOCK_SRC_ (clockSync.h) */
	uint8_t clockRate;		/* CLOCK_RATE_ */
	uint8_t clockBpm;		/* tempo set by hand, 40..240 */
	uint8_t clockLed;		/* 1: EDIT blinks on the clock's quarter notes */
} GlobalMix;

extern GlobalMix globalMix;

/* voices "kt", volume/pan from the kit (stock behaviour), FX return St1 */
void globalMix_setDefaults(void);

/* value the engine should get for a parameter, given the kit's value */
uint8_t globalMix_filter(uint16_t paramIdx, uint8_t kitValue);

/* 1 if the global settings currently replace this parameter's kit value
 * (the '.' mark on the voice pages). Never for the FX return: it isn't a kit
 * value being replaced, the FX page simply shows and edits the global one. */
uint8_t globalMix_isOverridden(uint16_t paramIdx, uint8_t kitValue);

/* 1 if a voice (0..5) fixed to a jack goes through the FX because the kit
 * says so (the '.' mark on the routing page) */
uint8_t globalMix_kitFxWins(uint8_t voice, uint8_t kitValue);

/* the FX return in kit format (0..5 = St1..R2), and stepping it (clamped
 * to St1..R2, 1 if it changed) */
uint8_t globalMix_fxReturn(void);
uint8_t globalMix_stepFxReturn(int16_t steps);

/* kit parameter indices */
uint16_t globalMix_volParam(uint8_t voice);
uint16_t globalMix_panParam(uint8_t voice);
uint16_t globalMix_routeParam(uint8_t route);	/* 0..5 voices, 6 FX bus */

/* glo.cfg extension block; deserialize falls back to defaults if the block
 * is missing (older or stock-written file) or damaged */
void globalMix_serialize(uint8_t *buf);
uint8_t globalMix_deserialize(const uint8_t *buf, uint16_t len);

/* global settings changed outside the mixer (they need saving); take
 * returns 1 once per change */
void    globalMix_markChanged(void);
uint8_t globalMix_takeChanged(void);

/* re-send all affected parameters (after loading settings) */
void globalMix_applyAll(void);

#endif /* INC_GLOBALMIX_H_ */
