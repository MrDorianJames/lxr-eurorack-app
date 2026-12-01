/* Host test: Kps, the resonator delay type (kpsDelay.c). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "Soundengine/DSPAudio/FX/kpsDelay.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

#define FS 44140.f
#define PI 3.14159265358979
static kps_sample_t buf[KPS_LINE];
static KpsDelay k;
#define N (3 * 44140)
static float y[N];

static float noise(void) { return (float)rand() / (float)RAND_MAX * 2.f - 1.f; }
static float val(uint8_t v) { return (float)v / 127.f; }

static void fresh(uint8_t note, uint8_t cv, float tone, float decay)
{
	memset(buf, 0, sizeof buf);
	KpsDelay_init(&k, buf, FS);
	KpsDelay_set(&k, val(kps_noteValue(note)), val(kps_cvValue(cv)), tone, decay);
}

/* the strongest frequency within 5% of f, from sample `from` for `len` */
static double peakHz(double f, int from, int len)
{
	double best = -1, bf = 0;
	for(double g = f * 0.95; g <= f * 1.05; g += f * 0.0002)
	{
		double s = 0, c = 0;
		for(int i = from; i < from + len; i++) { s += y[i] * sin(2 * PI * g * i / FS); c += y[i] * cos(2 * PI * g * i / FS); }
		if(s * s + c * c > best) { best = s * s + c * c; bf = g; }
	}
	return bf;
}
/* the level of frequency f around sample `at` (a window of `len`) */
static double levelAt(double f, int at, int len)
{
	double s = 0, c = 0;
	for(int i = at; i < at + len; i++) { s += y[i] * sin(2 * PI * f * i / FS); c += y[i] * cos(2 * PI * f * i / FS); }
	return sqrt(s * s + c * c) / len;
}

/* a CV input's 0..1 reading at v volts, as the calibration has it */
static float volts(float v) { return kps_cvReading(v); }
/* hold a CV reading for 40 blocks of 64 (58 ms): long enough to settle */
static void holdCv(float cv) { for(int i = 0; i < 40; i++) KpsDelay_setCv(&k, cv, 64); }
/* the input as measured with r32's readout: the 0..1 reading at 0, 0.5,
 * ... 4.5 V (a sequencer's C0, F#0, ... F#4), worked back from the note and
 * cents shown, and in between straight */
static const float measured[10] = { 0.49846f, 0.54809f, 0.59814f, 0.64815f, 0.69841f, 0.74863f, 0.79859f, 0.84876f, 0.89853f, 0.94906f };
static float measuredInput(float v)
{
	int i = (int)floorf(v * 2.f);
	if(i < 0) i = 0;
	if(i > 8) i = 8;
	return measured[i] + (v * 2.f - (float)i) * (measured[i + 1] - measured[i]);
}

