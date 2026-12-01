/* Host test: the delay with its custom types, through Delay_process as the
 * FX bus calls it: Tdl at full and half rate (delayHalfRate.c), Lfi
 * (lofiDelay_glue.c) and Kps (kpsDelay_glue.c). Built with __fp16 as float and stand-ins for the DSP
 * instructions (stub/stm32f7xx.h). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "Soundengine/DSPAudio/FX/Delay.h"
#include "Soundengine/DSPAudio/FX/delaySwitch.h"

static int fails = 0;

/* the module's CV inputs (IO/adcPots.c), for Kps's pitch CV */
/* the converter's readings (IO/adcPots.c): CV 1 is [8], inverted, 12 bits
 * in the top of 16 */
uint16_t adc_buf[13];
static void setCvIn(int input, float reading) { adc_buf[8 + input] = (uint16_t)((uint16_t)((1.f - reading) * 4096.f + 0.5f) << 4); }
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.f
#define PI 3.14159265f
#define BLOCK 32
static Delay d;

#define N (3 * 44140)
static float outL[N], outR[N];

/* input(i) for both sides; runs N samples in blocks, wet only (or dry/wet) */
typedef float (*Signal)(int i);
static void run(Signal in, uint8_t channels, float dryWet)
{
	for(int b = 0; b < N / BLOCK; b++)
	{
		int16_t fx[BLOCK * 2];
		int16_t out[BLOCK * 2];
		memset(out, 0, sizeof out);
		for(int k = 0; k < BLOCK; k++)
		{
			const int16_t v = (int16_t)(in(b * BLOCK + k) * 32767.f);
			fx[k*2] = v; fx[k*2 + 1] = v;
		}
		Delay_process(&d, fx, out, out + 1, BLOCK, channels, dryWet);
		for(int k = 0; k < BLOCK; k++)
		{
			outL[b * BLOCK + k] = out[k*2] / 32767.f;
			outR[b * BLOCK + k] = out[k*2 + 1] / 32767.f;
		}
	}
}

static float clickIn(int i) { return (i >= 100 && i < 120) ? 0.3f : 0.f; }
static float silence(int i) { (void)i; return 0.f; }
static float tone15k(int i) { return (float)(0.25 * sin(2.0 * 3.14159265358979 * 15000.0 * i / 44140.0)); }	/* double: a float phase gets noisy this far in */
static float tone1k(int i) { return (i < 8000) ? 0.25f * sinf(2.f * PI * 1000.f * (float)i / FS) : 0.f; }

static void fresh(uint8_t type, uint8_t half, float syncSamples, float feedback)
{
	memset(FX_BUFFER, 0, sizeof(FX_BUFFER));
	Delay_clearSyncMemory();
	memset(&d, 0, sizeof d);
	Delay_init(&d);
	d.delayType = type;
	Delay_selectMemory(&d);		/* as FxBus_setDelayType does */
	d.halfRate = half;
	d.syncSamples = syncSamples;
	Delay_setFilter(&d, 1.f);			/* tone open */
	Delay_setFeedback(&d, feedback);
	d.range = 1.f;
	Delay_setDelayTime(&d, 0.5f);
	d.interpValue = 0.f;				/* no crossfade from the start-up time */
	d.oldRead = d.newRead;
	d.fracReadOld = d.fracReadNew;
}

/* the biggest output after sample `from` and where it is */
static int peakAt(const float* y, int from, int to, float* level)
{
	int best = from;
	for(int i = from; i < to; i++) if(fabsf(y[i]) > fabsf(y[best])) best = i;
	*level = fabsf(y[best]);
	return best;
}

/* ---- r35: switching the delay type without a gap (delaySwitch.h) ---- */
static DelaySwitch sw;
/* the settings the FX bus sets after a switch: time 0.3 s for Del/Pp
 * (range 1), Lfi 0.4 s, Kps quiet; feedback as given */
