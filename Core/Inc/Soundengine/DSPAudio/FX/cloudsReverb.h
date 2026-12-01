/*
 * cloudsReverb.h
 *
 * The reverb from Mutable Instruments Clouds (Emilie Gillet, MIT licence,
 * see cloudsReverb.c), ported to C for the FX bus ("rev" on the FX page).
 * The Griesinger topology from the Dattorro paper: 4 allpass diffusers on
 * the input, then a loop of 2 x (2 allpasses + 1 delay), with two slow
 * LFOs smearing the first diffuser and one long delay.
 *
 * Changes from Clouds: the delay lengths are scaled from 32 kHz to the
 * module's 44.14 kHz (same room, same character), the delay memory is the
 * FX bus's shared buffer in half-float instead of 12-bit, there's a
 * predelay (up to 0.2 s) in front, and the decay stops at ~18 s.
 *
 * Kits store it as FX type 5 (FX_CLOUDS_REVERB). Stock firmware treats an
 * FX type it doesn't know as off: a rev kit plays its FX voices dry there.
 *
 * Settings, all 0..1 (the FX page's p1-p4):
 *   pre  predelay 0 - 0.2 s
 *   dif  diffusion: low = more distinct early echoes, high = smoother
 *   ton  damping in the loop: low = dark, high = bright
 *   dec  decay: about 1 s to 18 s, 3 s in the middle (at the default
 *        diffusion; with diffusion low too it goes down to ~0.4 s).
 *        Clouds goes longer, to a freeze.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_CLOUDSREVERB_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_CLOUDSREVERB_H_

#include <stdint.h>

#define CLOUDSREVERB_BUFFER_SIZE	32768	/* samples, a power of 2: the FX bus buffer */

/* the delay memory: half-float on the module (FX_BUFFER), float on a PC */
#ifdef __arm__
typedef __fp16 reverb_sample_t;
#else
typedef float reverb_sample_t;
#endif

typedef struct
{
	reverb_sample_t* buffer;
	int32_t writePtr;
	float lp1, lp2;				/* damping filters in the loop */
	float lfoY0[2], lfoY1[2], lfoCoef[2], lfoValue[2];
	float diffusion, damping, time, inputGain;
	float predelayTarget, predelay;	/* samples; predelay glides to the target */
} CloudsReverb;

/* buffer: CLOUDSREVERB_BUFFER_SIZE samples, cleared by the caller */
void CloudsReverb_init(CloudsReverb* r, reverb_sample_t* buffer, float sampleRate);
/* back to silence (the caller clears the buffer) */
void CloudsReverb_reset(CloudsReverb* r);

void CloudsReverb_setPredelay(CloudsReverb* r, float p);
void CloudsReverb_setDiffusion(CloudsReverb* r, float p);
void CloudsReverb_setTone(CloudsReverb* r, float p);
void CloudsReverb_setDecay(CloudsReverb* r, float p);

/* one sample: in is the summed input (about -2..2), out is the wet signal */
void CloudsReverb_tick(CloudsReverb* r, float in, float* outL, float* outR);

/* the FX bus: like Delay_process (cloudsReverb_glue.c, module only) */
void CloudsReverb_process(CloudsReverb* r, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet);

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_CLOUDSREVERB_H_ */
