/*
 * kpsDelay.h
 *
 * "Kps", the resonator delay type: a Karplus-Strong string. The delay is
 * one period of a note long, with a low-pass in its feedback loop, so the
 * drums going into the FX make it ring at that pitch, like a plucked or
 * struck string.
 *
 * Kits store it as delay type 4 (DELAY_KPS). Stock firmware plays a delay
 * type it doesn't know as ping-pong: there a Kps kit gives a ping-pong echo
 * (its note read as the time, its decay as the feedback).
 *
 * The delay page's columns, all 0..127:
 *   not  the note at 0 V, C0 to C7, in semitone steps
 *   cv   the pitch CV input: off, cv1 - cv5. 1V/oct in semitone steps: 0 V
 *        plays not, each volt up an octave higher, each volt down an
 *        octave lower (the inputs take -5..+5 V), from C0 up to C8.
 *        A CV has to pass the halfway point between two notes by a tenth
 *        of a semitone before the note moves.
 *
 * Reading the pitch CV: the input straight from the converter, averaged
 * over a few milliseconds (the stock reading holds still until the input
 * moves 5 steps of the converter, a sixth of a semitone, which can leave
 * it sitting next to the halfway point). A jump of more than half a
 * semitone, seen twice running, is taken at once, so sequencer steps
 * don't lag. The reading goes through a calibration of the input, a
 * point per volt from 0 to 5 V, set from r32's readout on the module
 * with a sequencer sending every C and F# from C0 to F#4: the input
 * turned out straight to within 0.04 of a semitone, 0 V reading 0.49812
 * and each volt 0.10016 (so the input tops out at about +5.0 V). Below
 * 0 V it carries on with the 0..1 V step. On the edit screen of the cv
 * column the reading shows live as a note and cents (0 V = C0), like a
 * tuner, averaged over about 0.15 s so it can be read.
 *   ton  how bright the string is: low is a soft strike that rings dull,
 *        127 a hard one that rings bright and metallic
 *   dec  how long it rings, 0.05 to 10 s (the fundamental; higher
 *        harmonics fade sooner, the more so the duller the tone, and high
 *        notes at dull settings can't ring the full time)
 *
 * Both inputs are added and the string goes to both outputs, like Del.
 * Note changes glide over a few milliseconds, so a CV step slides instead
 * of clicking. The loop is linear up to full scale and bends over smoothly
 * above it, and a DC blocker in the loop keeps it free of offset.
 */

#ifndef INC_SOUNDENGINE_DSPAUDIO_FX_KPSDELAY_H_
#define INC_SOUNDENGINE_DSPAUDIO_FX_KPSDELAY_H_

#include <stdint.h>

#define KPS_LINE			4096	/* samples, a power of 2 (C0 needs 2700) */
#define KPS_LOW_NOTE		12		/* MIDI note at knob 0: C0, 16.4 Hz */
#define KPS_NOTES			85		/* C0..C7 on the knob */
#define KPS_TOP_NOTE		108		/* with the CV: up to C8 */
#define KPS_CV_SMOOTH		0.008f	/* seconds: the CV reading's averaging */
#define KPS_CV_JUMP			0.004f	/* a reading this far off is a new note (half a semitone) */
#define KPS_CV_SHOW			0.15f	/* seconds: the readout's averaging */
#define KPS_CV_OPTIONS		6		/* off, cv1..cv5 */
#define KPS_MIN_DECAY		0.05f	/* seconds */
#define KPS_MAX_DECAY		10.f
#define KPS_MAX_FB			0.9995f

#ifdef __arm__
typedef __fp16 kps_sample_t;
#else
typedef float kps_sample_t;
#endif

typedef struct
{
	kps_sample_t* buffer;
	float sampleRate;
	int32_t writePtr;
	float delayTarget, delay;	/* one period, in samples, filters taken into account */
	float feedback, inGain;
	float fir;					/* the loop's damping, 0..0.25 */
	float r1, r2;				/* its last two inputs */
	float dcState, dcPrev;		/* the loop's DC blocker */
	float lpCoef, lpState;		/* the input's low-pass (the strike) */
	float inHp, inPrev;			/* the input's high-pass */
	float decay, tone;			/* seconds, 0..1 */
	uint8_t note;				/* semitones above C0, from the knob */
	uint8_t cvInput;			/* 0 off, 1..5 */
	int16_t cvNote;				/* semitones from the CV, -60..60 */
	uint8_t cvValid;			/* 0 until the CV input has been read */
	uint8_t cvJump;				/* the last reading was a jump away from cvAvg */
	float cvAvg;				/* the CV input's reading, averaged */
	float cvLast;				/* the reading before */
	float cvShow;				/* the reading averaged longer, for the readout */
	uint8_t snap;				/* 1: the next note jumps instead of gliding */
} KpsDelay;

/* the knob columns: value <-> note or CV option, and the encoder's steps */
uint8_t kps_note(uint8_t value);			/* 0..84 */
uint8_t kps_noteValue(uint8_t note);
uint8_t kps_noteStep(uint8_t value, int16_t steps);
uint8_t kps_cvInput(uint8_t value);			/* 0 off, 1..5 */
uint8_t kps_cvValue(uint8_t option);
uint8_t kps_cvStep(uint8_t value, int16_t steps);
/* "off" "cv1".."cv5" */
const char* kps_cvName(uint8_t option);

/* a CV input's 0..1 reading as 1V/oct semitones from 0 V, -60..60, and
 * rounded to the nearest; and the reading the calibration puts at a
 * voltage */
float kps_cvSemitonesF(float cv);
int16_t kps_cvSemitones(float cv);
float kps_cvReading(float volts);

/* buffer: KPS_LINE samples, cleared by the caller */
void KpsDelay_init(KpsDelay* k, kps_sample_t* buffer, float sampleRate);
/* back to silence (the caller clears the buffer); the next note jumps */
void KpsDelay_reset(KpsDelay* k);
/* the delay page's p1-p4, 0..1 */
void KpsDelay_set(KpsDelay* k, float note, float cv, float tone, float decay);
/* the selected CV input's reading, 0..1, every block of `samples`
 * (ignored with cv off) */
void KpsDelay_setCv(KpsDelay* k, float cv, uint16_t samples);
/* the CV as the edit screen shows it: 1 and its semitones from 0 V
 * (averaged, not rounded), or 0 with cv off or nothing read yet */
uint8_t KpsDelay_cvReadout(const KpsDelay* k, float* semis);
/* the MIDI note it rings at (with the CV), and its frequency */
uint8_t KpsDelay_midiNote(const KpsDelay* k);
float KpsDelay_frequency(const KpsDelay* k);

/* one sample: in is both inputs added (about -2..2), returns the string */
float KpsDelay_tick(KpsDelay* k, float in);

/* the FX bus: like Delay_process (kpsDelay_glue.c, module only) */
void KpsDelay_process(KpsDelay* k, int16_t* fxBuffer, int16_t* outL, int16_t* outR,
		uint16_t size, uint8_t channels, float dryWet);

#endif /* INC_SOUNDENGINE_DSPAUDIO_FX_KPSDELAY_H_ */
