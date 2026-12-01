/*
 * cfgMenu.h
 *
 * The config menu (Shift + Edit).
 *
 *   scr cv  rtg nfo>       screensaver, CV routing kit/global,
 *    on kit  v   v         routing page, firmware info
 *                          (v = the display's filled down triangle,
 *                           marking a sub-page)
 *   clk            <       page 2: clock / tempo sync (clockSync.h)
 *    v
 *
 * Encoder turns pick a column (past nfo to page 2); push toggles scr/cv
 * or opens a sub-page. The knob under a column changes scr/cv or opens
 * the sub-page (the rest of that turn is ignored, knobGuard.h).
 *
 * Clock:    SRC rat bpm         src: off, cv1-cv5, tr1-tr7, ac1-ac6
 *           cv1 16  128   *     rat: one pulse = 1/4, 1/8, 16 (1/16), 24p
 *   bpm: the measured tempo ("---" until the clock is recognised), or
 *   with src off the tempo set by hand (40-240). '*' blinks with each
 *   pulse. Knobs 1-3 edit src/rat/bpm, or encoder + push like routing.
 * Edit steps back from a sub-page; on the overview it leaves the menu as
 * stock (settings are saved to glo.cfg when the menu is left).
 *
 * Routing:  DR1 dr2 dr3 snr >   /   cym hat fx      <
 *           kt  L1  kt  St1          St1 kt  St2
 *   kt = follow the kit (including FX), or fixed: St1 St2 L1 R1 L2 R2,
 *   or FX (voices only: through the effect). A fixed choice always wins.
 *   Each knob edits the value under it; or turn the encoder to pick an
 *   item, push to edit it with the encoder, push again.
 *
 * The mixer is in the Perform menu (mixMenu.h).
 */

#ifndef INC_MENU_CFGMENU_H_
#define INC_MENU_CFGMENU_H_

#include <stdint.h>

void    cfgMenu_onEnter(void);			/* config opened: start on the overview */
uint8_t cfgMenu_isActive(void);
void    cfgMenu_repaint(void);
void    cfgMenu_handleEncoder(int8_t inc, uint8_t clicked);
uint8_t cfgMenu_handleKnob(uint8_t potNr, int8_t diff);	/* returns 1 to repaint */
uint8_t cfgMenu_onEditButton(void);		/* 1 if it stepped back (handled) */
void    cfgMenu_tick(uint32_t nowMs);		/* main loop: live tempo on the clk page */

/* ---- provided by cfgMenu_glue.c (firmware) or a test ---------------- */
void    cfgGlue_show(const char *row0, const char *row1, int8_t cursorRow, int8_t cursorCol);
void    cfgGlue_requestRepaint(void);
uint8_t cfgGlue_isConfigPage(void);
uint8_t cfgGlue_kitValue(uint16_t paramIdx);
void    cfgGlue_setKitValue(uint16_t paramIdx, uint8_t value);
void    cfgGlue_sendParameter(uint16_t paramIdx);
uint8_t cfgGlue_getScreensaver(void);
void    cfgGlue_setScreensaver(uint8_t on);
uint8_t cfgGlue_getCvGlobal(void);
void    cfgGlue_setCvGlobal(uint8_t global);
const char* cfgGlue_stockVersion(void);	/* e.g. "1.51" */

#endif /* INC_MENU_CFGMENU_H_ */
