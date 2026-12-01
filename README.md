# Custom firmware for the Erica Synths LXR Eurorack module

Unofficial custom firmware for the LXR V2 Eurorack drum module (STM32F765). It is based on
[Erica Synths' open-source firmware](https://github.com/erica-synths/lxr-eurorack-app) and stays close
to it: the sound engine is unchanged, and everything new is about saving, loading, mixing and editing
sounds faster while playing.

> **Not official firmware.** This is a modified version, not made, approved or supported by Erica
> Synths. The start-up screen shows **"V1.51 custom r36"** (the stock version it's based on and the
> custom revision) so you can always tell which firmware is running. Installing it is at your own risk. The bootloader is never changed, so you can always go
> back to the official firmware with a normal SD card update.
>
> **Licence and trademarks:** the firmware source code is free software under the GNU GPL version 3
> ([LICENSE](LICENSE)). The names **"Erica Synths" and "LXR"** and the **LXR hardware** are the property
> of Erica Synths and are **not** covered by this licence. See [NOTICE.md](NOTICE.md).

## Compatibility

- **Kits** are saved in the stock format and load on both the stock and the custom firmware.
- **Voice presets** are stored in a new `/voices` folder on the SD card, which the stock firmware
  ignores.
- **Global settings** (routing, mixer, mutate amounts and clock) are stored after the stock settings in `glo.cfg`. The stock
  firmware reads only its own part and ignores the rest, so you can switch firmware back and forth.
- The DC-coupled outputs stay disabled, as in the stock firmware.

## Features

### Voice presets

Save and load the sound of a single voice, without loading a whole kit.

- Sounds are stored per voice type: drums 1-3 share one list, and the snare, cymbal and hi-hat each
  have their own. A kick saved from drum 1 can be loaded into drum 2 or 3.
- 128 slots per type, each with an 8-character name. Files live in `/voices/drum`, `/voices/snare`,
  `/voices/cymbal` and `/voices/hihat` (for example `07-KICK8.vce`).
- A voice sound is everything that makes up the sound of that voice: oscillator, envelopes,
  modulation, filter and so on. Volume, pan, output routing, the 1V/oct input and the CV mod matrix
  belong to the kit and are not changed by loading a voice.
- **Loading is glitch-free:** a new sound is applied as soon as the voice is quiet, never in the
  middle of a hit (after at most half a second, like a kit load).
- All voice files are read into memory at start-up ("Loading voices"), so loading during a
  performance never waits for the SD card.

### Load/Save menu

Press **Load/Save**. The menu has two pages; turn the encoder past the last column to reach page 2.

```
SV  sv  ld  ld  >        ld  rv  rv      <
VC  kit vc  kit          kvc vc  kit
```

| Column | What it does |
|---|---|
| **sv vc** | Save the selected voice's sound. Knob 1 moves the cursor, knob 2 switches upper/lower case, knob 3 picks the letter, knob 4 adds a number. The encoder picks the slot (starts on the next empty one), push saves (asks before overwriting). |
| **sv kit** | The stock kit save page. If Morph is up, it first asks whether to save the morphed sound. |
| **ld vc** | Scroll the saved sounds for the selected voice with the encoder or knob 3, push to load. |
| **ld kit** | The stock kit load page. |
| **ld kvc** | Load one voice out of any saved kit: scroll the kits with the encoder or knob 1, push loads the selected voice's sound from that kit. |
| **rv vc** | Revert voice: asks first, then the voice goes back to the sound you last loaded or saved for it, or else to how it is in the saved kit. |
| **rv kit** | Revert kit: asks first, then reloads the current kit as it was last saved. |

- The knob under a column opens it directly (see "Knobs that open a screen" below).
- **Load/Save** steps back one level, and from the overview leaves to the Perform page.
- After loading, "Voice loaded" or "Kit loaded" shows with the slot and name for a second, then the
  module goes to the Perform page.

### Undo

**Shift + Load/Save** undoes the last edit of the selected voice, or of the kit-wide settings such as
FX.

- A short message shows what was undone, for example `Undo  Drm1` / `Osc  Coarse`, or
  "nothing to undo". Any knob, the encoder or a button ends it early.
- Up to 64 steps. One continuous knob turn counts as one step.
- Loading a kit clears the history; loading a voice clears that voice's steps.
- A randomize or mutate is one step: one undo puts the whole sound back.
- Not undone: the CV mod matrix, morph, and the global mixer and routing.

### Randomize and mutate (voice Mix page)

On each voice's **Mix** page, turn the encoder past `out` to reach two new columns:

```
out RND mut
L1       20
```

- **rnd:** select it and push the encoder to give the voice a new random sound.
- **mut:** select it and push the encoder to mutate the voice: its settings move randomly by up to the
  percentage shown below `mut`. Turn the knob under `mut` to set the percentage (0-100). Each voice has
  its own amount, saved with the global settings.
- Only the sound of that voice changes: oscillator, amp envelope, modulation, FM, transient, filter,
  and the rate, waveform and offset of the LFO with the voice's number (LFO 1 for drum 1, ... LFO 6
  for the hi-hat; see [LFOs](#lfos)). **Not changed:** everything on the Mix page
  (volume, pan, sample rate, drive, output), the modulation routing (LFO and velocity destinations)
  and LFO tempo sync (`snc`), so the voice keeps its place in the mix.
- Settings with only a few choices (waveforms, filter type, on/off) don't move gradually: when
  mutating, they switch to a random choice with the same percentage as their chance.
- The new sound is applied glitch-free, like loading a voice.
- A short message confirms it ("Randomize Drm1" or "Mutate 20% Drm1"). **Shift + Load/Save** undoes it
  in one step, and **rv vc** on the Load/Save menu goes back to the voice's saved sound.

### Mixer (Perform menu)

Global volume and pan for each voice, kept across kit loads.

Open it from Perform page 1 with knob 4 (under `mix`), by selecting `mix` with the encoder and
pushing, or with **Shift + Perform** from anywhere. **Perform** steps back.

```
VOL dr1 dr2 dr3 >        VOL snr cym hat <
    100  90  80              95 100  70
```

- Knob 1 picks **VOL**, **PAN** or **SRC**. Knobs 2-4 edit the three voices on screen; turn the
  encoder to reach the other three.
- **SRC** decides where a voice's level and pan come from: **kit** (as stored in the kit, the stock
  behaviour) or **glo** (the values set here, the same for every kit). Switching to glo starts from
  the current values, so nothing jumps.
- Changes are saved to the SD card when you leave the mixer.

### Config menu and global routing

Open with **Shift + Edit**. **Edit** steps back from a sub-page, then leaves.

```
scr cv  rtg nfo >        clk             <
 on kit  ▼   ▼            ▼
```

Turn the encoder past `nfo` for page 2.

| Column | What it does |
|---|---|
| **scr** | Screensaver on/off. |
| **cv** | CV mod routing from the kit or global (stock setting, moved here). |
| **rtg** | Routing page: fix each voice (dr1 dr2 dr3 snr cym hat) and the FX return (fx) to an output. |
| **nfo** | Shows the custom firmware revision and the stock version it's based on. |
| **clk** | Clock and tempo sync (see below). |

The routing page is your patch: you set up the jacks once, and loading kits doesn't move them. Kits
still decide which voices go through the FX, because that's part of their sound.

- **Each voice** can be **kt** (follow the kit, the stock behaviour), a fixed output (**St1 St2 L1 R1
  L2 R2**), or **FX** to send it through the effect in every kit. A fixed output replaces the kit's
  jack, but if the kit sends that voice through the FX, it goes through the FX, and the next kit
  without FX puts it back on your jack. The routing page then marks it with a dot, e.g. `St1.`
- **fx** is where the FX return comes out (**St1 St2 L1 R1 L2 R2**). It's always this setting, whatever
  the kit says. It starts on St1, where stock firmware sends the FX, and the FX page's routing
  column changes the same setting. Kits keep their own value, so stock firmware still plays them as
  saved.

On the voice pages, a value replaced by these global settings is marked with a dot after it (for example the
output of a voice fixed on the routing page, or the volume of a `glo` voice in the mixer).

### Mod matrix

Press **MOD** for the selected voice's three mod slots, in four columns like the other menus. The
first column names the voice (`dr1 dr2 dr3 snr cym hat`) and shows what you're looking at:

```
dr1 md1 md2 md3          dr1 src amt dst
src lf1 cv1 cv2          md2 cv1  40 frq
```

- **All three mods (left):** knob 1 picks what the bottom row shows: **src** (source), **amt**
  (amount) or **dst** (destination). Knobs 2-4 change it for mods 1-3, so you can set all three
  destinations without leaving the screen. Pushing the encoder on the first column also steps
  through them.
- **One mod (right):** select a mod with the encoder and push to see all of its settings. Knobs 2-4
  edit source, amount and destination, or select one with the encoder and push to edit it with the
  encoder, as on other pages. Knob 1 (or a push on the first column) switches to the voice's other mods.
  **MOD** goes back to all three.
- DRUM + voice button shows another voice's mods.
- The LFO settings that used to share these screens are on the LFO pages (see below).
- Kits don't change: these are the stock 18 slots, three per voice (the open hi-hat shows the
  hi-hat's).

### LFOs

There are six LFOs, **LFO 1–6**. Any voice can use any of them: in the mod matrix (**MOD**), pick an
LFO as a slot's source (`lf1`–`lf6`), then a destination and an amount. An LFO does nothing until a
mod slot uses it.

To change an LFO's settings, **hold MOD and press voice button N** (the buttons you also use with
DRUM to pick a voice): that opens **LFO N** (the 7th button, open hi-hat, also opens LFO 6). A short
`LFO N` message confirms which one you're on. Pressing **MOD** again takes you back to the mod
matrix of the voice you were on, on the same screen, so you can go from a mod to its LFO and back. MOD and then the
voice button one after the other works too. Shift + MOD still opens the LFO with the selected
voice's number, as in the stock firmware.

