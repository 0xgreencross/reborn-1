# ReBorn-1

ReBorn-1 turns your M-VAVE FM-1 into a groovebox. It has a 909, an 808 and two 303s,
and they all play at once, in stereo. You write patterns, switch between them as you play,
and put them in order to make a song.

**ReBorn-1 is in beta testing, and the final version is coming soon.** Until then, things can still break or change
from one beta to the next.

New to ReBorn-1? Start with [the FM-1 in front of you](#s3), then write [a beat](#beat). If you want to do one
particular thing, look it up in [Find it fast](#s2).

---

## Contents

1. Install
2. Find it fast
3. The FM-1 in front of you
4. The screen
5. 909 and 808
6. 303A and 303B
7. Arpeggios
8. LINE writes the bass
9. Patterns
10. Song
11. Recording and knob moves
12. Steps with a mind of their own
13. PUNCH-INS
14. Mixer and master
15. Effects
16. Saving and settings
17. Control it from another screen
18. Play it online
19. MIDI and USB audio
20. Troubleshooting
21. Parameters
22. Credits

---

## 1. Install

### Which FM-1 do you have?

There are two versions of the FM-1. The first has no logo under the screen, and that's the one we test ReBorn-1 on. The newer one has the M-VAVE logo printed under the screen. It has a different screen, and often a different memory chip.

> One tester has ReBorn-1 running on a newer FM-1. We haven't confirmed the sound, saving or updating there yet, and another person told us there was no sound after installing. We don't know why yet. If you install it on a newer one, please tell us how it goes.

If your screen looks wrong after installing, put M-VAVE's firmware back, as described [below](#go-back-to-m-vave-s-firmware). If the FM-1
won't start, see [Recovering an FM-1 that won't start](#recovering-an-fm-1-that-won-t-start). Either way, please tell us through
[the feedback page](https://reborn.greencross.art/feedback/).

### Install or update

You install ReBorn-1 from your web browser. Open your install link from [reborn.greencross.art](https://reborn.greencross.art/#beta)
in Chrome or Edge, on a computer. If you were given the testers' folder, open "Install ReBorn-1.html" in it instead.

1. Connect the FM-1 to your computer with a USB cable that carries data, and close other music software.
2. Press Install, and allow MIDI when the browser asks.
3. Leave the cable in until it says Done. The FM-1 then restarts into ReBorn-1.

The first time, this replaces M-VAVE's firmware and erases the patterns saved in it. To update ReBorn-1, do the same again.
Your patterns, sounds, song and settings stay as they are, but [back up your project](#backup) first: a beta can go wrong.

To go back to an earlier beta, install it the same way and restore a backup you made with it. Since BETA 17, the drums' ATTACK
turns the other way round, so a project saved with BETA 17 or later has that knob the wrong way round in BETA 16 and earlier.

If you install a different firmware, you lose your ReBorn-1 project, because the other firmware uses the same memory.

> This isn't M-VAVE's firmware, and you install it at your own risk. If your FM-1 ever won't start, see [Recovering an
> FM-1 that won't start](#recovering-an-fm-1-that-won-t-start).

### Go back to M-VAVE's firmware

1. Open [the install page](https://reborn.greencross.art/install/#stock), which works without a link for this, or the installer
   in the testers' folder. Go to the part about M-VAVE's firmware at the bottom.
2. Download the FM-1 file from the link there.
3. Choose the file and press the button. If the FM-1 doesn't take it, use the V15 file from the second link.

This erases your ReBorn-1 project. We haven't tried M-VAVE's own updater, M-UPGRADE, with ReBorn-1.

---

## 2. Find it fast

Look up what you want to do, or go straight to a chapter. "Hold HOME and press" means you keep HOME down while you press the next control.

| I want to | Do this |
|---|---|
| choose a part | Turn ALGORITHM. |
| make a groove without an FM-1 | Open [the online version](https://reborn.greencross.art/play/). See [Play it online](#s18). |
| control the FM-1 from a bigger screen | Open [the control page](https://reborn.greencross.art/control/). See [Control it from another screen](#s17). |
| write a beat | Choose the 909 or 808 and press SEQ. A black key chooses a drum, the white keys place it. |
| add an accent | On STEPS, tap the step's white key a second time. Its light goes from dim to full. |
| take a hit off | Tap its white key until the light is out: once more after the accent. |
| accent every drum on a step | On STEPS, hold ENV and press the step's white key. |
| make one step softer or louder | On STEPS, hold the step and turn KNOB 1 on a drum. On a 303, press SEL first. See [Velocity](#velocity). |
| play an arpeggio | Choose a 303, press ARP and hold a key. See [Arpeggios](#s7). |
| make my own scale | Choose a 303, press ARP twice and press keys. See [Make your own scale](#arp-own). |
| have a bass line written | Choose a 303, press ARP three times, then white key 1. |
| write a bass note by hand | Choose a 303 and press SEQ. Hold a step and turn KNOB 1. |
| play a bass line on the keys | Choose a 303, press SEQ, then REC, and play. To play without recording, see [free play](#free-play). |
| play in a beat | Choose a drum machine, press SEQ, hold REC and press PLAY, and play the black keys. [More](#record-live) |
| make a bass note longer | On STEPS, hold its step and press a later step. |
| make a part's pattern longer | Press EDIT and turn KNOB 1, up to 64 steps. On STEPS, OCT+ shows the next 16. |
| give one drum its own length | Press EDIT, press the drum's black key and turn KNOB 3. |
| start a second pattern | Press HOME, then white key 2. |
| copy a pattern | Hold SAVE and press the white key to copy to. |
| copy one part to another | Press EDIT and use COPY, then PASTE. See [Copy a part](#copy-part). |
| switch patterns from any screen | Hold HOME and press a white key. |
| switch one part's pattern | Hold HOME and the part's black key, black keys 1 to 4, and press a white key. |
| play patterns in a row | On LIVE, hold the first one's white key and press the last one's. |
| play patterns in my own order | Make a [song](#s10). |
| clear one part | Hold SAVE and press REC. |
| clear all four parts | Press GLO and choose CLEAR PATTERN. |
| undo, redo | Hold HOME and press REC, or PLAY to redo. |
| mute or solo a part | On LIVE, black keys 1 to 4 mute and black keys 6 to 9 solo. |
| mute or solo one drum | Press SEL for MUTES. A black key mutes its drum. Hold the key to solo it for as long. |
| end every solo | Hold SAVE and press SEL. |
| bring everything back at once | Hold HOME and press SEL. Effects, filter, mutes and solos all let go. See [Bring everything back](#all-back). |
| change the tempo | Hold HOME and turn SELECT, or tap SEQ in time. |
| add swing | Hold HOME and turn ALGORITHM. |
| open and close the 303s' filters | On LIVE, turn KNOB 1 for the 303A and KNOB 4 for the 303B. |
| sweep the filter | Turn SELECT, on any screen. See [The filter](#filter). |
| let go of every effect at once | On PUNCH-INS, press SEL. On any other screen, hold FX and press SEL. |
| set a part's volume | Press LFO. Each knob is one part's fader. |
| send a part to the reverb or the delay | Press FX until you see WIRES. KNOB 1 is the reverb and KNOB 2 the delay. |
| record a knob | Press REC and PLAY, and turn it. To clear it, hold SAVE and turn the knob. |
| give one step its own sound | On SOUND, hold the step and turn a knob. |
| make a step play now and then | Hold the step and turn SELECT. |
| put a knob back to its default | Hold SAVE and turn it. |
| repeat a beat live | Hold FX and press black key 1, on any screen. Let go of FX, and KNOB 1 sets the length for as long as you hold black key 1. |
| see the sound as a curve | On LIVE, press HOME again for SPECTRUM. |
| save | Press SAVE. |
| report a problem or send an idea | Open [the feedback page](https://reborn.greencross.art/feedback/). See [Send feedback](#s20). |

---

## 3. The FM-1 in front of you

You have one screen, eight knobs, fourteen buttons and 27 keys. This is what they do in ReBorn-1. The names printed on the FM-1 come from another firmware, so some don't match. The card for each button tells you what it does here: [hold it down](#help).

![The FM-1&#x27;s front, with what each control does. The table below says the same in words.](img/ww/draw-panel.svg "The FM-1&#x27;s front, with what each control does")

### The knobs and buttons {#controls}

Each button opens a screen as you press it. A tap stays there. Five of them have more screens: tap the button again for the next one.

| Button | Its screens |
|---|---|
| HOME | LIVE, the rack with all four parts. Again for SPECTRUM, and again for SONG. |
| SEQ | STEPS, the notes and hits of the chosen part. |
| ENV | SOUND, the chosen drum or 303. |
| EDIT | EDIT: length, speed, copy, clear, undo. |
| ARP | On a 303: ARP, its arpeggiator, then SCALE, then LINE, which writes bass lines. |
| LFO | MIXER, then the part's CHANNEL, then MASTER. |
| FX | PUNCH-INS, then WIRES, REVERB, DELAY, SLOT C and SLOT D. |
| SEL | MUTES, then SCENES. |
| GLO | SETUP. Hold it to choose the skin and its colour, or press another button with it for that button's card. |
| SAVE | Saves everything. Hold it and press a white key to copy the pattern there. |
| PLAY | Starts and stops. |
| REC | Turns recording on and off. Hold it for [how it records](#record-modes) and to erase. |
| OCT- OCT+ | The four knobs' next set. On STEPS, the previous or next 16 steps. On LIVE, patterns 1 to 16 or 17 to 32. When the keys play a 303, the octave. |

| Knob | What it does |
|---|---|
| MASTER | The volume. |
| KNOB 1 to 4 | The four knobs on the screen, in the same order. Turn slowly for one step at a time, or spin for big moves. Values in dB move by 0.1 dB on a slow turn. |
| ALGORITHM | The part, in the order of the rack: 303A, 303B, 808, 909. With HOME held, the swing. While you hold a step, it moves the step off the grid. |
| PRESETS | The pattern. On LIVE and SPECTRUM all four parts change, on a part's own screen only that part. The first click just says what the next one will do. With HOME held, all four change on the first click. On the other screens it does nothing, so a stray click can't take your pattern away. While you hold a step, it chooses a [condition](#cond). |
| SELECT | The [filter](#filter) over everything. With HOME held, the tempo. In SETUP, the line. While you hold a step, how often it plays. |

### More knobs than four {#banks}

![SOUND of the bass drum with its second set of knobs: the second red dot is lit](img/ww/banks.png)

Many screens have more than four settings. The red dots at the top show how many sets there are and which one you're on. OCT+ goes to the next four, OCT- back.

Each part remembers its own set.

### The black keys {#black}

On STEPS, SOUND, EDIT and MUTES the black keys choose or mute drums. On PUNCH-INS they are effects. Everywhere else, they do this:

![The black keys: 1 to 4 mute 303A, 303B, 808 and 909, 5 is FILL, 6 to 9 solo the same four, 10 taps the tempo, 11 is QUANTISE.](img/ww/keys-live.svg "The black keys")

| Key | What it does |
|---|---|
| Black keys 1 to 4 | Mute 303A, 303B, 808 and 909. A tap switches the mute. If you hold the key, it lasts until you let go. |
| Black key 5 | FILL. Plays the steps you marked FILL while you hold it. A tap gives you the next bar. A double tap leaves it on. |
| Black keys 6 to 9 | Solo 303A, 303B, 808 and 909. A tap switches the solo. If you hold the key, it lasts until you let go. |
| Black key 10 | Tap the tempo. |
| Black key 11 | QUANTISE. Mutes wait for the end of the bar, and so does HOME with SEL. |

To use them while you write drums, hold LFO. The screen then shows which keys are MUTE, FILL, SOLO and TAP. Let go and you're back at your steps. When the keys play a 303, LFO makes them slide instead.

![The mixer while LFO is held: MUTE, FILL, SOLO and TAP over the black keys they belong to](img/ww/lfo-keys.png)

### HOME as a shift key {#home-shift}

Hold HOME and:

- press a white key to switch patterns
- hold a black key, black keys 1 to 4, and press a white key to switch only that part
- press REC to undo, or PLAY to redo
- press SEL to [bring everything back](#all-back)
- turn SELECT to set the tempo
- turn ALGORITHM to set the swing
- tap SEQ in time to tap the tempo
- turn PRESETS for the next pattern
- turn KNOB 1 and KNOB 4 for the 303s' cutoffs, KNOB 2 for PUMP and KNOB 3 to fade between the scenes, as on LIVE

### Look without leaving {#peek}

Hold any screen's button, and you see that screen for as long as you hold it. Its keys and knobs work too. Let go and you're back where you were.

So you can hold SEL, mute a drum and let go, or hold FX and play an effect, without leaving the steps.

### What does this button do? {#help}

![The card of the SEL button: MUTES, with a picture of the black keys, the white keys, a knob and the button, each with a word or two](img/ww/help.png)

Hold a button for a moment and don't press anything else. A card shows where the button is and what its screen does with the black keys, the white keys and the knobs, and what a second press brings. Let go and nothing has happened.

You can also hold GLO and press the button. That's the way for FX, whose keys are for playing, and for PLAY, REC, OCT- and OCT+, which act as you press them.

### What the lights say {#lights}

A bright key is on, or chosen. A dim key is there for you to choose. On LIVE, the pattern that plays is bright, patterns with notes are dim and empty ones are dark. A pattern that is waiting for its turn blinks. On STEPS, a dim key is a step that plays and a bright one is accented. While a drum machine plays, its black keys on STEPS, SOUND and EDIT flash with the drums: see [The drums](#drum-keys). On PUNCH-INS, an effect you're holding is bright, and one you left on blinks. The button of the screen you're on is lit. FX blinks while an effect is left on or the filter is turned, and SEL while something is soloed.

---

## 4. The screen

The screen is a rack in a wooden case. Each part has its own front: the 303s are silver, the 808 is dark green and the 909 is cream.

### The rack {#rack}

![LIVE: the 303A, 303B, 808 and 909 stacked in a wooden rack, each with its steps, a green lamp and a level meter](img/ww/live.png)

- The tempo.
- Playing and recording.
- The sound, as a small spectrum.
- The pattern. A red light in its corner means something isn't saved yet.
- A part. The red edge marks the chosen one.
- Its lamp is green when you hear it and dark when it's muted. Beside it is its level.
- Its steps, with a light running along as it plays.

### Reading the other screens {#reading}

![STEPS of the bass drum: four knobs, the eleven drums as black keys, and sixteen step keys, four of them red](img/ww/steps.png)

The coloured band says where you are. The lamp in it blinks on the beat while ReBorn-1 plays. The pink number is the pattern, and it blinks when another one waits.

Below are the four knobs, drawn the way they stand. Then comes a picture of what they do, or the keys you can press. Drawings of white and black keys sit in the same order as the real ones.

Big buttons along the bottom, such as UNDO, belong to the white keys under them: the first four keys are the first button, the next four the second, and so on.

### Turning a knob {#readout}

![The TUNE knob fills the top of the screen, with 73 in large red digits](img/ww/readout.png)

While you turn a knob, it fills the top of the screen with its value in large digits. The rest of the screen stays.

### Questions {#questions}

![A question on the display: CLEAR 909 IN THIS PATTERN? and two big buttons, NO and YES](img/ww/ask.png)

ReBorn-1 asks before it does anything that loses notes. The right half of the white keys, white keys 9 to 16, is yes, and so is SEL. The left half and every other button is no.

### Undo {#undo}

Hold HOME and press REC to undo your last change. The screen says what it undid, for example UNDO 909 P1. Hold HOME and press PLAY to redo it. EDIT and LINE have an UNDO button too.

You can go back up to 32 changes, or fewer if some were very big. Things you do quickly one after another count as one: a few steps in a row, one turn of a knob, or a whole recording.

Undo covers the sounds, the patterns, the song and recorded knobs, even after CLEAR PATTERN or FACTORY RESET. It doesn't cover the tempo or the settings. The history is gone when you switch off.

### SPECTRUM {#spectrum}

![SPECTRUM: the main output as a red curve with a yellow line above it, from 100 to 10K](img/ww/spectrum.png)

On LIVE, press HOME again. The main output shows as a curve. Low sounds are on the left, high sounds on the right, and louder is higher. The keys and knobs work as on LIVE.

The yellow line is the highest each frequency has been. Press PLAY to clear it. When FILTER is on, a pale line shows what it lets through.

---

## 5. 909 and 808

Two drum machines with eleven drums each. They play side by side, each with its own pattern and its own length.

### The drums {#drum-keys}

Each black key is one drum. The white keys are the steps.

![The keys on the 909: black keys are bass drum, snare, low, mid and high tom, rim shot, clap, closed hat, open hat, crash and ride. White keys are the 16 steps.](img/ww/keys-909.svg "The keys on the 909")

![The keys on the 808: black keys are bass drum, snare, low, mid and high tom, rim shot, clap, cowbell, cymbal, open hat and closed hat. White keys are the 16 steps.](img/ww/keys-808.svg "The keys on the 808")

On the 808, five keys have a second drum: congas for the three toms, claves for the rim shot and maracas for the clap. Set the drum's SOUND to switch. On both machines, the closed hat cuts off the open hat.

While ReBorn-1 plays, each black key lights up at every hit of its drum that you hear. This works on STEPS, SOUND and EDIT, for the machine on the screen. Between hits, the drum you're editing stays dim and the others are dark. A muted drum doesn't light up. If it's the one you're editing, its key blinks. When ReBorn-1 is stopped, the drum you're editing is bright and the others with hits in the pattern are dim. On LIVE the black keys are mutes and solos, and they don't flash.

### Write a beat {#beat}

![STEPS of the 808's snare while it plays](img/ww/808.png)

Press SEQ. Press a black key to choose a drum, then white keys to place it. The four knobs are the drum's most useful ones.

Each white key goes round three states, as on the classic drum machines:

| Tap | The step | Its light |
|---|---|---|
| once | plays | dim |
| again | plays with an accent, louder | full |
| a third time | is off | out |

The accent belongs to the drum you chose. The other drums on that step stay as they are. While ReBorn-1 plays, a full light runs along the keys, and an accented step goes dark as it passes.

To accent every drum on a step at once, hold ENV and press the step. While you hold ENV, the lights show those accents. They add to the drums' own and don't show in the lights of a single drum, but the screen shows both. To set how hard one drum hits on one step, see [Velocity](#velocity).

While ReBorn-1 is stopped, you hear a drum as you choose it. While it plays you don't, so you can't add a stray hit by accident. To hear it every time, set KEY SOUND to ALWAYS in SETUP.

OCT+ and OCT- move the white keys through a long pattern, 16 steps at a time.

### Shape a drum {#drum-sound}

![SOUND of the snare: four knobs, and the shape of its sound drawn below](img/ww/sound-drum.png)

Press ENV. The picture is the sound itself, and it changes as you turn. The white keys still write steps, and the black keys choose the drum.

OCT+ goes on to the rest: whatever else the drum has, then DRIVE and DIST, then LEVEL, PAN, REVERB and DELAY. The last set, ALL ACCENTS, is for the whole machine: how much louder accents are, and on the 909 also how much softer soft steps are.

DECAY sets how long the drum rings. It doesn't make the hit itself quieter. All the way down, a hat is a tick of 1 to 3 ms, a snare, a clap or a cymbal is under 10 ms, and a kick or a tom is about 20 ms.

ATTACK shapes how the hit starts, on the kicks, the 909's toms and the 808's clap. The middle is the drum as recorded. Turned down, the drum starts at once with a harder hit that stands out from the rest of the sound. Turned up, the start gets slower and softer until the drum swells in.

[Every setting of every drum](#909-and-808-settings) is in the tables at the end.

### Mute or solo one drum {#drum-mute}

![MUTES: eleven drums as pads with green lamps, one dark, and below them M and S buttons for the four parts](img/ww/mutes.png)

Press SEL for MUTES, with the 909 or the 808 chosen. A black key mutes its drum. Press it again to bring it back.

Hold the black key to hear that drum alone for as long as you hold it. For solos that stay, press OCT+ so SOLO is lit, and tap the black keys. OCT- goes back to muting. [More about solo](#solo).

---

## 6. 303A and 303B

Two bass lines. The two are the same machine, but each has its own sound and its own notes.

### Write a line step by step {#bass-steps}

![STEPS of the 303A: a roll with the notes as bars, high notes higher, over a piano keyboard](img/ww/303-steps.png)

Press SEQ with a 303 chosen. The roll shows the notes, from low to high. Press a white key to turn a step on. Tap it again to accent the note, and once more to turn it off. The light is dim for a note and full for an accented one. A step that a [long note](#bass-long) holds is dim too, and one tap turns it off.

![A step of the 303A held: the knobs are NOTE, LENGTH, SLIDE and ACCENT](img/ww/303-held.png)

Hold a step and turn the knobs:

- KNOB 1 sets the note. OCT- and OCT+ move it an octave.
- KNOB 2 sets how long it plays: REST, a number of steps, or TIE.
- KNOB 3 is the slide. It glides from this note into the next.
- KNOB 4 is the accent. A second tap on the step, or ENV held and the step, does the same.

Press SEL while you hold the step for the next four knobs: [velocity](#velocity), [conditions](#cond), [ratchets](#ratchets), [timing](#micro) and then the [p-locks](#p-locks).

An empty step turns on as soon as you press it, so you can hold it and set its note right away.

### Longer notes {#bass-long}

On STEPS, hold the note's step and press a later one. The note now lasts through that step. To make it one step long again, hold its step and press its last step.

![A 303 line on 16 steps: a one-step note on step 1, a note three steps long on step 4, a note on step 9 that slides into step 11, and a one-step note on step 15.](img/ww/draw-notes.svg "A 303 line on 16 steps")

The steps a long note covers are **ties**. A tie carries on the note before it and doesn't play it again. To turn a tie into a note of its own, hold it and turn KNOB 1.

You can also hold the step and turn KNOB 2. The length goes up to the next note, and then to SLIDE, which holds the note until the next one and glides into it. A note can't go past the end of the pattern.

### Play it on the keys {#bass-keys}

![The 303A while recording: the keyboard is lit](img/ww/303-rec.png)

On STEPS or SOUND, press REC, and all 27 keys play the 303 like a keyboard. OCT- and OCT+ change the octave.

- While the pattern plays, each note goes to the nearest step and lasts as long as you hold the key. See [live recording](#record-live).
- While it's stopped, each key fills the next step, starting from step 1. See [step recording](#record-step).

To slide between two notes, press the second key while you still hold the first. Hold ENV with a key for an accent.

Press REC again when you're done.

### Play without recording {#free-play}

![EDIT of the 303A, its second set of knobs, with FREE PLAY on](img/ww/303-free.png)

Press EDIT, then OCT+, and set FREE PLAY to ON. The keys now play the 303 on STEPS and SOUND, so you can shape the sound as you play.

To use the white keys as steps again, set it to OFF. Each 303 has its own FREE PLAY, and both are off when you switch on.

### Shape the sound {#bass-sound}

![SOUND of the 303A: CUTOFF, RESO, ENV and DECAY over a drawing of its filter](img/ww/303a.png)

Press ENV. The picture is the filter: where it sits, how sharp it is, and how far each note opens it. The faint curve is where a plain note takes it, and an accent can take it further. Turning ENV up raises that top and lowers where the filter rests, as on a real 303. OCT+ goes on:

- CUTOFF, RESO, ENV (how much each note opens the filter) and DECAY.
- ACCENT, WAVE (saw or square), DRIVE and the drive's type (OFF, SOFT or RAT).
- SLIDE (how long a slide takes), TUNE, VOLUME and the accent's decay.
- MODEL, which switches between two versions of the 303, RB-1 and RB-2.
- LEVEL, PAN, REVERB and DELAY: how loud this 303 is, and how much of it goes to the reverb and the delay. For no delay at all, turn KNOB 4 all the way down.

DRIVE adds distortion more than volume. RAT starts mild and gets steadily dirtier. VOLUME comes after the drive, so you can change the level and keep the same distortion.

### Length, speed and key {#bass-seq}

![EDIT of the 303A with a length of 12: the lamps after step 12 are out](img/ww/lengths.png)

Press EDIT. LENGTH is 1 to 64 steps. RATE is 1/16, 1/16T, 1/32 or 1/8T. PLAYS is forward, reverse, ping-pong or random. KEY moves the whole line up or down.

---

## 7. Arpeggios

An arpeggio plays a chord one note at a time. Each 303 has its own arpeggiator, with 22 orders to play in, 47 scales, and room for 8 scales of your own.

### Play one {#arp-play}

![ARP of the 303A: STYLE, RATE and OCTS, the arpeggio drawn as notes, and the keys with the scale's notes marked](img/ww/arp.png)

Choose a 303 and press ARP. Now hold a key. ReBorn-1 builds a chord on it and plays its notes one after another, stopped or while the pattern plays. Its notes always fall on the beat of the pattern, swing included.

- Hold several keys, and it plays those notes instead of building a chord.
- Press SEL for HOLD. The arpeggio goes on when you let go, and the next key you press takes its place. Press SEL again, or stop the pattern, to end it.
- Hold ENV while you press a key and its notes are accented.
- OCT- and OCT+ move the arpeggio an octave while you hold a key. With no key down, they bring the other knobs.

### Where its notes come from {#arp-modes}

KNOB 1, ARP, decides what the arpeggiator does when you leave this screen:

- OFF: only the keys on this screen play arpeggios.
- KEYS: every key you play on this 303 becomes an arpeggio, on the other screens and over MIDI too. While you hold keys, the pattern's own line waits.
- STEPS: the line plays the arpeggios by itself. Each note of the pattern is a chord, and it lasts until the next note or the next rest. An accented step gives accented notes.

The settings belong to the pattern, so each pattern can have its own. They are saved, copied, cleared and undone with it.

### Order, speed and rhythm {#arp-knobs}

OCT+ brings the next four knobs.

| Knob | What it does |
|---|---|
| STYLE | The order of the notes. See the list below. |
| RATE | How fast: 1/1 to 1/32, with triplets (T) and dotted notes. |
| OCTS | How many octaves it covers, 1 to 4. |
| GATE | How long each note is. At 100 % the notes touch. |
| ACCENT | Which notes are accented: none, the first of each round, every second to every eighth, a random 25, 50 or 75 %, or all. |
| SLIDE | Which notes glide into the next one, with the same choices. |
| CHANCE | How likely each note is to play. |
| HITS, OF, SHIFT | A rhythm. 5 HITS OF 8 spreads five notes as evenly as they go over eight. SHIFT starts it later. HITS at ALL plays every note. |
| RESTART | When the order starts again: with each new CHORD, at each BAR, or NEVER. |

The styles:

| Style | The order |
|---|---|
| UP, DOWN | Low to high, or high to low. |
| UP DOWN, DOWN UP | There and back. With 2 after the name, the notes at the ends play twice. |
| INWARD, OUTWARD, IN OUT | From the outer notes to the middle, from the middle out, or both. |
| THUMB, PINKY | The lowest note between all the others, or the highest. With 2, there and back. |
| THREES, SKIPS | Up in groups of three, or up in jumps. |
| TWICE, THRICE | Each note two or three times. |
| AS PLAYED | In the order you pressed the keys. |
| RANDOM, SHUFFLE, WALK | Any note, each note once a round in a new order, or a step up or down at a time. |
| ACID | The lowest note again and again, in any octave, with the others in between. |

### Scales and chords {#arp-scale}

![SCALE of the 303A: SCALE, ROOT, CHORD and TURN over the keys, the scale's notes marked](img/ww/scale.png)

Press ARP again for SCALE.

- SCALE has 47 scales, from minor, Dorian and Phrygian to blues, whole tone, Hirajoshi and Pelog, and then your own 8.
- ROOT is the note the scale starts on.
- CHORD is what one key becomes: ONE NOTE, FIFTH, TRIAD, SUS 2, SUS 4, SIXTH, SEVENTH, ADD 9, NINTH, ELEVENTH, FOURTHS, CLUSTER or the whole SCALE. Its notes are always taken from the scale.
- TURN puts the chord's lowest note on top, up to six times.

The keys show the scale: every marked key is in it. A key that isn't plays the next scale note below it.

### Make your own scale {#arp-own}

On SCALE, press a key. Its note goes into the scale, or comes out if it was in. The root always stays.

If you start from one of the 47 scales, ReBorn-1 leaves it as it is and copies it to the first free one of USER 1 to USER 8. Your scales are saved with your project. Every pattern and both 303s can use them, and so can [LINE](#s8).

A change to one of your scales is heard in every pattern that uses it.

> When all 8 are in use, choose one of them with KNOB 1 and change that one.

### Record it {#arp-record}

Set ARP to KEYS, press REC and PLAY, and hold your keys. The notes of the arpeggio are written into the pattern as steps, so you can edit them on STEPS. Set ARP to OFF afterwards, or the keys go on playing arpeggios.

While the pattern is stopped, REC writes the keys you press, one step at a time, without the arpeggio.

---

## 8. LINE writes the bass

LINE makes up bass lines for either 303. Keep pressing until you like one.

### Get a new line {#line-new}

![LINE of the 303A: four knobs, the line as notes, and the buttons NEW LINE, BEND IT, UNDO and GO TO B](img/ww/line.png)

Press ARP three times: the first is [the arpeggiator](#s7), the second its scale, the third LINE. The white keys are the four buttons:

- White keys 1 to 4, NEW LINE, write a new line.
- White keys 5 to 8, BEND IT, change about a quarter of the steps in the line you have.
- White keys 9 to 12 undo.
- White keys 13 to 16 go to the other 303.

The knobs set what the next line will be like. They don't touch the line you hear, so your own edits are safe until you press a button. If you've turned a knob since the last line, NEW LINE is lit.

### Steer it {#line-knobs}

![LINE's second set of knobs: ROOT, SCALE, OCTAVE and MUTATE](img/ww/line-scale.png)

- DENS is how many steps play, ACCENT how many are accented, SLIDE how many slide, and OCTS how many octaves the line covers.
- After OCT+, ROOT and SCALE set the key. SCALE has the same 47 scales as the arpeggiator, and [your own](#arp-own). OCTAVE moves the line. MUTATE changes the line by itself every 1 to 16 bars, or never.

The same number and settings always give the same line. The screen says the number when it writes one.

To edit the line by hand, press SEQ. To change its sound, press ENV.

---

## 9. Patterns

A pattern holds the steps of all four parts, and repeats until you choose another. There are 32.

### LIVE {#home}

![LIVE while pattern 1 plays and pattern 2 waits](img/ww/live-many.png)

Press HOME. The whole rack is in front of you, and the white keys are the patterns.

![The keys on LIVE: white keys are patterns 1 to 16, or 17 to 32.](img/ww/keys-home.svg "The keys on LIVE")

You have patterns 1 to 16 first. OCT+ is 17 to 32, and OCT- goes back.

The knobs here are for playing: KNOB 1 is the 303A's CUTOFF and KNOB 4 the 303B's, so you can open and close both bass lines from here. KNOB 2 is PUMP, and KNOB 3 fades from scene A to [scene B](#scenes). SELECT is the [filter](#filter) over everything. For the tempo, hold HOME and turn SELECT.

![The pattern card with HOME held: a large 3, the pattern of each part, and which patterns have notes](img/ww/patterns.png)

Hold HOME to see which patterns have notes, and which one each part plays.

### Make a second pattern {#second-pattern}

The quickest way is to copy the first one and change it.

1. Hold SAVE and press white key 2. Pattern 1 is now in pattern 2 as well.
2. Press HOME, then white key 2. You're on pattern 2.
3. Choose a part with ALGORITHM, press SEQ and change its steps.

To start from nothing, skip the copy and press the white key of an empty pattern on LIVE.

A copy takes all four parts, each from the pattern it's playing, with their recorded knobs. If the other pattern already has notes, ReBorn-1 asks first. An empty pattern can't be copied over one with notes. To copy to patterns 17 to 32, press OCT+ while you hold SAVE.

### Switch patterns {#switch}

On LIVE, press a white key, or turn PRESETS: the first click only says which pattern comes next, and the second goes there. On any other screen, hold HOME and press a white key.

While ReBorn-1 plays, the new pattern starts at the end of the bar, so you can press the key early. While it's stopped, it changes right away.

### Give one part its own pattern {#part-pattern}

The drums can play pattern 7 while the basses play pattern 3. Hold HOME and the part's black key, black keys 1 to 4 for 303A, 303B, 808 and 909, and press a white key. Only that part changes.

On STEPS, SOUND, EDIT or LINE you can also turn PRESETS. The first click only says which pattern the part would go to, and the next one goes there.

To bring all four back together, press a white key on LIVE.

### Play several in a row {#chain}

![The pattern card with patterns 1 to 4 lit as a chain](img/ww/chain.png)

On LIVE, hold the white key of the first pattern and press the key of the last one. Hold white key 1 and press white key 4, and patterns 1, 2, 3 and 4 play a bar each, then start again. That's a chain. To end it, press a single white key.

A chain always goes from the lower number to the higher. For your own order, make a [song](#s10).

### Copy a part {#copy-part}

![EDIT of the 909: LENGTH, RATE, DRUM LEN and SWING, the steps as lamps, and the buttons UNDO, REDO, COPY and CLEAR](img/ww/edit.png)

Press EDIT. The white keys are four buttons: UNDO, REDO, COPY and CLEAR.

To copy one part, choose it and press COPY. Then choose where it goes: another pattern, or the other machine of the same kind. The button now says PASTE. A 303's line goes to either 303, and a drum machine's beat to either drum machine.

### Parts of different lengths {#lengths}

Every drum machine and every 303 has its own LENGTH, from 1 to 64 steps, on EDIT. When lengths differ, the parts drift against each other and the music takes longer to repeat.

![A 909 pattern of 16 steps over a 303 line of 12 steps. The two start together, drift apart and meet again after 48 steps.](img/ww/draw-lengths.svg "A 909 pattern of 16 steps over a 303 line of 12 steps")

The 909's length sets how long a bar is.

### Drums of different lengths {#drum-lengths}

A single drum can have its own length too, such as a closed hat of 15 steps over a kick of 16. On EDIT, press the drum's black key and turn KNOB 3, from 1 to 64 steps. The other drums keep theirs.

SAME means the drum is as long as its machine and follows its LENGTH. To go back to that, turn KNOB 3 to the machine's length.

The drum starts again on step 1 when you press PLAY or when its pattern changes, not at each bar. Its conditions count its own passes. Accents keep the machine's length, and each pattern has its own drum lengths.

### Tempo and swing {#tempo}

For the swing, hold HOME and turn ALGORITHM. It's also on EDIT: KNOB 4 on a drum machine, and on a 303 press OCT+ and turn KNOB 2. It delays every second 16th note in all the parts. 50% is straight and 75% is the most. Each pattern has its own swing.

For the tempo, hold HOME and turn SELECT, on any screen. To tap it, press black key 10 on LIVE in time, or hold HOME and tap SEQ. The third tap sets it, and after that it follows your last five taps. While ReBorn-1 plays, the beat also moves onto your tap. One or two stray taps change nothing. Tapping does nothing while the FM-1 follows a MIDI clock.

### Mute {#mute}

![LIVE with the 808 muted: its lamp is out and its steps are dark](img/ww/mute.png)

On LIVE, press black keys 1 to 4 to mute 303A, 303B, 808 or 909, and again to bring it back. The key acts as you press it, and what is sounding stops at once. Hold the key to mute only for as long as you hold it. The same keys work on SPECTRUM, SONG, MIXER, the effects and every other screen where the black keys have nothing else to do. From a drum machine's STEPS, hold LFO and press them.

MUTES has the drums and the parts side by side. Press SEL, or hold it to look in and let go. It always opens in MUTE.

To bring back every mute at once, hold HOME and press SEL. That ends the effects, the filter and the solos too. See [Bring everything back](#all-back).

A part you mute by hand stays silent until you bring it back, also while a song plays. Bring it back, and from the next bar the song decides again whether it plays.

Mutes aren't saved with the project, but you can write them into a [song](#s10).

### Solo {#solo}

![LIVE with the 303A soloed and the other parts dark](img/ww/solo.png)

On LIVE, press black keys 6 to 9 to hear only the 303A, 303B, 808 or 909. For a single drum, use [MUTES](#drum-mute).

Do it again to end that solo. Hold the key to solo only for as long as you hold it. To end them all, hold SAVE and press SEL.

- Solos add up, so you can listen to the kick and the 303A together.
- A muted part or drum plays while it's soloed, and is muted again afterwards.
- If you solo a whole drum machine and also some of its drums, you hear only those drums.

While any solo is on, the light of SEL blinks. Solos aren't saved. If you record a song while a solo is on, the bars are written the way you hear them.

### Clear a pattern {#clear}

To clear one part, choose it, hold SAVE and press REC, or press CLEAR on EDIT. This clears only the pattern that part is playing. To clear all four, press GLO and choose CLEAR PATTERN.

### What a pattern keeps {#pattern-holds}

A pattern keeps each part's steps, length and rate, the swing, and everything you do to single steps: recorded knobs, p-locks, velocities, conditions, ratchets and timing.

It doesn't keep the sounds, the effects or the mix. If you turn the 303's CUTOFF, it changes in every pattern. To have a sound change with the pattern, [record the knob](#motion) or use a [p-lock](#p-locks).

---

## 10. Song

A song is a list of up to 192 bars. For each bar you choose what every part plays, and which parts are silent.

### Write a song {#song-write}

![SONG: bars side by side, each with the four parts on top of each other, and the buttons ADD BAR, CUT BAR, MUTE and PLAY SONG](img/ww/song-play.png)

Press HOME until you see SONG. Each column is a bar. The four rows are the parts, and the numbers are their patterns.

Turn KNOB 1 to a bar. Hold HOME and press a white key to give it a pattern. Then press white key 1, ADD BAR, for the next one, and choose its pattern the same way.

### Play it {#song-play}

On SONG, press PLAY or PLAY SONG, white keys 13 to 16. The song starts at the bar you chose, and goes back to the start when it ends. You can visit other screens while it plays.

If you press PLAY on any other screen, you hear the pattern, not the song. While ReBorn-1 plays, PLAY SONG changes between the two.

### Change a bar {#song-edit}

Turn KNOB 1 to the bar. Then:

- Turn KNOB 2 to choose a part, and KNOB 3 to change that part's pattern in this bar.
- Turn KNOB 4 to play the bar up to 8 times.
- Press white keys 9 to 12, MUTE, to silence the chosen part in this bar.
- Press white keys 1 to 4, ADD BAR, to put in another bar, or white keys 5 to 8, CUT BAR, to take this one out.
- Hold HOME and a part's black key, and press a white key, to give only that part a pattern.

After OCT+, KNOB 1 is the length of the whole song. To start over, press GLO and choose CLEAR SONG.

### Record a song as you play {#song-record}

1. On SONG, turn KNOB 1 to the bar you want to start from.
2. Press REC, then PLAY.
3. Switch patterns and mute parts as you like. Each bar is written as it goes by.

If you play past the end, the song gets longer. Recording replaces what was in those bars. You can also start from [SCENES](#scenes): REC MOVES does the same while you play the effects and mutes.

---

## 11. Recording and knob moves

Press REC to turn recording on, and again to turn it off. What it records depends on where you are.

### What you can record {#record-what}

| To record | Do this |
|---|---|
| Drums, live | On STEPS or SOUND, press REC and PLAY, and play the black keys. Hold ENV for accents. [More](#record-live) |
| Drums, step by step | Stop, press REC, and press the black keys. Drums you press together share a step. [More](#record-step) |
| A 303, live | On STEPS or SOUND, press REC and PLAY, and play the keys. [More](#record-live) |
| A 303, step by step | Stop, press REC, and play. Each key fills the next step. [More](#record-step) |
| Notes over MIDI | Press REC and PLAY, and [play from your controller](#record-midi-notes). |
| A knob | Press REC and PLAY, and turn it. |
| A song | On SONG, press REC and PLAY. |

### Step recording: one step at a time {#record-step}

Stop, press SEQ for STEPS, and press REC. The screen says STEP RECORD and marks the step you're on. Each note you play goes there, and the mark moves to the next step. Press PLAY to hear it.

| To | Do this |
|---|---|
| play a note | Press a key. On a 303 all 27 keys are a piano, and OCT- and OCT+ change the octave. On a drum machine the black keys are the drums. |
| put several drums on one step | Press them together. The mark moves on when you let go of the last one. |
| leave a rest | Press SEL. It also takes away what was on that step: the note, or the hit of the chosen drum. |
| go to another step | Turn KNOB 1, STEP. On a drum machine you can also press the step's white key. |
| write longer notes | Turn KNOB 2, LENGTH. Each note takes that many steps, and the mark moves on by as many. |
| set a note's length by ear | On a 303, hold SAVE and hold the key for as long as the note should last. |
| accent | Hold ENV with the key. On a drum machine this accents every drum on the step. |
| slide | Press the next key before you let go of the last one, or hold LFO with a key. |
| hold the last note one step longer | On a 303, hold LFO and press OCT+. |

On a drum machine LENGTH only sets how far the mark moves on: at 4, each kick lands on a beat.

At the end of the pattern the mark goes back to step 1. A new note replaces the old one. Press REC again to finish, and the white keys are steps again.

### Live recording: play along {#record-live}

On STEPS or SOUND, press REC and PLAY, or hold REC and press PLAY. Play the black keys on the 909 or the 808, or all the keys on a 303. You can change to another part while it plays and record that one too.

What you play goes to the nearest step, so a hit that comes a little early or late still lands on the beat. That's QUANTIZE. Turn it off and each hit and note stays exactly where you played it, as the step's own [timing](#micro).

### How it records: hold REC {#record-modes}

Hold REC for a moment and the screen shows the modes. Press a white key, or turn a knob. Let go of REC and you're back, with recording on or off as it was.

| White keys | Mode | What it does |
|---|---|---|
| White keys 1 to 4 | NORMAL | A new take. From your first hit or note on, what that drum or 303 had goes as the pattern comes round, once. Other drums stay. |
| White keys 5 to 8 | OVERDUB | What was there stays, and you add to it. If you play on a step that has something, the new one replaces it. ReBorn-1 starts with this one. |
| White keys 9 to 12 | ADD | Nothing is ever replaced. You only fill empty steps. |
| White keys 13 to 16 | QUANTIZE | On or off. |

The knobs have the rest, and OCT+ shows the last one:

| Knob | What it does |
|---|---|
| MODE, QUANTIZE | The same as the white keys. |
| KEYS | What the white keys do on a drum machine while you record live. STEPS: they're the steps, as always. VELOCITY: they play the chosen drum, from soft at white key 1 to loud at white key 16. ROLLS: hold one and the drum repeats, 1, 2, 3, 4, 6 or 8 hits a step on white keys 1 to 6. White keys 9 to 14 do the same, getting louder within each step. |
| COUNT IN | ON: four clicks before it starts. The click is only on the main mix. To call it off, press PLAY again or send a stop from your computer. There is no count-in for a song, or while the FM-1 follows a MIDI clock. |
| KNOBS | ALL STEPS: a [knob's moves](#motion) are written on every step. NOTES ONLY: only on steps that have a note. |

These settings are saved with your project.

### Erase while it plays {#record-erase}

Hold REC, wait for the modes to show, and hold a drum's black key. Its hits go as the pattern passes over them, for as long as you hold the key. Hold REC and SEL to erase the whole part, or a 303's notes. The pattern has to be playing.

Undo works after every take and every erase: hold HOME and press REC.

### Knob motion {#motion}

![The 303A playing back a recorded CUTOFF sweep](img/ww/sweep.png)

Press REC, press PLAY, and turn any sound knob. Press REC again when you're done. The movement plays back every time the pattern repeats, gliding from step to step.

To clear a knob's motion, hold SAVE and turn the knob.

- Where you didn't move the knob, it plays at its own setting.
- Turn the knob while REC is off, and you take over until the pattern has gone around once.
- When you stop, every knob goes back to its own setting.
- A 303's knobs are kept in that 303's pattern. The effects and the master are kept in the 909's.

### P-locks: one step, its own sound {#p-locks}

![SOUND of the 909's bass drum with step 5 held and its TUNE turned up](img/ww/plock.png)

![The 303A after a knob was turned on an empty step: a lock without a note](img/ww/trigless.png)

Press ENV for SOUND. Hold a step and turn a knob. Only that step plays the new value. Tune one kick higher, or open the filter on a single note.

If the step was empty, it stays empty when you let go. The knob still changes there, but nothing plays. Tap the step to make it play as well.

To clear a lock, hold the step, hold SAVE and turn the knob. You can also lock from STEPS: hold the step and press SEL until the sound knobs show.

If you lock the same knob on two steps next to each other, it glides from one value to the other.

A step can have p-locks and a [condition](#cond) at the same time. The locks then only happen on the passes where the step plays.

### When it says MOTION FULL {#motion-full}

All your patterns together have room for 160 recorded or locked knobs. Each knob counts once per pattern, however many steps use it, and so do each drum's or bass line's velocities, and its set of conditions, ratchets and timing. All the accents of a drum machine count as one or two. When there's no more room, clear some you don't need. Until then, a second tap on a drum's step turns it off, without the accent.

---

## 12. Steps with a mind of their own

A step doesn't have to play every time, or once, or on the grid. Hold it, and turn.

![A held step of the 909: VELOCITY, CHANCE, RATCHET and TIMING, and a picture of the step](img/ww/held.png)

| While you hold a step on STEPS | It sets |
|---|---|
| KNOB 1 | how hard it plays, its velocity |
| KNOB 2 or SELECT | how often it plays |
| KNOB 3 | how many hits, its ratchet |
| KNOB 4 or ALGORITHM | how early or late it plays |
| PRESETS | the kind of condition |

Press SEL while you hold the step for four more, and again for the next. On a drum you can press OCT+ too. On a 303, the knobs start with the note, so press SEL once to get to these.

### Conditions {#cond}

![A held step that plays on the first of every three passes](img/ww/cond.png)

Hold a step and turn SELECT for a chance, from 100% down to 1%. For the other conditions, turn PRESETS to choose the kind, then SELECT for its value. KNOB 2 goes through all of them in one long turn.

A:B counts the passes of the pattern. At 1:4, the step plays on the first of every four.

![When a step plays over four passes of its pattern. 100%: every pass. 1:2: passes 1 and 3. 3:4: pass 3. NOT 1:4: passes 2, 3 and 4. 1ST: only the first.](img/ww/draw-cond.svg "When a step plays over four passes of its pattern")

| Condition | The step plays |
|---|---|
| 100% | every time |
| 99% to 1% | that often, by chance |
| 1:2 to 8:8 | on that pass of every so many |
| NOT 1:2 to NOT 8:8 | on every pass except that one |
| FILL, NOT FILL | only while [FILL](#black) is on, or only while it's off |
| PRE, NOT PRE | if the last condition on this drum or line came true, or if it didn't |
| NEI, NOT NEI | if the last condition on the track before this one came true, or if it didn't |
| 1ST, NOT 1ST | only the first time after you press PLAY, or every time but the first |
| LAST, NOT LAST | only on the pass before the part changes pattern, or on all the others |
| IF ... MUTED, IF ... PLAYS | while another part is muted, or playing. SELECT chooses the part |
| SCENE A, SCENE B | while the [scenes](#scenes) fader is on that side |
| ONE-SHOT | once, and not again until RELOAD on [SCENES](#scenes) |

Each part counts its own passes. It starts again from 1 when you press PLAY or when the part changes pattern. For NEI, the tracks run in this order: the 909's drums, the 808's drums, 303A, 303B.

A step that doesn't play sends no MIDI note, and its p-locks don't happen either.

### Velocity {#velocity}

![A held step of the closed hat, with its velocity turned down](img/ww/velocity.png)

Every step has its own velocity, on the 909, the 808 and both 303s. On STEPS, hold a step and turn KNOB 1. On a 303, press SEL first. It goes from 1 to 127, and a step you haven't changed is 88.

- On a drum machine, each drum on a step has its own velocity. An accent still makes it louder on top.
- On a 303, velocity changes the level only. The accent does what it always did to the filter.
- To put a step back to 88, hold it, hold SAVE and turn the knob.

Velocity is saved with the pattern, and copy and undo take it along. A step you play in from the keys or over MIDI starts at 88, because how hard you played isn't recorded. To play drums in at different velocities, set [KEYS to VELOCITY](#record-modes).

### Ratchets and flams {#ratchets}

![A held step with three hits in it](img/ww/ratchet.png)

Hold a step and turn RATCHET, KNOB 3. On a 303, press SEL first.

- RATCHET is how many hits: 1, then 2, 3, 4, 6 or 8 HITS, or FLAM, which adds a soft hit just before. Turn it further to spread the hits over two steps: 2 IN 2 to 8 IN 2.
- RAMP makes them get louder or softer. It's in the next set of knobs: press SEL. On a drum, its ACCENT is there too.
- RAT PITCH, beside it, makes them rise or fall.

![Five versions of one step: one hit; three hits in the step; four hits getting louder; a flam, with a soft hit just before; and one hit 6/48 of a step early.](img/ww/draw-ratchet.svg "Five versions of one step")

### Early and late {#micro}

![A held step that plays a little early](img/ww/micro.png)

Hold a step and turn ALGORITHM. It moves up to half a step early or late, in 48ths of a step.

---

## 13. PUNCH-INS

Effects to play live. Press FX, or hold it on any other screen and use the keys without leaving.

### Every key is an effect {#punch-keys}

![PUNCH-INS while a beat repeats: a picture on every black and white key, in coloured groups](img/ww/punch.png)

Hold a key and the effect plays until you let go. The screen shows the keys as they lie under your fingers.

To leave an effect on, tap its key twice quickly. You can leave as many on as you like. Their keys blink.

Some effects can't play together, and the one you pressed last wins. When you let it go, the one before comes back. These are the groups: REPEAT, PAGE LOOP and JUMP BACK. SEQ REVERSE, HALF-TIME and DOUBLE-TIME. TAPE STOP, REVERSE, FREEZE and SCRATCH. SHUFFLE and SWING KILL.

From another screen, hold FX and press the effect. You can then let go of FX: PUNCH-INS and its knobs stay until you lift your finger from the effect, so your other hand is free to turn them. Hold HOME or ENV if you need that screen's knobs meanwhile.

### Let go of everything {#let-go}

Press SEL once, and every effect you left on stops at the same moment. The filter opens too. So you can pile up effects, and bring the whole beat back on the one.

It works from any screen: hold FX and press SEL. The light of FX blinks for as long as an effect is left on or the filter is turned. The mutes and solos stay. To end those too, see [Bring everything back](#all-back).

DROP and BUILD normally come back at the next bar. SEL brings them back at once. An effect you're still holding goes on until you lift your finger.

When nothing is left on, SEL is LATCH: now a tap turns an effect on and another tap turns it off. The button on the screen always says which of the two it is, LET GO or LATCH.

### Bring everything back {#all-back}

Hold HOME and press SEL, on any screen. This lets go of more than SEL alone:

- every effect you left on
- the filter
- every mute, of parts and of single drums
- every solo
- a FILL you left on, and a held arpeggio

So you can take the music apart, and bring the whole band back on the one. Your sounds and your scenes stay as they are. Parts you muted on purpose come back too.

If QUANTISE is on, it happens as the next bar starts, and the muted parts' lights blink until then. Press SEL again to have it at once. An effect you're still holding goes on until you lift your finger.

### The filter {#filter}

Turn SELECT on any screen. To the left it takes the highs away, to the right the lows. In the middle it's OFF, and the knob stops there for a moment so you can't miss it.

To get back to OFF without turning:

- Hold FX while you turn SELECT. When you let go of FX, the filter is OFF.
- Hold FX and press SEL. On PUNCH-INS, SEL alone is enough.
- Hold SAVE and turn SELECT one click.

If you're recording, the filter's moves are recorded like any other [knob](#motion).

### What each key does {#punch-list}

The white keys change the tone:

![PUNCH-INS&#x27; white keys, 1 to 16: low-pass, high-pass, band, acid, kill low, kill mid, kill high, throw, echo freeze, wash, crush, drive, pump, octave up, build, drop.](img/ww/keys-punch-w.svg "PUNCH-INS&#x27; white keys, 1 to 16")

| Key | What you hear |
|---|---|
| White key 1 LOW-PASS | Takes the highs away. |
| White key 2 HIGH-PASS | Takes the lows away. |
| White key 3 BAND | Leaves only a band. |
| White key 4 303 ACID | Opens the 303s' filters. |
| White key 5 KILL LOW, white key 6 KILL MID, white key 7 KILL HIGH | Takes out the lows, the mids or the highs. |
| White key 8 DELAY THROW | Sends the parts into the delay. |
| White key 9 ECHO FREEZE | The echoes hold on. |
| White key 10 REVERB WASH | Sends the parts into the reverb. |
| White key 11 CRUSH | Fewer bits. |
| White key 12 DRIVE | Distortion. |
| White key 13 PUMP | Ducks the mix on each kick. |
| White key 14 OCTAVE UP | Up an octave. |
| White key 15 BUILD | A snare roll and a rising filter. |
| White key 16 DROP | Everything goes but the kick, and comes back at the bar. |

The black keys change the time:

![PUNCH-INS&#x27; black keys, 1 to 11: repeat, page loop, jump back, reverse, sequence reverse, tape stop, freeze, gate, half-time, double-time, scratch.](img/ww/keys-punch-b.svg "PUNCH-INS&#x27; black keys, 1 to 11")

| Key | What you hear |
|---|---|
| Black key 1 REPEAT | Loops what's playing. KNOB 1 sets the length, KNOB 3 makes each repeat fall in pitch. |
| Black key 2 PAGE LOOP | The 8 steps that are playing, looped. |
| Black key 3 JUMP BACK | The half bar before, again. |
| Black key 4 REVERSE | The sound plays backwards. |
| Black key 5 SEQ REVERSE | The steps play backwards. |
| Black key 6 TAPE STOP | Slows to a halt, and spins back up when you let go. |
| Black key 7 FREEZE | A moment of the sound loops. |
| Black key 8 GATE | Chops the parts in 16ths. |
| Black key 9 HALF-TIME | The parts play at half speed. |
| Black key 10 DOUBLE-TIME | The parts play twice as fast. |
| Black key 11 SCRATCH | KNOB 2 drags the sound back. |
| OCT- SHUFFLE | Heavy swing. |
| OCT+ SWING KILL | Dead straight. |

### Beat repeat {#beat-repeat}

Hold black key 1. It catches the beat you're in and loops it. While you hold it, turn KNOB 1 clockwise for a shorter loop, or back for a longer one: 1 bar, 1/2 bar, 1 beat, 1/8, 1/8T, 1/16, 1/16T or 1/32.

![Beat repeat. While black key 1 is held over beats 4, 5 and 6, you hear beat 3 again and again. The song keeps counting underneath, so when you let go it carries on at beat 7.](img/ww/draw-repeat.svg "Beat repeat")

The song keeps counting underneath. When you let go, it carries on where it would have been.

### Aim an effect {#punch-aim}

ALGORITHM chooses which parts the effects hit: ALL, DRUMS, BASSES, or a single part.

KNOB 1 sets how long REPEAT's loop is. KNOB 2 is how strong the effect you're holding is, though not every effect has a strength. KNOB 3 is the resonance of LOW-PASS, HIGH-PASS and BAND, and with REPEAT how far each repeat falls.

KNOB 4, ECHO, is the delay's feedback: turn it up and the echoes go on for longer. You hear it on parts that go to the delay, or together with DELAY THROW. It goes back to where it was when you let go of the effect or of FX. If you turn it with nothing held, it goes back when you press SEL or leave PUNCH-INS. The FEEDBACK you set on DELAY stays as it is.

TAPE STOP, REVERSE, FREEZE and SCRATCH work on the whole mix. While one of them plays, the delay pauses.

### Scenes {#scenes}

![SCENES: two displays, A and B, a crossfader between them, and the buttons KEEP A, KEEP B, RELOAD and REC MOVES](img/ww/scenes.png)

A scene is the sound of everything at one moment. Keep two and fade between them. Press SEL until you see SCENES.

1. Press white keys 1 to 4, KEEP A, to keep the sound as it is.
2. Change what you like: filters, levels, effects.
3. Press white keys 5 to 8, KEEP B.
4. Turn KNOB 1 to fade from A to B. On LIVE it's KNOB 3.

To replace a scene you've kept, hold its key for half a second. A short press leaves it as it is. KNOB 2 and KNOB 4 are the 303A's and 303B's CUTOFF here, and KNOB 3 is PUMP.

RELOAD, white keys 9 to 12, turns every punch-in, mute and solo off, brings back the sound you last saved, and makes ONE-SHOT steps ready again. REC MOVES, white keys 13 to 16, writes your mutes and pattern changes into the song. It works while ReBorn-1 plays.

---

## 14. Mixer and master

Every part has a fader and a channel strip. Press LFO for the mixer, again for the channel of the chosen part, and again for the master.

### Where the sound goes {#signal}

![Where the sound goes. Each part runs through its channel strip, then to the master. Sends go to the effects, whose returns also reach the master, and to Bus B. The master feeds the headphones, the line out and USB channels 1 and 2. The parts and the returns also go to USB channels 3 to 10 before the master.](img/ww/draw-flow.svg "Where the sound goes")

Sends to the effects and to Bus B are taken after the strip, so they follow the fader.

### Four faders {#parts}

![MIXER: a fader and a level meter for each part, with a green lamp that says it's playing](img/ww/parts.png)

Each knob is one part: KNOB 1 is 303A, KNOB 2 303B, KNOB 3 808 and KNOB 4 909. OCT+ turns all four into PAN, then REVERB, DELAY, SEND C and SEND D.

The black keys black keys 1 to 4 mute, black keys 6 to 9 solo. If you hold LFO, the screen shows where they are.

The white keys choose a part, four keys each. Press them again to open its channel.

### The channel {#channel}

![The 303A's channel: LOW CUT, LOW, MID and HIGH, and the curve they make](img/ww/channel.png)

Press LFO again on MIXER for the channel of the part you're on, or its white keys on MIXER. OCT+ goes on through its pages. Each part remembers its own page: choose another part and you see the page you last had there, at first EQ.

| Page | What it has |
|---|---|
| EQ | LOW CUT, and LOW, MID and HIGH, about 15 dB up or down and flat in the middle |
| COMP | COMP, DRIVE, PAN and LEVEL. DRIVE is off at 0 and comes in gradually. Low settings keep a drum's punch. Higher ones distort, hold the peaks down and bring up the quiet parts |
| SENDS | How much goes to the reverb, the delay and the two extra effects |
| EQ SHAPE | LF BELL and HF BELL turn the EQ's low and high bands from a shelf into a bell |
| ROUTE | BUS B, and MUTE |
| INS 1, INS 2 | The channel's two [insert effects](#inserts) |

### Levels of single drums {#drum-mix}

Each drum has its own LEVEL, PAN and sends. Choose the 909 or 808, press ENV, choose the drum with its black key and go through its knobs with OCT+. The bass drums and the toms have no PAN. They sit in the middle.

### MASTER {#master}

![MASTER: a needle shows how far the compressor turns the mix down](img/ww/master.png)

Press LFO until you see MASTER. Four knobs for the whole mix. The needle shows how much the compressor is turning it down.

| Knob | What it does |
|---|---|
| DRIVE | Adds distortion. Off at 0. The first time you turn it up, it's SAT. DIST, on the COLOUR page, has the other kinds, and DRIVE keeps your kind when you turn it down to 0 and up again. |
| COMP | Compresses the mix, and makes up the lost volume as you turn it up. Off at 0. About three quarters is a hard squeeze. |
| PUMP | Ducks the whole mix on each kick and lets it swell back, by up to 24 dB. It works even with the kick muted, so you can pump to a kick you don't hear. |
| FILTER | Off in the middle. Left takes away the highs, right the lows. |

PUMP follows the 909's kick, the 808's or both. That's PUMP BY, on the second COMP page.

> A new project starts clean. The compressor, PUMP and every effect are off, and one knob brings each back. For a loud mix, try COMP at about 95 and PUMP at 21, both 303s' DRIVE at 110, and some delay on the 303s.

### The rest of the master {#comp}

OCT+ goes through 14 pages. The number at the top says where you are.

| Pages | What they have |
|---|---|
| BUS COMP, 2 to 4 | A second compressor. IN switches it on. Then THRESH, MAKEUP, RELEASE, RATIO (2, 4 or 10), ATTACK, SC HPF, which keeps the low end from triggering it, MIX and MODE. MODE goes to FULL by itself when you turn RATIO, ATTACK, SC HPF or MIX, because BASIC doesn't have those |
| COLOUR, 5 | RESO of the FILTER, DIST, GLUE and VOLUME |
| COMP, 6 and 7 | The master compressor in detail: THRESH, RATIO, ATTACK, RELEASE, MAKEUP, and MIX, which blends in the dry sound. Then PUMP BY and LIMIT |
| BUS INS 1 and 2, 8 and 9 | Two [insert effects](#inserts) on the main mix |
| BUS B, 10 to 14 | [Bus B](#bus-b) and its two inserts |

COMP on the first page sets THRESH, RATIO and MAKEUP together, so if you turn it after you've changed them, it sets them again. LIMIT keeps the output from clipping, so leave it on.

### Bus B {#bus-b}

A second stereo bus, for parallel compression. Each part sends to it with BUS B on its ROUTE page. Each effect's return can go there too. Bus B has its own strip and two inserts, at the end of the MASTER pages, and goes back into the mix before the bus compressor.

To thicken the drums, send the 909 to Bus B, put FAT or a hard compressor on it, and bring its FADER up slowly.

---

## 15. Effects

A reverb and a delay that all the parts share, two more slots for others, and two inserts on every strip.

### Plug a part in {#sends}

![WIRES: the back of the rack, with cables from the 303A's jack to the reverb and the delay](img/ww/wires.png)

Press FX until you see WIRES. It's the rack from behind, with the four parts at the top and the four effects at the bottom.

Choose a part with ALGORITHM. The four knobs are its cables: REVERB, DELAY, SEND C and SEND D. As you turn one up, a cable grows from the part to the effect. The louder the send, the thicker the cable. All the way down, there is none.

The white keys open an effect: the first four REVERB, the next four DELAY, then slots C and D.

The same sends are on MIXER and with each part's sound. A single drum has its own, on its [SOUND](#drum-sound) screen.

### Reverb and delay {#reverb-delay}

![REVERB: DECAY, TONE, LOW CUT and LEVEL over a drawing of its tail](img/ww/reverb.png)

![DELAY: TIME, FEEDBACK, TONE and LEVEL over a drawing of its echoes](img/ww/delay.png)

Press FX until you see REVERB. DELAY comes after it.

- REVERB has DECAY, TONE, LOW CUT and LEVEL. LOW CUT comes before the reverb and keeps the low end out of it. It starts at 120 Hz.
- DELAY has TIME, FEEDBACK, TONE and LEVEL. TIME is a note value, from 1/32 to a dotted half.
- After OCT+, the delay has TAPE, WIDTH and LOW CUT. With TAPE all the way left it's a clean digital delay. Turned up, it's a tape echo that wobbles and wears. WIDTH bounces the echoes between left and right. 0 is off.

The delay follows the tempo. A delay longer than two seconds plays at half its length, which still lands on the beat.

### EQ the echoes {#delay-eq}

![DELAY EQ, with LOW turned down](img/ww/delay-eq.png)

On DELAY, press OCT+ twice for DELAY EQ. LOW, MID and HIGH shape the echoes, each about 15 dB up or down and flat in the middle. The parts themselves stay as they are. LOW CUT, on the page before, takes the low end off what goes into the delay.

### Two more: C and D {#send-c-d}

![SLOT C with BBD in it: circles that get smaller, one for each echo](img/ww/send-c.png)

Keep pressing FX for SLOT C and SLOT D, or use the white keys on WIRES. KNOB 1 picks the MODEL. Its own knobs follow, and more after OCT+. Each part sends to them from [WIRES](#sends).

| MODEL | What it is | Its knobs |
|---|---|---|
| PLATE | Plate reverb | DECAY, TONE, PRE DELAY, MOD |
| BBD | Analogue delay | TIME, FEEDBACK, MOD, WIDTH |
| ECHO | Drum echo with four heads | TIME, SWELL, HEADS, TONE |
| TAPE | Tape echo with three heads | TIME, INTENS, MODE, TONE |
| SPRNG | Spring reverb | DECAY, TONE, DRIP, LENGTH |
| HALL | Hall reverb | DECAY, TONE, SIZE, PRE DELAY |
| GATED | Gated reverb | HOLD, TONE, SIZE, RELEASE |
| EP3 | Tape echo | DELAY, REPEAT, TONE, WOBBLE |

PLATE, SPRNG, HALL and GATED have a fixed low cut before them, at 120 Hz, so no low end goes into them.

### The return strips {#returns}

Each effect comes back on a stereo strip of its own, with FADER, PAN, MUTE, COMP, LOW, MID, HIGH and LOW CUT. It's on the last pages of the effect: press OCT+.

A return can feed the effects after it, on the page SENDS ON. TO REV on the delay, for example, puts the echoes in the reverb. The effects run in the order C, D, delay, reverb. A return can't feed one that comes before it, so nothing runs away.

### Inserts {#inserts}

![The 303A's first insert with RAT in it](img/ww/insert.png)

Every part has two insert slots. Open the part's [channel](#channel) and press OCT+ until you see INS 1 or INS 2. KNOB 1 picks the MODEL, and the next knobs are its own. MIX goes from dry to fully wet.

An effect keeps its settings. Turn MODEL to OFF or to another effect, and when you come back its knobs are where you left them, also after a restart if you saved. The FM-1 remembers 15 effects that are out of use. When that's full, older ones start fresh, but every slot keeps at least the last effect whose knobs you moved. SLOT C and SLOT D work the same way.

The main mix has two slots and so does Bus B. They're on the [MASTER pages](#comp).

**Compressors**

| MODEL | What it is | Its knobs |
|---|---|---|
| CH COMP | A console channel's compressor with a gate | THRESH, RATIO, RELEASE, GATE |
| FET | A fast limiter. ALL is every button in | INPUT, RATIO, SPEED, OUT |
| OPTO | A smooth optical leveller | PEAK RED, GAIN, MODE, EMPHASIS |
| VARI-MU | A tube compressor. Times 5 and 6 follow the music | INPUT, TIME, OUT, TUBE |
| VCA | A punchy compressor | THRESH, RATIO, OUT, OVEREASY |
| TRANS | Makes hits sharper or softer, and tails longer or shorter | ATTACK, SUSTAIN, OUT |
| LISTEN | A wild talkback-mic squash | SQUASH, TONE, DIRT, OUT |
| PUMP | Ducks to the tempo | DEPTH, SHAPE, RATE, OFFSET |
| PUNCH | A tube compressor for punch | COMPRESS, CHARACTER, OUT |
| OTT | Squashes three bands from above and below | DEPTH, TIME, UPWARD, DOWNWARD |
| DEVIL | A brutal, fast squash that distorts | CRUSH, DARKNESS, VOLUME |

**Drive and distortion**

| MODEL | What it is | Its knobs |
|---|---|---|
| CLIP | A clipper for loudness | DRIVE, KNEE, CEIL, TRIM |
| FAT | Thickens with one knob | FAT, COLOR, GAIN |
| TAPE | Tape saturation | DRIVE, BUMP, HF LOSS, OUT |
| CONSOLE | A desk's colour, from clean to thick | DRIVE, CHARACTER, TONE, OUT |
| RAT | A distortion pedal | DIST, FILTER, VOLUME, TURBO |
| SCREAM | An overdrive pedal that keeps the bass clean | DRIVE, TONE, LEVEL |
| MUFF | A fuzz pedal | SUSTAIN, TONE, VOLUME |
| CRUSH | Distortion and squash in one | TUBE, MECH, COMP, FILTER |
| DECAP | Saturation in five flavours | DRIVE, STYLE, TONE, PUNISH |
| TRASH | Wrecked: fuzz, tube, rectifier or folder | DRIVE, TYPE, FILTER, OUT |
| SATURN | Three-band saturation | DRIVE, STYLE, LOW/HIGH, OUT |
| ONEKNOB | One knob that does a lot | AMOUNT, TYPE |

**EQ, movement and lo-fi**

| MODEL | What it is | Its knobs |
|---|---|---|
| CH EQ | A console channel's EQ. The middle is flat | LF, MF, MF FREQ, HF |
| TUBE EQ | A tube EQ. Turn up both LOW knobs for a big, tight low end | LOW BOOST, LOW ATTEN, HI BOOST, HI ATTEN |
| CHORUS | An 80s synth chorus | MODE, WIDTH, HISS |
| FLANGE | A jet flanger | RATE, DEPTH, FEEDBACK, MANUAL |
| PHASER | A pedal phaser | RATE, DEPTH, FEEDBACK, STAGES |
| AUTOFILT | A filter that follows the level | CUTOFF, RESO, ENV, TYPE |
| SP12 | The grit of a 12-bit drum sampler | FILTER, DRIVE, OUT |
| BITS | A bitcrusher | BITS, RATE, OUT |
| TREMOLO | Level or pan wobble | RATE, DEPTH, SHAPE, SYNC |

CHORUS and FLANGE take some of the effects' shared memory. If there's none left, the insert switches itself OFF.

---

## 16. Saving and settings

ReBorn-1 keeps one project: the sounds, 32 patterns, the song, the tempo and the settings.

### Save {#save}

Press SAVE. ReBorn-1 also saves by itself: once it's stopped, you haven't touched anything for four seconds and the sound has died away, it says AUTOSAVED. A small red light in the corner of the pattern number means there are changes that aren't saved yet.

It can't save while it plays. If you press SAVE then, it says SAVES WHEN STOPPED and does it after you stop. SAVES WHEN SILENT means it waits for the last sound to die away. You can press PLAY during a save: the pattern starts at once, and the rest is saved after you stop.

If a project gets too big, it says MEMORY FULL: NOT SAVED and keeps the last one you saved. Clear patterns you don't need. ABOUT, in SETUP, shows how full it is.

### Keep more than one project {#backup}

Use the Back up page, one of the downloads on your install page. Open it in Chrome or Edge with the FM-1 connected by USB.

- **To back up**, stop ReBorn-1 and press Back up. You get a file in your downloads.
- **To restore**, stop ReBorn-1, choose the file and press Restore. The FM-1 asks first: SEL is yes.

The file holds the whole project.

### Choose a skin {#skins}

![LEVEL ONE: four little creatures run through a green platform level, one for each part](img/ww/skin-lv.png)

![SECOND SUMMER: a big yellow smiley whose teeth are the steps](img/ww/skin-sm.png)

![SIXTEEN TEETH: four grins with sixteen teeth each, and a pair of eyes above them](img/ww/skin-gr.png)

The FM-1 has four looks. The knobs, keys and pages are the same in all of them, and so is the sound. Each has its own start-up picture.

| Skin | What it is |
|---|---|
| WALNUT & WIRE | The wooden rack with its knobs and lamps. The lights and digits come in five colours. |
| LEVEL ONE | A little platform game in one colour. There are 16 to choose from. |
| SECOND SUMMER | One big smiley. The steps are its teeth. Five colours. |
| SIXTEEN TEETH | Four grins, and eyes for knobs. Five colours. |

In LEVEL ONE, SECOND SUMMER and SIXTEEN TEETH, the bar at the top tells you which drum machine you're on. It's dark for the 909 and light for the 808, and the title starts with its name: 909 KICK or 808 KICK. If you swap light and dark in LEVEL ONE, the two bars swap too. In WALNUT & WIRE the two machines have their own colours.

Hold GLO. The first four black keys choose the skin, the white keys its colour. In LEVEL ONE the fifth black key swaps light and dark. Let go of GLO and you are back where you were. Your choice is kept at once, also while a pattern plays, and it's still there after you switch the FM-1 off and on. Each skin keeps its own colour. The website wears the same four skins: choose one at the top of any page. SKIN, the last line in SETUP, chooses too.

### The settings {#settings-list}

![SETUP: one setting between the ones before and after it, its value in red digits](img/ww/global.png)

Press GLO. Turn SELECT to move and ALGORITHM to change. For the ones that do something, such as SAVE PROJECT, press a key on the right half, white keys 9 to 16.

| Setting | What it does |
|---|---|
| CLOCK OUT | Sends MIDI clock, start and stop. It's on from the start. |
| NOTES OUT | Sends the patterns as MIDI notes. |
| 909 to 303B MIDI CH | Each part's MIDI channel, in and out. OFF ignores MIDI for that part. |
| CC OUT | OFF, KNOBS (the knobs you turn) or ALL (recorded knobs and p-locks too). |
| MIX MIDI CH | The channel for the mixer's levels, the effects and the master. |
| OUTPUT | NORMAL, or LOUD for 6 dB more on the headphones, the line out and USB channels 1 and 2. |
| OUT PHASE | Try FLIP R if the kick sounds thin, but full when you pan it. |
| USB AUDIO | FOLLOWS KNOB, or FULL to record at full level whatever MASTER says. |
| STOP ECHOES | FADE ends the echoes soon after you stop. RING lets them ring on. A TAPE delay with its feedback near the top feeds itself: a note you play while stopped then rings until you press PLAY twice or your computer sends a Stop. |
| LIGHTS | ON lights the keys, and the buttons dimly. KEYS lights only the keys. OFF lights neither. |
| KEY SOUND | STOPPED: you hear a drum as you choose it only while stopped. ALWAYS: every time. |
| DIGITS or COLOUR | The skin's colour. In WALNUT & WIRE, the lights and digits: red, green, blue, amber or white. |
| AUTOSAVE | OFF saves only when you press SAVE. |
| BLUETOOTH | ON or OFF, and whether something is connected. |
| SAVE PROJECT | Saves everything. |
| CLEAR PATTERN | Clears all four parts of this pattern. |
| CLEAR SONG | Takes out all the bars of the song. |
| FACTORY RESET | The factory sounds, and no patterns or song. The project you saved stays until you save over it. |
| PERFORMANCE | How hard the FM-1 is working. On its page, white keys 9 to 16 start a test of 15 seconds. It plays patterns of its own and then puts yours back. |
| 2ND CORE | OFF uses one of the two processor cores, from the next time you switch on. After a crash with both, ReBorn-1 turns it off by itself. |
| ABOUT | The version, and how full the memory is. |
| BATTERY | FULL, 2/3, 1/3 or EMPTY. USB POWER while a computer powers it. The thin strip at the top edge of every screen shows the same: one cell for each third, a blinking cell when it is empty, and one strip without gaps on USB power. On a plain charger it may read too high, because the FM-1 can't tell that it is charging. |
| SKIN | How the screens look. [More](#skins). |

### More about saving {#more-saving}

<details><summary>How much fits</summary>

Empty steps take almost no room, so most projects use a small part of the memory. To see how much
yours uses, press GLO, turn SELECT to ABOUT, press white key 9 and read MEM.

If a project gets too big, ReBorn-1 says MEMORY FULL: NOT SAVED and keeps the last version you saved.
To make room, clear patterns you don't need.

Projects from earlier versions still load. Their steps are on 1–32 and their patterns on 1–16.

</details>

<details><summary>How hard the FM-1 is working</summary>

Press GLO and choose PERFORMANCE. The page shows the audio load and its peak, any dropouts, and
how much of the processor each part uses. It updates every second.

To measure your FM-1, press one of the white keys 9 to 16. ReBorn-1 plays three patterns of its own for
about 15 seconds, from a simple loop to the busiest it can be. Then it puts your project back as
it was and shows the results. Press HOME or PLAY to stop the test early.

**If ReBorn-1 gets very close to the limit**, it makes the sound a little simpler for a moment so that it doesn't drop out.
Bright 303 notes get slightly grittier and the drums' tails end a little sooner, until there is room again.

**ReBorn-1 uses both of the FM-1's processor cores**, and shares the parts, the effects and the inserts between them. The top
line of the page says 2 CORES. The rows show the first core's work, so a 303 that runs on the second core shows 0%. In the 808's
row, you see how long the first core waits for the second.

On some FM-1s, the second core misreads its data. ReBorn-1 notices the first time and carries on with
one core, and the page says 1 CORE: BAD READS in red. Everything still works, but the busiest
patterns may drop out.

If ReBorn-1 crashes while it uses both cores, it restarts with one and sets 2ND CORE in SETUP to OFF. To try two cores again,
set 2ND CORE to ON, switch the FM-1 off and switch it on. If ReBorn-1 crashes while starting, it also uses one core for the next
start.

**After a crash**, ReBorn-1 shows a red screen for a few seconds and starts again. The performance page
keeps the crash's numbers in red, on a line that begins with CRASH, until you switch off.

If you report a crash, send a photo of those numbers. If you report a dropout, send a photo of the
test results and one of the pattern.

KNOB 1 turns on some extra counters (STALLS). They're experimental. If the FM-1 misbehaves with
them on, switch it off and on again.

</details>

<details><summary>More about backups</summary>

You can restore a backup from an earlier version in a later one. To go back from BETA 17 or later to BETA 16 or earlier, restore a backup you
made with that beta: the drums' ATTACK turns the other way there. While the FM-1 plays, a backup doesn't have the changes you haven't saved yet.

**From the command line.**

With the FM-1 connected, run:

```
python3 tools/fm1_backup.py backup my-song.x0b
python3 tools/fm1_backup.py restore my-song.x0b
```

`python3 tools/fm1_backup.py info my-song.x0b` shows what a backup holds. The files are the same
as the ones the backup page makes.

</details>

---

## 17. Control it from another screen

[The control page](https://reborn.greencross.art/control/) puts ReBorn-1 on one large screen: the mixer, both 303s, the 808, the 909, the effects and the song. It follows what you do on the FM-1, and the FM-1 follows the page. The sound comes out of the FM-1.

![The control page on a computer: the mixer with a strip for each part, and the first 303 under it](img/ww/control.jpg)

### Connect it {#control-connect}

Switch the FM-1 on, open [the control page](https://reborn.greencross.art/control/) and press Bluetooth. Choose the name that starts with ReBorn-1. You don't have to pair it first.

| On | Do this |
|---|---|
| Computer | Use Chrome or Edge. With a cable, press USB. |
| Android phone or tablet | Use Chrome or Edge. |
| iPhone, iPad | Open the page in the app Bluefy. Safari, Chrome and Brave can't use Bluetooth there. |

If ReBorn-1 isn't in the list, something else is connected to it. One device can be connected over Bluetooth at a time.

> It has worked on a Mac, and in Bluefy on an iPhone and an iPad. Android, Windows and Linux aren't tested yet. [Tell us](https://reborn.greencross.art/feedback/) how it goes on yours.

Until you connect, the page is a demo: you can look around, but you won't hear anything.

### Knobs, steps and patterns {#control-use}

Drag a knob or a fader up or down. Double-tap a knob for its default. M mutes a part and S solos it.

On the 909 and 808, tap a step to place or remove a hit. On a 303, tap a step and then a key to set its note, and tap the step again to turn it off. STEPS sets the pattern's length. Past 16 steps, SHOW picks which 16 you see.

Under each 303 is its [arpeggiator](#s7), with all sixteen settings. Tap a note under them to put it in the scale or take it out. That makes a scale of your own, as on the FM-1.

The patterns are numbered 1 to 32, as on the FM-1. Under each part you see eight of them, and the buttons beside them bring the next eight.

The page doesn't have everything. The inserts, the velocity and conditions of single steps, some knobs of the sounds, and SAVE are only on the FM-1.

### Song, cables and PERFORM {#control-more}

- SONG: tap a bar, then set each part's pattern, mute parts, or change how often the bar repeats. INSERT, DELETE, ADD BAR and MOVE shape the song. You can also drag a bar to its new place. With a finger, hold it first. PLAY FROM HERE plays the song from that bar.
- BACK, CABLES: tap an output, then an input, and a cable goes in. That send comes up on the FM-1. Do the same again to pull it out. A kick's BD TRIG into PUMP IN makes that kick pump the mix.
- PERFORM: hold a pad for its [punch-in](#s13). Tap it twice quickly and it stays, and tap it again to stop it. If the connection drops while you hold a pad, the FM-1 lets go after 3 seconds. The filter pad moves the master's filter sideways and its resonance up and down.
- USB AUDIO shows the level of each channel while a computer records.

---

## 18. Play it online

[The online version](https://reborn.greencross.art/play/) runs the same firmware in your browser, on a computer, a tablet or a phone. You don't need an FM-1 or a link. The small FM-1 on the front page stays as it is on the real one, and this is the version with room to work.

### Write in the grids {#online-grids}

Press Play, then click or drag across the steps. Each drum has its own row, and each bass line has a grid of notes: click for a note, and drag right to hold it. You hear each change the next time that step comes round.

Click a drum's name for its sound. Mute, Solo and the number of steps are beside each part. Velocity, locks and conditions opens the settings of single steps. Hold Alt (Option on a Mac) and drag up or down on a step for its velocity.

Under the grids is a whole FM-1 with all its screens. What you do there changes the grids too, and the other way round.

### On a phone or tablet {#online-touch}

You get one screen at a time: Steps, Sound, Mix, Perform and FM-1. Tap the tempo at the top for the swing and the length. A tablet shows the sound beside the steps. Under Parts playing in Perform, tap a part to mute it: its button says Playing or Muted.

Tap More to choose a skin or to go back to the website.

You can install the online version as an app, with its own icon. Tap More, then Install as an app. If your browser can't ask you itself, the page shows you the steps. That also works after you've removed the app. Instagram's own browser can't install it, so open the page in Chrome or Safari first.

Is the sound choppy? Tap More, then Sound check. Steady is the safer output, and Quick lets you hear a key sooner. Android starts with Steady. Tap Test the sound for 10 seconds with each one, and send us a picture of the result. On a computer, Sound check is at the bottom of the page.

### What it keeps {#online-keeps}

Your pattern stays in that browser, on that device, and it's there when you come back. Nothing you do changes the website or anybody else's pattern. Start again from the site's groove brings back the one it opens with. It can't send a pattern to an FM-1.

---

## 19. MIDI and USB audio

### MIDI notes and clock

Connect the FM-1 by USB, and it shows up as a MIDI device called "ReBorn-1". You can also use
its TRS MIDI IN jack. ReBorn-1 treats both the same way.

Each part listens on its own channel. These are the defaults:

| Input | What it plays |
|---|---|
| Channel 10 | The 909, with General MIDI drum notes: 36 kick, 38 snare, 41, 45 and 50 toms, 37 rim, 39 clap, 42 closed hat, 46 open hat, 49 crash, 51 ride. |
| Channel 11 | The 808, with the same notes, plus 56 for the cowbell and 49 for the cymbal. |
| Channel 2 | 303A. Overlapping notes slide, and a velocity of 100 or more plays an accent. |
| Channel 3 | 303B, in the same way. |
| Clock | ReBorn-1 follows a MIDI clock by itself, and goes back to its own tempo half a second after the clock stops. Start, Stop and Continue work too. If the clock begins a moment after Start, step 1 plays at Start and the rest follows the clock. The steps stay even when the clock comes in unevenly. They play a few milliseconds behind it, always by about the same amount. |

To change a part's channel, press GLO and turn to 909 MIDI CH and the settings after it. Set a
part to OFF if another device sends notes on its channel that you don't want ReBorn-1 to play.

ReBorn-1 sends MIDI too. Clock, start and stop go out unless you set CLOCK OUT to OFF. Set NOTES OUT to ON to
send the patterns as notes, each part on its own channel.

While ReBorn-1 follows an external clock, the tempo on the top line is an average over about a second.

### Bluetooth

The FM-1 also sends and receives MIDI over Bluetooth: notes, clock and CCs, the same as over USB, and at the
same time. Audio goes over USB or the jacks, not over Bluetooth.

Its Bluetooth name is "ReBorn-1" and four more characters. Connect it from the app that uses it, not from the
Bluetooth list in your phone's settings:

| On | Do this |
|---|---|
| iPhone or iPad | In a music app such as GarageBand, open its Bluetooth MIDI Devices list and tap ReBorn-1. |
| Android | In an app that has Bluetooth MIDI, or in Google's MIDI BLE Connect, scan and tap ReBorn-1. |
| Mac | Open Audio MIDI Setup, choose Window > Show MIDI Studio, click the Bluetooth button and connect ReBorn-1. |
| Windows | Pair ReBorn-1 in Settings > Bluetooth, then choose it in an app that supports Bluetooth MIDI. Not every Windows music app does. |

To control the FM-1 from a bigger screen, see [Control it from another screen](#s17).

One device can be connected at a time. To connect another, disconnect the first.

Over Bluetooth, ReBorn-1 keeps the tempo of a clock it follows, also when the radio delays or loses some of it. If
the clock goes away without a Stop, ReBorn-1 plays on for about a second. A Stop can come late too, and after a
change of tempo single beats can land early or late. When you need tight timing, send the clock over USB.

It has worked with a Mac, and with [the control page](#s17) on an iPhone and an iPad. Other apps there, Android and Windows
should work as above, but are untested.

BLUETOOTH in SETUP shows what it's doing: ON (waiting for a connection), CONNECTED, or OFF. After you turn it on
while ReBorn-1 plays, it says WHEN STOPPED: the radio needs a moment of silence to start. FAILED means that the
radio didn't start; everything else still works. Switch the FM-1 off and on to try again.

### Record MIDI notes

Turn REC on, press PLAY and play the 909, the 808 or a 303 over MIDI. ReBorn-1 writes each note into
the pattern its part is playing, on the nearest step. With QUANTIZE off, it stays exactly where you played it.
NORMAL, OVERDUB and ADD [work here too](#record-modes). You can record several parts at once,
whatever part is on screen.

- A 303 note lasts as long as you hold it. Overlapping notes slide.
- On a 303, a velocity of 100 or more writes an accent.
- On a drum machine, hold ENV to write an accent, as with the keys. An accent applies to every drum
  on that step.
- With ReBorn-1 stopped and REC on, each note fills the next step of the chosen 303.

ReBorn-1 doesn't record MIDI notes on the SONG screen. If NOTES OUT is on too, make sure
your DAW doesn't send ReBorn-1's notes back while you record, or they're written again.

### MIDI CC

You can turn ReBorn-1's knobs from a MIDI controller. Each part takes CCs on the same channel as its
notes. The mixer, the effects and the master use MIX MIDI CH, which is channel 1 by default.

A CC works just like turning the knob, whatever screen you're on. If REC is on while ReBorn-1 plays,
the movement is recorded as knob motion. If the knob already has motion, the CC takes over until
the pattern has gone around once. You can undo a whole sweep in one go.

You can't change which CC sets which knob. The first banks match CTL-1's, so you can use CTL-1
without setting anything up.

On a part's channel (909 on 10, 808 on 11, 303A on 2, 303B on 3):

| CC | 303A and 303B | 909 and 808 |
|---|---|---|
| 7, 10, 91, 93 | The part's level, pan, reverb send and delay send | The same |
| 16–19 | CUTOFF, RESO, ENVMOD, DECAY | |
| 20–23 | ACCENT, WAVE, DRIVE, SLIDE | 20–30: TUNE of tracks 1–11 |
| 24–27 | TUNE, VOLUME, DRVTYP, ACCDEC | |
| 74, 71, 75 | CUTOFF, RESO, DECAY again (taken in, never sent) | |
| 70–80 | | DECAY of tracks 1–11 |
| 102–112 | | LEVEL of tracks 1–11 |
| 12 | | The kit's ACCENT |

The drum tracks count in screen order. On the 909 that's BD, SD, LT, MT, HT, RS, CP, CH, OH, CR,
RD, and on the 808 BD, SD, LT, MT, HT, RS, CP, CB, CY, OH, CH. The 909 clap's DECAY is its TAIL.
The 909 rim shot has no DECAY, so CC 75 does nothing on channel 10.

On MIX MIDI CH:

| CC | What it sets |
|---|---|
| 16–19 | The MASTER screen: DRIVE, COMP, PUMP, FILTER (64 is off) |
| 74, 71 | The master's FILTER again, and its RESO |
| 20, 21 | The reverb's DECAY and TONE |
| 22–25 | The delay's TIME, FEEDBACK, TONE and TAPE |
| 102–105 | The level of the 909, 808, 303A and 303B |

A switch such as WAVE changes at 64. CC 120 (all sound off) and CC 123 (all notes off) on a part's
channel let go of the notes that MIDI is holding there.

### Send CCs from ReBorn-1

Press GLO and set CC OUT. With KNOBS, ReBorn-1 sends a CC each time you change a knob by hand. With ALL, it also sends what knob motion and p-locks play, so your patterns can
move the knobs on another synth.

When a project loads, and after an undo or a redo, ReBorn-1 sends every knob once. A controller with
LED rings then shows the right values.

<details><summary>More about the CCs ReBorn-1 sends</summary>

ReBorn-1 never sends back a CC it received, so a DAW that echoes MIDI doesn't cause a loop. With ALL,
ReBorn-1 ignores a CC that comes back with the value it just sent.

A part's level goes out twice: as CC 7 on the part's channel, and as CC 102–105 on MIX MIDI CH.

Knob motion and p-locks send at most 4 CCs every 6 ms, and only when there's room left after the
notes. A busy pattern never loses a note to its CCs.

</details>

### USB audio

Over the same USB cable, the FM-1 is also an audio input on your computer. It's called "ReBorn-1", and you
don't need a driver. It has 10 channels, 16-bit at 44.1 kHz, so you can record every machine on its own track:

| Channel | What's on it |
|---|---|
| 1, 2 | The main mix, left and right: what you hear in the headphones |
| 3 | 303A |
| 4 | 303B |
| 5, 6 | 808, left and right |
| 7, 8 | 909, left and right |
| 9, 10 | The effects' returns, left and right |

The machines' channels come after their EQ, inserts and level, and before the master's compressor and
limiter. They're 15 dB lower than the main mix, so accents don't clip.

Record it in any audio app, or listen to it live through one. It stays in time with the computer,
so it doesn't drift. Start recording two seconds before you press PLAY: while the computer opens the input, very short
sounds can lose their end. It has worked on a Mac and on an iPhone. Windows, Linux, iPad
and Android aren't tested yet. Use a USB cable that carries data. With one that only charges, there is no sound over USB. You may hear a click when an app first opens the input.

The MASTER knob changes the level you record. To record at full level whatever the knob says,
press GLO and set USB AUDIO to FULL.

### Screen reader

ReBorn-1 can send its screen to a screen reader page on the web. We've only tested the
FM-1's side of it, not the page itself with this version. Connect the FM-1 by USB, open the [FM-1 Screen
Reader](https://charlesvestal.github.io/fm1-reader/) in Chrome or Edge and click Connect.

It reads the page you're on, its knobs and their values as you turn them. It also reads the settings,
help cards, questions, messages, the steps you turn on or off, and play and stop. In SETUP, it
says where you are, for example "clock out on, 1 of 26". It uses whole words: "bass drum tune 37",
not "BD TUNE 37".

The page can speak with its own voice, and you can set the speed and pitch. Or it can pass
everything to your own screen reader, such as VoiceOver, NVDA, JAWS or TalkBack. Press W to hear
the whole screen again.

The FM-1 sends nothing until the page connects, so this doesn't get in the way of a DAW on the
same cable.

---

## 20. Troubleshooting

To report a problem or send an idea, use [the feedback page](https://reborn.greencross.art/feedback/) with your install link.

### A part makes no sound {#silent}
- Press HOME. If the part's green lamp is out, it's muted. Press its black key, black keys 1 to 4.
- If the light of SEL blinks, something is soloed. Hold SAVE and press SEL. To end the mutes as well, hold HOME and press SEL.
- Press LFO and check the part's fader.
- Check that the part has steps in the pattern it's playing. It can be on a [different pattern](#part-pattern) from the others.

### The white keys don't write steps {#no-steps}
They write steps on STEPS and SOUND. On LIVE they choose patterns, and on PUNCH-INS they play effects. On a 303 they play notes while REC or FREE PLAY is on. Press SEQ to get to the steps.

### A button or knob does the wrong thing

Calibrate the FM-1. Hold OCT- and OCT+ while you switch it on. The screen asks you to press each
button and turn each knob in turn.

### The knobs feel slow, or the sound gets rougher {#load}

A very full project can still come close to what the FM-1 can do. ReBorn-1 then makes some sounds a little simpler, so that
nothing drops out, and the knobs can answer later. If it
happens to you, take off an insert or two, and please tell us what was running. PERFORMANCE, in SETUP, shows how hard the FM-1 is working.

### ReBorn-1 crashes

ReBorn-1 shows a red CRASH screen and restarts by itself after a few seconds. When it starts, it shows
RESTARTED AFTER A CRASH and an address (PC ...) for a moment. If you report the problem, send that
address and say what you were doing.

If ReBorn-1 crashes twice in a row while starting, it starts in SAFE MODE. There's no sound, but USB
works, so you can reinstall ReBorn-1 or go back to the stock firmware from the web installer. Press
PLAY to try a normal start again. If safe mode fails twice too, the FM-1 goes into its chip's own
update mode, and you need the [rescue script](#recovering-an-fm-1-that-won-t-start).

### Put the FM-1 in update mode

Hold OCT- and OCT+ together for five seconds. A countdown appears. Let go before it ends to
cancel.

### Recovering an FM-1 that won't start

Try the web installer first. If ReBorn-1 says SAFE MODE, the installer can fix it.

If the screen stays blank and only the red charging light is on, the FM-1 may be in its chip's own
update mode. This can happen if an install was cut short, for example because the cable came out
or the computer went to sleep. The web
installer and M-VAVE's updater can't see an FM-1 in this state. On a Mac, you can use a script to
put M-VAVE's firmware back, with your normal USB cable.

Open Terminal, paste this line and press Return:

```
bash -c "$(curl -fsSL https://raw.githubusercontent.com/0xgreencross/reborn-1/main/open/tools/fm1_rescue.sh)"
```

1. If a window asks you to install the command line developer tools, click Install. When it has
   finished, paste the line again.
2. If it asks for a password, type your Mac password and press Return. Nothing shows as you type.
3. When it says it's waiting, plug the FM-1 in and switch it on. It crashes and goes blank, and
   the script finds it. If ReBorn-1 starts normally instead, hold OCT- and OCT+ until the countdown
   ends and the screen goes black.
4. The script checks the chip and saves a backup of the FM-1's memory in the `fm1-rescue` folder
   in your home folder. Then it asks before it writes anything. Type **yes** and press Return.
5. Leave everything plugged in until it says it's restarting the FM-1. The FM-1 starts with
   M-VAVE's firmware, and you can install ReBorn-1 again from there.

You can run the script again as often as you need. If it fails, copy everything in the Terminal
window and send it with your report.

If the FM-1 never shows up at all, Felucca's
[FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter) can still reach it. It's a
small RP2040 board that you wire to the USB lines.

<details><summary>What the script does</summary>

It downloads M-VAVE's FM-1 firmware (V16, and V15 from the Internet Archive) and JieLi's flash
loader, and checks that they're the right files. It puts back the version that matches the
bootloader your FM-1 already has. To go from V15 to V16 after that, use M-VAVE's M-UPGRADE.

It writes only the firmware area of the memory, never the bootloader or the FM-1's own settings,
and it checks everything it writes.

</details>

---

## 21. Parameters

Drum settings go from 0 to 127. DIST chooses the kind of distortion: DIODE, CLIP, SAT, BFZ, PDIST,
FOLD or CRUSH. PAN goes from L64 through C (the middle) to R63.

All of a drum's settings are on its SOUND screen: press ENV, choose the drum and go on with OCT+. The kicks and the toms
have no Pan, because they are mono.

### 909 and 808 {#909-and-808-settings}

<details><summary>909 tracks</summary>

| 909 track | Settings |
|---|---|
| BD | Tune, Attack, Decay, Level, Pitch depth, Pitch, Drive, Dist, Rev, Dly |
| SD | Tune, Tone, Snappy, Decay, Level, Drive, Dist, Rev, Dly, Pan |
| LT, MT, HT | Tune, Decay, Level, Attack, Drive, Dist, Rev, Dly |
| RS | Level, Tune, Drive, Dist, Rev, Dly, Pan |
| CP | Level, Tune, Tail, Drive, Dist, Rev, Dly, Pan |
| CH, OH | Decay, Level, Tune, Drive, Dist, Rev, Dly, Pan |
| CR, RD | Tune, Level, Decay, Drive, Dist, Rev, Dly, Pan |
| ALL ACCENTS | Accent (how much louder accented steps are), Velocity (how much softer soft steps are) |

</details>

<details><summary>808 tracks</summary>

| 808 track | Settings |
|---|---|
| BD | Level, Tone, Decay, Tune, Attack, Drive, Dist, Rev, Dly |
| SD | Level, Tone, Snappy, Tune, Decay, Drive, Dist, Rev, Dly, Pan |
| LT, MT, HT | Level, Tune, Decay, Sound, Drive, Dist, Rev, Dly |
| RS | Level, Tune, Decay, Sound, Drive, Dist, Rev, Dly, Pan |
| CP | Level, Tune, Decay, Attack, Sound, Drive, Dist, Rev, Dly, Pan |
| CB, CH | Level, Tune, Decay, Drive, Dist, Rev, Dly, Pan |
| CY | Level, Decay, Tune, Drive, Dist, Rev, Dly, Pan, Tone |
| OH | Level, Decay, Tune, Drive, Dist, Rev, Dly, Pan |
| ALL ACCENTS | Accent |

</details>

### 303 {#303-settings}

<details><summary>303 settings</summary>

| 303 setting | Range |
|---|---|
| Cutoff, Reso, EnvMod | 0–127 |
| Decay | 200–2000 ms |
| Accent | 0–127 |
| Wave | Saw or square |
| Tune | A from 400 to 480 Hz; the middle is 440 Hz |
| Volume | 0–127 |
| Drive, Drive type | Off, soft or RAT |
| Slide | 2–360 ms |
| Accent decay | 30–3000 ms |
| Model | RB-1 or RB-2, two versions of the 303 |

</details>

### Effects and master {#fx-settings}

<details><summary>Effects and master settings</summary>

| Effect page | Settings |
|---|---|
| REVERB | Decay, Tone, Low cut (30 to 800 Hz, starts at 120), Level |
| DELAY | Time (1/32, 1/16T, 1/16, 1/8T, 1/16., 1/8, 1/4T, 1/8., 1/4, 1/2T, 1/4., 1/2, 1/2.), Feedback, Tone, Level, Tape (DIGI, then tape and its wear), Width (0 = off), Low cut |
| DELAY EQ | Low, Mid, High (about 15 dB up or down) |
| MASTER | Drive, Comp, Pump, Filter; on its next pages: the bus compressor, resonance, the drive's type, glue, volume, the compressor's details, pump by and limiter |

The delay follows the tempo, including an external MIDI clock. A delay longer than two seconds
(1/2. below 90 BPM, 1/2 below 60) plays at half that length, which still lands on the beat. With
WIDTH above 0, the echoes bounce from left to right, one delay time apart. Delays longer than
one second play in the middle instead.

</details>

---

## 22. Credits

ReBorn-1 is free software under the GNU General Public License, version 3. If you share the firmware,
you must also share its source code. [Credits and licences](https://github.com/0xgreencross/reborn-1/blob/main/open/LICENSING.md) names every project it uses.

- The platform (hardware layer, USB, update loader, installer and storage) comes from **Felucca**
  by Leo Kuroshita, Hügelton Instruments.
- The 909 and the 808 are ReBirth RB-338's, ported from **OpenRB-338** by pingw33n, with ReBirth's
  drum samples by Propellerhead Software.
- The effects and the drive come from **9W9** by athousanddetails, which is based on **ER-99** by
  Matthew Cieplak.
- The reverb is by **luchak**.
- The 303 comes from **OpenRB-338** too, and from **schwung-303**, built on Open303 by Robin Schmidt (MIT license), with
  extensions based on jc303 and dm-Rat.
- LINE, which writes the bass, is TB-3PO from **schwung-tb3po**, which is a port from the Phazerville Hemisphere Suite.
- Bluetooth uses the **Optimist** project's Bluetooth stack, by way of **fm1-base**.
- The screen's lettering was drawn for this firmware.

M-VAVE and FM-1 are trademarks of their owners, and TR-808, TR-909 and TB-303 are Roland
trademarks. ReBorn-1 is not affiliated with M-VAVE, Roland or Hügelton Instruments.
