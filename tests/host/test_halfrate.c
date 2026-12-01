/* Host test: the filter around Tdl's half-rate delay (halfRate.h). */
#include <stdio.h>
#include <math.h>
#include "Soundengine/DSPAudio/FX/halfRate.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.0
#define PI 3.14159265358979

/* the filter's gain for a sine, in dB (after it settles) */
static double gainDb(double f)
{
	HalfRateFilter h; HalfRate_reset(&h);
	double in = 0, out = 0;
	for(int i = 0; i < 44140; i++)
	{
		const float x = (float)sin(2 * PI * f * i / FS);
		const float y = HalfRate_process(&h, x);
		if(i > 4414) { in += (double)x * x; out += (double)y * y; }
	}
	return 10 * log10(out / in);
}

/* the whole half-rate path without the delay: filter, every second sample,
 * zero between them (times 2), filter. Returns the output's level at f and
 * everything else, in dB relative to the input. */
static void chain(double f, double* atF, double* rest)
{
	HalfRateFilter a, b; HalfRate_reset(&a); HalfRate_reset(&b);
	const int n = 44140;
	static float y[44140];
	for(int i = 0; i < n; i++)
	{
		const float x = HalfRate_process(&a, (float)sin(2 * PI * f * i / FS));
		y[i] = HalfRate_process(&b, (i & 1) ? 2.f * x : 0.f);
	}
	/* the level at f, by correlating with sin/cos (over whole seconds), and
	 * what's left */
	double s = 0, c = 0, total = 0;
	const int from = 4414;
	for(int i = from; i < n; i++)
	{
		s += y[i] * sin(2 * PI * f * i / FS);
		c += y[i] * cos(2 * PI * f * i / FS);
		total += (double)y[i] * y[i];
	}
	const int m = n - from;
	const double powF = 2.0 * (s * s + c * c) / ((double)m * m);	/* amplitude^2 / 2 */
	const double powAll = total / m;
	*atF = 10 * log10(powF / 0.5);
	*rest = 10 * log10(fmax(powAll - powF, 1e-20) / 0.5);
}

int main(void)
{
	const double pass[] = { 50, 500, 1000, 3000, 6000, 8000, 9000, 9400 };
	for(unsigned i = 0; i < sizeof pass / sizeof pass[0]; i++)
	{
		const double g = gainDb(pass[i]);
		CHECK(g > -0.3 && g < 0.3, "%.0f Hz passes (%.2f dB)", pass[i], g);
	}
	const double stop[] = { 12600, 13500, 15000, 17000, 20000, 22000 };
	for(unsigned i = 0; i < sizeof stop / sizeof stop[0]; i++)
	{
		const double g = gainDb(stop[i]);
		CHECK(g < -59, "%.0f Hz is stopped (%.1f dB)", stop[i], g);
	}
	CHECK(gainDb(11035) < -25, "the half rate's top is down (%.1f dB)", gainDb(11035));

	/* through the whole path: low notes come out as they went in, high ones
	 * leave next to nothing, folded back or not */
	const double low[] = { 100, 1000, 5000, 9000 };
	for(unsigned i = 0; i < sizeof low / sizeof low[0]; i++)
	{
		double atF, rest;
		chain(low[i], &atF, &rest);
		CHECK(fabs(atF) < 0.6, "path: %.0f Hz level %.2f dB", low[i], atF);
		CHECK(rest < -55, "path: %.0f Hz, anything else %.1f dB", low[i], rest);
	}
	const double high[] = { 13000, 15000, 18000 };
	for(unsigned i = 0; i < sizeof high / sizeof high[0]; i++)
	{
		double atF, rest;
		chain(high[i], &atF, &rest);
		CHECK(atF < -55 && rest < -55, "path: %.0f Hz is gone (%.1f, folded %.1f dB)", high[i], atF, rest);
	}

	/* stable and quiet again after a loud burst */
	{
		HalfRateFilter h; HalfRate_reset(&h);
		float peak = 0, tail = 0;
		for(int i = 0; i < 44140; i++)
		{
			const float x = (i < 2000) ? ((i & 1) ? 1.f : -1.f) : 0.f;
			const float y = HalfRate_process(&h, x);
			if(i > 500 && i < 2000) peak = fmaxf(peak, fabsf(y)); else if(i > 6000) tail = fmaxf(tail, fabsf(y));
		}
		CHECK(peak < 0.002f, "a tone at the full rate's top is stopped once it settles (%g)", peak);
		CHECK(tail < 1e-6f, "rings out (%g)", tail);
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
