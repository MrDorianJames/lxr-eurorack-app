/*
 * undo.c
 *
 * Undo history. See undo.h.
 */

#include "Preset/undo.h"
#include "Preset/voicePreset.h"
#include "Parameters.h"
#include <string.h>

static UndoStep undo_steps[UNDO_STEPS];	/* oldest first */
static uint16_t undo_num;
static uint32_t undo_lastMs;
static uint8_t  undo_lastGroup;

/* ---------------------------------------------------------------------- */
/* kit sound parameters only: not the CV mod matrix block (it starts below
 * 256 and isn't restored the same way) or the global settings after it */
static uint8_t undo_covers(uint16_t param)
{
	return param != PAR_NONE && param < PAR_CV_DEST_1 && param < 256;
}
/* ---------------------------------------------------------------------- */
static void undo_push(uint16_t param, uint8_t oldValue, uint8_t group, uint8_t kind)
{
	if(undo_num == UNDO_STEPS)
	{
		memmove(&undo_steps[0], &undo_steps[1], (UNDO_STEPS - 1) * sizeof(UndoStep));
		undo_num--;
	}
	UndoStep *s = &undo_steps[undo_num++];
	s->param = param;
	s->oldValue = oldValue;
	s->owner = voicePreset_ownerOfParam(param);
	s->group = group;
	s->kind = kind;
}
/* ---------------------------------------------------------------------- */
void undo_record(uint16_t param, uint8_t oldValue, uint32_t nowMs)
{
	if(!undo_covers(param)) return;

	const uint8_t merge = undo_num > 0
		&& undo_steps[undo_num - 1].group == 0
		&& undo_steps[undo_num - 1].param == param
		&& (uint32_t)(nowMs - undo_lastMs) < UNDO_MERGE_MS;
	undo_lastMs = nowMs;
	if(merge) return;	/* same knob turn: keep the value from before it started */

	undo_push(param, oldValue, 0, UNDO_KIND_EDIT);
}
/* ---------------------------------------------------------------------- */
uint8_t undo_newGroup(void)
{
	if(++undo_lastGroup == 0) undo_lastGroup = 1;
	return undo_lastGroup;
}
/* ---------------------------------------------------------------------- */
void undo_recordInGroup(uint16_t param, uint8_t oldValue, uint8_t group, UndoKind kind)
{
	if(!undo_covers(param) || group == 0) return;
	undo_push(param, oldValue, group, (uint8_t)kind);
}
/* ---------------------------------------------------------------------- */
static void undo_removeAt(uint16_t i)
{
	memmove(&undo_steps[i], &undo_steps[i + 1], (size_t)(undo_num - 1 - i) * sizeof(UndoStep));
	undo_num--;
	undo_lastMs = 0;		/* the next edit starts a new step */
}
/* ---------------------------------------------------------------------- */
uint8_t undo_pop(uint8_t voice, UndoStep *out)
{
	for(int16_t i = (int16_t)undo_num - 1; i >= 0; i--)
	{
		const uint8_t owner = undo_steps[i].owner;
		if(owner != voice && owner != VOICEPRESET_KIT_LEVEL) continue;
		*out = undo_steps[i];
		undo_removeAt((uint16_t)i);
		return 1;
	}
	return 0;
}
/* ---------------------------------------------------------------------- */
uint8_t undo_popGroup(uint8_t group, UndoStep *out)
{
	if(group == 0) return 0;
	for(int16_t i = (int16_t)undo_num - 1; i >= 0; i--)
	{
		if(undo_steps[i].group != group) continue;
		*out = undo_steps[i];
		undo_removeAt((uint16_t)i);
		return 1;
	}
	return 0;
}
/* ---------------------------------------------------------------------- */
void undo_clear(void) { undo_num = 0; }
/* ---------------------------------------------------------------------- */
void undo_clearVoice(uint8_t voice)
{
	uint16_t j = 0;
	for(uint16_t i = 0; i < undo_num; i++)
	{
		if(undo_steps[i].owner != voice) undo_steps[j++] = undo_steps[i];
	}
	undo_num = j;
}
/* ---------------------------------------------------------------------- */
uint16_t undo_count(void) { return undo_num; }