int main(void)
{
	/* the knob columns: every note and CV input has a value, and the
	 * encoder steps one at a time */
	{
		int ok = 1;
		for(int n = 0; n < KPS_NOTES; n++) if(kps_note(kps_noteValue((uint8_t)n)) != n) ok = 0;
		CHECK(ok, "every note has its value");
		CHECK(kps_note(0) == 0 && kps_note(127) == KPS_NOTES - 1 && KPS_LOW_NOTE == 12 && KPS_LOW_NOTE + KPS_NOTES - 1 == 96, "the knob covers C0 to C7");
		CHECK(kps_note(kps_noteStep(kps_noteValue(30), 1)) == 31 && kps_note(kps_noteStep(kps_noteValue(30), -1)) == 29, "the encoder steps a semitone");
		CHECK(kps_note(kps_noteStep(127, 1)) == KPS_NOTES - 1 && kps_note(kps_noteStep(0, -1)) == 0, "and stops at the ends");
		for(int o = 0; o < KPS_CV_OPTIONS; o++) if(kps_cvInput(kps_cvValue((uint8_t)o)) != o) ok = 0;
		CHECK(ok && kps_cvInput(0) == 0 && kps_cvInput(127) == 5, "every CV option has its value");
		CHECK(!strcmp(kps_cvName(0), "off") && !strcmp(kps_cvName(3), "cv3") && !strcmp(kps_cvName(9), "off"), "CV names");
		CHECK(kps_cvInput(kps_cvStep(kps_cvValue(2), 1)) == 3, "the encoder steps a CV input");
	}

	/* 1V/oct over the -5..+5 V inputs: 0 V is no change, every volt is 12
	 * semitones, every twelfth of a volt one, through the calibration */
	{
		int ok = 1, worst = 0;
		for(int st = -60; st <= 60; st++)
			if(kps_cvSemitones(volts((float)st / 12.f)) != st) { ok = 0; worst = st; }
		CHECK(ok, "every semitone from -5 to +5 V (first miss at %d)", worst);
		CHECK(kps_cvSemitones(volts(0.f)) == 0 && kps_cvSemitones(volts(1.f)) == 12 && kps_cvSemitones(volts(-1.f)) == -12, "0, 1 and -1 V");
		/* a CV a third of a semitone off still reads as its note */
		CHECK(kps_cvSemitones(volts(2.f + 0.33f / 12.f)) == 24 && kps_cvSemitones(volts(2.f - 0.33f / 12.f)) == 24, "near a note rounds to it");
		CHECK(kps_cvSemitones(NAN) == -60 && kps_cvSemitones(2.f) == 60 && kps_cvSemitones(-1.f) == -60, "out of range CV");
		/* the calibration: a straight line, 0.49812 at 0 V and 0.10016 a volt */
		int same = 1;
		for(int v = -5; v <= 5; v++) if(fabsf(volts((float)v) - (0.49812f + 0.10016f * (float)v)) > 2e-5f) same = 0;
		CHECK(same, "the calibration is the measured line");
		CHECK(volts(-4.9f) > 0.f && volts(5.f) < 1.f, "-4.9..+5 V fit in the reading");
	}

	/* the input as measured: a sequencer stepping a semitone at a time from
	 * C0 (0 V) to F#4 (4.5 V), up and back down, into a Kps set to C0 plays
	 * every note it sends, each within a tenth of a semitone of the middle
	 * of its range */
	{
		fresh(0, 2, 0.8f, 0.5f);	/* C0, cv2 */
		int miss = -1;
		float worst = 0.f;
		for(int i = 0; i <= 108; i++)
		{
			const int n = i <= 54 ? i : 108 - i;
			holdCv(measuredInput((float)n / 12.f));
			if(KpsDelay_midiNote(&k) != 12 + n && miss < 0) miss = n;
			float s;
			KpsDelay_cvReadout(&k, &s);
			for(int j = 0; j < 200; j++) KpsDelay_setCv(&k, measuredInput((float)n / 12.f), 64);	/* let the readout settle */
			KpsDelay_cvReadout(&k, &s);
			if(fabsf(s - (float)n) > worst) worst = fabsf(s - (float)n);
		}
		CHECK(miss < 0, "the measured input: semitone %d of the run is wrong", miss);
		CHECK(worst < 0.1f, "the measured input reads within a tenth of a semitone (%.3f)", worst);
	}

	/* a noisy CV: the reading wanders a quarter of a semitone either way,
	 * every block, sitting a third of a semitone off its note. The note
	 * never moves and the averaged reading is within a tenth of a
	 * semitone. */
	{
		fresh(0, 1, 0.8f, 0.5f);
		const float centre = volts((48.f + 0.33f) / 12.f);	/* C4, a third of a semitone sharp */
		const float semi = volts(49.f / 12.f) - volts(48.f / 12.f);
		holdCv(centre);
		srand(5);
		int moved = 0;
		for(int i = 0; i < 20000; i++)
		{
			KpsDelay_setCv(&k, centre + 0.25f * semi * noise(), 64);
			if(KpsDelay_midiNote(&k) != 60) moved++;
		}
		float s = 0.f;
		CHECK(moved == 0, "a noisy CV holds its note (%d blocks off)", moved);
		CHECK(KpsDelay_cvReadout(&k, &s) && fabsf(s - 48.33f) < 0.1f, "and reads steady (%.2f)", s);
	}

	/* a step is taken within two blocks; one stray reading isn't */
	{
		fresh(0, 1, 0.8f, 0.5f);
		holdCv(volts(3.f));
		KpsDelay_setCv(&k, volts(3.f + 1.f / 12.f), 64);
		KpsDelay_setCv(&k, volts(3.f + 1.f / 12.f), 64);
		CHECK(KpsDelay_midiNote(&k) == 12 + 37, "a semitone step lands in two blocks (%d)", KpsDelay_midiNote(&k));
		holdCv(volts(3.f));
		KpsDelay_setCv(&k, volts(4.f), 64);
		KpsDelay_setCv(&k, volts(3.f), 64);
		holdCv(volts(3.f));
		CHECK(KpsDelay_midiNote(&k) == 12 + 36, "one stray reading doesn't move it (%d)", KpsDelay_midiNote(&k));
		holdCv(volts(1.f));
		CHECK(KpsDelay_midiNote(&k) == 12 + 12, "a big step lands too (%d)", KpsDelay_midiNote(&k));
	}

	/* the readout: only with a CV input that has been read */
	{
		float s = 99.f;
		fresh(0, 0, 0.8f, 0.5f);
		holdCv(volts(2.f));
		CHECK(!KpsDelay_cvReadout(&k, &s), "no readout with cv off");
		fresh(0, 3, 0.8f, 0.5f);
		CHECK(!KpsDelay_cvReadout(&k, &s), "nor before the input is read");
		holdCv(volts(2.5f));
		CHECK(KpsDelay_cvReadout(&k, &s) && fabsf(s - 30.f) < 0.05f, "2.5 V reads as 30 semitones (%.2f)", s);
	}

	/* in tune, C1 to C7, dull to bright (the strongest partial is the
	 * fundamental, within 5 cents) */
	{
		const float tones[3] = { 0.f, 0.5f, 1.f };
		for(int t = 0; t < 3; t++)
		for(int n = 0; n <= 84; n += 12)
		{
			fresh((uint8_t)n, 0, tones[t], 0.8f);
			srand(1);
			const int len = n == 0 ? N : 44140;
			for(int i = 0; i < len; i++) y[i] = KpsDelay_tick(&k, i < 400 ? 0.5f * noise() : 0.f);
			const double f0 = KpsDelay_frequency(&k);
			/* low notes need a longer look */
			const double got = peakHz(f0, 2000, n == 0 ? N - 2000 : n < 24 ? 32000 : 8000);
			const double cents = 1200.0 * log2(got / f0);
			CHECK(fabs(cents) < 5.0, "C%d tone %.1f: %.2f Hz, want %.2f (%.1f cents)", n / 12, tones[t], got, f0, cents);
			if(n == 0) CHECK(fabsf((float)f0 - 16.3516f) < 0.01f, "the knob's bottom is C0 (%.3f Hz)", f0);
		}
		CHECK(fabsf(KpsDelay_frequency(&k) - 2093.f) < 1.f, "the knob's top is C7");
	}

	/* the CV moves the note: 0 V plays not, a volt up is twice the pitch,
	 * a volt down half, and it stays within C0..C8 */
	{
		fresh(36, 1, 0.8f, 0.5f);				/* C3, cv1 */
		CHECK(KpsDelay_midiNote(&k) == 48, "C3 before the CV is read (%d)", KpsDelay_midiNote(&k));
		holdCv(volts(0.f));
		CHECK(KpsDelay_midiNote(&k) == 48, "0 V plays not (%d)", KpsDelay_midiNote(&k));
		const float base = KpsDelay_frequency(&k);
		holdCv(volts(1.f));
		CHECK(fabsf(KpsDelay_frequency(&k) / base - 2.f) < 1e-3f, "1 V up is an octave (%.2f -> %.2f)", base, KpsDelay_frequency(&k));
		holdCv(volts(-1.f));
		CHECK(fabsf(KpsDelay_frequency(&k) / base - 0.5f) < 1e-3f, "1 V down is an octave down (%.2f -> %.2f)", base, KpsDelay_frequency(&k));
		holdCv(1.f);
		CHECK(KpsDelay_midiNote(&k) == KPS_TOP_NOTE, "never past C8 (%d)", KpsDelay_midiNote(&k));
		holdCv(0.f);
		CHECK(KpsDelay_midiNote(&k) == KPS_LOW_NOTE, "never under C0 (%d)", KpsDelay_midiNote(&k));
		/* a new input is read afresh, however far it is from the last */
		KpsDelay_set(&k, val(kps_noteValue(36)), val(kps_cvValue(3)), 0.8f, 0.5f);
		KpsDelay_setCv(&k, volts(2.f), 64);	/* one reading */
		CHECK(KpsDelay_midiNote(&k) == 72, "a new input reads afresh (%d)", KpsDelay_midiNote(&k));
		/* cv off: the CV is ignored */
		fresh(36, 0, 0.8f, 0.5f);
		holdCv(volts(3.f));
		CHECK(KpsDelay_midiNote(&k) == KPS_LOW_NOTE + 36, "cv off ignores the CV");
	}

	/* a CV sitting between two notes doesn't flicker between them */
	{
		fresh(36, 1, 0.8f, 0.5f);
		const float base = volts(-2.f);	/* right on a note */
		holdCv(base);
		const uint8_t n0 = KpsDelay_midiNote(&k);
		/* find where the next step starts, then wobble right around it */
		float edge = base;
		while(kps_cvSemitones(edge) == kps_cvSemitones(base)) edge += 0.00001f;
		int flips = 0;
		uint8_t last = n0;
		for(int i = 0; i < 1000; i++)
		{
			KpsDelay_setCv(&k, edge + ((i & 1) ? 0.0003f : -0.0003f), 64);
			if(KpsDelay_midiNote(&k) != last) { flips++; last = KpsDelay_midiNote(&k); }
		}
		CHECK(flips <= 1, "a wobbling CV moves the note at most once (%d)", flips);
		holdCv(edge + 0.0035f);	/* nearly half a semitone on */
		CHECK(KpsDelay_midiNote(&k) == n0 + 1, "a clear move up moves it");
		holdCv(base);
		CHECK(KpsDelay_midiNote(&k) == n0, "and back");
	}

	/* dec: the fundamental takes about that long to fall 60 dB */
	{
		const float decs[3] = { 0.3f, 0.5f, 0.7f };
		for(int d = 0; d < 3; d++)
		{
			fresh(36, 0, 1.f, decs[d]);
			srand(2);
			for(int i = 0; i < N; i++) y[i] = KpsDelay_tick(&k, i < 300 ? 0.5f * noise() : 0.f);
			const double f0 = KpsDelay_frequency(&k);
			const double want = 0.05 * pow(200.0, decs[d]);
			const int a = 2000, len = 2048;
			const int b = a + (int)(0.5 * want * FS);
			const double drop = 20.0 * log10(levelAt(f0, b, len) / levelAt(f0, a, len));
			const double t60 = (double)(b - a) / FS * (-60.0 / drop);
			CHECK(fabs(t60 / want - 1.0) < 0.2, "dec %.1f: rings %.2f s, want %.2f", decs[d], t60, want);
		}
	}

	/* loud noise, every corner, and a tone right at the note: never past
	 * full scale, no NaN, quiet again after (unless it's set to ring on) */
	{
		const float set[][3] = { { 0.f, 0.f }, { 0.f, 1.f }, { 1.f, 0.f }, { 1.f, 1.f }, { 0.5f, 0.5f } };
		const uint8_t notes[4] = { 0, 12, 48, 84 };
		for(unsigned s = 0; s < sizeof set / sizeof set[0]; s++)
		for(int n = 0; n < 4; n++)
		{
			fresh(notes[n], 0, set[s][0], set[s][1]);
			srand(9);
			float peak = 0; int bad = 0;
			for(int i = 0; i < 44140; i++)
			{
				const float o = KpsDelay_tick(&k, 2.f * noise());
				if(isnan(o)) bad = 1;
				peak = fmaxf(peak, fabsf(o));
			}
			CHECK(!bad && peak <= 1.f, "tone %.1f dec %.1f note %d: bounded (%g)", set[s][0], set[s][1], notes[n], peak);
		}
		fresh(36, 0, 1.f, 1.f);
		float peak = 0;
		for(int i = 0; i < 2 * 44140; i++)
			peak = fmaxf(peak, fabsf(KpsDelay_tick(&k, 0.8f * sinf((float)(2 * PI * 130.8128 * i / FS)))));
		CHECK(peak <= 1.f && peak > 0.8f, "a tone at the note, longest ring: loud but never past full scale (%g)", peak);
		/* short decay: quiet within a second */
		fresh(36, 0, 0.5f, 0.f);
		srand(3);
		float tail = 0;
		for(int i = 0; i < 2 * 44140; i++)
		{
			const float o = KpsDelay_tick(&k, i < 44140 ? noise() : 0.f);
			if(i > 44140 + 22070) tail = fmaxf(tail, fabsf(o));
		}
		CHECK(tail < 1e-4f, "shortest dec dies away (%g)", tail);
	}

	/* an offset going in doesn't come out */
	{
		fresh(36, 0, 0.7f, 1.f);
		double mean = 0;
		for(int i = 0; i < 3 * 44140; i++)
		{
			const float o = KpsDelay_tick(&k, 0.3f);
			if(i >= 2 * 44140) mean += o;
		}
		mean /= 44140;
		CHECK(fabs(mean) < 0.005, "a steady offset is blocked (%g left)", mean);
	}

	/* silence in, silence out */
	{
		fresh(42, 0, 1.f, 1.f);
		float peak = 0;
		for(int i = 0; i < 44140; i++) peak = fmaxf(peak, fabsf(KpsDelay_tick(&k, 0.f)));
		CHECK(peak == 0.f, "silence stays silent (%g)", peak);
	}

	/* a note change while it rings glides: no step bigger than the string's
	 * own (a click would be) */
	{
		fresh(36, 0, 1.f, 0.8f);
		srand(4);
		float before = 0, after = 0, prev = 0;
		for(int i = 0; i < 44140; i++)
		{
			if(i == 20000) KpsDelay_set(&k, val(kps_noteValue(43)), 0.f, 1.f, 0.8f);
			const float o = KpsDelay_tick(&k, i < 400 ? 0.5f * noise() : 0.f);
			if(i > 10000 && i < 20000) before = fmaxf(before, fabsf(o - prev));
			if(i >= 20000 && i < 21000) after = fmaxf(after, fabsf(o - prev));
			prev = o;
		}
		CHECK(after < 1.5f * before + 1e-3f, "note change: steps %.4f against %.4f before", after, before);
		CHECK(fabsf(k.delay - k.delayTarget) < 0.01f, "and it got there");
	}

	/* reset: silence, and the next note jumps */
	{
		fresh(36, 0, 1.f, 0.8f);
		KpsDelay_set(&k, val(kps_noteValue(72)), 0.f, 1.f, 0.8f);
		CHECK(fabsf(k.delay - k.delayTarget) > 10.f, "a change glides");
		memset(buf, 0, sizeof buf);
		KpsDelay_reset(&k);
		CHECK(k.delay == k.delayTarget && k.writePtr == 0, "after reset it jumps, the string starts over");
	}

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
