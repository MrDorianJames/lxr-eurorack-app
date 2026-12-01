/*
 * delaySync.h
 *
 * The tempo-synced delay (delay type "Tdl"): the delay's time knob picks a
 * note division, and the delay follows the same tempo as the synced LFOs
 * (the clk page: the clock input, or the BPM set there).
 *
 *   32 24 16 12 16d 1/8 1/6 8d 1/4 4d 1/2 2d
 *                                      same names as the LFO divisions,
 *                                      "d" = dotted (24 = 1/16 triplet,
 *                                      12 = 1/8 triplet, 1/6 = 1/4 triplet)
 *
 * The time knob's 0-127 range is split into these divisions, so a kit keeps
 * a normal time value: stock firmware plays a Tdl kit as a ping-pong delay
 * with a time that grows with the division.
 *
 * Tdl has a memory of its own (delayHalfRate.c), 1.48 s at the full sample
 * rate. A division that's longer runs the delay at half rate, where the
 * memory holds 2.97 s and the echoes go up to about 9.5 kHz. Played at its
 * real length:
 *
 *   division   full rate down to   half rate down to
 *   1/4        41 BPM              21 BPM
 *   4d         61 BPM              31 BPM
 *   1/2        81 BPM              41 BPM
 *   2d         122 BPM             61 BPM
 *
 * One that's longer still plays half as long (again if needed), so it
 * stays on the beat.
 *
 * Kits saved with r26-r33's nine divisions come back up to three divisions
 * longer: the time knob's range is split twelve ways now.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSYNC_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSYNC_H_

#include <stdint.h>

#define DELAYSYNC_NUM_DIVISIONS	12

/* time knob value (0-127) -> division 0-11, shortest first */
uint8_t     delaySync_division(uint8_t value);
/* the time value in the middle of a division's range */
uint8_t     delaySync_value(uint8_t division);
/* the encoder: the time value of the next / previous division */
uint8_t     delaySync_step(uint8_t value, int16_t steps);
/* the division's length in quarter notes */
float       delaySync_beats(uint8_t division);
/* the delay in samples at a tempo, halved until it fits in maxSamples */
float       delaySync_samples(uint8_t division, float bpm, float sampleRate, float maxSamples);
/* its name on the display, up to 3 chars */
const char* delaySync_name(uint8_t division);

/* 1 if a delay of `samples` needs the half rate: longer than fullCap, what
 * fits at full rate. Once at half rate it stays there until it's 3% under,
 * so a clock that wobbles around the limit doesn't keep switching (each
 * switch starts the echoes over). */
uint8_t     delaySync_needsHalfRate(float samples, float fullCap, uint8_t isHalf);

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_DELAYSYNC_H_ */
