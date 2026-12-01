/*
 * clockSync.c
 *
 * Tempo from an external clock or a steady drum trigger. See clockSync.h.
 * Pure logic: the firmware feeds it pulses and input samples
 * (clockSync_glue.c), so the tempo detection can be tested on a PC.
 */

#include "clockSync.h"
#include "globalMix.h"
#include <math.h>

#define DEBOUNCE_MS			4		/* edges closer than this are one pulse */
#define MAX_GAP_MS			3000	/* longer: the clock stopped, start over */
#define LOCK_TOLERANCE		0.10f	/* intervals within 10% count as the same */
#define EXTRA_HIT_RATIO		0.80f	/* shorter than 80% of a pulse: a fill, ignored */
#define GRID_TOLERANCE		0.20f	/* 1.8..2.2 pulses counts as 2 (a missing hit) */
#define MAX_PULSES_PER_GAP	8
#define SNAP_CHANGE			0.04f	/* a steady tempo 4% off the current one replaces it */
#define NEAR_CHANGE			1.5f	/* tempo changes up to 1.5x need... */
#define NEAR_RELOCK			4		/* ...4 steady intervals; bigger ones... */
#define FAR_RELOCK			12		/* ...12, so a short roll isn't a new tempo
									   (also 24 ppqn: averages out its jitter) */
#define PULSE_SHOW_MS		100
#define CV_MIN_RANGE		300		/* of 4095: smaller swings aren't a clock */
#define CV_FOLLOW			(1.f/4096.f)	/* per ms: how fast the CV range adapts */

static const uint8_t pulsesPerQuarter[CLOCK_NUM_RATES] = { 1, 2, 4, 24 };

/* tempo measurement */
static uint32_t cs_last;			/* last pulse on the beat grid */
static uint8_t  cs_haveLast;
static float    cs_period;			/* ms per pulse, 0 = not locked on yet */
static float    cs_cand[3];			/* intervals while locking on */
static uint8_t  cs_candN;
static float    cs_lastBpm;			/* kept when the clock stops or the source changes */
static uint8_t  cs_haveLastBpm;
static uint8_t  cs_measured;		/* locked on since the last restart */
static float    cs_reportedBpm;

/* every interval between pulses, for tempo changes */
#define RAW_LEN	FAR_RELOCK
static float    cs_raw[RAW_LEN];	/* newest at cs_rawPos - 1 */
static uint8_t  cs_rawPos, cs_rawN;
static uint32_t cs_rawLast;
static uint8_t  cs_haveRaw;

/* display, inputs */
static uint32_t cs_pulseAt;
static uint8_t  cs_pulseValid;
static float    cs_cvHi, cs_cvLo;
static uint8_t  cs_cvInit, cs_cvHigh;
static uint8_t  cs_accHigh;

/* quarter notes, for the EDIT LED */
static uint8_t  cs_beatCount;		/* pulses since the last beat */
static volatile uint8_t cs_beat;	/* a beat to show */