| Column | What it does |
|---|---|
| **frq** | Speed (when `snc` is off). |
| **ofs** | Start point of the waveform, used when the LFO restarts (see `rtg`). |
| **wav** | Waveform. |
| **rtg** | Restart the LFO on every hit of a voice, or `off` to let it run freely. With a busy voice (e.g. 16th hi-hats) a slow LFO restarts before it gets far, so it hardly moves: use `off` for slow sweeps. |
| **snc** | Tempo sync (see [Clock and tempo sync](#clock-and-tempo-sync)). |

An LFO page has no destination or amount of its own: where an LFO goes and how much is set in the
mod matrix slot that uses it.

### Clock and tempo sync

The module can follow a clock, so LFOs run in time with your music. Set it up on the config menu's
**clk** page:

```
SRC rat bpm led
cv1 16  128 on *
```

| Column | What it does |
|---|---|
| **src** | Where the clock comes from: `off`, a CV input (`cv1`–`cv5`), a trigger input (`tr1`–`tr7`, `tr7` = open hi-hat) or an accent input (`ac1`–`ac6`). |
| **rat** | What one pulse is: `1/4` (quarters), `1/8`, `16` (16ths) or `24p` (24 per quarter). |
| **bpm** | The measured tempo (`---` until the clock is recognised). With `src` off, set the tempo here by hand (40–240), so tempo sync also works without a cable. |
| **led** | `on`: the EDIT button blinks on every quarter note of the clock (a short flash, or a short gap while EDIT is lit), on any page. `off`: it doesn't. |

`*` blinks with every pulse that comes in, so you can see the clock arriving. Knobs 1–4 edit the four
columns, or select one with the encoder, push, turn and push again. Settings are saved globally.

The EDIT blink counts pulses the same way as the tempo reading below: the first pulse after the clock
starts (or starts again after a pause of 3 seconds or more) is beat 1, fills don't count, and a missing
hit counts as the pulses it stood for. If the hit on a beat itself is missing, that beat doesn't blink
and the next one is on time. It only blinks with a clock coming in, never at the tempo set by hand.

- **CV input:** the recommended place for a clock. It has no other effect unless that CV is also used
  in the mod matrix.
- **Trigger input:** the drum keeps playing and its hits also give the tempo, so a steady kick or
  hi-hat can be the clock. Set `rat` to what one hit is (a four-on-the-floor kick is `1/4`).
- **Accent input:** clock only. The voices still play from their trigger inputs as normal, but the
  voice whose accent jack is the clock gets no accents.

The tempo reading copes with drum patterns: after a few even hits it locks on, then missing hits
count as gaps and extra hits (fills, ghost notes) are ignored. A new tempo is taken once it holds
for 4 pulses (12 for a jump of more than 1.5x, so a short roll isn't mistaken for double time).
When the clock stops, the last tempo stays.

**Tempo-synced LFOs:** each LFO page has a new `snc` column (turn the encoder past `rtg`):
`off` (free-running, the rate knob sets the speed) or a note value from `4/1` to `32` (1/32). The
setting is saved in the kit; stock firmware ignores it. Kits that came from the desktop LXR may
already have `snc` set, which now takes effect; set it to `off` to get the free-running LFO back.

### FX

**rev, the reverb:** a new FX type on the FX page (`off drv rng cmp del rev`). It's the reverb from
Mutable Instruments Clouds, retuned for the module, with a predelay added. It shares the delay's
memory, so it needs no extra RAM.

```
TYP out d/w          pre dif ton dec
rev St1  40           20  90  80  60
```

| Column | What it does |
|---|---|
| **pre** | Predelay, 0 to 0.2 s. |
| **dif** | Diffusion: low gives more separate early echoes, high is smoother. |
| **ton** | Damping: dark to bright. |
| **dec** | Decay: about 1 s to 18 s (about 3 s in the middle). With `dif` low as well, it goes down to about 0.4 s for small rooms. |

Stock firmware treats an FX type it doesn't know as off, so a kit with `rev` plays its FX voices
dry there (its FX page shows stock's unused reverb settings, which do nothing).

**Tdl, the tempo-synced delay:** a new delay type on the FX page (`del`, then the delay's `typ`
column: `Del`, `Pp`, `Tdl`, `Lfi`, `Kps`). The time column becomes `div` and picks a note value:

```
32  24  16  12  16d 1/8 1/6 8d  1/4 4d  1/2 2d
```

These are the same names as the LFO divisions: `24` is a 1/16 triplet, `12` a 1/8 triplet, `1/6` a 1/4
triplet, and `d` means dotted (`4d` a dotted 1/4, `2d` a dotted 1/2). The encoder steps one division at a time, and the knob sweeps through
them. Tone and feedback stay on the same knobs as the normal delay; the range column isn't used, so
it's blank and the cursor skips it.

- It follows the same tempo as the synced LFOs: the clk page's clock input, or the BPM set there when
  the source is `off`. A tempo change moves the delay smoothly.
- Tdl has a delay memory of its own in the module's main RAM (128 KB), twice what the other delay
  types share: 1.48 seconds at the full sample rate. A division that's longer at the current tempo runs
  the delay at half the sample rate, where the memory holds 2.97 seconds. The echoes then go up to about
  9.5 kHz instead of the full range, and the `ton` knob sounds the same at both rates. The longest
  divisions play their real length down to:

  | Division | Full rate | Half rate |
  |---|---|---|
  | `1/4` | 41 BPM | 21 BPM |
  | `4d` | 61 BPM | 31 BPM |
  | `1/2` | 81 BPM | 41 BPM |
  | `2d` | 122 BPM | 61 BPM |

- Switching between the two rates (a tempo or division change across the limit) starts the echoes
  over. It switches back to the full rate only once the division is 3% shorter than the limit, so a
  clock that wobbles around it doesn't keep switching.
- Switching the delay type doesn't cut the echoes: see "Switching delay types" below.
- Kits saved with a Tdl before r34 come back with a longer division (up to three steps): the `div`
  knob's range is split twelve ways now instead of nine. Set `div` again.
- A division too long even at half rate plays at half the length (again if needed), so the echoes stay
  on the beat.
- Stock firmware plays a Tdl kit as a ping-pong delay, with a time that grows with the division.

**Lfi, the lo-fi delay:** a delay type whose memory runs at a reduced sample rate with no smoothing
filters, so the echoes come back grainy and crunchy, like an old sampler or a cheap digital delay. The
range column becomes `srt`:

```
TYP out d/w typ      tim srt ton fbk
del St1  60 Lfi       70  30  90  60
```

| Column | What it does |
|---|---|
| **tim** | Delay time, 15 ms to 1.48 s, the same at every `srt`. |
| **srt** | The echoes' sample rate, from about 2.8 kHz (`0`) to 22 kHz (`127`), like the voices' `srt`: lower is crunchier, and high notes fold back down as off-key tones. |
| **ton** | A low-pass in the feedback loop, 100 Hz to open: each repeat a little darker. Low settings also smooth the steps. |
| **fbk** | Feedback, up to almost endless. |

- Both inputs are added and the echo goes to both outputs, like `Del`.
- Turning `srt` changes the echoes recorded from then on; the ones already in the memory keep their pitch
  and time. With feedback, each repeat is recorded again, so the echoes still going round take on the
  new crunch.
- Turning `tim` while echoes ring bends them, tape style: the memory plays slower or faster (between a
  quarter and 1.75 times speed) until the new time is reached. A big jump takes a second or two.
- Switching to `Lfi` while echoes ring lets them ring out (see "Switching delay types" below); Lfi
  itself starts from silence.
- It needs 8 KB of normal RAM and less CPU than `Del`.
- Stock firmware plays an Lfi kit as a clean ping-pong delay, reading `srt` as the delay's range.

**Kps, the resonator:** a delay type that turns the delay into a tuned string (Karplus-Strong). The
delay is one period of a note long, so the drums going into the FX make it ring at that pitch, like a
plucked or struck string.

```
TYP out d/w typ      not cv  ton dec
del St1 100 Kps      A 2 cv1  80  70
```

| Column | What it does |
|---|---|
| **not** | The note at 0 V, `C 0` to `C 7`. The encoder steps a semitone at a time. |
| **cv** | The pitch CV input: `off`, or `cv1` to `cv5`. 1V/oct over the inputs' -5 to +5 V, in semitone steps: 0 V plays `not`, each volt up is an octave higher and each volt down an octave lower, from C0 up to C8. With `not` at `C 0`, a sequencer that puts C1 at 1 V plays the notes it sends. |
| **ton** | How bright the string is: low is a soft strike that rings dull, `127` a hard one that rings bright and metallic. |
| **dec** | How long it rings, 0.05 to 10 s. That's for the fundamental; higher harmonics fade sooner, the more so the duller the tone, and high notes at dull settings can't ring the full time. |

- It stays in tune at every `ton` setting (within a few cents).
- A note change glides over a few milliseconds, so a CV step slides instead of clicking. A CV sitting
  halfway between two notes doesn't flicker between them.
- The CV is read straight from the converter and averaged over a few milliseconds, so a little noise
  doesn't move the note. A sequencer step still lands within a couple of milliseconds.
- The calibration comes from the module itself: the readout below, with a sequencer sending every C
  and F# from C0 to F#4. The input is straight to within a few cents over that range.
- The inputs take -5 to +5 V, so with `not` at `C 0` a 0-5 V sequencer reaches C5 and nothing above
  it changes the pitch. To play higher, raise `not`: the CV always covers 5 octaves above it (up to C8).
- The cv column's edit screen shows the CV live, like a tuner: `in C 4 +12c` is the note the CV reads
  as (0 V = C0) and how many cents off it is, averaged over about 0.15 s so it can be read. More than
  about 40 cents off means the calibration needs a trim for that input.

```
    Pitch CV
in C 4 +12c  cv1
```
- Kits saved with r30's Kps play lower in r31 (an octave at the bottom of `not`, less toward the top),
  because the knob now starts at C0. Set `not` again.
- Drums come out at about the same level whatever `dec` is. A tone that matches the note can build up,
  as on any resonator: the string then rounds off softly toward full scale instead of clipping.
- Both inputs are added and the string goes to both outputs, like `Del`. Switching to `Kps` starts the
  string from silence while the old delay rings out (see "Switching delay types" below).
- Stock firmware plays a Kps kit as a ping-pong delay, reading `not` as the time and `dec` as the
  feedback, so expect long echoes there.

**Switching delay types:** changing `typ` (or loading a kit with another delay type) doesn't cut the
echoes. The old type keeps ringing on its own, with its own time, tone and feedback but no new input,
and fades out over 1.5 s, while the new type starts from silence and takes the input. Changing `typ`
again during a fade cuts the older tail with a 2 ms fade, so scrolling through the types never stacks
up more than two.

- The two can't share a memory, so they take turns with the two there are: the FX buffer (32k
  samples, shared with the other FX types) and Tdl's memory (64k). Tdl always runs in its own; the
  other types use 32k samples of whichever is free. When switching to Tdl from a type that's in Tdl's
  memory, that type first moves to the FX buffer (a copy taking about a tenth of a millisecond).
- Two delays run at once during the fade, so it takes more CPU for those 1.5 s.
- Switching Tdl between the full and half rate (a tempo or division change across the limit) still
  starts its echoes over: the two rates need the same memory.

**cho and flg, chorus and flanger:** two new FX types (`off drv rng cmp del rev cho flg`). Both use
short delay lines, one per side, with a slowly moving tap. At 100% `d/w` you hear the whole effect,
as from a pedal: they mix the plain sound back in themselves, so lower amounts just make the effect
subtler.

```
TYP out d/w          rat dep tim wid
cho St1 100           40  50  60  80
```

| Column | What it does |
|---|---|
| **rat** | LFO rate, 0.05 to 6.4 Hz. |
| **dep** | How far the taps move: up to half the delay time either way. |
| **tim** | Delay time, 2 to 30 ms: short gives doubling, long a wide ensemble. |
| **wid** | Stereo: `0` both sides move together, `127` they're a quarter cycle apart. |

The chorus has two taps per side, half a cycle apart, so one goes up while the other goes down and
the detune is even.

```
TYP out d/w          rat dep man fbk
flg St1 100           30  60  50  20
```

| Column | What it does |
|---|---|
| **rat** | LFO rate, 0.02 to 5.1 Hz. |
| **dep** | Sweep: up to 2 octaves either side of the manual delay. `0` gives a fixed comb. |
| **man** | Manual: the delay the sweep centres on, 0.25 to 10 ms. Turning it up moves the comb lower in pitch. |
| **fbk** | Feedback, `-63` to `64`, none at `0`: positive is sharper and ringing, negative hollow. The level is kept about the same as you turn it. |

Left and right sweep a quarter cycle apart. Changes to the delay time, depth and feedback glide over
about 30 ms, so turning a knob bends the sound instead of clicking.

Stock firmware plays a `cho` or `flg` kit dry, like `rev`. Stock has no FX page for these two types,
so its FX page is blank for such a kit until you load another kit.

### Knobs that open a screen

Several knobs open another screen: the knob under `mix` (Perform page 1), under `rtg`, `nfo` and
`clk` (config), and under each Load/Save column. The turn that opens the screen only opens it; the rest of
that turn is ignored, so nothing changes on a screen you haven't seen yet. Pause briefly (about a third
of a second) and turn again to edit. The other knobs work straight away.

### Smaller changes

- Changing the FX type clears the effect's memory, so there are no leftover echoes or noise bursts
  from the previous effect.
- Leaving the Load/Save menu, and the stock "kit saved" message, go to the Perform page instead of
  the voice edit page.
- Sub-pages are marked with a filled down triangle (`▼`).

## Recent changes

| Revision | Changes |
|---|---|
| **r36** | The start-up screen's second line shows the custom revision (`V1.51 custom r36`) instead of the stock `LXR2 Drums V1.51`, so it's marked as modified on every start, with or without an SD card. Before, the revision was only on the brief "Loading voices" screen. |
| **r35** | Switching the delay type no longer cuts the echoes: the old type rings out over 1.5 s while the new one starts (see FX). |
| **r34** | Tdl gets `4d`, `1/2` and `2d`, and a delay memory of its own in the main RAM: 1.48 s at the full rate, 2.97 s at half (see FX). Also fixes a stock overrun: switching the delay from `Del` to `Pp` with the write position in the upper half of the memory wrote past its end. |
| **r33** | Kps pitch CV calibrated from the module's own readout (every C and F# from C0 to F#4): a straight line, every note within a few cents of the middle. r32's curve played A3 and up a semitone sharp. The readout is averaged longer so it can be read. |
| **r32** | Kps pitch CV steadier above C4: read straight from the converter and averaged, and calibrated with Erica's curve (narrower top octave). The cv column's edit screen shows the CV live as a note and cents (see FX). |
| **r31** | Kps pitch CV fixed: it read the CV at half scale (a semitone for every two). It is now 1V/oct over the full -5 to +5 V, 0 V playing `not`. `not` goes down to C0 (see FX). |
| **r30** | `Kps`, a resonator delay type: a tuned Karplus-Strong string with a 1V/oct pitch CV input (see FX). |
| **r29** | `Lfi`, a lo-fi delay type with a sample-rate column (`srt`). Tdl runs at half the sample rate for divisions that don't fit at full rate, so they play their real length instead of half (see FX). |
| **r28** | `cho` and `flg`, chorus and flanger, as new FX types (see FX). The EDIT button blinks on the clock's quarter notes, with an on/off setting on the clk page (`led`). |
| **r27** | `rev`, the Clouds reverb, as a new FX type (see FX). |
| **r26** | Tdl, a tempo-synced delay type with note divisions (see FX). |
| **r25** | The mark for values the global settings replace (voice pages) and for fixed voices a kit sends through the FX (routing page) is a dot instead of `*`. |
| **r24** | Routing: kits keep their FX (a voice the kit sends through the FX goes there even when it's fixed to a jack, marked on the routing page), and the FX return is always the global setting (no `kt`; St1 by default, also set from the FX page). |
| **r23** | The mod matrix's first column shows the voice (`dr1`…`hat`) instead of `att`/`mod`. |
| **r22** | Mod matrix in four columns: all three of a voice's mods at a glance (knob 1 picks src/amt/dst), push for one mod's settings. The LFO settings are no longer on the mod screens. Also fixes the stock encoder scrolling past the last mod screen into the next voice's slots. |
| **r21** | LFO 1–6: MOD + voice button N opens LFO N, MOD goes back to where you were. |
| **r20** | Clock sync: a CV, trigger or accent input as the clock (or a tempo set by hand), and tempo-synced LFOs (`snc` on each LFO page). |
| **r19** | A knob that opens a screen (`mix`, `rtg`, `nfo`, Load/Save columns) no longer changes a value on that screen in the same turn. |
| **r18** | Randomize (`rnd`) and mutate (`mut`) on each voice's Mix page, undone in one step. |
| **r17** | The encoder can select `mix` on Perform page 1 and push to open the mixer. |
| **r16** | Undo (Shift + Load/Save), revert voice/kit, load a voice from any saved kit, FX memory cleared when changing FX type. |
| **r15 and earlier** | Voice presets, Load/Save menu, config menu with global routing, mixer on the Perform page. |

## Roadmap

Plans, roughly in order, not promises. Each lands as its own revision, tested on the module before
the next one starts (see the [hardware checklist](tests/hardware-checklist.md)). The ground rules stay
the same: kits keep loading on the stock firmware, the bootloader is never touched, and nothing may
pop, click or put DC on the outputs.

**Next**

- **Save the routing into a kit.** When a kit is saved while the global routing (Config > rtg) sends
  voices somewhere other than the kit does, ask whether to write the global routing into the kit.
  The kit then plays the same way on any firmware, stock included. Still to decide: a voice fixed to a
  jack that the kit sends through the FX.
- **Performance FX**, for the whole mix and per voice, including rhythm effects that work on the
  triggers rather than the audio, in the spirit of Mutable Instruments Grids and Mystic Circuits IDUM:
  ratchets, gate lengths, breakbeat rearrangements, a trigger looper, pattern-based fills. To be
  designed first.

**Later**

- Reverb modes: full rate, half rate and lo-fi (depending on how the reverb's CPU test goes).
- A bit-depth setting for the Lfi delay.
- An internal ducker (sidechain). The DC-coupled outputs stay disabled.
- Trigger swap.
- A per-voice morph on/off mask, on a Perform sub-page.
- A filter envelope on the voice filter page (not for the hi-hats).
- More LFO options. Whether LFO settings belong in kits is still open.
- A CPU load readout.
- A calibration page for the CV inputs, if inputs turn out to differ from one another.

**Some day**

- LED dimming, and LEDs that follow the LFOs.

**After the firmware**

- A PC tool that splits the stock kits into voice presets, so every stock sound can be loaded as a
  voice.

## Installing

1. Build the firmware (see [Building](#building)): you get `build/release/LXRE_V2_V1.51.img`.
2. Copy the `.img` file to the top folder of a FAT32 SD card and delete any older `LXRE*.img` files
   from it.
3. With the module powered off, insert the card, hold down the encoder button and power on. Keep
   holding until "LXR Updater" appears.
4. Wait for "Update OK!". The module restarts, and the start-up screen shows the custom revision
   under "Sonic Potions", for example `V1.51 custom r36`.

The updater (bootloader) is never changed by an update, so a failed or interrupted update can simply be
repeated. To go back to the official firmware, do the same with Erica Synths' update file. Your kits
work on both.

## Building

You need [CMake](https://cmake.org/download/) 3.21+, [Ninja](https://ninja-build.org/), the
[Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
(`arm-none-eabi-gcc`, tested with 14.3.rel1 and GCC 16) and
[Python 3](https://www.python.org/downloads/), all on `PATH`.

- Arch / CachyOS: `sudo pacman -S cmake ninja python arm-none-eabi-gcc arm-none-eabi-newlib`
- Debian / Ubuntu: `sudo apt install cmake ninja-build python3` plus Arm's toolchain, with its `bin`
  folder on `PATH`.
- macOS: `brew install cmake ninja && brew install --cask gcc-arm-embedded`. Don't use
  `brew install arm-none-eabi-gcc`: it lacks the C library and the build fails with it.
- Windows: `winget install Kitware.CMake Ninja-build.Ninja Python.Python.3.12` plus Arm's installer
  (tick "Add path to environment variable").

Then, in this folder:

```sh
cmake --preset release
cmake --build --preset release
```

The update file is written to `build/release/LXRE_V2_V<version>.img`. The version number is the stock
one it's based on; the custom revision is set in [Core/Inc/customVersion.h](Core/Inc/customVersion.h).

| Option | Effect |
|---|---|
| `cmake --preset debug` | Debug build (`-O3 -g3`, `DEBUG` defined) in `build/debug/` |
| `-DARM_TOOLCHAIN_DIR=<bin folder>` | Use a toolchain that isn't on `PATH` |
| `-DLXR_ITCM_OPT=-O2` | Lower optimisation for code in the 16 KB ITCM, if a change or compiler makes it overflow at `-O3` |
| `-DLXR_GENERATE_LISTING=ON` | Also write a disassembly listing (`.list`) |

To start from scratch (e.g. after switching compilers), delete the `build/` folder.

### Tests

The new menus and the voice preset code are written so they can also be tested on a PC. With a normal
C compiler (`gcc`):

```sh
make -C tests/host
```

This runs seventeen test programs (voice tables, SD storage, glitch-free loading, the Load/Save menu,
the config menu and routing (including the knob behaviour above and the clk page), the mixer, undo,
randomize/mutate, the clock's tempo detection and beats, the mod matrix screens, the Tdl delay's
divisions and half rate, the reverb, the chorus and flanger, the Lfi delay, the Kps resonator, and the
delay as the FX bus runs it, switching types included). Each prints
`ALL TESTS PASSED`.

What needs a real module (how it sounds, CV and clocks, the CPU under a full load) is in the
[hardware checklist](tests/hardware-checklist.md), worked through after each revision, with the latest
results.

## Programming with a debug probe

Not needed for updates. With an ST-Link and [OpenOCD](https://openocd.org/) on `PATH`:

```sh
cmake --build --preset release --target flash        # firmware only, bootloader untouched
```

For blank devices, configure with the Eurorack bootloader, either from source
(`-DLXR_BOOTLOADER_DIR=path/to/LXR_V2_STM32F765_Bootloader`, built with `LXR_BOOTLOADER_EURORACK`) or
prebuilt (`-DLXR_BOOTLOADER_HEX=path/to/LXR_V2_Eurorack_Bootloader.hex`). The build then also writes
`LXRE_V2_V<version>_full.hex/.bin` (whole flash from 0x08000000) and enables the `flash_full` target.

> **Warning:** `flash_full` overwrites the bootloader and asks you to type `yes` first (or set
> `LXR_CONFIRM_BOOTLOADER_OVERWRITE=yes`). If it is interrupted, the module can only be recovered with a
> debug probe.

## Memory map

| Region | Address | Size | Contents |
|---|---|---|---|
| FLASH | 0x08000000 | 32 KB | Bootloader |
| FLASH | 0x08008000 | 992 KB | This firmware |
| ITCM | 0x00000000 | 16 KB | `IN_ITCM_RAM` DSP code |
| DTCM | 0x20000000 | 128 KB | `INDTCM`/`INDTCMZ` data, DMA buffers, stack |
| RAM | 0x20020000 | 384 KB | `.data`, `.bss`, heap |

## Source layout

New code for the custom firmware:

| Files | Contents |
|---|---|
| `Core/Src/Preset/voicePreset.c` | Which kit parameters make up each voice's sound |
| `Core/Src/Preset/voiceStore.c` | Voice preset files on the SD card and the RAM cache |
| `Core/Src/Preset/voiceLoad*.c` | Glitch-free voice loading |
| `Core/Src/Preset/undo.c` | Undo history |
| `Core/Src/Preset/voiceRandom.c` | Randomize and mutate |
| `Core/Src/menu/knobGuard.c` | Ignores the rest of a knob turn that opened a screen |
| `Core/Src/clockSync*.c` | Clock input and tempo detection |
| `Core/Src/menu/lsMenu*.c` | Load/Save menu |
| `Core/Src/menu/cfgMenu*.c` | Config menu and routing page |
| `Core/Src/menu/mixMenu*.c` | Mixer |
| `Core/Src/menu/modMenu.c` | Mod matrix screens |
| `Core/Src/Soundengine/DSPAudio/FX/delaySync.c` | Note divisions for the Tdl delay |
| `Core/Src/Soundengine/DSPAudio/FX/cloudsReverb*.c` | The reverb (from Mutable Instruments Clouds) |
| `Core/Src/Soundengine/DSPAudio/FX/modDelay*.c` | Chorus and flanger |
| `Core/Src/Soundengine/DSPAudio/FX/lofiDelay*.c` | The Lfi delay |
| `Core/Src/Soundengine/DSPAudio/FX/kpsDelay*.c` | The Kps resonator |
| `Core/Src/Soundengine/DSPAudio/FX/delayHalfRate.c`, `halfRate.c` | Tdl's own memory, Tdl at half rate, and its filter |
| `Core/Src/Soundengine/DSPAudio/FX/delaySwitch.c` | Switching the delay type with the old echoes ringing out |
| `Core/Src/globalMix.c` | Global routing and mix, saved in `glo.cfg` |
| `tests/host/` | PC tests for the above |

The `*_glue.c` files connect each module to the rest of the firmware, so the modules themselves can be
tested on a PC. Changes to stock files are small hooks into these modules.

The stock layout:

Originally an STM32CubeIDE project; the CubeMX `.ioc` was removed because regenerating code from it
overwrites application code. Pins, clocks and peripherals live in `Core/Inc/main.h`, `Core/Src/main.c`
and `Core/Src/stm32f7xx_hal_msp.c`. Source files are listed explicitly in the `CMakeLists.txt` files
(`Core/` is split into `lxr_platform`, `lxr_io`, `lxr_ui`, `lxr_preset`, `lxr_dsp`, `lxr_engine` and
`lxr_midi`); add new files there.

## Licence

Copyright (C) 2012-2026 Erica Synths; custom firmware changes by MrDorianJames. Licensed under the [GNU GPL version 3](LICENSE) (GPL-3.0-only)
with the additional permission and terms in [NOTICE.md](NOTICE.md): modified firmware must be marked as
modified and must not be presented as official Erica Synths firmware. The trademarks and the hardware
are not licensed. Third-party components (STMicroelectronics, Arm, ChaN FatFs, and the reverb from Mutable
Instruments Clouds under the MIT licence) keep their own licences, see
[NOTICE.md](NOTICE.md#third-party-components).
