/*
 * voiceRandom.h
 *
 * Randomize and mutate one voice's sound (rnd and mut on each voice's Mix
 * page).
 *
 * Works on a voice-relative sound buffer (see voicePreset.h), so the result
 * goes through the same glitch-free voice loader as a voice preset.
 *
 * Changed: the sound pages (oscillator, amp EG, modulation, FM, transient,
 * filter) and the LFO's rate, amount, waveform, offset; velocity
 * modulation amount.
 * Left alone: everything on the Mix page (volume, pan, sample rate, drive,
 * output), the modulation routing (LFO/velocity destinations, LFO voice
 * and retrigger, velocity-to-volume switch) and LFO tempo sync, so a
 * randomized voice keeps its place in the mix and its routing.
 *
 * Randomize: every changed parameter gets a new random value in its range.
 * Mutate by p %: continuous parameters move by up to p % of their range
 * up or down; parameters with only a few choices (waveforms, filter type,
 * on/off...) switch to a random choice with a probability of p %.
 */

#ifndef INC_PRESET_VOICERANDOM_H_
#define INC_PRESET_VOICERANDOM_H_

#include <stdint.h>
#include "Preset/voicePreset.h"

#define VOICERANDOM_MUTATE_DEFAULT	20		/* % */
#define VOICERANDOM_MUTATE_MAX		100
#define VOICERANDOM_FEW_CHOICES		16		/* ranges smaller than this switch instead of move */

/* 1 if randomize/mutate leave this kit parameter alone */
uint8_t voiceRandom_isExcluded(uint16_t paramIdx);

/* lo[k]/hi[k]: value range of voice-relative parameter k (kit encoding) */
void voiceRandom_randomize(uint8_t voice, uint8_t *sound,
						   const uint8_t *lo, const uint8_t *hi, uint32_t *rng);
void voiceRandom_mutate(uint8_t voice, uint8_t *sound, uint8_t percent,
						const uint8_t *lo, const uint8_t *hi, uint32_t *rng);

/* small, fast pseudo random generator (xorshift32); state must not be 0 */
uint32_t voiceRandom_next(uint32_t *rng);

#endif /* INC_PRESET_VOICERANDOM_H_ */