/* ---------------------------------------------------------------------- */
static uint8_t cs_src(void)  { return globalMix.clockSrc < CLOCK_NUM_SRC ? globalMix.clockSrc : CLOCK_SRC_OFF; }
static uint8_t cs_ppq(void)  { return pulsesPerQuarter[globalMix.clockRate < CLOCK_NUM_RATES ? globalMix.clockRate : 0]; }
/* ---------------------------------------------------------------------- */
void clockSync_restart(void)
{
	cs_haveLast = 0;
	cs_period = 0;
	cs_candN = 0;
	cs_measured = 0;
	cs_rawN = 0;
	cs_rawPos = 0;
	cs_haveRaw = 0;
	cs_cvInit = 0;
	cs_cvHigh = 0;
	cs_accHigh = 0;
	cs_pulseValid = 0;
	cs_beatCount = 0;
	cs_beat = 0;
}
/* ---------------------------------------------------------------------- */
/* the clock (re)started: this pulse is a beat */
static void cs_beatStart(void)
{
	cs_beatCount = 0;
	cs_beat = 1;
}
/* n pulses on the grid: a beat if they land on one */
static void cs_beatAdd(uint8_t n)
{
	const uint8_t ppq = cs_ppq();
	uint16_t c = (uint16_t)(cs_beatCount + n);
	if(c >= ppq)
	{
		c = (uint16_t)(c % ppq);
		if(c == 0) cs_beat = 1;
	}
	cs_beatCount = (uint8_t)c;
}
uint8_t clockSync_takeBeat(void)
{
	const uint8_t b = cs_beat;
	cs_beat = 0;
	return b;
}
/* ---------------------------------------------------------------------- */
static void cs_setPeriod(float period)
{
	cs_period = period;
	cs_lastBpm = 60000.f / (period * (float)cs_ppq());
	cs_haveLastBpm = 1;
	cs_measured = 1;
}
/* ---------------------------------------------------------------------- */
/* all of the newest n intervals within LOCK_TOLERANCE of their mean? */
static uint8_t cs_steady(uint8_t n, float *mean)
{
	if(cs_rawN < n) return 0;
	float sum = 0;
	for(uint8_t i = 0; i < n; i++) sum += cs_raw[(cs_rawPos + RAW_LEN - 1 - i) % RAW_LEN];
	const float m = sum / n;
	for(uint8_t i = 0; i < n; i++)
	{
		const float v = cs_raw[(cs_rawPos + RAW_LEN - 1 - i) % RAW_LEN];
		if(fabsf(v - m) > m * LOCK_TOLERANCE) return 0;
	}
	*mean = m;
	return 1;
}
/* ---------------------------------------------------------------------- */
/* a different tempo that has held long enough replaces the current one */
static void cs_checkTempoChange(uint32_t nowMs)
{
	float m;
	if(!cs_steady(cs_ppq() >= 24 ? FAR_RELOCK : NEAR_RELOCK, &m)) return;
	const float ratio = m / cs_period;
	if(ratio > 1.f - SNAP_CHANGE && ratio < 1.f + SNAP_CHANGE) return;	/* smoothing follows it */
	if(ratio >= NEAR_CHANGE || ratio <= 1.f / NEAR_CHANGE)
	{
		if(!cs_steady(FAR_RELOCK, &m)) return;
	}
	cs_setPeriod(m);
	cs_last = nowMs;
}
/* ---------------------------------------------------------------------- */
void clockSync_pulse(uint32_t nowMs)
{
	if(cs_src() == CLOCK_SRC_OFF) return;

	/* every pulse: interval for tempo changes */
	if(cs_haveRaw)
	{
		const uint32_t riv = nowMs - cs_rawLast;
		if(riv < DEBOUNCE_MS) return;				/* the same pulse again */
		if(riv > MAX_GAP_MS) cs_rawN = 0;
		else
		{
			cs_raw[cs_rawPos] = (float)riv;
			cs_rawPos = (uint8_t)((cs_rawPos + 1) % RAW_LEN);
			if(cs_rawN < RAW_LEN) cs_rawN++;
		}
	}
	cs_rawLast = nowMs;
	cs_haveRaw = 1;
	cs_pulseAt = nowMs;
	cs_pulseValid = 1;

	if(!cs_haveLast)
	{
		cs_last = nowMs;
		cs_haveLast = 1;
		cs_beatStart();
		return;
	}

	const float iv = (float)(nowMs - cs_last);
	if(iv > MAX_GAP_MS || (cs_period > 0 && iv > (MAX_PULSES_PER_GAP + 0.5f) * cs_period))
	{
		/* the clock stopped and started again: start counting from here */
		cs_last = nowMs;
		cs_candN = 0;
		cs_beatStart();
		return;
	}

	if(cs_period <= 0)
	{
		/* locking on: 3 similar intervals in a row */
		cs_last = nowMs;
		cs_beatAdd(1);
		if(cs_candN == 3) { cs_cand[0] = cs_cand[1]; cs_cand[1] = cs_cand[2]; cs_candN = 2; }
		cs_cand[cs_candN++] = iv;
		if(cs_candN == 3)
		{
			const float m = (cs_cand[0] + cs_cand[1] + cs_cand[2]) / 3.f;
			uint8_t ok = 1;
			for(uint8_t i = 0; i < 3; i++) if(fabsf(cs_cand[i] - m) > m * LOCK_TOLERANCE) ok = 0;
			if(ok) cs_setPeriod(m);
		}
		return;
	}

	const float ratio = iv / cs_period;
	if(ratio < EXTRA_HIT_RATIO)
	{
		/* a fill or ghost note between pulses: not on the grid */
		cs_checkTempoChange(nowMs);
		return;
	}

	const float n = floorf(ratio + 0.5f);
	cs_beatAdd((uint8_t)(n < 1.f ? 1.f : n));	/* at most 8: longer gaps restart above */
	if(n >= 1.f && n <= MAX_PULSES_PER_GAP && fabsf(ratio - n) <= GRID_TOLERANCE)
	{
		/* on the grid, n pulses after the last one (n > 1: hits were missing) */
		const float alpha = (cs_ppq() >= 24) ? 0.05f : 0.2f;
		cs_setPeriod(cs_period + alpha * (iv / n - cs_period));
	}
	cs_last = nowMs;
	cs_checkTempoChange(nowMs);
}
/* ---------------------------------------------------------------------- */
void clockSync_triggerInput(uint8_t input, uint32_t nowMs)
{
	if(cs_src() == CLOCK_SRC_TRIG1 + input) clockSync_pulse(nowMs);
}
/* ---------------------------------------------------------------------- */
void clockSync_accentSample(uint8_t high, uint32_t nowMs)
{
	if(high && !cs_accHigh) clockSync_pulse(nowMs);
	cs_accHigh = high ? 1 : 0;
}
/* ---------------------------------------------------------------------- */
void clockSync_cvSample(uint16_t value, uint32_t nowMs)
{
	/* the switching level adapts to the clock's low and high voltage, so it
	 * works for 5 V and 10 V clocks and any CV input scaling */
	const float v = (float)value;
	if(!cs_cvInit) { cs_cvHi = cs_cvLo = v; cs_cvInit = 1; }
	if(v > cs_cvHi) cs_cvHi = v; else cs_cvHi -= (cs_cvHi - v) * CV_FOLLOW;
	if(v < cs_cvLo) cs_cvLo = v; else cs_cvLo += (v - cs_cvLo) * CV_FOLLOW;

	const float range = cs_cvHi - cs_cvLo;
	if(range < CV_MIN_RANGE) { cs_cvHigh = 0; return; }

	if(!cs_cvHigh && v > cs_cvLo + 0.6f * range)
	{
		cs_cvHigh = 1;
		clockSync_pulse(nowMs);
	}
	else if(cs_cvHigh && v < cs_cvLo + 0.4f * range)
	{
		cs_cvHigh = 0;
	}
}
/* ---------------------------------------------------------------------- */
float clockSync_bpm(void)
{
	if(cs_src() != CLOCK_SRC_OFF && cs_haveLastBpm) return cs_lastBpm;
	uint8_t bpm = globalMix.clockBpm;
	if(bpm < CLOCK_BPM_MIN || bpm > CLOCK_BPM_MAX) bpm = CLOCK_BPM_DEFAULT;
	return (float)bpm;
}
/* ---------------------------------------------------------------------- */
uint8_t clockSync_hasTempo(void)
{
	return cs_src() != CLOCK_SRC_OFF && cs_measured;
}
/* ---------------------------------------------------------------------- */
uint8_t clockSync_pulseSeen(uint32_t nowMs)
{
	return cs_src() != CLOCK_SRC_OFF && cs_pulseValid && (uint32_t)(nowMs - cs_pulseAt) < PULSE_SHOW_MS;
}
/* ---------------------------------------------------------------------- */
uint8_t clockSync_takeTempoChanged(void)
{
	const float bpm = clockSync_bpm();
	if(fabsf(bpm - cs_reportedBpm) < 0.05f) return 0;
	cs_reportedBpm = bpm;
	return 1;
}
/* ---------------------------------------------------------------------- */
uint8_t clockSync_isAccentClock(uint8_t accent)
{
	return cs_src() == CLOCK_SRC_ACC1 + accent;
}
/* ---------------------------------------------------------------------- */
int8_t clockSync_polledCv(void)
{
	const uint8_t s = cs_src();
	return (s >= CLOCK_SRC_CV1 && s < CLOCK_SRC_CV1 + CLOCK_NUM_CV) ? (int8_t)(s - CLOCK_SRC_CV1) : -1;
}
int8_t clockSync_polledAccent(void)
{
	const uint8_t s = cs_src();
	return (s >= CLOCK_SRC_ACC1 && s < CLOCK_SRC_ACC1 + CLOCK_NUM_ACC) ? (int8_t)(s - CLOCK_SRC_ACC1) : -1;
}
/* ---------------------------------------------------------------------- */
const char* clockSync_srcLabel(uint8_t src)
{
	static const char* const labels[CLOCK_NUM_SRC] = {
		"off", "cv1", "cv2", "cv3", "cv4", "cv5",
		"tr1", "tr2", "tr3", "tr4", "tr5", "tr6", "tr7",
		"ac1", "ac2", "ac3", "ac4", "ac5", "ac6" };
	return labels[src < CLOCK_NUM_SRC ? src : 0];
}
const char* clockSync_rateLabel(uint8_t rate)
{
	static const char* const labels[CLOCK_NUM_RATES] = { "1/4", "1/8", "16", "24p" };
	return labels[rate < CLOCK_NUM_RATES ? rate : 0];
}
