/*
 * delaySwitch.h
 *
 * Switching the delay type without a gap: the type switched away from keeps
 * ringing out on its own while the new one starts, so the echoes already
 * going round fade out over 1.5 s instead of stopping. The old type gets no
 * new input (only its echoes, with its own feedback, time and tone), and the
 * new type starts from silence.
 *
 * The two can't share a memory, so they take turns with the two there are:
 *
 *   A  FX_BUFFER, 32k samples, in the fast DTCM (shared with the other FX)
 *   B  delaySyncMemory, 64k samples, in the main RAM
 *
 * Tdl always runs in B (it needs all of it). Del, Pp, Lfi and Kps use 32k
 * samples of whichever memory is free. A switch puts the new type in the
 * memory the old one isn't using; when the new type is Tdl and the old one
 * is in B, the old one first moves to A (a copy of its 32k samples).
 *
 * A switch during a fade cuts the older tail (the oldest of the three)
 * with a 2 ms declick, so its memory is free for the new type.
 *
 * Two delays run at once while a tail fades: more CPU for those 1.5 s.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSWITCH_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSWITCH_H_

#include <stdint.h>
#include "Soundengine/DSPAudio/FX/Delay.h"

#define DELAYSWITCH_FADE		1.5f	/* seconds */
#define DELAYSWITCH_MAX_BLOCK	64		/* frames per call (OUTPUT_DMA_SIZE) */

typedef struct
{
	Delay tail;					/* the type switched away from */
	volatile uint8_t tailOn;
	float tailGain;				/* 1 down to 0 */
	float declick[2];			/* a cut tail's last output, dying away */
	int16_t last[2];			/* the tail's last output */
} DelaySwitch;

void DelaySwitch_init(DelaySwitch* s);
/* no tail (the FX type changed, the memories are cleared) */
void DelaySwitch_reset(DelaySwitch* s);

/* switch d, the delay in use, to `type`. With `running` 0 (the FX isn't
 * the delay) it just switches, in the type's own memory, without a tail
 * and without clearing (the FX change clears). From the main loop: it holds
 * the audio interrupt off only for the pointer changes (and the 32k copy,
 * when the old type moves). */
void DelaySwitch_setType(DelaySwitch* s, Delay* d, uint8_t type, uint8_t running);

/* the tail, added into out (interleaved, as the delay writes it), from the
 * audio interrupt after the delay in use: no input, its echoes times
 * dryWet, fading */
void DelaySwitch_process(DelaySwitch* s, int16_t* out, uint16_t size, uint8_t channels, float dryWet);

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSWITCH_H_ */
