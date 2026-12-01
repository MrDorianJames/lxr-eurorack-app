/*
 * knobGuard.c
 *
 * Ignore the rest of a knob turn that opened a screen. See knobGuard.h.
 */

#include "menu/knobGuard.h"

static uint32_t knobGuard_lastMove[KNOBGUARD_NUM_KNOBS];
static uint8_t  knobGuard_blocked[KNOBGUARD_NUM_KNOBS];

/* ---------------------------------------------------------------------- */
uint8_t knobGuard_pass(uint8_t potNr, uint32_t nowMs)
{
	if(potNr >= KNOBGUARD_NUM_KNOBS) return 1;

	const uint32_t still = nowMs - knobGuard_lastMove[potNr];
	knobGuard_lastMove[potNr] = nowMs;

	if(knobGuard_blocked[potNr])
	{
		if(still < KNOBGUARD_PAUSE_MS) return 0;	/* still the same turn */
		knobGuard_blocked[potNr] = 0;				/* a new turn: works again */
	}
	return 1;
}
/* ---------------------------------------------------------------------- */
void knobGuard_block(uint8_t potNr)
{
	if(potNr < KNOBGUARD_NUM_KNOBS) knobGuard_blocked[potNr] = 1;
}
