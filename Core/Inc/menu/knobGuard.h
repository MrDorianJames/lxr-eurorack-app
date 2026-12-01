/*
 * knobGuard.h
 *
 * When turning a knob opens another screen (the knob under "mix" opens the
 * mixer, the knob under "rtg" opens routing, the knobs under the Load/Save
 * columns...), the rest of that same turn must not change a value on the
 * new screen before you can even see it.
 *
 * So the knob that opened a screen is ignored until it has been still for
 * KNOBGUARD_PAUSE_MS; then it works normally. Other knobs aren't affected.
 */

#ifndef INC_MENU_KNOBGUARD_H_
#define INC_MENU_KNOBGUARD_H_

#include <stdint.h>

#define KNOBGUARD_PAUSE_MS	350
#define KNOBGUARD_NUM_KNOBS	4

/* call for every knob movement before handling it; 0 = ignore this one */
uint8_t knobGuard_pass(uint8_t potNr, uint32_t nowMs);

/* this knob just opened a screen: ignore it until it pauses */
void knobGuard_block(uint8_t potNr);

#endif /* INC_MENU_KNOBGUARD_H_ */
