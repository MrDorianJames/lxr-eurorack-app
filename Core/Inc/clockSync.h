/*
 * clockSync.h
 *
 * Tempo from an external clock, for tempo-synced LFOs (and later the delay,
 * ducker and trigger swap). Set up on the config menu's clk page.
 *
 * Source (any one input):
 *   cv1-cv5   a CV input. Recommended: a clock there has no other effect
 *             unless the CV is also used in the mod matrix.
 *   tr1-tr7   a trigger input (tr7 = open hihat). The drum keeps playing;
 *             a steady kick or hihat works as a clock.
 *   ac1-ac6   an accent input. Clock only: that voice gets no accents
 *             while its accent jack is the clock.
 *   off       no clock: the tempo is set by hand (bpm on the clk page).
 *
 * Rate: what one pulse is: a quarter, an 8th, a 16th, or 24 ppqn.
 *
 * Tempo detection is made for drum patterns as well as clocks:
 *   - it locks on after 3 similar intervals in a row (so a pattern needs
 *     a few even hits to start with),
 *   - then a missing hit (gap of 2-8 pulses) counts as that many pulses,
 *   - extra hits between pulses (fills, ghost notes) are ignored,
 *   - a new tempo (more than 4% off) is taken once it holds for 4 pulses
 *     (12 if it's more than 1.5x faster or slower, so a short roll doesn't
 *     double the tempo; always 12 at 24 ppqn),
 *   - intervals are smoothed, so a loose clock doesn't wobble the LFOs,
 *   - when the clock stops, the last tempo stays.
 */

#ifndef INC_CLOCKSYNC_H_
#define INC_CLOCKSYNC_H_

#include <stdint.h>

/* sources (globalMix.clockSrc) */
#define CLOCK_SRC_OFF		0
#define CLOCK_SRC_CV1		1		/* ..CV5   = 5  */
#define CLOCK_SRC_TRIG1		6		/* ..TRIG7 = 12 */
#define CLOCK_SRC_ACC1		13		/* ..ACC6  = 18 */
#define CLOCK_NUM_SRC		19
#define CLOCK_NUM_CV		5
#define CLOCK_NUM_TRIG		7
#define CLOCK_NUM_ACC		6

/* rates (globalMix.clockRate) */
enum { CLOCK_RATE_4TH = 0, CLOCK_RATE_8TH, CLOCK_RATE_16TH, CLOCK_RATE_24PPQ, CLOCK_NUM_RATES };

/* tempo set by hand (globalMix.clockBpm) */
#define CLOCK_BPM_MIN		40
#define CLOCK_BPM_MAX		240
#define CLOCK_BPM_DEFAULT	120

/* ---- inputs ------------------------------------------------------------ */

/* source or rate changed: measure again (the last tempo stays until then) */
void clockSync_restart(void);

/* trigger input 0..6 fired (from its interrupt) */
void clockSync_triggerInput(uint8_t input, uint32_t nowMs);

/* every millisecond: state of the selected accent input (1 = high) */
void clockSync_accentSample(uint8_t high, uint32_t nowMs);

/* every millisecond: the selected CV input, 0..4095 (higher = more voltage) */
void clockSync_cvSample(uint16_t value, uint32_t nowMs);

/* one clock pulse (used by the three above; also for tests) */
void clockSync_pulse(uint32_t nowMs);

/* ---- results ----------------------------------------------------------- */

/* tempo for synced LFOs: measured when a source is set and has locked on
 * (or the last measured one), else the tempo set by hand */
float   clockSync_bpm(void);

/* 1 once a tempo has been measured from the current source */
uint8_t clockSync_hasTempo(void);

/* 1 for ~100 ms after each accepted pulse (blinks on the clk page) */
uint8_t clockSync_pulseSeen(uint32_t nowMs);

/* 1 once each time the tempo changed noticeably (LFOs need updating) */
uint8_t clockSync_takeTempoChanged(void);

/* 1 once per quarter note of the clock, for the EDIT LED. Counted on the
 * pulses' grid like the tempo: fills don't count, a missing hit counts as
 * the pulses it stood for (a beat whose pulse is missing isn't shown).
 * The first pulse after the clock starts, or restarts after a pause, is a
 * beat. Never without a clock source. */
uint8_t clockSync_takeBeat(void);

/* 1 if accent input 0..5 is the clock (its voice gets no accents) */
uint8_t clockSync_isAccentClock(uint8_t accent);

/* selected input, for the firmware's 1 ms poll: CV 0..4 / accent 0..5, or -1 */
int8_t  clockSync_polledCv(void);
int8_t  clockSync_polledAccent(void);

/* labels for the clk page */
const char* clockSync_srcLabel(uint8_t src);	/* "off" "cv1" .. "tr7" .. "ac6" */
const char* clockSync_rateLabel(uint8_t rate);	/* "1/4" "1/8" "16" "24p" */

/* ---- firmware (clockSync_glue.c) ---------------------------------------- */
void clockSync_poll1ms(void);	/* SysTick: read the selected CV/accent input */
void clockSync_mainTick(void);	/* main loop: update synced LFOs after a tempo change */

#endif /* INC_CLOCKSYNC_H_ */
