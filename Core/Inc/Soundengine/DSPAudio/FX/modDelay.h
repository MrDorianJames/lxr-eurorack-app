/*
 * modDelay.h
 *
 * Chorus ("cho") and flanger ("flg") for the FX bus: short delay lines,
 * one per side, read through a slowly moving tap.
 *
 * Kits store them as FX types 6 and 7 (FX_CHORUS, FX_FLANGER). Stock
 * firmware treats an FX type it doesn't know as off: such a kit plays its
 * FX voices dry there, and stock's FX page for it is blank (stock has no
 * page for types 6 and 7; another kit, or another FX type sent over MIDI,
 * brings it back).
 *
 * At 100% FX amount you hear the whole effect, as from a pedal: both mix
 * the plain sound back in themselves. Lower amounts blend toward the plain
 * sound.
 *
 * Chorus settings, all 0..1 (the FX page's p1-p4):
 *   rat  LFO rate 0.05 - 6.4 Hz
 *   dep  how far the taps move: up to half the delay time
 *   tim  delay time 2 - 30 ms (short: doubling, long: wide ensemble)
 *   wid  stereo: 0 both sides move together, 1 a quarter cycle apart
 *   Two taps per side, half a cycle apart (one goes up while the other
 *   goes down), so the detune is even.
 *
 * Flanger settings, all 0..1:
 *   rat  LFO rate 0.02 - 5.1 Hz
 *   dep  sweep: up to 2 octaves either side of the manual delay
 *   man  manual, the delay the sweep centres on: 0.25 - 10 ms
 *   fbk  feedback, -0.85 .. +0.85, none in the middle (63, shown as 0)
 *   Left and right sweep a quarter cycle apart.
 *
 * Changes to time, depth and feedback glide (about 30 ms), so turning a
 * knob bends the sound instead of clicking.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_MODDELAY_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_MODDELAY_H_

#include <stdint.h>

#define MODDELAY_LINE		4096	/* samples per side, a power of 2 (93 ms) */
#define MODDELAY_BUFFER_SIZE	(2 * MODDELAY_LINE)

/* the delay memory: half-float on the module (FX_BUFFER), float on a PC */
#ifdef __arm__
typedef __fp16 moddelay_sample_t;
#else
typedef float moddelay_sample_t;
#endif

typedef struct
{
	moddelay_sample_t* buffer;
	int32_t writePtr;
	float sampleRate;
	float phase, phaseInc;			/* LFO, 0..1 */
	float delayTarget, delay;		/* samples: chorus time / flanger manual */
	float depthTarget, depth;		/* chorus: fraction of the time; flanger: octaves */
	float width;					/* chorus: right taps' phase offset, 0..0.25 */
	float feedbackTarget, feedback;	/* flanger */
	float levelTarget, level;		/* flanger: output level, lower with more feedback */
	float glide;					/* per-sample glide coefficient */
	uint8_t snap;					/* 1: the next settings jump instead of gliding */
} ModDelay;

/* buffer: MODDELAY_BUFFER_SIZE samples, cleared by the caller */
void ModDelay_init(ModDelay* m, moddelay_sample_t* buffer, float sampleRate);
/* back to silence (the caller clears the buffer); the next settings jump */
void ModDelay_reset(ModDelay* m);

void ModDelay_setChorus(ModDelay* m, float rate, float depth, float time, float width);
void ModDelay_setFlanger(ModDelay* m, float rate, float depth, float manual, float feedback);

/* the flanger's feedback amount for a setting 0..1 (63/127 -> 0) */
float ModDelay_flangerFeedback(float p);

/* one sample per side, about -1..1; out is the wet signal */
void ModDelay_tickChorus(ModDelay* m, float inL, float inR, float* outL, float* outR);
void ModDelay_tickFlanger(ModDelay* m, float inL, float inR, float* outL, float* outR);

/* the FX bus: like Delay_process (modDelay_glue.c, module only) */
void ModDelay_process(ModDelay* m, uint8_t flanger, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet);

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_MODDELAY_H_ */
