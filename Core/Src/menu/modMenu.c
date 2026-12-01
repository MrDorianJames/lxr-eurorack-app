/*
 * modMenu.c
 *
 * The mod matrix screens (MOD button). See modMenu.h.
 */

#include "menu/modMenu.h"
#include <string.h>

#define LIST_KNOB_STEPS		3	/* knob steps per entry, like the mixer */
#define NUM_VOICE_SLOTS		6	/* voices with their own mods; the open hat uses the hihat's */

static uint8_t	mod_expanded;	/* 0: overview, 1: one mod's settings */
static uint8_t	mod_attr;		/* overview: what the bottom row shows */
static uint8_t	mod_nr;			/* expanded view: mod 0-2 of the voice */
static int8_t	mod_knobAcc;

static const char* const attrLabels[MODMENU_NUM_ATTRS] = { "src", "amt", "dst" };
static const uint8_t  attrTexts[MODMENU_NUM_ATTRS]  = { TEXT_CV_SRC, TEXT_CV_AMT, TEXT_CV_DEST };
static const uint16_t attrParams[MODMENU_NUM_ATTRS] = { PAR_CV_SRC_1, PAR_CV_MOD_AMT_1, PAR_CV_DEST_1 };
static const char* const modLabels[MODMENU_MODS_PER_VOICE] = { "md1", "md2", "md3" };
/* the same voice names as the mixer and routing page; the open hat's page
 * shows the hihat's mods */
static const char* const voiceLabels[NUM_VOICE_SLOTS] = { "dr1", "dr2", "dr3", "snr", "cym", "hat" };

static const char* voiceLabel(uint8_t voicePage)
{
	return voiceLabels[voicePage >= NUM_VOICE_SLOTS ? NUM_VOICE_SLOTS - 1 : voicePage];
}

/* ===================================================================== */
uint8_t modMenu_firstSlot(uint8_t voicePage)
{
	const uint8_t voice = (voicePage >= NUM_VOICE_SLOTS) ? NUM_VOICE_SLOTS - 1 : voicePage;
	return (uint8_t)(voice * MODMENU_MODS_PER_VOICE);
}
/* --------------------------------------------------------------------- */
void modMenu_buildPage(uint8_t voicePage, uint8_t subPage, Page *page)
{
	uint8_t  *top = &page->top1;
	uint16_t *bot = &page->bot1;
	for(uint8_t i = 0; i < 8; i++) { top[i] = TEXT_EMPTY; bot[i] = PAR_NONE; }
	if(subPage != 0) return;

	const uint8_t slot = modMenu_firstSlot(voicePage);
	/* column 0 (the voice) has no parameter; any text that isn't empty lets
	 * the encoder reach it, its label comes from modMenu_header */
	top[0] = TEXT_CV_SRC;
	if(mod_expanded)
	{
		for(uint8_t a = 0; a < MODMENU_NUM_ATTRS; a++)
		{
			top[1 + a] = attrTexts[a];
			bot[1 + a] = (uint16_t)(attrParams[a] + slot + mod_nr);
		}
	}
	else
	{
		for(uint8_t m = 0; m < MODMENU_MODS_PER_VOICE; m++)
		{
			top[1 + m] = attrTexts[mod_attr];
			bot[1 + m] = (uint16_t)(attrParams[mod_attr] + slot + m);
		}
	}
}

/* ===================================================================== */
uint8_t modMenu_isExpanded(void)	{ return mod_expanded; }
uint8_t modMenu_attribute(void)		{ return mod_attr; }
uint8_t modMenu_mod(void)			{ return mod_nr; }
/* --------------------------------------------------------------------- */
uint8_t modMenu_isPushAction(uint8_t column)
{
	return column == 0 || (!mod_expanded && column <= MODMENU_MODS_PER_VOICE);
}
/* --------------------------------------------------------------------- */
uint8_t modMenu_push(uint8_t column)
{
	if(column == 0)
	{
		/* the next attribute / mod */
		if(mod_expanded) mod_nr = (uint8_t)((mod_nr + 1) % MODMENU_MODS_PER_VOICE);
		else mod_attr = (uint8_t)((mod_attr + 1) % MODMENU_NUM_ATTRS);
		return 0;
	}
	if(!mod_expanded && column <= MODMENU_MODS_PER_VOICE)
	{
		/* open that mod, with the cursor on what the overview was showing */
		mod_expanded = 1;
		mod_nr = (uint8_t)(column - 1);
		return (uint8_t)(1 + mod_attr);
	}
	return column;
}
/* --------------------------------------------------------------------- */
uint8_t modMenu_knob1(int8_t diff)
{
	mod_knobAcc = (int8_t)(mod_knobAcc + diff);
	int8_t steps = 0;
	while(mod_knobAcc >=  LIST_KNOB_STEPS) { mod_knobAcc = (int8_t)(mod_knobAcc - LIST_KNOB_STEPS); steps++; }
	while(mod_knobAcc <= -LIST_KNOB_STEPS) { mod_knobAcc = (int8_t)(mod_knobAcc + LIST_KNOB_STEPS); steps--; }
	if(steps == 0) return 0;

	uint8_t *value = mod_expanded ? &mod_nr : &mod_attr;
	const int16_t max = mod_expanded ? MODMENU_MODS_PER_VOICE - 1 : MODMENU_NUM_ATTRS - 1;
	int16_t v = (int16_t)(*value + steps);
	if(v < 0) v = 0;
	if(v > max) v = max;
	if(v == *value) return 0;
	*value = (uint8_t)v;
	return 1;
}
/* --------------------------------------------------------------------- */
uint8_t modMenu_back(void)
{
	if(!mod_expanded) return 0xFF;
	mod_expanded = 0;
	return (uint8_t)(1 + mod_nr);
}
void modMenu_collapse(void)
{
	mod_expanded = 0;
	mod_knobAcc = 0;
}

/* ===================================================================== */
void modMenu_header(uint8_t voicePage, uint8_t column, char *out)
{
	const char *label = "   ";
	if(column == 0) label = voiceLabel(voicePage);
	else if(column <= MODMENU_MODS_PER_VOICE)
		label = mod_expanded ? attrLabels[column - 1] : modLabels[column - 1];
	memcpy(out, label, 3);
}
/* --------------------------------------------------------------------- */
void modMenu_firstValue(char *out)
{
	memcpy(out, mod_expanded ? modLabels[mod_nr] : attrLabels[mod_attr], 3);
}
/* --------------------------------------------------------------------- */
void modMenu_editTitle(uint8_t voicePage, char *out)
{
	const char *v = voiceLabel(voicePage);
	const char *m = modLabels[mod_nr];
	out[0] = (char)(v[0] - 'a' + 'A'); out[1] = v[1]; out[2] = v[2]; out[3] = ' ';
	out[4] = (char)(m[0] - 'a' + 'A'); out[5] = m[1]; out[6] = m[2]; out[7] = ' ';
}
