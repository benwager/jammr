# Make a beat

This is where a beat becomes yours.

**MENU → CART EDIT**, then **A** on a beat.

A built-in beat is copied into one of your 24 slots first. The original is left alone. **+ NEW CART** starts blank, at 120 BPM.

## Five tabs

**L1** and **R1** move between the tabs. The beat keeps playing, so you hear each change.

| Tab | It is |
| --- | --- |
| **1 Beat** | Drums, bass, and chords, step by step |
| **2 Harmony** | Key, scale, and the chord progression |
| **3 Synth** | Speed, swing, and the sounds |
| **4 Drums** | The kit, the fills, and the drop |
| **5 Mix** | How loud each part is |

| Anywhere in here | |
| --- | --- |
| **MENU** | Save and go back to playing |
| **SELECT** | Back to the list of beats |
| **START** | Pause or resume |
| **SELECT + B** | Undo. Up to 8 edits |
| **B** | Back to the list, from inside a tab |

## 1 Beat

![The beat grid. Rows are kick, snare, hat, clap, bass, and chords. Columns are steps.](images/studio-beat.png)

Rows are instruments. Columns are steps in the bar. The playhead moves across the grid.

| | |
| --- | --- |
| D-pad | Move |
| **A** | Turn the step on or off |
| **B** | Erase it |
| **X** and **Y** | Change how that hit sounds. Louder, softer, a different note, a strum |
| **L2 / R2** | Another bar. A part can be up to 16 bars long |

The line under the grid describes the step you are on. Read that line. You do not have to memorize the codes.

Along the bottom: bar length, copy this bar to the next, seed a groove, clear the bar, and shift. **X** on **SHIFT** shifts the other way. **Y** or **B** undoes.

<details>
<summary>What X and Y do on each row</summary>

**Kick, snare, hat, clap**

- **X** cycles the hit: Hit, Accent, Ghost, Soft, Open Hat
- **Y** toggles accent, or an open hat

**Bass**

- **X** picks the note: 1, 2, 3, 4, 5, 7, +8, −8, −7, −5
- **Y** cycles the feel: NORM, ACC, W1 through W6, HOLD. The W steps are wobble speeds

**Chords**

- **X** picks the chord for the bar, a high voicing (`+8`), or a scale degree (`I`–`VII`)
- **Y** picks the strum: AUTO, TIGHT CHOP, STRUM UP, STRUM DOWN, HARP ROLL, WARM SWELL

</details>

## 2 Harmony

![Harmony. Scale, how often the chord changes, the key, two sections of chords, and a groove arp.](images/studio-harmony.png)

| Control | What to do with it |
| --- | --- |
| **Scale** | Major, minor, and a few others. This is why the notes you play fit |
| **Chord pace** | How long a chord lasts. Half a bar, or 1, 2, 4, or 8 bars. One bar is a calm start |
| **Key** | C through B |
| **Song form** | How section A and section B take turns. **X** copies A into B |
| **The eight chords** | **A** and **B** step through choices. **X** flips a chord up an octave |
| **Groove arp** | A pattern that can sparkle over the chords. **Y** plays it |

## 3 Synth

![Synth. Sliders for tempo, swing, bass, and chords, plus a live waveform.](images/studio-synth.png)

Left and right change the highlighted row. Up and down move between rows. **A** steps through named sounds. Hold **Y** to move a slider faster.

The useful ones on a first visit:

| | |
| --- | --- |
| **Tempo** | 60 to 200 BPM |
| **Swing** | How much the offbeats lean. 50% is straight |
| **Lead, bass, chord** | The sounds this beat is built from |
| **Chord strum** | Straight, chopped, strummed, or a harp roll |

The waveform on the right is the sound you are hearing.

## 4 Drums

![Drums. Kit, fill, and drop, with meters for kick, snare, hat, and clap.](images/studio-drums.png)

| | |
| --- | --- |
| **Kit** | The drum machine character |
| **Turnaround** | The fill at the end of a phrase. **OFF** means no fill |
| **Fill interval** | How often that fill arrives |
| **Drop impact** | The sound when you let go of a build, a roll, or a breakdown |
| **The sliders** | Length and tone of the kick, snare, and hat |

**X** previews the fill or the drop. **Y** solos the kit so you hear the drums on their own.

## 5 Mix

![Mix. Four level sliders at 100%, plus echo, drive, and tape.](images/studio-mix.png)

Four levels: **chords**, **bass**, **drums**, **lead**. **100%** is normal. Each one goes from silent to twice as loud.

| | |
| --- | --- |
| Left / right | Move the slider |
| **Y** | Solo that part |
| **X** | Put the slider back |

Under those: reverb, echo, drive, and a vinyl and tape tone. Leave them down until you want the beat wetter or dirtier. **Chord ducking** pulls the chords down for a moment when the kick hits. Lower it if that pump is too strong.

## Rename and share

![The rename keyboard, over a dimmed studio.](images/rename.png)

**Y** on the beat list opens the keyboard. Inside the studio, **SELECT + Y** opens it.

| | |
| --- | --- |
| D-pad | Move between letters |
| **A** | Type |
| **Y** | Space |
| **B** | Delete one character |
| **X** | Clear the name |
| **START** | Save |

Names can be 23 characters.

**L2** on the beat list writes two files. Inside the studio, **SELECT + X** does the same thing.

- A 4-bar `.wav` you can play anywhere
- A `.cart` file someone else can load with **R2**

On a handheld, both land in `ports/jammr/exports/`. Drop a `.cart` in that same folder, then press **R2**.

Next: [Settings](Settings)
