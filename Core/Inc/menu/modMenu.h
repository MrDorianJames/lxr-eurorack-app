/*
 * modMenu.h
 *
 * The mod matrix (MOD button): one screen per voice with its three mods,
 * laid out in four columns like the other menus. The first column names
 * the voice and shows what you're looking at.
 *
 *   dr1 md1 md2 md3      knob 1: what the bottom row shows (src, amt, dst)
 *   src lf1 cv1 cv2      knobs 2-4: change it for mods 1-3
 *
 * Select a mod with the encoder and push to see all of its settings:
 *
 *   dr1 src amt dst      knob 1: mod 1-3; knobs 2-4 edit it
 *   md2 cv1  40 frq      MOD steps back to the overview
 *
 * Pushing on the first column steps to the next attribute / mod. Push on src/amt/dst in
 * the expanded view to edit with the encoder, as everywhere else.
 * The voice's LFO settings aren't here any more: MOD + voice button opens
 * LFO 1-6, Shift + MOD the selected voice's.
 *
 * Kits are unchanged: these are the stock mod slots (3 per voice, the open
 * hihat shares the hihat's), only shown differently.
 */

#ifndef INC_MENU_MODMENU_H_
#define INC_MENU_MODMENU_H_

#include <stdint.h>
#include "menu/menu.h"

#define MODMENU_MODS_PER_VOICE	3

/* what the overview's bottom row shows, in the expanded view's order */
enum { MODMENU_SRC = 0, MODMENU_AMT, MODMENU_DST, MODMENU_NUM_ATTRS };

/* the screen for a voice page (0-6) as a normal menu page: sub-page 0 is the
 * only one (its 2nd half is empty), any other sub-page is empty */
void    modMenu_buildPage(uint8_t voicePage, uint8_t subPage, Page *page);
/* the voice page's first mod slot (0-based, 0-17) */
uint8_t modMenu_firstSlot(uint8_t voicePage);

uint8_t modMenu_isExpanded(void);
uint8_t modMenu_attribute(void);	/* overview: MODMENU_SRC/AMT/DST */
uint8_t modMenu_mod(void);			/* expanded view: 0-2 */

/* encoder push on column 0-3: 1 if modMenu handles it (otherwise it's the
 * normal edit mode); modMenu_push returns the column the cursor goes to */
uint8_t modMenu_isPushAction(uint8_t column);
uint8_t modMenu_push(uint8_t column);

/* knob 1: the attribute (overview) or the mod (expanded); 1 if it changed */
uint8_t modMenu_knob1(int8_t diff);

/* MOD in the expanded view: back to the overview. Returns the column for
 * the cursor (that mod's), or 0xFF if already on the overview. */
uint8_t modMenu_back(void);
/* coming from another screen: the overview (what it shows is kept) */
void    modMenu_collapse(void);

/* the top row label of column 0-3 on a voice page (column 0: the voice) and
 * the first column's value (src/amt/dst, or md1-md3), 3 chars each, not
 * terminated */
void    modMenu_header(uint8_t voicePage, uint8_t column, char *out);
void    modMenu_firstValue(char *out);
/* the full view's title while editing a mod's setting, e.g. "Dr1 Md2 ",
 * 8 chars, not terminated */
void    modMenu_editTitle(uint8_t voicePage, char *out);

#endif /* INC_MENU_MODMENU_H_ */
