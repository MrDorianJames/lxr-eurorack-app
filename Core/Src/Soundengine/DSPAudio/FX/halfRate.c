/*
 * halfRate.c
 *
 * Coefficients for halfRate.h: scipy.signal.ellip(6, 0.2, 60, 9500,
 * fs=44140, output='sos'), the first section scaled for 0 dB at DC.
 */

#include "Soundengine/DSPAudio/FX/halfRate.h"

const float halfRate_coef[HALFRATE_SECTIONS][5] =
{
	{ 2.430920760e-02f, 4.293459983e-02f, 2.430920760e-02f, -8.766468069e-01f, 2.769159435e-01f },
	{ 1.000000000e+00f, 8.436762999e-01f, 1.000000000e+00f, -5.634817616e-01f, 5.865323780e-01f },
	{ 1.000000000e+00f, 3.929439532e-01f, 1.000000000e+00f, -3.539192839e-01f, 8.752937060e-01f },
};
