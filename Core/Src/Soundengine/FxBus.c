/*
 * FxBus.c
 *
 *  Created on: 26.08.2020
 *      Author: julian
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */


#include <string.h>
#include "Soundengine/FxBus.h"
#include "Soundengine/DSPAudio/FX/delaySync.h"
#include <math.h>
#include "clockSync.h"
#include "Soundengine/DSPAudio/BufferTools.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/DSPAudio/FX/delaySwitch.h"
INDTCMZ FxBus fxBus;
//the delay type switched away from, ringing out (delaySwitch.h); in the main RAM
static DelaySwitch delaySwitch;
static void FxBus_delayTail(int16_t* out, uint32_t size, uint8_t channels);

void FxBus_init()
{
	fxBus.dryWet = 0;
	fxBus.audioRouting = 0;
	fxBus.fxType = FX_OFF;

	fxBus.delay.delayType = DELAY_NORMAL;

	Distortion_init(&fxBus.distortion);
	Ringmod_init(&fxBus.ringmod);
	Compressor_init(&fxBus.compressor);
	Delay_init(&fxBus.delay);
	DelaySwitch_init(&delaySwitch);
#if !USE_REVERB
	CloudsReverb_init(&fxBus.cloudsReverb, FX_BUFFER, REAL_FS);
#endif
	ModDelay_init(&fxBus.modDelay, FX_BUFFER, REAL_FS);



#if USE_REVERB
	Reverb_init(&fxBus.reverb);
#endif
}

