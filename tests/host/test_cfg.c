/* Host test: config menu (cfgMenu.c) and global routing/mix (globalMix.c). The mixer has its own test (test_mix.c). */
#include <stdio.h>
#include <string.h>
#include "Parameters.h"
#include "globalMix.h"
#include "menu/knobGuard.h"
#include "menu/cfgMenu.h"
#include "clockSync.h"

static int fails = 0;
#define CHECK(c,...) do{ if(!(c)){ printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } }while(0)

/* ---- simulated firmware --------------------------------------------- */
static uint8_t kit[512];					/* kit edit buffer */
static uint8_t engine[512];					/* what the sound engine got */
static uint8_t screensaver = 1, cvGlobal = 0, onConfig = 1;
static int sends;
/* the firmware hook in midiParser_ccHandler, simulated */
void preset_sendParameter(uint16_t idx) { engine[idx] = globalMix_filter(idx, kit[idx]); sends++; }

static char shown[2][17]; static int curCol = -1;
void cfgGlue_show(const char *a, const char *b, int8_t row, int8_t col){ (void)row; memcpy(shown[0],a,16); memcpy(shown[1],b,16); shown[0][16]=shown[1][16]=0; curCol=col; }
void cfgGlue_requestRepaint(void){ cfgMenu_repaint(); }
uint8_t cfgGlue_isConfigPage(void){ return onConfig; }
uint8_t cfgGlue_kitValue(uint16_t i){ return kit[i]; }
void cfgGlue_setKitValue(uint16_t i, uint8_t v){ kit[i] = v; }
void cfgGlue_sendParameter(uint16_t i){ preset_sendParameter(i); }
uint8_t cfgGlue_getScreensaver(void){ return screensaver; }
void cfgGlue_setScreensaver(uint8_t on){ screensaver = on; }
uint8_t cfgGlue_getCvGlobal(void){ return cvGlobal; }
void cfgGlue_setCvGlobal(uint8_t g){ cvGlobal = g; }
const char* cfgGlue_stockVersion(void){ return "1.51"; }

static void turn(int8_t n){ cfgMenu_handleEncoder(n, 0); }
static void push(void){ cfgMenu_handleEncoder(0, 1); }
static void knob(uint8_t p, int n){ while(n){ int8_t d = n > 0 ? 1 : -1; cfgMenu_handleKnob(p, d); n -= d; } }
static void loadKit(void){ for(int i = 0; i < 512; i++) preset_sendParameter((uint16_t)i); }  /* a kit load sends everything */
#define SCREEN(a,b) CHECK(!strcmp(shown[0],a) && !strcmp(shown[1],b), "screen\n   [%s]\n   [%s]\n expected\n   [%s]\n   [%s]", shown[0], shown[1], a, b)

