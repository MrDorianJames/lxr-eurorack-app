# Hardware test checklist

The host tests (`make -C tests/host`, see [README.md](../README.md#tests)) check the code on a PC: the
menus, the voice presets, the DSP of every new effect. What they can't check is how it sounds and
behaves on a real module, with real CV, clocks, speakers and a full CPU load. That's this checklist.

It's worked through on a module after each revision is flashed. A row says what to do and what you
should see or hear; **Result** is how it went on the last check (`Pass`, `Fail`, `Skip` or `To do`).
**#** is the row's number in the working copy of the checklist (a spreadsheet), which the notes refer
to. Rows that a later revision changed keep their original wording, with a note saying what changed.

Last updated: r36, 2026-12-01.

## Setup

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 2 | Pass | Setup | Flash r28 and power up. | The start-up screen shows "custom fw r28". Kits, routing and clock settings are as before. | |
| 34 | Pass | r31 setup | Flash r31 and power up. | The start-up screen shows "custom fw r31". | |
| 39 | Pass | r32 setup | Flash r32 and power up. | The start-up screen shows "custom fw r32". | |
| 44 | To do | r33 setup | Flash r33 and power up. | The start-up screen shows "custom fw r33". | |
| 48 | To do | r34 setup | Flash r34 and power up. | The start-up screen shows "custom fw r34". | |
| 58 | To do | r35 setup | Flash r35 and power up. | The start-up screen shows "custom fw r35". | |
| 65 | To do | r36 setup | Flash r36 and power up, with the SD card in. | The first screen reads Sonic Potions over V1.51 custom r36, for about a second. Then Loading voices over custom fw r36. | |
| 66 | To do | r36 setup | Power up without an SD card (or with the card out). | The first screen still reads Sonic Potions over V1.51 custom r36. | |

## Routing

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 3 | To do | r24 routing | FX page: turn the out column. | Steps St1 to R2 (no kt). Config > rtg shows the same FX setting. Loading another kit doesn't move it. | |
| 4 | To do | r24 routing | Config > rtg: fix a voice to a jack (e.g. dr1 to L1). Load a kit that sends that voice to FX. | The voice plays through the FX, and the rtg page shows a dot after its jack. | |
| 5 | To do | r24 routing | Then load a kit that doesn't send that voice to FX. | It plays from the fixed jack again, and the dot is gone. | |
| 6 | Pass | r25 marks | Look at the out column on the voice page of a voice fixed on the rtg page. | A small dot after the value, not \*. | |

## Tdl, the tempo-synced delay

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 7 | Pass | r26 Tdl | FX page: del, then typ to Tdl. | The time column reads div with a note value. The range column is blank and the cursor skips it. | |
| 8 | To do | r26 Tdl | Turn the encoder on div, then knob 1, then knob 2. | The encoder steps one division at a time (32 24 16 12 16d 1/8 1/6 8d 1/4), knob 1 sweeps them, knob 2 does nothing. | r34: the encoder goes on to 4d, 1/2, 2d (row 49). |
| 9 | Pass | r26 Tdl | Clock in (clk page), Tdl on 1/8 with some feedback. | The echoes sit on the clock's 1/8 grid. | |
| 10 | To do | r26 Tdl | Change the clock tempo while echoes ring. | The delay follows smoothly: no clicks or bursts. | |
| 11 | To do | r26 Tdl | 1/4 at a tempo under 81 BPM. | It plays at half the length, still on the beat. | r34: no longer applies; a 1/4 plays its full length down to 41 BPM (row 51). |
| 12 | To do | r26 Tdl | Switch typ Del > Pp > Tdl while echoes ring. | No pops. | r35: switching now lets the old echoes ring out (rows 59 to 62). |
| 13 | To do | r29 Tdl | 1/4 at 70 BPM (clock in, or bpm set by hand). | It plays the full 1/4, on the beat, a little darker on top. (Before r29 it played as 1/8, so row 11 no longer applies.) | r34: a 1/4 at 70 is now at full rate, full brightness (row 51). |
| 14 | To do | r29 Tdl | Tdl 1/4 with echoes ringing: move the tempo across 81 BPM, e.g. 85 down to 78 and back up. | Going below about 81, the echoes start over once and turn a little darker. Going back up, they start over once more, but only past about 83. No pops or noise bursts. | r34: the 81 BPM switch now happens with a 1/2, not a 1/4 (row 52). |
| 15 | To do | r29 Tdl | 1/4 at 41 BPM, then at 40. | 41: the full length. 40: it plays as 1/8 (too long even at half rate). | r34: a 1/4 at 40 BPM is at half rate now, full length; the halving test is row 53 (2d at 60). |
| 22 | To do | r29 CPU | Lfi, then a Tdl 1/4 under 81 BPM, with all voices busy. | No crackles. | r34: a 1/4 no longer goes to half rate above 41 BPM; the half-rate CPU test is row 56. |
| 23 | To do | r29 save | Save a kit with Lfi and one with a Tdl 1/4, then load them back. | The delay type and its settings come back. The Tdl kit at a slow tempo comes back at half rate. | r34: Tdl kits saved before r34 come back with a longer division (row 57). |
| 49 | To do | r34 Tdl | Tdl: encoder on div, all the way up, then knob 1 end to end. | The encoder steps on past 1/4 to 4d, 1/2 and 2d (12 divisions in all). Knob 1 sweeps all of them. | |
| 50 | To do | r34 Tdl | Clock or bpm at 120. Tdl on 4d, then 1/2, then 2d, with some feedback. | The echoes sit on the grid: 4d every 0.75 s, 1/2 every second, 2d every 1.5 s. 2d is at half rate at 120, so a little darker on top. | |
| 51 | To do | r34 Tdl | 1/4 at 70 BPM. | The full 1/4, on the beat, at full brightness (before r34 it needed half rate below 81 BPM). | |
| 52 | To do | r34 Tdl | 1/2 with echoes ringing: move the tempo across 81 BPM, e.g. 85 down to 78 and back up. | Going below about 81, the echoes start over once and turn a little darker. Going back up, they start over once more, but only past about 83. No pops or noise bursts. | |
| 53 | To do | r34 Tdl | 2d at 62 BPM, then at 60. | 62: the full 2d (about 2.9 s). 60: it plays as 4d (1.5 s), still on the beat. | |
| 54 | To do | r34 Tdl | Switch typ Del > Tdl > Del while echoes ring. | Each switch starts the echoes over cleanly (Tdl has its own memory now). No pops or noise bursts. | r35: the echoes now ring out instead of starting over (rows 59 and 60). |
| 55 | To do | r34 delay | Del with a long time and echoes ringing, then switch typ Del > Pp > Del > Pp a few times. | No freezes, crashes or noise bursts (r34 fixes a stock overrun on this switch). | |
| 56 | To do | r34 CPU | Tdl 2d at 100 BPM (half rate), then 1/2 at 120 (full rate), with all voices busy. | No crackles. | |
| 57 | To do | r34 save | Save a kit with Tdl on 2d, then load it back. | It comes back on 2d. Kits saved with a Tdl before r34 come back up to three divisions longer: set div again. | |

## Lfi, the lo-fi delay

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 16 | To do | r29 Lfi | FX page: del, then typ to Lfi. | The range column reads srt. Switching to Lfi cuts any echoes that were ringing, cleanly, without a pop. | r35: switching to Lfi now lets the old echoes ring out instead of cutting them (row 59). |
| 17 | To do | r29 Lfi | Turn srt from 127 down to 0 while playing hats and snare. | The echoes get grainier. At the bottom, high sounds come back as off-key metallic tones. | |
| 18 | To do | r29 Lfi | Turn srt while echoes ring (fbk around 90). | The echoes already playing keep their pitch and timing. New ones, and the repeats, take on the new crunch. | |
| 19 | To do | r29 Lfi | Turn tim slowly, then end to end quickly, while echoes ring. | Slowly: the echoes bend in pitch like tape. Quickly: a deep swoop that settles within a second or two. No clicks or noise bursts. | |
| 20 | To do | r29 Lfi | ton from 127 down, with some feedback. | Each repeat gets darker. Low settings also smooth out the grain. | |
| 21 | To do | r29 Lfi | fbk 127 with ton 127: a few hits, then stop playing. | Long repeats that keep going but slowly fade. They never build up or turn into harsh distortion. | |

## Kps, the resonator

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 24 | Pass | r30 Kps | FX page: del, then typ to Kps. | The columns read not cv ton dec. not shows a note name (C 1 to C 7), cv shows off. Switching to Kps cuts any echoes cleanly. | r35: switching to Kps now lets the old echoes ring out instead of cutting them (row 60). |
| 25 | Pass | r30 Kps | Play kick or snare into the FX. Turn the encoder on not, then the knob. | The drums ring at the note shown, like a struck string. The encoder steps one semitone at a time. | |
| 26 | Pass | r30 Kps | Tuning: not on A 2 or A 3, checked with a tuner or a known A. | It rings at A (110 Hz for A 2, 220 Hz for A 3), within a few cents. | |
| 27 | Pass | r30 Kps | Turn ton from 0 to 127. | 0: a soft strike that rings dull. 127: a hard strike, bright and metallic. It stays in tune all the way. | |
| 28 | Pass | r30 Kps | Turn dec from 0 to 127, with a few hits at each. | From a short pluck to a long ring (up to about 10 s on low and middle notes). The hits come out at about the same level. | |
| 31 | To do | r30 Kps | dec 127, ton 127, and a long tone or kick tuned to the same note. | It can build up and get loud, but it rounds off smoothly at full scale: no harsh clipping, no runaway, no pops. | |
| 32 | Pass | r30 CPU | Kps with all voices busy. | No crackles. | |
| 33 | Pass | r30 save | Save a kit with Kps (with a cv input set), then load it back. | The type, note, cv input and the other settings come back. | |
| 38 | To do | r31 Kps | Encoder on not, all the way down. | It stops at C 0 (r30 stopped at C 1). C 0 is 16.4 Hz, more felt than heard: a tuner will likely pick up the octave above. | |

## Kps pitch CV

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 29 | Pass | r30 Kps pitch CV | Patch a 1V/oct sequencer or keyboard into a CV jack, set cv to that input, and play notes. | The ring follows the notes in semitones, an octave per volt, starting from the not setting at 0 V. Each step slides in quickly, with no clicks. | r30 moved half a semitone per sequencer step (second sheet). Fixed in r31: re-test in rows 35 to 37. |
| 30 | Pass | r30 Kps pitch CV | Hold the CV steady on one note for a while. | The note doesn't flicker or wobble between two notes. | |
| 35 | Pass | r31 Kps pitch CV | not on C 0, cv on the sequencer's input. Step the sequencer up from C1 to E3 a semitone at a time, against the reference oscillator (the same run as your second sheet). | Kps plays each note the sequencer sends, one semitone per step, C1 (1 V) up to E3. In r30 it moved half a semitone per step. | C0 is hard to hear and tune but C1 to C4  track well |
| 36 | Pass | r31 Kps pitch CV | Keep going up past E3, as high as the tuner reads reliably. If the sequencer can go below C1, try those notes too. | Still the note sent, all the way. If one comes out a semitone off, write down the first such note: the scaling then needs a trim. | r31: right up to C4, then a wobble of about a semitone from C4 up, getting worse higher. Fix in r32: rows 40 to 43. |
| 37 | Pass | r31 Kps pitch CV | not on A 2, then send the sequencer's C1 (1 V). | It rings at A 3 (220 Hz): each volt adds an octave to the not setting. | |
| 40 | To do | r32 Kps CV readout | Kps with cv set to the sequencer's input. Push the encoder on the cv column to open its edit screen (Pitch CV). Send C1, C2, C3, C4 and C5 in turn. | The bottom row reads in C 1, in C 2 and so on, with the cents after the note (e.g. in C 4 +12c). Put the cents for each C in Notes: past about 40c either way, that input needs a trim. | r32 readings (sent: shown): C0 -35c, F#0 -30c, C1 -20c, F#1 -13c, C2 -4c, F#2 +12c, C3 +26c, F#3 +43c, C4 as C#4 -40c (+60c), F#4 as G4 +26c. The input is a straight line: r33 calibrates from these. |
| 41 | To do | r32 Kps pitch CV | not on C 0. Step the sequencer from C3 up to C5 a semitone at a time against the reference oscillator, holding each note a moment. | Every note matches, steady, including C4 and above (r31 wobbled from C4 up). | r32: right up to G#3, then A3 and every note above a semitone sharp (A3 played A#3, 233.1 Hz). Calibration to be set from the row 40 readings. |
| 42 | To do | r32 Kps pitch CV | A fast sequence (16ths) over an octave or two. | Every step lands in time, sliding in quickly, with no stray notes in between. | |
| 43 | To do | r32 Kps pitch CV | A slowly moving CV (a slow LFO or ramp) into the input. | The note steps through the semitones one at a time, without fluttering between two. | |
| 45 | Pass | r33 Kps CV readout | Same as row 40: send each C and F# from C0 to C5 and read the Pitch CV screen. | Each reads as its own note, within about 10c either way. The cents hold still long enough to read. | |
| 46 | Pass | r33 Kps pitch CV | not on C 0. Step the sequencer from C0 up to C5 a semitone at a time against the reference oscillator. | Every note matches, steady, all the way up. Above C5 nothing changes: the input tops out at +5 V. | |
| 47 | To do | r33 Kps pitch CV | not on C 2, then send C5. | It plays C7: the CV adds up to 5 octaves to not, so raise not to play higher. | |

## Switching delay types

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 59 | To do | r35 delay switch | Del with echoes ringing (fbk around 90), then switch typ to Lfi and keep playing. | No gap: the Del echoes keep going and fade out over about 1.5 s, while Lfi's echoes start with the next hits. No pop at the switch. | |
| 60 | To do | r35 delay switch | Go through Del > Pp > Tdl > Lfi > Kps > Del, about 2 s on each, with echoes ringing. | At each switch the old echoes ring out while the new type starts. No pops or noise bursts. | |
| 61 | To do | r35 delay switch | Del > Lfi > Tdl quickly (under a second apart), with echoes ringing. | The Lfi echoes keep ringing after the switch to Tdl (they move memory for it). No pop or noise burst. | |
| 62 | To do | r35 delay switch | Scroll typ back and forth quickly through all the types while playing with echoes ringing. | No pops, crackles or freezes. When you stop, the last type plays and the rest fades within 1.5 s. | |
| 63 | To do | r35 CPU | All voices busy, Kps on a high dec, then switch to Tdl 2d at 100 BPM (half rate). | No crackles during the 1.5 s fade (two delays run at once then). | |
| 64 | To do | r35 kits | With echoes ringing, load a kit whose delay is another type. | The old echoes fade out over 1.5 s while the new kit's delay starts. | |

## Reverb

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 67 | To do | r27 rev CPU | Most important: all six voices busy (16th hats, kick, snare...) into rev with dec 127 and d/w 100, for a few minutes. | No crackles or dropouts, and the triggers stay tight. If it crackles, tell Claude: running the reverb at half rate is the fix. | |
| 68 | To do | r27 rev | Turn pre, dif, ton and dec slowly while playing. | Smooth changes, no zipper noise or clicks. | |
| 69 | To do | r27 rev | dec 127: one hit, then silence. | A long tail (about 18 s) that fades out and never builds up. | |
| 70 | To do | r27 rev | dec 0 and dif 0. | A small room, under half a second. | |
| 71 | To do | r27 rev | Loud hits with dec 127 and dif 127. | It gets big but stays clean: no runaway or harsh blow-up. | |

## Chorus and flanger

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 73 | To do | r28 cho | FX type cho, d/w 100. Play hats and snare. | A clear chorus, with the plain sound still in it. | |
| 74 | To do | r28 cho | Turn rat, dep, tim and wid. | Wobble speed, amount, doubling (low tim) to a wide ensemble (high tim), stereo width. Turning tim bends the pitch, with no clicks. | |
| 75 | To do | r28 cho | wid 0 against 127, on a stereo FX return. | 127 sounds wider. 0 keeps the original stereo picture. | |
| 76 | To do | r28 flg | FX type flg. | The columns read rat dep man fbk. fbk shows -63 to 64, with 0 in the middle. | |
| 77 | To do | r28 flg | Turn fbk slowly through 0 while playing. | No jump at 0. Positive rings and sounds metallic, negative sounds hollow. | |
| 78 | To do | r28 flg | Turn man end to end quickly. | A swoosh or pitch bend, no clicks. | |
| 79 | To do | r28 flg | fbk at 64 and at -63 on kick and snare, dep 0, a few man settings. | Resonant but bounded, not much louder than the plain sound. Note any setting that jumps in volume. | |
| 80 | To do | r28 flg | dep 0. | A fixed comb, no sweep. | |
| 81 | To do | r28 CPU | cho, then flg, with all voices busy. | No crackles (both are lighter than rev). | |
| 82 | To do | r28 levels | d/w 100: switch between off, cho and flg. | About the same loudness (within a couple of dB). | |
| 83 | To do | r28 mono | FX return on L1 (mono), with cho and with flg. | Both still work, and nothing goes silent. | |
| 84 | To do | r28 save | Save a kit with cho and one with flg, then load them back. | The FX type and its settings come back. | |

## Switching FX types

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 72 | To do | FX switching | Switch del > rev > del while each is ringing. | A clean cut each time, no noise burst. | |
| 85 | To do | FX switching | Step through all 8 FX types while playing. | No pops, and each type shows its own columns. | |

## Clock LED

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 86 | To do | r28 clock LED | Clock into a CV input. clk page: src that input, rat its rate. | EDIT blinks once per quarter note: a short gap in edit mode, a short flash in the other modes. | |
| 87 | To do | r28 clock LED | A 16ths clock (rat 16) or 24 ppqn (24p). | Still one blink per quarter note. | |
| 88 | To do | r28 clock LED | Stop the clock for 3 s or more, then restart it from the top of a bar. | The blinking stops, and the first pulse after the restart blinks. | |
| 89 | Pass | r28 clock LED | A kick into tr1 as the clock (src tr1, rat 1/4). Once bpm shows a tempo, add a fill. | A blink with each kick. The fill adds none. | |
| 90 | Pass | r28 clock LED | src off, any bpm. | No blinking. | |
| 91 | To do | r28 clock LED | led off, leave the config menu, then power off and on. | No blinking, and led is still off after the restart. | |
| 92 | To do | r28 noise | Volume up, nothing playing, clock running. | No ticks in the outputs in time with the blinks. | |

## Mod matrix and LFO pages

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 93 | To do | r22 mod matrix | Press MOD on a voice. | The top row reads dr1 md1 md2 md3 (the voice's short name first). The bottom row starts with src, then the three sources. | |
| 94 | To do | r22 mod matrix | Knob 1, then knobs 2 to 4. | Knob 1 switches the bottom row between src, amt and dst. Knobs 2 to 4 change mods 1 to 3. | |
| 95 | To do | r22 mod matrix | Encoder to md2, push. Then MOD. | dr1 src amt dst opens for mod 2. MOD goes back to the overview. | |
| 96 | To do | r22 LFO pages | Hold MOD and press voice button 3. Then MOD. | LFO 3 shows, with its page. MOD goes back to the mod matrix on the same screen. | |
| 97 | To do | r22 open hat | Open hat (7th button), then MOD. | The hat's mods, labelled hat. | |
| 98 | To do | r22 kits | Load a kit with mods set up. | The modulation sounds the same as before r22. | |

## Any time

| # | Result | Area | Do this | You should see or hear | Notes |
|---|---|---|---|---|---|
| 99 | To do | Any | Anything freezes or acts strangely. | Write down what you were doing just before. | |