IN_ITCM_RAM void FxBus_process(int16_t *fxBuffer, int16_t* outL,int16_t* outR,int16_t* outL2, int16_t* outR2, uint32_t size)
{
	int16_t* out;
	int16_t* out2 = NULL;
	// < MIXER_ROUTING_DAC1_L -> stereo 1 or 2
	const uint8_t channels = fxBus.audioRouting < MIXER_ROUTING_DAC1_L ? 2 : 1;
	switch(fxBus.audioRouting)
	{
	default:
	case MIXER_ROUTING_DAC1_STEREO:
		out = outL2;
		out2 = outR2;
		break;
	case MIXER_ROUTING_DAC2_STEREO:
		out = outL;
		out2 = outR;
		break;
	case MIXER_ROUTING_DAC1_L:
		out = outL2;
		break;
	case MIXER_ROUTING_DAC1_R:
		out = outR2;
		break;
	case MIXER_ROUTING_DAC2_L:
		out = outL;
		break;
	case MIXER_ROUTING_DAC2_R:
		out = outR;
		break;

	}

	switch(fxBus.fxType)
	{
	default:
	case FX_OFF:
		{
			if(channels == 2)
			{
				int32_t* stereoIn = (int32_t*)fxBuffer;
				int32_t* stereoOut = (int32_t*)out;

				for(uint8_t i=0;i<size;i++)
				{
					//add stereo samples using SIMD
					*stereoOut = __QADD16(*stereoOut, *stereoIn);
					stereoOut++;
					stereoIn++;
				}
			}
			else
			{
				int32_t* in = (int32_t*)fxBuffer;
				for(uint8_t i=0;i<size;i++)
				{
					*out =  __QADD16(*out, *in);
					out +=2;
					in++;

				}
			}
		}
		break;

	case FX_DISTORTION:
		Distortion_process(&fxBus.distortion, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;

	case FX_RING:
		Ringmod_process(&fxBus.ringmod, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;

	case FX_COMPRESSOR:
		Compressor_process(&fxBus.compressor, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;

#if !USE_REVERB
	case FX_CLOUDS_REVERB:
		CloudsReverb_process(&fxBus.cloudsReverb, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;
#endif

	case FX_CHORUS:
	case FX_FLANGER:
		ModDelay_process(&fxBus.modDelay, fxBus.fxType == FX_FLANGER, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;

	case FX_DELAY:
		if(!Delay_isPingPong(&fxBus.delay))
		{
			Delay_process(&fxBus.delay, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		}
		else
		{
			Delay_processPingPong(&fxBus.delay, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		}
		FxBus_delayTail(out, size, channels);	//the type switched away from, fading
		break;
#if USE_REVERB
	case FX_REVERB:
		Reverb_process(&fxBus.reverb, fxBuffer, out, out2, size, channels, fxBus.dryWet);
		break;
#endif

	}

}

void FxBus_prepareFxChange()
{
	//clear the shared FX buffer on every FX type change, so the new effect
	//never starts with the previous effect's audio (leftover echoes, or
	//noise when a buffer holds data in another number format)
	memset(FX_BUFFER, 0, (FX_BUFFER_SIZE+1)*sizeof(__fp16) );
	Delay_clearSyncMemory();	//Tdl's own memory
	DelaySwitch_reset(&delaySwitch);
	Ringmod_resetPhase(&fxBus.ringmod);
	CloudsReverb_reset(&fxBus.cloudsReverb);
	ModDelay_reset(&fxBus.modDelay);
	Delay_resetCustom(&fxBus.delay);
}

IN_ITCM_RAM void FxBus_updateParameter()
{
	switch(fxBus.fxType)
	{
	case FX_OFF:

		break;

	case FX_DISTORTION:
		Distortion_setDrive(&fxBus.distortion, fxBus.parameter[0] );
		Distortion_setParam1(&fxBus.distortion, fxBus.parameter[1] );
		Distortion_setParam2(&fxBus.distortion, fxBus.parameter[2] );
		Distortion_setParam3(&fxBus.distortion, fxBus.parameter[3] );
		break;

	case FX_RING:
		Ringmod_setFreq(&fxBus.ringmod, fxBus.parameter[0] );
		//Ringmod_setWave(&fxBus.ringmod, fxBus.parameter[1] );
		break;

	case FX_COMPRESSOR:

		Compressor_setAttack(&fxBus.compressor , fxBus.parameter[0]);
		Compressor_setRelease(&fxBus.compressor , fxBus.parameter[1]);
		Compressor_setTreshold(&fxBus.compressor , fxBus.parameter[2]);
		Compressor_setGain(&fxBus.compressor , fxBus.parameter[3]);
		break;

	case FX_DELAY:
		FxBus_syncDelayTime();	//Tdl: before the time is set (setRange sets it too)
		Delay_setRange(&fxBus.delay, fxBus.parameter[1]);
		Delay_setDelayTime(&fxBus.delay, fxBus.parameter[0]);
		Delay_setFilter(&fxBus.delay, fxBus.parameter[2]);
		Delay_setFeedback(&fxBus.delay, fxBus.parameter[3]);

		break;
#if !USE_REVERB
	case FX_CLOUDS_REVERB:
		FxBus_updateReverb();
		break;
#endif
	case FX_CHORUS:
	case FX_FLANGER:
		FxBus_updateModDelay();
		break;
#if USE_REVERB
	case FX_REVERB:
		Reverb_setDelayTime(&fxBus.reverb, fxBus.parameter[0]);
		Reverb_setFeedback(&fxBus.reverb, fxBus.parameter[1]);
		Reverb_setComposition(&fxBus.reverb, fxBus.parameter[2]);

		Reverb_setVariation(&fxBus.reverb, fxBus.parameter[3]);
		break;
#endif
	default:
		break;
	}
}

IN_ITCM_RAM void FxBus_setParameter(uint8_t idx, float value)
{
	fxBus.parameter[idx] = value;

	FxBus_updateParameter();


}

//-------------------------------------------------------------------------------------------------
//Tdl at half rate or not (delayHalfRate.c). The memory holds the echoes at
//one rate or the other, so a switch starts them over: the delay's memory to
//silence (not the other one, where a tail may be fading), then the rate.
static void FxBus_setHalfRate(uint8_t on)
{
	Delay* d = &fxBus.delay;
	if(d->halfRate == on) return;
	memset(d->mem, 0, (d->mask + 1) * sizeof(__fp16));
	const uint32_t primask = __get_PRIMASK();
	__disable_irq();
	Delay_restart(d, d->mem);
	d->halfRate = on;
	__set_PRIMASK(primask);
}
//-------------------------------------------------------------------------------------------------
//The custom delay types, before the stock delay's settings are made.
//Tdl, the tempo-synced delay (delaySync.h): the time knob picks a note
//division, the length follows the clock (clockSync.h), and a division too
//long for the full rate runs the delay at half rate.
//Lfi, the lo-fi delay (lofiDelay.h): p1-p4 are time, srt, tone, feedback.
//Kps, the resonator (kpsDelay.h): p1-p4 are note, pitch CV, tone, decay.
//Kept out of the fast code memory: FxBus_updateParameter (ITCM) calls it.
__attribute__((noinline)) void FxBus_syncDelayTime(void)
{
	Delay* d = &fxBus.delay;
	const float* p = fxBus.parameter;
	if(d->delayType == DELAY_LOFI) LofiDelay_set(&d->lofi, p[0], p[1], p[2], p[3]);
	if(d->delayType == DELAY_KPS) KpsDelay_set(&d->kps, p[0], p[1], p[2], p[3]);
	if(d->delayType != DELAY_SYNCED)
	{
		d->syncSamples = 0.f;
		FxBus_setHalfRate(0);
		return;
	}
	float v = fxBus.parameter[0] * 127.f + 0.5f;	//the time knob (modulation can push it out of range)
	if(v < 0.f) v = 0.f;
	if(v > 127.f) v = 127.f;
	const float fullCap = (float)(DELAY_SYNC_MEMORY_SIZE - 2);	//Tdl's own memory
	const float samples = delaySync_samples(delaySync_division((uint8_t)v), clockSync_bpm(),
			REAL_FS, 2.f * fullCap);
	FxBus_setHalfRate(delaySync_needsHalfRate(samples, fullCap, d->halfRate));
	d->syncSamples = samples;
}
//-------------------------------------------------------------------------------------------------
//the delay type (MIDI, kits, the menu): the new type starts from silence
//while the old one rings out over 1.5 s (delaySwitch.h)
void FxBus_setDelayType(uint8_t type)
{
	DelaySwitch_setType(&delaySwitch, &fxBus.delay, type, fxBus.fxType == FX_DELAY);
	FxBus_delayTypeChanged();
}
//the tail, after the delay in use (FxBus_process, in ITCM: this stays out)
__attribute__((noinline)) static void FxBus_delayTail(int16_t* out, uint32_t size, uint8_t channels)
{
	DelaySwitch_process(&delaySwitch, out, (uint16_t)size, channels, fxBus.dryWet);
}
//-------------------------------------------------------------------------------------------------
//Kps's pitch CV for the menu's live readout (kpsDelay.h): 0 unless the FX
//is Kps with a CV input that has been read
uint8_t FxBus_kpsCvReadout(float* semis)
{
	if(fxBus.fxType != FX_DELAY || fxBus.delay.delayType != DELAY_KPS) return 0;
	return KpsDelay_cvReadout(&fxBus.delay.kps, semis);
}
//-------------------------------------------------------------------------------------------------
//the delay type changed: work out its time again (Del/Tdl use the whole
//buffer, ping-pong half of it)
void FxBus_delayTypeChanged(void)
{
	if(fxBus.fxType == FX_DELAY) FxBus_updateParameter();
}
//-------------------------------------------------------------------------------------------------
//"rev" (cloudsReverb.h): p1-p4 are predelay, diffusion, tone and decay.
//Kept out of the fast code memory: FxBus_updateParameter (ITCM) calls it.
__attribute__((noinline)) void FxBus_updateReverb(void)
{
	CloudsReverb_setPredelay(&fxBus.cloudsReverb, fxBus.parameter[0]);
	CloudsReverb_setDiffusion(&fxBus.cloudsReverb, fxBus.parameter[1]);
	CloudsReverb_setTone(&fxBus.cloudsReverb, fxBus.parameter[2]);
	CloudsReverb_setDecay(&fxBus.cloudsReverb, fxBus.parameter[3]);
}
//-------------------------------------------------------------------------------------------------
//"cho" and "flg" (modDelay.h): p1-p4 are rate, depth, time, width (chorus)
//or rate, depth, manual, feedback (flanger).
//Kept out of the fast code memory: FxBus_updateParameter (ITCM) calls it.
__attribute__((noinline)) void FxBus_updateModDelay(void)
{
	const float* p = fxBus.parameter;
	if(fxBus.fxType == FX_FLANGER)
		ModDelay_setFlanger(&fxBus.modDelay, p[0], p[1], p[2], p[3]);
	else
		ModDelay_setChorus(&fxBus.modDelay, p[0], p[1], p[2], p[3]);
}
//-------------------------------------------------------------------------------------------------
//main loop, when the tempo changed: a Tdl delay follows it. A clock input
//wobbles a little; changes under 0.2% (half a millisecond on a 1/8 at 120
//BPM) are ignored, so the delay doesn't keep crossfading to the same time.
void FxBus_tempoChanged(void)
{
	if(fxBus.fxType != FX_DELAY || fxBus.delay.delayType != DELAY_SYNCED) return;
	const float before = fxBus.delay.syncSamples;
	const uint8_t wasHalf = fxBus.delay.halfRate;
	FxBus_syncDelayTime();
	if(fxBus.delay.halfRate == wasHalf
		&& before > 0.f && fabsf(fxBus.delay.syncSamples - before) <= before * 0.002f)
	{
		fxBus.delay.syncSamples = before;
		return;
	}
	Delay_setDelayTime(&fxBus.delay, fxBus.delay.delayTime);
}
