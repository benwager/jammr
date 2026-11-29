# Make a beat

Open **MENU → CART EDIT** and press **A** on any cartridge to open the **Cartridge Studio** (picking a built-in ROM track automatically forks a copy into one of your 24 user slots first, or choose **+ NEW CART** to start from a clean 120 BPM template).

## Navigating the 5 tabs

Use **L1** and **R1** to move across the five Studio tabs while the groove plays live in the background:

| Tab | What you edit |
| --- | --- |
| **1 Beat** | 6-lane step sequencer for Kick, Snare, Hi-Hat, Clap, Bass, and Chords |
| **2 Harmony** | Scale, chord pace, key, song form, 8-chord progression, and Groove Arp |
| **3 Synth** | Tempo, swing, lead synth, bass engine/filter/wobble, and chord/pad voice |
| **4 Drums** | Drum kit character, turnaround fills, drop impacts, and drum tone sliders |
| **5 Mix** | Per-stem levels (0%–200%), sidechain ducking, reverb, dub echo, drive, and vinyl |

### Global Studio shortcuts (work on every tab)
- **MENU:** Save and return to Play mode.
- **SELECT** *(tap)*: Return to the Cartridge Deck (pressing **B** also returns to the Deck from tabs **3**, **4**, and **5**).
- **START:** Pause or resume playback.
- **SELECT + B:** Undo (up to 8 edits).
- **SELECT + Y:** Rename the cartridge.
- **SELECT + X:** Export a 4-bar `.wav` loop + `.cart` file.
- **SELECT + L1 / R1:** Load a built-in ROM preset into the current user cart as a starting point.

---

## 1 Beat

![Studio 1 Beat step sequencer](images/studio-beat.png)

Each row is one instrument (`KICK`, `SNARE`, `HI-HAT`, `CLAP`, `BASS`, `CHORDS`) and each column is one 16th-note step in the bar:

- **D-pad** moves around the grid (and down onto the 5 pattern tools along the bottom).
- **A** turns a step on or off; **B** erases it.
- **X** and **Y** change velocity, pitch, chord degree, wobble speed, or strum style for the highlighted step. The readout directly below the grid explains the current step in plain English so you don't need to memorize symbols.
- **L2 / R2** switches between bars (each lane can be `1`, `2`, `4`, `8`, or `16` bars long), and **SELECT + Left / Right** rotates the current bar's steps left or right.
- **Bottom toolbar:** `BARS` (change pattern length), `COPY -> NEXT`, `SEED GROOVE`, `CLEAR BAR`, and `SHIFT >>` (press **A** to apply to the current lane, **X** to apply across all lanes / shift left, or **Y** / **B** to undo).

<details>
<summary>Details: what X and Y adjust on each lane</summary>

- **Kick / Snare / Hi-Hat / Clap:** **X** cycles hit types (`Hit`, `Accent`, `Ghost`, `Soft`, `Open Hat`); **Y** toggles Accent (or Open Hat on the Hi-Hat lane).
- **Bass:** **X** cycles scale intervals (`1`, `2`, `3`, `4`, `5`, `7`, `+8`, `-8`, `-7`, `-5`); **Y** cycles accent and per-step wobble LFO rates (`NORM`, `ACC`, `W1`–`W6`, `HOLD`).
- **Chords:** **X** picks the bar's progression chord (`PROG`), high voicing (`+8`), or a specific scale degree (`I`–`VII`); **Y** sets per-step articulation (`AUTO`, `TIGHT CHOP`, `STRUM UP`, `STRUM DOWN`, `HARP ROLL`, `WARM SWELL`).

</details>

---

## 2 Harmony

![Studio 2 Harmony tab](images/studio-harmony.png)

