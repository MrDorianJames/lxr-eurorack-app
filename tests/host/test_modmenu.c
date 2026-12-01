/* Host test: the mod matrix screens (modMenu.c). */
#include <stdio.h>
#include <string.h>
#include "Parameters.h"
#include "menu/menu.h"
#include "menu/modMenu.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

static const uint16_t attrParam[3] = { PAR_CV_SRC_1, PAR_CV_MOD_AMT_1, PAR_CV_DEST_1 };	/* src amt dst */

/* the top row as menu_repaintGeneric draws it: labels, selected column in capitals */
static void topRow(char *row, uint8_t voicePage, uint8_t cursor)
{
	memset(row, ' ', 16); row[16] = 0;
	for(uint8_t c = 0; c < 4; c++)
	{
		modMenu_header(voicePage, c, &row[c*4]);
		if(c == cursor) for(int i = 0; i < 3; i++) if(row[c*4+i] >= 'a' && row[c*4+i] <= 'z') row[c*4+i] = (char)(row[c*4+i] - 32);
	}
}
#define TOP(page, cursor, expect) do{ char r[17]; topRow(r, page, cursor); CHECK(!strcmp(r, expect), "top row [%s], expected [%s]", r, expect); }while(0)
#define FIRST(expect) do{ char v[4] = {0}; modMenu_firstValue(v); CHECK(!memcmp(v, expect, 3), "first column [%s], expected [%s]", v, expect); }while(0)

static void knob1(int n){ while(n){ int8_t d = n > 0 ? 1 : -1; modMenu_knob1(d); n -= d; } }