int main(void)
{
	globalMix_setDefaults();
	for(int v = 0; v < 6; v++){ kit[PAR_AUDIO_OUT1+v] = 0; kit[PAR_VOL1+v] = (uint8_t)(90+v); kit[globalMix_panParam((uint8_t)v)] = 63; }
	kit[PAR_AUDIO_OUT1+3] = GLOBALMIX_OUT_FX;   /* the snare is sent through the FX */
	kit[PAR_FX_ROUTING] = 1;                    /* FX bus returns on St2 */
	loadKit();

	/* 1. defaults behave like stock, except the FX return: always global, St1 (r24) */
	for(int i = 0; i < 512; i++) if(i != PAR_FX_ROUTING) CHECK(engine[i] == kit[i], "default changes param %d", i);
	CHECK(engine[PAR_FX_ROUTING] == 0, "FX return on St1 although the kit says St2 (engine %d)", engine[PAR_FX_ROUTING]);

	/* 2. overview */
	cfgMenu_onEnter(); cfgMenu_repaint();
	SCREEN("SCR cv  rtg nfo>", " on kit  \xF5   \xF5  ");
	turn(1); SCREEN("scr CV  rtg nfo>", " on kit  \xF5   \xF5  ");
	push();  SCREEN("scr CV  rtg nfo>", " on glo  \xF5   \xF5  ");
	CHECK(cvGlobal == 1, "cv toggled");
	knob(0, -1); SCREEN("SCR cv  rtg nfo>", "off glo  \xF5   \xF5  ");
	knob(0, 1); knob(1, -1); CHECK(screensaver == 1 && cvGlobal == 0, "knobs set scr/cv");

	/* 3. routing page */
	knob(2, 1);
	SCREEN("DR1 dr2 dr3 snr>", "kt  kt  kt  kt  ");
	knob(1, 3*3);   /* dr2: kt -> St1 -> St2 -> L1 */
	SCREEN("dr1 DR2 dr3 snr>", "kt  L1  kt  kt  ");
	CHECK(engine[PAR_AUDIO_OUT2] == 2, "dr2 now on L1 (engine %d)", engine[PAR_AUDIO_OUT2]);
	CHECK(engine[PAR_AUDIO_OUT4] == GLOBALMIX_OUT_FX, "snr on kt follows its kit, which says FX");
	knob(3, 3);     /* snr fixed to St1, while its kit says FX */
	CHECK(engine[PAR_AUDIO_OUT4] == GLOBALMIX_OUT_FX, "the kit's FX wins over a fixed jack (engine %d)", engine[PAR_AUDIO_OUT4]);
	SCREEN("dr1 dr2 dr3 SNR>", "kt  L1  kt  St1.");   /* '.': this kit sends it through the FX */
	kit[PAR_AUDIO_OUT4] = 3; preset_sendParameter(PAR_AUDIO_OUT4);   /* next kit: snare dry on R1 */
	CHECK(engine[PAR_AUDIO_OUT4] == 0, "a kit without FX: back on the fixed jack (engine %d)", engine[PAR_AUDIO_OUT4]);
	cfgMenu_repaint(); SCREEN("dr1 dr2 dr3 SNR>", "kt  L1  kt  St1 ");
	kit[PAR_AUDIO_OUT4] = GLOBALMIX_OUT_FX; preset_sendParameter(PAR_AUDIO_OUT4);
	CHECK(engine[PAR_AUDIO_OUT4] == GLOBALMIX_OUT_FX, "and a kit with FX gets its FX again");
	turn(10);       /* to the FX bus item on the second screen */
	SCREEN("cym hat FX     <", "kt  kt  St1     ");
	knob(2, -30); CHECK(globalMix.route[6] == 1, "FX return stops at St1 (no kt)");
	push(); turn(4); push();   /* encoder edit: St1 -> L2 (St1 St2 L1 R1 L2) */
	SCREEN("cym hat FX     <", "kt  kt  L2      ");
	CHECK(engine[PAR_FX_ROUTING] == 4, "FX bus on L2 (engine %d)", engine[PAR_FX_ROUTING]);
	knob(0, -30); CHECK(globalMix.route[4] == 0, "cym stops at kt");
	knob(2, 300); CHECK(globalMix.route[6] == 6, "fx bus stops at R2 (no FX option for itself)");
	knob(1, 300); SCREEN("cym HAT fx     <", "kt  FX  R2      ");
	CHECK(engine[PAR_AUDIO_OUT6] == GLOBALMIX_OUT_FX, "hat fixed to FX goes to the FX bus (engine %d)", engine[PAR_AUDIO_OUT6]);
	kit[PAR_AUDIO_OUT6] = 0; preset_sendParameter(PAR_AUDIO_OUT6);
	CHECK(engine[PAR_AUDIO_OUT6] == GLOBALMIX_OUT_FX, "fixed FX holds when the kit says St1");
	knob(1, -300); CHECK(globalMix.route[5] == 0, "hat back to kt");
	knob(2, -3);  /* back to L2 */

	/* kit loads no longer move fixed outputs */
	kit[PAR_AUDIO_OUT2] = 5; kit[PAR_AUDIO_OUT1] = 5; kit[PAR_FX_ROUTING] = 0; loadKit();
	CHECK(engine[PAR_AUDIO_OUT2] == 2, "fixed dr2 kept on kit load");
	CHECK(engine[PAR_AUDIO_OUT1] == 5, "kt dr1 follows the kit");
	CHECK(engine[PAR_FX_ROUTING] == 4, "fixed FX bus kept on kit load");

	/* 4. Edit steps back to the overview, then leaves */
	CHECK(cfgMenu_onEditButton() == 1, "edit handled in sub-page");
	SCREEN("scr cv  RTG nfo>", " on kit  \xF5   \xF5  ");
	CHECK(cfgMenu_onEditButton() == 0, "edit on the overview leaves (stock)");

	/* 4b. firmware info in the 4th column */
	turn(1); SCREEN("scr cv  rtg NFO>", " on kit  \xF5   \xF5  ");
	turn(5); SCREEN("CLK            <", " \xF5              ");   /* page 2, last column */
	turn(-1); SCREEN("scr cv  rtg NFO>", " on kit  \xF5   \xF5  ");
	push();  CHECK(!strncmp(shown[0], "custom fw r", 11) && !strncmp(shown[1], "stock V1.51", 11), "info screen [%s] [%s]", shown[0], shown[1]);
	knob(2, 5); turn(3); CHECK(!strncmp(shown[1], "stock V1.51", 11), "info screen ignores knobs and encoder");
	CHECK(cfgMenu_onEditButton() == 1, "edit steps back from info");
	SCREEN("scr cv  rtg NFO>", " on kit  \xF5   \xF5  ");
	knob(3, 1); CHECK(!strncmp(shown[0], "custom fw r", 11), "knob 4 opens info");
	cfgMenu_onEditButton();
	turn(-1); SCREEN("scr cv  RTG nfo>", " on kit  \xF5   \xF5  ");

	/* 5c. knob guard: the turn that opens a screen doesn't edit it */
	{
		uint32_t t = 100000;
		/* firmware order: guard first, then the menu (menu.c) */
		#define GKNOB(p, d) do{ if(knobGuard_pass((p), t)) cfgMenu_handleKnob((p), (d)); }while(0)
		cfgMenu_onEnter(); globalMix_setDefaults();
		GKNOB(2, 1); SCREEN("DR1 dr2 dr3 snr>", "kt  kt  kt  kt  ");   /* knob 3 opens routing */
		for(int i = 0; i < 20; i++) { t += 40; GKNOB(2, 1); }          /* same turn continues */
		CHECK(globalMix.route[2] == 0, "rest of the opening turn ignored (dr3 = %u)", globalMix.route[2]);
		t += 10; GKNOB(1, 3); CHECK(globalMix.route[1] == 1, "other knobs work right away");
		t += 400; GKNOB(2, 3); CHECK(globalMix.route[2] == 1, "after a pause knob 3 edits dr3");
		t += 40; GKNOB(2, 3); CHECK(globalMix.route[2] == 2, "and keeps working");
		/* a slow turn with short gaps stays ignored the whole time */
		cfgMenu_onEditButton(); globalMix_setDefaults();
		t += 1000; GKNOB(3, 1); CHECK(!strncmp(shown[0], "custom fw r", 11), "knob 4 opens info");
		for(int i = 0; i < 10; i++) { t += 300; CHECK(!knobGuard_pass(3, t), "slow turn %d ignored", i); }
		t += 351; CHECK(knobGuard_pass(3, t), "works after a 351 ms pause");
		CHECK(knobGuard_pass(7, t), "unknown knob numbers pass");
		#undef GKNOB
		cfgMenu_onEditButton();
	}

	/* 5d. clk page: source, rate, tempo */
	{
		uint32_t t = 200000;
		cfgMenu_onEnter(); globalMix_setDefaults(); clockSync_restart();
		turn(4); SCREEN("CLK            <", " \xF5              ");
		push();  SCREEN("SRC rat bpm led ", "off 16  120 on  ");
		knob(2, 5); SCREEN("src rat BPM led ", "off 16  125 on  ");     /* by hand: one bpm per step */
		CHECK(clockSync_bpm() > 124.9f && clockSync_bpm() < 125.1f, "tempo set by hand");
		knob(2, 300); CHECK(globalMix.clockBpm == CLOCK_BPM_MAX, "stops at 240");
		knob(2, -300); CHECK(globalMix.clockBpm == CLOCK_BPM_MIN, "stops at 40");
		knob(2, 80); CHECK(globalMix.clockBpm == 120, "back to 120");
		knob(0, 3); SCREEN("SRC rat bpm led ", "cv1 16  --- on  ");     /* waiting for the clock */
		knob(2, 5); CHECK(globalMix.clockBpm == 120, "no manual tempo while a source is set");
		/* 16ths at 132 bpm: 113.6 ms apart */
		for(int i = 0; i < 6; i++) { clockSync_pulse(t + (uint32_t)(i * 113.636f + 0.5f)); }
		t += (uint32_t)(5 * 113.636f + 0.5f);
		cfgMenu_tick(t + 10);
		SCREEN("src rat BPM led ", "cv1 16  132 on *");     /* measured, pulse marker */
		cfgMenu_tick(t + 150);
		SCREEN("src rat BPM led ", "cv1 16  132 on  ");     /* marker goes away */
		/* encoder: pick the rate, push, turn, push */
		turn(-1); push(); turn(-2); push();
		SCREEN("src RAT bpm led ", "cv1 1/4 --- on  ");     /* new rate: measure again */
		CHECK(clockSync_bpm() > 131.f && clockSync_bpm() < 133.f, "last tempo kept until the new rate locks");
		turn(-1); push(); turn(30); push();
		SCREEN("SRC rat bpm led ", "ac6 1/4 --- on  ");     /* last source */
		CHECK(clockSync_isAccentClock(5) && !clockSync_isAccentClock(4), "accent 6 is the clock");
		/* led: EDIT blinks on the beat, on by default; knob 4 or the encoder */
		knob(3, -3); SCREEN("src rat bpm LED ", "ac6 1/4 --- off ");
		CHECK(globalMix.clockLed == 0, "clock LED off");
		knob(3, 3); CHECK(globalMix.clockLed == 1, "and on again");
		turn(1); SCREEN("src rat bpm LED ", "ac6 1/4 --- on  ");	/* the cursor stops at led */
		push(); turn(-1); push(); CHECK(globalMix.clockLed == 0, "encoder turns it off");
		turn(1); push(); turn(1); push(); CHECK(globalMix.clockLed == 1, "and on");
		turn(-3); SCREEN("SRC rat bpm led ", "ac6 1/4 --- on  ");
		CHECK(cfgMenu_onEditButton() == 1, "edit steps back from clk");
		SCREEN("CLK            <", " \xF5              ");
		knob(0, 1); SCREEN("SRC rat bpm led ", "ac6 1/4 --- on  ");  /* knob 1 on page 2 opens clk */
		cfgMenu_onEditButton(); turn(-1);
		globalMix_setDefaults(); clockSync_restart();
		cfgMenu_onEditButton();
	}

	/* 6. settings survive a save and load, and stay stock-compatible */
	uint8_t stock[31], file[31 + GLOBALMIX_EXT_LEN];
	for(int i = 0; i < 31; i++) stock[i] = (uint8_t)(i * 7);
	memcpy(file, stock, 31); globalMix_serialize(&file[31]);
	CHECK(memcmp(file, stock, 31) == 0, "stock part unchanged (stock firmware reads only this)");
	GlobalMix saved = globalMix;
	globalMix_setDefaults();
	CHECK(globalMix_deserialize(&file[31], GLOBALMIX_EXT_LEN) == 1, "extension read back");
	CHECK(memcmp(&saved, &globalMix, sizeof saved) == 0, "settings identical after reload");

	/* a glo.cfg written by stock firmware has no extension: defaults */
	CHECK(globalMix_deserialize(&file[31], 0) == 0 && globalMix.route[1] == 0 && globalMix.src[0] == 0, "no extension -> stock behaviour");
	CHECK(globalMix.route[GLOBALMIX_ROUTE_FX_BUS] == 1, "no extension -> FX return St1");
	/* r16-r23 could leave the FX return on kt: now St1 */
	{
		uint8_t old[GLOBALMIX_EXT_LEN]; memcpy(old, &file[31], sizeof old); old[5+6] = 0; old[5+2] = 4;
		CHECK(globalMix_deserialize(old, sizeof old) == 1 && globalMix.route[6] == 1 && globalMix.route[2] == 4, "old kt FX return -> St1, rest kept");
	}
	/* damaged extension: defaults, never out-of-range values */
	uint8_t bad[GLOBALMIX_EXT_LEN]; memcpy(bad, &file[31], sizeof bad); bad[5] = 99;
	CHECK(globalMix_deserialize(bad, sizeof bad) == 0 && globalMix.route[0] == 0, "bad route rejected");
	memcpy(bad, &file[31], sizeof bad); bad[5+6] = 7;
	CHECK(globalMix_deserialize(bad, sizeof bad) == 0, "FX bus routed to FX rejected");
	memcpy(bad, &file[31], sizeof bad); bad[5+0] = 7;
	CHECK(globalMix_deserialize(bad, sizeof bad) == 1 && globalMix.route[0] == 7, "voice routed to FX accepted");
	memcpy(bad, &file[31], sizeof bad); bad[0] = 'X';
	CHECK(globalMix_deserialize(bad, sizeof bad) == 0, "bad magic rejected");

	/* mutate amounts (r18): appended after the r17 block */
	globalMix_setDefaults();
	CHECK(globalMix.mutate[0] == 20 && globalMix.mutate[5] == 20, "default mutate 20%%");
	globalMix.route[2] = 3; globalMix.mutate[1] = 55; globalMix.mutate[5] = 0;
	uint8_t ext[GLOBALMIX_EXT_LEN]; globalMix_serialize(ext);
	CHECK(ext[4] == 1, "still format 1, so r17 reads its 30 bytes");
	globalMix_setDefaults();
	CHECK(globalMix_deserialize(ext, GLOBALMIX_EXT_LEN) == 1 && globalMix.mutate[1] == 55 && globalMix.mutate[5] == 0 && globalMix.route[2] == 3, "amounts read back");
	globalMix_setDefaults();
	CHECK(globalMix_deserialize(ext, GLOBALMIX_EXT_LEN_V1) == 1 && globalMix.route[2] == 3 && globalMix.mutate[1] == 20, "r17 file (30 bytes): routing kept, default amounts");
	ext[30+2] = 101;
	CHECK(globalMix_deserialize(ext, GLOBALMIX_EXT_LEN) == 1 && globalMix.route[2] == 3 && globalMix.mutate[1] == 20, "bad amount: routing kept, default amounts");
	/* clock settings (r20): appended after the r18 block */
	globalMix_setDefaults();
	CHECK(globalMix.clockSrc == CLOCK_SRC_OFF && globalMix.clockRate == CLOCK_RATE_16TH && globalMix.clockBpm == 120, "clock defaults");
	globalMix.clockSrc = CLOCK_SRC_CV1 + 2; globalMix.clockRate = CLOCK_RATE_24PPQ; globalMix.clockBpm = 98; globalMix.mutate[0] = 33;
	{
		uint8_t c[GLOBALMIX_EXT_LEN]; globalMix_serialize(c);
		globalMix_setDefaults();
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN) == 1 && globalMix.clockSrc == 3 && globalMix.clockRate == 3 && globalMix.clockBpm == 98, "clock read back");
		globalMix_setDefaults();
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN_R18) == 1 && globalMix.mutate[0] == 33 && globalMix.clockSrc == 0 && globalMix.clockBpm == 120, "r18 file (36 bytes): amounts kept, clock defaults");
		c[38] = 250;
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN) == 1 && globalMix.mutate[0] == 33 && globalMix.clockSrc == 0, "bad tempo: clock defaults, rest kept");
		c[38] = 98; c[36] = CLOCK_NUM_SRC;
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN) == 1 && globalMix.clockSrc == 0, "bad source: clock defaults");
	}
	/* clock LED (r28): one more byte; missing or damaged -> on */
	globalMix_setDefaults();
	CHECK(globalMix.clockLed == 1, "clock LED on by default");
	globalMix.clockLed = 0; globalMix.clockSrc = 4;
	{
		uint8_t c[GLOBALMIX_EXT_LEN]; globalMix_serialize(c);
		globalMix_setDefaults();
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN) == 1 && globalMix.clockLed == 0 && globalMix.clockSrc == 4, "clock LED read back");
		globalMix_setDefaults();
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN_R20) == 1 && globalMix.clockLed == 1 && globalMix.clockSrc == 4, "r20-r27 file (39 bytes): clock kept, LED on");
		c[39] = 2;
		CHECK(globalMix_deserialize(c, GLOBALMIX_EXT_LEN) == 1 && globalMix.clockLed == 1 && globalMix.clockSrc == 4, "bad LED byte: on, rest kept");
	}
	globalMix_setDefaults();
	CHECK(!globalMix_takeChanged(), "nothing to save");
	globalMix_markChanged();
	CHECK(globalMix_takeChanged() && !globalMix_takeChanged(), "changed flag taken once");

	/* 6b. isOverridden drives the '.' mark on the voice pages */
	globalMix_setDefaults();
	CHECK(!globalMix_isOverridden(PAR_AUDIO_OUT1, 2) && !globalMix_isOverridden(PAR_VOL1, 90), "nothing marked by default");
	globalMix.route[0] = 3;
	CHECK(globalMix_isOverridden(PAR_AUDIO_OUT1, 0), "fixed jack marked");
	CHECK(!globalMix_isOverridden(PAR_AUDIO_OUT1, GLOBALMIX_OUT_FX) && globalMix_filter(PAR_AUDIO_OUT1, GLOBALMIX_OUT_FX) == GLOBALMIX_OUT_FX, "not over the kit's FX: that plays");
	CHECK(globalMix_kitFxWins(0, GLOBALMIX_OUT_FX) && !globalMix_kitFxWins(0, 2) && !globalMix_kitFxWins(1, GLOBALMIX_OUT_FX), "routing page marker");
	globalMix.route[0] = GLOBALMIX_ROUTE_TO_FX;
	CHECK(globalMix_filter(PAR_AUDIO_OUT1, 1) == GLOBALMIX_OUT_FX && !globalMix_kitFxWins(0, GLOBALMIX_OUT_FX), "fixed to FX: FX for every kit");
	globalMix.route[0] = 3;
	CHECK(!globalMix_isOverridden(PAR_AUDIO_OUT2, 0), "other voice not marked");
	globalMix.src[4] = GLOBALMIX_SRC_GLOBAL;
	CHECK(globalMix_isOverridden(PAR_VOL5, 10) && globalMix_isOverridden(PAR_PAN5, 10), "glo voice: volume and pan marked");
	CHECK(!globalMix_isOverridden(PAR_FILTER_FREQ_5, 10) && !globalMix_isOverridden(PAR_VOL4, 10), "sound and other voices not marked");
	globalMix.route[GLOBALMIX_ROUTE_FX_BUS] = 2;
	CHECK(!globalMix_isOverridden(PAR_FX_ROUTING, 0), "FX return not marked: the FX page shows the global one");
	CHECK(globalMix_fxReturn() == 1 && globalMix_filter(PAR_FX_ROUTING, 4) == 1, "FX return St2 whatever the kit says");
	CHECK(globalMix_stepFxReturn(-5) == 1 && globalMix_fxReturn() == 0 && globalMix_stepFxReturn(-1) == 0, "steps stop at St1");
	CHECK(globalMix_stepFxReturn(20) == 1 && globalMix_fxReturn() == 5 && globalMix_stepFxReturn(1) == 0, "and at R2");
	CHECK(!globalMix_isOverridden(PAR_NONE, 0) && !globalMix_isOverridden(400, 0), "unknown parameters never marked");

	/* 7. applyAll re-sends every affected parameter */
	globalMix_deserialize(&file[31], GLOBALMIX_EXT_LEN); sends = 0; globalMix_applyAll();
	CHECK(sends == 7 + 12, "applyAll sent %d", sends);

	/* 8. not active outside the config page */
	onConfig = 0; CHECK(!cfgMenu_isActive() && cfgMenu_onEditButton() == 0, "inactive elsewhere");

	printf("%s (%d failures)\n", fails ? "TESTS FAILED" : "ALL TESTS PASSED", fails);
	return fails != 0;
}