- **Scale:** Choose from 9 scales (`MAJOR`, `MINOR`, `DORIAN`, `LYDIAN`, `MIXOLYDIAN`, `PHRYGIAN`, `HARM MINOR`, `PHRYG DOM`, `MELODIC MIN`).
- **Chord Pace:** How fast chords advance (`1/2`, `1`, `2`, `4`, or `8` bars per chord).
- **Session Key:** Transposes the session across all 12 chromatic keys (`C`–`B`).
- **Song Form:** Controls how Section A and Section B alternate (`AA->BB`, `A->B`, `A->B PUSH`, `LOOP A`, `LOOP B`). Press **X** here to copy Section A's chords into Section B.
- **Section A & B Chords (8 slots):** Press **A** / **B** (or `R2` / `L2`) to step through chord degrees, and **X** to flip between normal and lower octave voicing.
- **Groove Arp Phrase (8 steps):** Customizes the cartridge's `GROOVE` arpeggiator pattern (**A / B** steps pitch, **X** toggles a rest, and **Y** auditions the arp live over the track).

---

## 3 Synth

![Studio 3 Synth tab](images/studio-synth.png)

Use **Up / Down** to pick a row and **Left / Right** (or `L2 / R2`) to adjust it. Hold **Y** (or **X**) for larger jumps, and press **A** to cycle choice rows or audition the sound:

- **Groove & Lead:** Adjust **Tempo** (`60–200 BPM`), **Swing** (`50%–70%`), and the default **Lead Synth** (`13` engines).
- **Bass Synth:** Pick from `9` **Bass Engines** (`CLASSIC SAW`, `PURE SUB`, `JUMP-UP WOBBLE`, `DETUNED REESE`, `ACID SQUARE`, `FM DONK`, `SLAP FUNK`, `FM GROWLER`, `WARM PICK`) and shape sustain, filter bite, resonance, and glide or wobble LFO speed.
- **Harmonic Bed:** Choose from `9` **Chord / Pad Voices** (including stabs, Rhodes, organ, chorus strings, Wurlitzer, clav, and breathing ambient pads) and `7` **Strum Feels**.

---

## 4 Drums

![Studio 4 Drums tab](images/studio-drums.png)

- **Kit Character:** Switch between `8` drum kits (`CLUB 909`, `AMEN BREAK`, `BRUSHED SOFT`, `TR-808 SUB`, `12-BIT CRUNCH`, `80S LINN`, `INDUSTRIAL RAVE`, `STUDIO DRY`).
- **Turnaround Fill & Interval:** Pick what happens at the end of 4/8/16-bar phrases (`AUTO`, `OFF`, `SUBTLE PICKUP`, `CLUB SNARE ROLL`, `BREAK CHOP`, `DROP-OUT MUTE`, `TOM PITCH ROLL`, or `RANDOM FILL`). Press **X** to audition the turnaround fill right away.
- **Drop Impact:** Pick the landing sound after a Build, Roll, or Breakdown (`CLUB SMASH`, `808 + BLOOM`, `SUB DIVE`, `DUB SIREN`, `LASER RAVE`, `DRY CUT`, or `RANDOM DROP`). Press **X** on this row to test the drop impact.
- **Drum Sculpting & Solo:** Tweak kick boom, sub pitch, snare body/snap, ghost snares, and hi-hat sizzle. Press **Y** at any time to solo the drum kit.

---

## 5 Mix

![Studio 5 Mix tab](images/studio-mix.png)

- **Stem Levels (`Chords / Pad`, `Bass`, `Drums`, `Lead Synth`):** Balance each part from `0%` (muted) to `200%` (`+6 dB`), with `100%` unity ticks and live post-fader VU meters on the right.
- **Master Bus Macros:** Adjust **Chord Ducking** (kick sidechain pump), **Reverb Space**, **Dub Echo Send**, **Master Drive** (warm saturation), and **Vinyl & Tape** dust/hiss.
- Press **Y** to solo the highlighted stem, or **X** to reset a slider to its default value.

---

## Renaming & exporting

![On-screen rename keyboard](images/rename.png)

- **Rename:** Press **Y** on the Cartridge Deck (or **SELECT + Y** inside Studio) to open the 23-character keyboard (**D-pad** moves, **A** types, **Y** adds a space, **B** deletes, **X** clears, **START** saves; typing on a computer keyboard works too).
- **Export & Share:** Press **L2** on the Cartridge Deck (or **SELECT + X** inside Studio) to write both a seamless **4-bar 16-bit `.wav` loop** and a tiny **`.cart` file** into `exports/`. Anyone else can drop that `.cart` file into their `exports/` folder and press **R2** on the Cartridge Deck to load it.

Next: [Settings](Settings)