int main(void)
{
	Page p;

	/* ---- the same slots as stock: 3 per voice, the open hat shares the hihat's */
	const uint8_t stockFirst[7] = { 0, 3, 6, 9, 12, 15, 15 };
	for(uint8_t v = 0; v < 7; v++)
		CHECK(modMenu_firstSlot(v) == stockFirst[v], "voice page %u: first slot %u, expected %u", v, modMenu_firstSlot(v), stockFirst[v]);

	/* ---- power-up: the overview, showing sources */
	CHECK(!modMenu_isExpanded(), "starts on the overview");
	CHECK(modMenu_attribute() == MODMENU_SRC, "starts on src");
	TOP(0, 1, "dr1 MD1 md2 md3 ");
	TOP(3, 0, "SNR md1 md2 md3 ");
	FIRST("src");
	/* the first column names the voice; the open hat's page shows the hihat's mods */
	{
		const char *names[7] = { "dr1", "dr2", "dr3", "snr", "cym", "hat", "hat" };
		for(uint8_t v = 0; v < 7; v++) { char h[4] = {0}; modMenu_header(v, 0, h); CHECK(!strcmp(h, names[v]), "voice page %u named [%s]", v, h); }
	}

	/* ---- overview pages: column 0 + the voice's 3 mods, nothing in the 2nd half */
	{
		int seen[END_OF_SOUND_PARAMETERS] = {0};
		for(uint8_t a = 0; a < 3; a++)
		{
			for(uint8_t v = 0; v < 6; v++)
			{
				modMenu_buildPage(v, 0, &p);
				const uint8_t *top = &p.top1; const uint16_t *bot = &p.bot1;
				for(int c = 0; c < 4; c++) CHECK(top[c] != TEXT_EMPTY && top[c] != TEXT_SKIP, "attr %u voice %u column %d reachable", a, v, c);
				for(int c = 4; c < 8; c++) CHECK(top[c] == TEXT_EMPTY && bot[c] == PAR_NONE, "attr %u voice %u: 2nd half empty", a, v);
				CHECK(bot[0] == PAR_NONE, "column 0 has no parameter");
				for(int m = 0; m < 3; m++)
				{
					CHECK(bot[1+m] == attrParam[a] + 3*v + m, "attr %u voice %u mod %d: param %u", a, v, m, bot[1+m]);
					if(bot[1+m] < END_OF_SOUND_PARAMETERS) seen[bot[1+m]]++;
				}
				for(uint8_t sp = 1; sp < 8; sp++)
				{
					modMenu_buildPage(v, sp, &p);
					for(int c = 0; c < 8; c++) CHECK((&p.top1)[c] == TEXT_EMPTY && (&p.bot1)[c] == PAR_NONE, "voice %u sub-page %u empty", v, sp);
				}
			}
			modMenu_push(0);	/* next attribute */
		}
		/* every mod slot setting appears exactly once across voices 1-6 */
		for(int a = 0; a < 3; a++) for(int s = 0; s < 18; s++)
			CHECK(seen[attrParam[a] + s] == 1, "param %d shown %d times", attrParam[a] + s, seen[attrParam[a] + s]);
		/* the open hat's page is the hihat's */
		Page hat, open;
		modMenu_buildPage(5, 0, &hat); modMenu_buildPage(6, 0, &open);
		CHECK(!memcmp(&hat, &open, sizeof(Page)), "open hat shows the hihat's mods");
	}
	CHECK(modMenu_attribute() == MODMENU_SRC, "three pushes on the first column: back to src");

	/* ---- knob 1 picks the attribute, a few knob steps per entry, no wrap */
	knob1(2);  CHECK(modMenu_attribute() == MODMENU_SRC, "2 steps: still src");
	knob1(1);  CHECK(modMenu_attribute() == MODMENU_AMT, "3 steps: amt"); FIRST("amt");
	knob1(3);  CHECK(modMenu_attribute() == MODMENU_DST, "dst"); FIRST("dst");
	knob1(30); CHECK(modMenu_attribute() == MODMENU_DST, "stops at dst");
	knob1(-3); CHECK(modMenu_attribute() == MODMENU_AMT, "back to amt");
	knob1(-30); CHECK(modMenu_attribute() == MODMENU_SRC, "stops at src");
	modMenu_buildPage(2, 0, &p);
	CHECK(p.bot2 == PAR_CV_SRC_1 + 6 && p.bot4 == PAR_CV_SRC_1 + 8, "voice 3 sources");

	/* ---- push: att cycles, a mod opens; nothing else is taken from edit mode */
	CHECK(modMenu_isPushAction(0) && modMenu_isPushAction(1) && modMenu_isPushAction(3), "overview pushes");
	knob1(6);	/* dst */
	uint8_t cursor = modMenu_push(2);	/* md2 */
	CHECK(modMenu_isExpanded() && modMenu_mod() == 1, "md2 opened");
	CHECK(cursor == 3, "cursor on dst, what the overview showed (got %u)", cursor);
	TOP(0, 3, "dr1 src amt DST ");
	TOP(5, 0, "HAT src amt dst ");
	FIRST("md2");
	{
		char t[9] = {0};
		modMenu_editTitle(0, t); CHECK(!strcmp(t, "Dr1 Md2 "), "edit title [%s]", t);
		modMenu_editTitle(6, t); CHECK(!strcmp(t, "Hat Md2 "), "open hat edit title [%s]", t);
	}
	modMenu_buildPage(3, 0, &p);	/* snare: slots 9-11, mod 2 = slot 10 */
	CHECK(p.top2 == TEXT_CV_SRC && p.top3 == TEXT_CV_AMT && p.top4 == TEXT_CV_DEST, "expanded labels");
	CHECK(p.bot1 == PAR_NONE && p.bot2 == PAR_CV_SRC_1 + 10 && p.bot3 == PAR_CV_MOD_AMT_1 + 10 && p.bot4 == PAR_CV_DEST_1 + 10, "snare mod 2 params");
	CHECK(p.top5 == TEXT_EMPTY, "expanded: one screen");
	CHECK(modMenu_isPushAction(0) && !modMenu_isPushAction(1) && !modMenu_isPushAction(2) && !modMenu_isPushAction(3), "expanded: src/amt/dst use normal edit mode");
	CHECK(modMenu_push(2) == 2 && modMenu_isExpanded(), "modMenu_push on amt in the expanded view changes nothing");

	/* ---- expanded: knob 1 / push on the first column pick the mod */
	knob1(3);  CHECK(modMenu_mod() == 2, "knob 1: mod 3"); FIRST("md3");
	knob1(9);  CHECK(modMenu_mod() == 2, "stops at mod 3");
	knob1(-30); CHECK(modMenu_mod() == 0, "stops at mod 1");
	CHECK(modMenu_attribute() == MODMENU_DST, "knob 1 in the expanded view leaves the attribute alone");
	modMenu_push(0); CHECK(modMenu_mod() == 1, "push on the first column: next mod");
	modMenu_push(0); modMenu_push(0); CHECK(modMenu_mod() == 0, "push on the first column wraps");
	modMenu_push(0);	/* mod 2 */

	/* ---- MOD steps back to the overview, onto that mod */
	cursor = modMenu_back();
	CHECK(cursor == 2 && !modMenu_isExpanded(), "back to md2 (got %u)", cursor);
	CHECK(modMenu_back() == 0xFF, "back on the overview does nothing");
	TOP(4, 2, "cym md1 MD2 md3 ");
	FIRST("dst");

	/* ---- leaving and coming back: the overview, still showing what it did */
	modMenu_push(1);
	modMenu_collapse();
	CHECK(!modMenu_isExpanded() && modMenu_attribute() == MODMENU_DST, "collapse keeps the attribute");

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails ? 1 : 0;
}