static float swFeedback = 0.6f;
static void swParams(void)
{
	d.range = 1.f;
	Delay_setFilter(&d, 1.f);
	Delay_setFeedback(&d, swFeedback);
	d.interpValue = 0.f;
	Delay_setDelayTime(&d, 0.4f);
	if(d.delayType == DELAY_LOFI) LofiDelay_set(&d.lofi, 0.27f, 1.f, 1.f, swFeedback);
	if(d.delayType == DELAY_KPS) KpsDelay_set(&d.kps, 0.5f, 0.f, 0.5f, 0.2f);
}
static void swStart(uint8_t type)
{
	memset(FX_BUFFER, 0, sizeof(FX_BUFFER));
	Delay_clearSyncMemory();
	memset(&d, 0, sizeof d);
	Delay_init(&d);
	DelaySwitch_init(&sw);
	d.delayType = type;
	d.syncSamples = 13242.f;	/* Tdl: 0.3 s */
	Delay_selectMemory(&d);
	swParams();
}
/* run samples [from, to) in blocks, the active type and the tail */
static void swRun(Signal in, int from, int to)
{
	for(int b = from / BLOCK; b < to / BLOCK; b++)
	{
		int16_t fx[BLOCK * 2], out[BLOCK * 2];
		memset(out, 0, sizeof out);
		for(int k = 0; k < BLOCK; k++)
		{
			const int16_t v = (int16_t)(in(b * BLOCK + k) * 32767.f);
			fx[k*2] = v; fx[k*2 + 1] = v;
		}
		if(Delay_isPingPong(&d)) Delay_processPingPong(&d, fx, out, out + 1, BLOCK, 2, 1.f);
		else Delay_process(&d, fx, out, out + 1, BLOCK, 2, 1.f);
		DelaySwitch_process(&sw, out, BLOCK, 2, 1.f);
		for(int k = 0; k < BLOCK; k++)
		{
			outL[b * BLOCK + k] = out[k*2] / 32767.f;
			outR[b * BLOCK + k] = out[k*2 + 1] / 32767.f;
		}
	}
}
static void swTo(uint8_t type) { DelaySwitch_setType(&sw, &d, type, 1); swParams(); }
static float burst220(int i) { return i < 8828 ? 0.3f * sinf(2.f * PI * 220.f * (float)i / FS) : 0.f; }
static float energy(const float* y, int from, int to) { double e = 0; for(int i = from; i < to; i++) e += (double)y[i] * y[i]; return (float)(e / (to - from)); }
static float maxStep(const float* y, int from, int to) { float m = 0; for(int i = from + 1; i < to; i++) { const float st = fabsf(y[i] - y[i - 1]); if(st > m) m = st; } return m; }
static int allFinite(const float* y, int n) { for(int i = 0; i < n; i++) if(!isfinite(y[i]) || fabsf(y[i]) > 1.01f) return 0; return 1; }

static float refL[N];
static int clickAt;
static float clickThen(int i) { return (i >= clickAt && i < clickAt + 20) ? 0.3f : 0.f; }
/* the same run with no switch, for comparison: into refL */
static void swReference(uint8_t type, Signal in, int at)
{
	swStart(type);
	swRun(in, 0, at);
	swRun(silence, at, N);
	memcpy(refL, outL, sizeof refL);
}

