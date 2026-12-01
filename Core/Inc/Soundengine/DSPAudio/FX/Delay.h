/*
 * simpleDelay.h
 *
 *  Created on: 29.11.2013
 *      Author: Julian
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */

#ifndef SIMPLEDELAY_H_
#define SIMPLEDELAY_H_


#include "../1PoleLp.h"
#include "Soundengine/DSPAudio/FX/FxRamBuffer.h"
#include "Soundengine/DSPAudio/FX/halfRate.h"
#include "Soundengine/DSPAudio/FX/lofiDelay.h"
#include "Soundengine/DSPAudio/FX/kpsDelay.h"
/*
#include "filter.h"
#include "shaper.h"
#include "Redux.h"
#*/
//#include "OtaFourPole.h"
/*
 * size =
 * variation =
 * composition = filter LP
 */

#define SECONDS_TO_SAMPLES(s) (s*REAL_FS)

#define LOW_MIN SECONDS_TO_SAMPLES(0.0006)
#define LOW_MAX SECONDS_TO_SAMPLES(0.02)

#define HI_MIN SECONDS_TO_SAMPLES(0.02)
#define HI_MAX FX_BUFFER_SIZE //SECONDS_TO_SAMPLES(6)

enum DelayTypesEnum
{
	DELAY_NORMAL,
	DELAY_PINGPONG,
	DELAY_SYNCED,	/* Tdl: like DELAY_NORMAL, time from a note division (delaySync.h).
					 * Stock firmware plays any type above Pp as ping-pong. */
	DELAY_LOFI,		/* Lfi: the lo-fi delay (lofiDelay.h) */
	DELAY_KPS		/* Kps: the resonator, a Karplus-Strong string (kpsDelay.h) */
};

typedef struct DelayStruct
{

	uint32_t oldRead;
	uint32_t newRead;
	uint32_t write;
	float fracReadNew,fracReadOld;
	float interpValue;
	float interpStep;
	int16_t tmpBuffer[2];
	int16_t tmpBuffer2[2]; //used for stereo or pingpong delay
	float feedback;
	float range;

	float delayTime;
	float pendingDelayTime;
	uint8_t timePending;

	OnePoleFilter tone;
	OnePoleFilter tone2;
	//RingBuffer timeBuffer;
	uint8_t delayType;
	float syncSamples;	/* Tdl: the delay in samples, 0 otherwise */
	uint8_t halfRate;	/* Tdl: 1 while it runs at half rate (delayHalfRate.c) */
	uint8_t halfPhase;
	HalfRateFilter halfIn, halfOut;
	LofiDelay lofi;		/* Lfi */
	KpsDelay kps;		/* Kps */
	__fp16* mem;		/* Del's and Tdl's memory: FX_BUFFER, or Tdl's own (delayHalfRate.c) */
	uint32_t mask;		/* its size less one, a power of 2 less one */
} Delay;

/* ping-pong uses the buffer in two halves; Del, Tdl, Lfi and Kps use it in
 * one piece. Like stock, a type this firmware doesn't know plays as
 * ping-pong. */
static inline uint8_t Delay_isPingPong(const Delay* d)
{
	return d->delayType == DELAY_PINGPONG || d->delayType > DELAY_KPS;
}


void Delay_init(Delay* d);
void Delay_calcBuffer(Delay* d, uint8_t bufferIdx);
void Delay_process(Delay *d, int16_t *fxBuffer,int16_t* outL, int16_t* outR, uint16_t size,  uint8_t channels, float dryWet);
void Delay_processPingPong(Delay *d, int16_t *fxBuffer,int16_t* outL, int16_t* outR, uint16_t size,  uint8_t channels, float dryWet);
void Delay_setDelayTime(Delay* d, float t);
void Delay_setFeedback(Delay* d, float fb);
void Delay_setRange(Delay* d, float r);
void Delay_setFilter(Delay* d, float f);
/* Tdl at half rate (delayHalfRate.c) */
void Delay_processHalfRate(Delay *d, int16_t *fxBuffer,int16_t* outL, int16_t* outR, uint16_t size,  uint8_t channels, float dryWet);
/* the custom types' state back to silence, after the FX buffer was cleared */
void Delay_resetCustom(Delay* d);
/* Tdl's own memory, in the main RAM (delayHalfRate.c): 1.48 s at the full
 * rate, 2.97 s at half rate, against FX_BUFFER's 0.74 s */
#define DELAY_SYNC_MEMORY_SIZE	0xFFFF	/* less one, like FX_BUFFER_SIZE */
extern __fp16 delaySyncMemory[DELAY_SYNC_MEMORY_SIZE + 1];
/* the delay's memory (delaySwitch.h): Tdl always delaySyncMemory, all of
 * it; the other types 32k samples of mem (FX_BUFFER or delaySyncMemory).
 * The pointers are pulled inside it. Call with the audio interrupt held off,
 * or from it. */
void Delay_useMemory(Delay* d, __fp16* mem);
/* the type's own memory: Tdl delaySyncMemory, the others FX_BUFFER */
void Delay_selectMemory(Delay* d);
/* the delay starts over in mem, from silence (the caller clears it), with
 * its settings kept. Of the custom engines only the type's own is reset
 * (Lfi's history is shared with a tail). */
void Delay_restart(Delay* d, __fp16* mem);
/* Tdl's memory to silence */
void Delay_clearSyncMemory(void);





#endif /* SIMPLEDELAY_H_ */
