/*
 * halfRate.h
 *
 * The filter around a delay that runs at half the sample rate (Tdl, when a
 * note division is longer than the delay memory holds at full rate): one
 * before it, so nothing above its new top end folds back down as noise, and
 * one after it, to smooth its output back to the full rate.
 *
 * 6th-order elliptic low-pass for 44140 Hz: flat (within 0.2 dB) to 9.5 kHz,
 * -27 dB at 11.0 kHz (the half rate's top), 60 dB or more down from 12.6 kHz
 * (what would fold back below 9.5 kHz).
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_HALFRATE_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_HALFRATE_H_

#define HALFRATE_SECTIONS	3

typedef struct
{
	float z1[HALFRATE_SECTIONS];
	float z2[HALFRATE_SECTIONS];
} HalfRateFilter;

/* b0 b1 b2 a1 a2 per section (a0 = 1) */
extern const float halfRate_coef[HALFRATE_SECTIONS][5];

static inline void HalfRate_reset(HalfRateFilter* f)
{
	for(int i = 0; i < HALFRATE_SECTIONS; i++) f->z1[i] = f->z2[i] = 0.f;
}

/* one sample at the full rate (transposed direct form II) */
static inline float HalfRate_process(HalfRateFilter* f, float x)
{
	for(int i = 0; i < HALFRATE_SECTIONS; i++)
	{
		const float* c = halfRate_coef[i];
		const float y = c[0] * x + f->z1[i];
		f->z1[i] = c[1] * x - c[3] * y + f->z2[i];
		f->z2[i] = c[2] * x - c[4] * y;
		x = y;
	}
	return x;
}

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_HALFRATE_H_ */