static void switchTests(void)
{
	const int at = 44160;	/* the switch, 1 s in (a block boundary) */

	/* Del -> Pp with the echoes ringing: the Del echoes go on, fading over
	 * 1.5 s, with no jump at the switch; Pp starts from silence in the other
	 * memory */
	swReference(DELAY_NORMAL, burst220, at);
	swStart(DELAY_NORMAL);
	swRun(burst220, 0, at);
	swTo(DELAY_PINGPONG);
	CHECK(d.mem == delaySyncMemory && sw.tail.mem == FX_BUFFER && sw.tailOn, "Del -> Pp: Pp in Tdl's memory, Del fading in the FX buffer");
	swRun(silence, at, N);
	{
		/* the first 0.3 s after the switch: the fade has only just begun */
		const float after = energy(outL, at, at + 13000), unswitched = energy(refL, at, at + 13000), gone = energy(outL, at + 68000, at + 80000);
		CHECK(after > 0.6f * unswitched && after < 1.01f * unswitched, "Del -> Pp: the echoes go on (%.3g, unswitched %.3g)", after, unswitched);
		CHECK(gone < 1e-7f, "Del -> Pp: and are gone after 1.5 s (%.2g)", gone);
		const float step = maxStep(outL, at - 4000, at + 4000), ref = maxStep(outL, 13242, at - 4000);
		CHECK(step <= 1.2f * ref + 1e-4f, "Del -> Pp: no jump at the switch (%.4f, the echoes' own %.4f)", step, ref);
		CHECK(!sw.tailOn && allFinite(outL, N) && allFinite(outR, N), "Del -> Pp: the tail ends; all finite");
	}

	/* Lfi in Tdl's memory -> Tdl: Lfi moves to the FX buffer, its echoes
	 * carry on there (an echo due after the switch still comes) */
	swStart(DELAY_NORMAL);
	swTo(DELAY_LOFI);		/* Lfi in delaySyncMemory */
	CHECK(d.mem == delaySyncMemory && d.lofi.buffer == (lofidelay_sample_t*)delaySyncMemory, "Lfi in Tdl's memory");
	const float t = LofiDelay_timeFor(0.27f) * FS;
	clickAt = at - (int)t + 500;	/* its echo is due 500 samples after the switch */
	swRun(clickThen, 0, at);
	swTo(DELAY_SYNCED);
	CHECK(d.mem == delaySyncMemory && d.mask == DELAY_SYNC_MEMORY_SIZE, "Tdl gets its memory");
	CHECK(sw.tail.mem == FX_BUFFER && sw.tail.lofi.buffer == (lofidelay_sample_t*)FX_BUFFER, "Lfi moved to the FX buffer");
	swRun(silence, at, N);
	{
		float lvl;
		const int e = peakAt(outL, at + 100, at + 2000, &lvl);
		CHECK(abs(e - (clickAt + (int)t)) < 200 && lvl > 0.1f, "Lfi's echo after the move: at %d (want ~%d), %.3f", e, clickAt + (int)t, lvl);
		CHECK(allFinite(outL, N), "Lfi -> Tdl: finite");
	}

	/* Tdl -> Del: Del in the FX buffer, the Tdl echoes fade in their memory */
	swReference(DELAY_SYNCED, burst220, at);
	swStart(DELAY_SYNCED);
	swRun(burst220, 0, at);
	swTo(DELAY_NORMAL);
	CHECK(d.mem == FX_BUFFER && d.mask == FX_BUFFER_SIZE && sw.tail.mem == delaySyncMemory, "Tdl -> Del: memories");
	swRun(silence, at, N);
	{
		const float after = energy(outL, at, at + 13000), unswitched = energy(refL, at, at + 13000);
		CHECK(after > 0.6f * unswitched && after < 1.01f * unswitched, "Tdl -> Del: the echoes go on (%.3g, unswitched %.3g)", after, unswitched);
		const float step = maxStep(outL, at - 4000, at + 4000), ref = maxStep(outL, 13242, at - 4000);
		CHECK(step <= 1.2f * ref + 1e-4f, "Tdl -> Del: no jump at the switch (%.4f, own %.4f)", step, ref);
	}

	/* switching fast (every 20 ms) through every type while echoes ring:
	 * each switch cuts the older tail with a declick; nothing jumps much,
	 * nothing blows up, and the pointers stay inside the memories (the
	 * sanitizer run catches a slip) */
	swStart(DELAY_NORMAL);
	swRun(burst220, 0, at);
	{
		const uint8_t order[10] = { DELAY_PINGPONG, DELAY_SYNCED, DELAY_LOFI, DELAY_KPS, DELAY_NORMAL, DELAY_SYNCED, DELAY_PINGPONG, DELAY_LOFI, DELAY_SYNCED, DELAY_NORMAL };
		int pos = at;
		for(int k = 0; k < 10; k++)
		{
			swTo(order[k]);
			CHECK(d.mem != sw.tail.mem, "fast switching %d: the two in different memories", k);
			CHECK(d.delayType != DELAY_SYNCED || d.mem == delaySyncMemory, "fast switching %d: Tdl in its memory", k);
			swRun(burst220, pos, pos + 896);		/* 28 blocks */
			pos += 896;
		}
		swRun(silence, pos, N);
		const float ref = maxStep(outL, 13242, at - 4000);
		CHECK(maxStep(outL, at, pos) <= 3.f * ref + 0.01f, "fast switching: no big jumps (%.4f, the echoes' own %.4f)", maxStep(outL, at, pos), ref);
		CHECK(allFinite(outL, N) && allFinite(outR, N), "fast switching: finite");
	}

	/* with the FX not on the delay: just the switch, in the type's own
	 * memory, no tail */
	swStart(DELAY_LOFI);
	DelaySwitch_setType(&sw, &d, DELAY_SYNCED, 0);
	CHECK(!sw.tailOn && d.mem == delaySyncMemory && d.delayType == DELAY_SYNCED, "not running: Tdl, no tail");
	DelaySwitch_setType(&sw, &d, DELAY_KPS, 0);
	CHECK(!sw.tailOn && d.mem == FX_BUFFER && d.kps.buffer == (kps_sample_t*)FX_BUFFER, "not running: Kps in the FX buffer");
}

