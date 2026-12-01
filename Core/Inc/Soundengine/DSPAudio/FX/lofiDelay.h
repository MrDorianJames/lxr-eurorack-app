/*
 * lofiDelay.h
 *
 * "Lfi", the lo-fi delay type: a delay whose memory runs at a reduced
 * sample rate, with no smoothing filters, so the echoes come back grainy and
 * crunchy, like an old sampler or a cheap digital delay.
 *
 * Kits store it as delay type 3 (DELAY_LOFI). Stock firmware plays a delay
 * type it doesn't know as ping-pong: there an Lfi kit gives a clean
 * ping-pong echo, its srt read as the delay's range.
 *
 * Settings, all 0..1 (the delay page's columns):
 *   tim  delay time, 15 ms - 1.48 s (the same at every srt)
 *   srt  the echoes' sample rate, about 2.8 kHz (0) to 22 kHz (1): lower is
 *        crunchier. High notes fold back down as off-key tones.
 *   ton  a low-pass in the feedback loop, 100 Hz - open: each repeat a
 *        little darker, and low settings smooth the steps too
 *   fbk  feedback, up to 0.98
 *
 * Like the delay, both inputs are added together and the echo goes to both
 * outputs.
 *
 * Turning srt changes the echoes recorded from then on; the ones already in
 * the memory keep their pitch and their time (the memory remembers at which
 * rate it was written). With feedback, a repeat is recorded again at the new
 * rate, so the echoes still going round take on the new crunch.
 *
 * Turning tim while echoes ring bends them, tape style: the memory plays
 * slower or faster (never further than a quarter or 1.75 times speed) until
 * the new time is reached.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_LOFIDELAY_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_LOFIDELAY_H_

#include <stdint.h>

#define LOFIDELAY_LINE		32768	/* samples, a power of 2: the FX buffer */
#define LOFIDELAY_BLOCK		64		/* output samples between notes of the write position */
#define LOFIDELAY_HISTORY	2048	/* those notes, a power of 2: 2.97 s */
#define LOFIDELAY_MIN_TIME	0.0148f	/* seconds */
#define LOFIDELAY_MAX_TIME	1.48f
#define LOFIDELAY_MAX_RATE	0.5f	/* echo samples per output sample (srt 1) */
#define LOFIDELAY_MIN_RATE	0.0625f	/* (srt 0) */
#define LOFIDELAY_MAX_FB	0.98f
#define LOFIDELAY_MAX_SLEW	0.75f	/* how fast the time may change, per output sample */

#ifdef __arm__
typedef __fp16 lofidelay_sample_t;
#else
typedef float lofidelay_sample_t;
#endif

typedef struct
{
	lofidelay_sample_t* buffer;		/* LOFIDELAY_LINE echo samples */
	uint32_t* history;				/* LOFIDELAY_HISTORY: writePos every LOFIDELAY_BLOCK samples */
	float sampleRate;
	uint32_t now;					/* output samples so far */
	uint32_t writePos;				/* echo samples so far, 16.16 fixed point */
	float rateTarget, rate;			/* echo samples per output sample */
	float timeTarget, time;			/* the delay, in output samples */
	float feedback;
	float toneCoef, toneState;
	uint8_t snap;					/* 1: the next settings jump instead of gliding */
} LofiDelay;

/* buffer: LOFIDELAY_LINE samples, cleared by the caller; history:
 * LOFIDELAY_HISTORY entries */
void LofiDelay_init(LofiDelay* l, lofidelay_sample_t* buffer, uint32_t* history, float sampleRate);
/* back to silence (the caller clears the buffer); the next settings jump */
void LofiDelay_reset(LofiDelay* l);
void LofiDelay_set(LofiDelay* l, float time, float srt, float tone, float feedback);

/* one output sample: in is both inputs added (about -2..2), returns the echo */
float LofiDelay_tick(LofiDelay* l, float in);

/* what the settings give, for the tests */
float LofiDelay_rateFor(float srt);			/* echo samples per output sample */
float LofiDelay_timeFor(float time);		/* seconds */

/* the FX bus: like Delay_process (lofiDelay_glue.c, module only) */
void LofiDelay_process(LofiDelay* l, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet);
/* the write-position notes for the FX bus's Lfi (lofiDelay_glue.c) */
extern uint32_t lofiDelay_history[LOFIDELAY_HISTORY];

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_LOFIDELAY_H_ */