int main(void)
{
	float lvl;

	/* Tdl at full rate: the echo of a click (both sides added: 0.6) at the
	 * synced length */
	fresh(DELAY_SYNCED, 0, 22070.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		const int at = peakAt(outL, 200, N, &lvl);
		CHECK(abs(at - (100 + 22070)) <= 22, "Tdl full rate: echo at %d, want ~%d", at, 100 + 22070);
		CHECK(lvl > 0.5f && lvl < 0.65f, "Tdl full rate: echo level %.3f (0.6 in)", lvl);
	}

	/* r34: Tdl's own memory. At full rate it holds 1.48 s: a 1.4 s echo,
	 * written to Tdl's memory and not the FX buffer */
	fresh(DELAY_SYNCED, 0, 61796.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		const int at = peakAt(outL, 200, N, &lvl);
		CHECK(abs(at - (100 + 61796)) <= 22, "Tdl full rate 1.4 s: echo at %d, want ~%d", at, 100 + 61796);
		CHECK(lvl > 0.5f && lvl < 0.65f, "Tdl full rate 1.4 s: echo level %.3f", lvl);
		/* (the echo itself shows the memory: the FX buffer holds 0.74 s) */
		int fxUsed = 0;
		for(int i = 0; i <= FX_BUFFER_SIZE; i++) if(FX_BUFFER[i] != 0) fxUsed++;
		CHECK(fxUsed == 0 && d.mem == delaySyncMemory, "Tdl leaves the FX buffer alone (%d)", fxUsed);
	}
	/* at half rate 2.97 s: a 2.5 s echo (a 1/2d at 72 BPM) */
	fresh(DELAY_SYNCED, 1, 110350.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		const int at = peakAt(outL, 200, N, &lvl);
		CHECK(abs(at - (100 + 110350)) <= 30, "Tdl half rate 2.5 s: echo at %d, want ~%d", at, 100 + 110350);
		CHECK(lvl > 0.5f && lvl < 0.8f, "Tdl half rate 2.5 s: echo level %.3f", lvl);
	}
	/* Del keeps to the FX buffer */
	fresh(DELAY_NORMAL, 0, 0.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		int ownUsed = 0;
		for(int i = 0; i <= DELAY_SYNC_MEMORY_SIZE; i++) if(delaySyncMemory[i] != 0) ownUsed++;
		CHECK(ownUsed == 0 && d.mem == FX_BUFFER, "Del doesn't touch Tdl's memory (%d)", ownUsed);
	}
	/* switching from Tdl, its pointers far past the FX buffer's end, to
	 * ping-pong or Del stays inside the FX buffer (the sanitizer run catches
	 * any slip) */
	{
		int16_t fx[BLOCK * 2], out[BLOCK * 2];
		memset(fx, 0, sizeof fx);
		fresh(DELAY_SYNCED, 0, 61796.f, 0.f);
		d.write = d.oldRead = d.newRead = 0xFFF0;
		d.delayType = DELAY_PINGPONG;	/* without Delay_selectMemory */
		for(int b = 0; b < 4; b++) { memset(out, 0, sizeof out); Delay_processPingPong(&d, fx, out, out + 1, BLOCK, 2, 1.f); }
		CHECK(d.write <= (FX_BUFFER_SIZE >> 1) && d.oldRead <= (FX_BUFFER_SIZE >> 1), "ping-pong pulls the pointers into its half");
		fresh(DELAY_SYNCED, 0, 61796.f, 0.f);
		d.write = d.oldRead = d.newRead = 0xFFF0;
		d.delayType = DELAY_NORMAL;		/* without Delay_selectMemory */
		for(int b = 0; b < 4; b++) { memset(out, 0, sizeof out); Delay_process(&d, fx, out, out + 1, BLOCK, 2, 1.f); }
		CHECK(d.mask == FX_BUFFER_SIZE && d.write <= FX_BUFFER_SIZE && d.oldRead <= FX_BUFFER_SIZE, "Del pulls its pointers into 32k samples");
	}

	/* Tdl at half rate: a 1 s delay */
	fresh(DELAY_SYNCED, 1, 44140.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		const int at = peakAt(outL, 200, N, &lvl);
		CHECK(abs(at - (100 + 44140)) <= 30, "Tdl half rate: echo at %d, want ~%d", at, 100 + 44140);
		/* the filters overshoot a hard-edged click a little, like any steep filter */
		CHECK(lvl > 0.5f && lvl < 0.8f, "Tdl half rate: echo level %.3f (0.6 in)", lvl);
		CHECK(fabsf(outL[at] - outR[at]) < 1e-4f, "both sides the same");
		float early;
		peakAt(outL, 200, 44140 - 200, &early);
		CHECK(early < 0.01f, "nothing before the echo (%g)", early);
	}

	/* half rate with feedback: repeats every second, each half as loud */
	fresh(DELAY_SYNCED, 1, 44140.f, 0.5f);
	run(clickIn, 2, 1.f);
	{
		float a, b;
		const int at1 = peakAt(outL, 200, 44140 + 2000, &a);
		const int at2 = peakAt(outL, 44140 + 2000, N, &b);
		CHECK(abs(at2 - at1 - 44140) <= 4, "half rate: repeats a second apart (%d, %d)", at1, at2);
		CHECK(fabsf(b / a - 0.5f) < 0.06f, "half rate: each repeat half as loud (%.3f)", b / a);
	}

	/* half rate: a 15 kHz tone (over the half rate's top) leaves next to
	 * nothing, folded back or not; a 1 kHz one comes through */
	fresh(DELAY_SYNCED, 1, 22070.f * 1.2f, 0.f);
	run(tone15k, 2, 1.f);
	{
		peakAt(outL, 30000, N, &lvl);
		CHECK(lvl < 0.25f * 0.002f, "half rate: 15 kHz is gone (%g of 0.5)", lvl);
	}
	fresh(DELAY_SYNCED, 1, 22070.f * 1.2f, 0.f);
	run(tone1k, 2, 1.f);
	{
		peakAt(outL, 26484 + 500, 26484 + 7000, &lvl);
		CHECK(lvl > 0.45f && lvl < 0.55f, "half rate: 1 kHz echo %.3f (0.5 in)", lvl);
	}

	/* the tone knob sounds the same at half rate: a dark tone setting takes
	 * about as much off 1 kHz at both rates */
	{
		float full, half;
		fresh(DELAY_SYNCED, 0, 26484.f, 0.f); Delay_setFilter(&d, 0.3f);
		run(tone1k, 2, 1.f); peakAt(outL, 26484 + 500, 26484 + 7000, &full);
		fresh(DELAY_SYNCED, 1, 26484.f, 0.f); Delay_setFilter(&d, 0.3f);
		run(tone1k, 2, 1.f); peakAt(outL, 26484 + 500, 26484 + 7000, &half);
		CHECK(fabsf(20.f * log10f(half / full)) < 1.f, "tone at half rate matches full rate (%.3f vs %.3f)", half, full);
	}

	/* Lfi through the delay: the echo at its time, the same on both sides */
	fresh(DELAY_LOFI, 0, 0.f, 0.f);
	LofiDelay_set(&d.lofi, 0.6f, 0.4f, 1.f, 0.f);
	run(clickIn, 2, 1.f);
	{
		const float want = 100.f + LofiDelay_timeFor(0.6f) * FS;
		const int at = peakAt(outL, 200, N, &lvl);
		CHECK(fabsf((float)at - want) <= 30.f, "Lfi: echo at %d, want ~%.0f", at, want);
		CHECK(lvl > 0.5f && lvl <= 0.61f, "Lfi: echo level %.3f (0.6 in)", lvl);
		CHECK(fabsf(outL[at] - outR[at]) < 1e-4f, "Lfi: both sides the same");
	}

	/* Kps through the delay: a click rings at the note, on both sides */
	fresh(DELAY_KPS, 0, 0.f, 0.f);
	KpsDelay_set(&d.kps, (float)kps_noteValue(45) / 127.f, 0.f, 1.f, 0.6f);	/* A3, 220 Hz */
	run(clickIn, 2, 1.f);
	{
		double best = 0, bf = 0;
		for(double f = 200; f < 240; f += 0.05)
		{
			double sn = 0, cs = 0;
			for(int i = 4000; i < 24000; i++) { sn += outL[i] * sin(2 * 3.14159265358979 * f * i / 44140.0); cs += outL[i] * cos(2 * 3.14159265358979 * f * i / 44140.0); }
			if(sn * sn + cs * cs > best) { best = sn * sn + cs * cs; bf = f; }
		}
		CHECK(fabs(1200.0 * log2(bf / 220.0)) < 5.0, "Kps: rings at 220 Hz (%.2f)", bf);
		peakAt(outL, 200, N, &lvl);
		CHECK(lvl > 0.1f && lvl <= 1.f, "Kps: a click makes it ring (%.3f)", lvl);
		CHECK(fabsf(outL[5000] - outR[5000]) < 1e-4f, "Kps: both sides the same");
	}
	/* Kps's pitch CV, read every block: 1 V on cv2 puts it up an octave */
	fresh(DELAY_KPS, 0, 0.f, 0.f);
	KpsDelay_set(&d.kps, (float)kps_noteValue(45) / 127.f, (float)kps_cvValue(2) / 127.f, 1.f, 0.6f);
	setCvIn(1, kps_cvReading(1.f));
	run(clickIn, 2, 1.f);
	CHECK(fabsf(KpsDelay_frequency(&d.kps) - 440.f) < 0.5f, "Kps: cv2 at 1 V, 440 Hz (%.2f)", KpsDelay_frequency(&d.kps));
	setCvIn(1, kps_cvReading(0.f));

	/* every type: silence in, silence out; dry/wet 0 is the plain sound;
	 * one output (mono) only writes the left slots */
	{
		const uint8_t types[4][2] = { { DELAY_SYNCED, 0 }, { DELAY_SYNCED, 1 }, { DELAY_LOFI, 0 }, { DELAY_KPS, 0 } };
		for(int k = 0; k < 4; k++)
		{
			fresh(types[k][0], types[k][1], 30000.f, 0.9f);
			if(types[k][0] == DELAY_LOFI) LofiDelay_set(&d.lofi, 0.5f, 0.5f, 0.5f, 1.f);
			if(types[k][0] == DELAY_KPS) KpsDelay_set(&d.kps, 0.5f, 0.f, 0.5f, 1.f);
			run(silence, 2, 1.f);
			peakAt(outL, 0, N, &lvl);
			CHECK(lvl == 0.f, "type %d: silence stays silent (%g)", k, lvl);

			fresh(types[k][0], types[k][1], 30000.f, 0.5f);
			if(types[k][0] == DELAY_LOFI) LofiDelay_set(&d.lofi, 0.5f, 0.5f, 0.5f, 0.5f);
			if(types[k][0] == DELAY_KPS) KpsDelay_set(&d.kps, 0.5f, 0.f, 0.5f, 0.5f);
			run(tone1k, 2, 0.f);
			float worst = 0;
			for(int i = 0; i < N; i++) worst = fmaxf(worst, fabsf(outL[i] - (float)(int16_t)(tone1k(i) * 32767.f) / 32767.f));
			CHECK(worst < 1e-4f, "type %d: dry/wet 0 is the plain sound (%g)", k, worst);

			fresh(types[k][0], types[k][1], 30000.f, 0.5f);
			if(types[k][0] == DELAY_LOFI) LofiDelay_set(&d.lofi, 0.5f, 0.5f, 0.5f, 0.5f);
			if(types[k][0] == DELAY_KPS) KpsDelay_set(&d.kps, 0.5f, 0.f, 0.5f, 0.5f);
			run(clickIn, 1, 1.f);
			peakAt(outR, 0, N, &lvl);
			CHECK(lvl == 0.f, "type %d: mono leaves the right slots alone", k);
			peakAt(outL, 200, N, &lvl);
			CHECK(lvl > 0.3f, "type %d: mono echo on the left (%g)", k, lvl);
		}
	}

	/* stock types still ping-pong; Lfi and Tdl don't */
	{
		Delay t; memset(&t, 0, sizeof t);
		t.delayType = DELAY_PINGPONG; CHECK(Delay_isPingPong(&t), "Pp is ping-pong");
		t.delayType = DELAY_NORMAL; CHECK(!Delay_isPingPong(&t), "Del isn't");
		t.delayType = DELAY_SYNCED; CHECK(!Delay_isPingPong(&t), "Tdl isn't");
		t.delayType = DELAY_LOFI; CHECK(!Delay_isPingPong(&t), "Lfi isn't");
		t.delayType = DELAY_KPS; CHECK(!Delay_isPingPong(&t), "Kps isn't");
		t.delayType = DELAY_KPS + 1; CHECK(Delay_isPingPong(&t), "an unknown type plays as ping-pong, like stock");
	}

	switchTests();

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
