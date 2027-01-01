# What's new

The newest version first. Install it with the [web installer](../install/); the
[manual](../manual/) covers everything in detail.

## The betas

- **The black keys light up as their drums play** (BETA 18). On STEPS, SOUND and EDIT of the 909 or the 808, each drum's black key flashes at every hit you hear, the drum you're editing too. Between its hits the drum you're editing stays dim and the others are dark, so you always see which one you're on. Muted drums don't flash. When ReBorn-1 is stopped, the lights are as before.
- **You see whether you're on the 909 or the 808** (BETA 18). In LEVEL ONE, SECOND SUMMER and SIXTEEN TEETH, a drum's screens now say 909 KICK or 808 KICK, and each machine has its own bar at the top: dark for the 909, light for the 808. MUTES shows it too.
- **No more dropouts with a send effect in SLOT C** (BETA 17.1). In BETA 17, the sound could drop out while a send effect was on in SLOT C, most of all in busy projects. One number in the sound engine wasn't set when the FM-1 started, so it depended on what was left in the memory: some FM-1s could have it after one start and not after the next. Your projects were never harmed. That number is now set at every start.
- **The battery on every screen** (BETA 17). A thin strip at the top edge shows its charge in all four skins: three cells, one for each third, or one strip without gaps while a computer powers the FM-1. Nothing on the screens moved for it.
- **Fixed** (BETA 17): the battery's reading could stay almost a third behind as it ran down.
- **Fixed** (BETA 17): under some insert effects' knobs, a long name ran into the one beside it. EMPHASIS, OVEREASY, LOW/HIGH, MF FREQ and DOWNWARD are now short there; turn the knob to see the whole name.
- **Effects keep their settings when you switch them off** (BETA 17). Turning an insert or send slot to OFF, or to another effect, used to put its knobs back to their starting values. Now they are where you left them when you come back, also after a restart if you saved. The master's DRIVE comes back with the kind of distortion it had.
- **The 303's second model is called RB-2** (BETA 17). Only the name on the screen changes: it sounds the same, and so do your projects.
- **A smoother SPECTRUM in heavy projects** (BETA 17). With many inserts and compressors on, the curve became slow and
  choppy, because the sound comes first and left it little time. Working it out and drawing it now takes much less. The sound
  is the same.
- **More power to spare** (BETA 17). The sound is shared better between the FM-1's two processors, and the sequencer, the drums, the reverb, the channels' filters and several insert effects take less work, the compressors, OTT, PHASER, CH EQ and TUBE EQ among them. The busiest drum hits are split between the two as well, so the heaviest moments ask for less. Effects that feed each other, Bus B and two effects on the whole mix are now split too. Recording all ten USB channels takes less as well: both processors share it. The distortions, the drums' DRIVE and the master are lighter too, and the code that runs all the time now sits in the FM-1's fast memory. Where BETA 16 had power to spare, the sound stays the same apart from the five effects below: what differs is tiny, mostly rounding. While a pattern plays, the highest moments come down most: a step, or the MIDI clock ReBorn-1 sends, no longer makes the effects and the mix work twice.
- **Heavy patterns can sound fuller** (BETA 17). When BETA 16 ran short of power, it cut the drums' tails short so that nothing dropped out. BETA 17 rarely has to, so a busy pattern can have more low end and louder drums than before. In one heavy pattern of ours, the 909 came out 6 dB louder. Lighter patterns sound the same. If you balanced a full mix on BETA 16, check your levels.
- **Five effects closer to what they are modelled on** (BETA 17). TUBE EQ now follows the whole circuit, so its two LOW knobs work together as they do there: turned up together they lift the deep lows and dip a little around 300 Hz. MUFF has its real tone control with the hollow middle, and SUSTAIN reaches further down. RAT, SCREAM and VCA (its attack and release) are closer too. At the same knob settings, projects that use these five sound different.
- **Lighter echoes** (BETA 17). ECHO, TAPE and BBD take less of the FM-1's power, CLIP too.
- **A broken value can't get the sound stuck** (BETA 17). If a faulty number ever reached the mix, the main output could have stayed at full level until a restart. We have not seen it happen in a public beta. ReBorn-1 now plays silence instead and starts its sound again within a moment.
- **The control page matches the FM-1** (BETA 17). Patterns are numbered 1 to 32 and the knobs have the names you see on the FM-1. The delay's PING knob, which did nothing, is now TAPE and WIDTH.
- **Screen readers hear ReBorn-1's own name** (BETA 17).
- **Full speed after M-VAVE's V16** (BETA 17). An FM-1 that has had V16 should have started ReBorn-1 about 11 % slower than one with V15. ReBorn-1 now sets the speed itself. Nothing changes on an FM-1 that already ran at full speed.
- **Stop ends a count-in from your computer too** (BETA 17). With recording and its count-in on, a Stop from the computer during the four clicks was ignored, and ReBorn-1 went on to play and record.
- **Bluetooth searches nearby no longer hold up the sound** (BETA 17). Every time a phone or computer looked for Bluetooth devices, the FM-1 waited about 0.4 thousandths of a second for it. Connecting works as before.
- **PERFORMANCE keeps nothing of the last page** (BETA 17). In WALNUT & WIRE, a thin frame around its box still showed the page you came from.
- **SCENES draws its faces cleanly** (BETA 17). In the smiley look, turning the crossfader could leave a few pixels of the last mouth on the screen.
- **The runner on STEPS is always the right one** (BETA 17). In LEVEL ONE, changing between the 909 and the 808 could leave the last one's runner on its step until the next step.
- **The 303's filter curve on SOUND draws cleanly** (BETA 17). While a note faded, a few dots of the curve could stay where they had been a moment before.
- **ATTACK turns the usual way round** (BETA 17). On the kicks, the 909's toms and the 808's clap, 0 now starts the drum at once, with the hardest hit, and 127 is the slowest swell. The middle is still the drum as recorded. ATTACK in your projects sounds as before: saved knobs, locked steps, recorded knob moves and both scenes are turned round when they load. If you ever go back to BETA 16, restore a backup made with BETA 16, or ATTACK will be the wrong way round there.
- **The 303's filter curve shows the filter** (BETA 17). It followed the loudness of the note before. Now it moves with the filter's own envelope: a note takes it up to the faint curve and it falls back from there. Turning ENV up takes that top higher and the place it falls back to lower, as on a real 303. The sound is the same as before.
- **No more hanging note on a 303** (BETA 17). With the arpeggiator on, while you record steps: holding a key, pressing PLAY and tapping another key could leave the first note sounding, also after a stop.
- **Your skin always stays** (BETA 17). After 256 changes of skin or colour with no save in between, new ones chosen while playing could be gone after a restart. ReBorn-1 now makes room for them by itself while it is silent.
- **AUTOSAVE OFF is off at once** (BETA 17). When you switched it off and pressed SAVE, the next change was still saved by itself once.
- **Silence is silence after a stop** (BETA 17). With the master's DRIVE on and a strong compressor on the mix, a tiny constant offset stayed after a stop. You could not hear it, but the FM-1 took it for sound: saving could wait a few seconds longer than it had to, and old echoes were not cleared away.
- **No tick in a USB recording when you choose a skin** (BETA 17). ReBorn-1 keeps your choice at once, and for about a thousandth of a second it sent the computer nothing.
- **Knobs point where they should** (BETA 17). On a new page, a knob could keep the pointer of the one drawn there before, if the two stood within half a degree of each other.
- **No more mixed screens** (BETA 17). In a heavy project, opening another page or letting go of a step while the screen was still being drawn could show parts of both pages for a moment.
- **One press brings everything back** (BETA 16). Hold HOME and press SEL, on any screen. The effects you left on, the filter,
  every mute and solo, a FILL and a held arpeggio let go together. With QUANTISE on it happens as the next bar starts. To end
  the solos only, hold SAVE and press SEL (it was SEL and HOME).
- **LIVE's knobs play both basses** (BETA 16). KNOB 1 is the 303A's cutoff and KNOB 4 the 303B's, also with HOME held. The
  filter over everything is SELECT, as before. The tempo is HOME and SELECT, and HOME and ALGORITHM is the swing.
- **An effect keeps its knobs while you hold it** (BETA 16). Hold FX, press an effect and let go of FX: PUNCH-INS stays until
  you lift your finger, so the other hand can turn the knobs. KNOB 4 there is now ECHO, the delay's feedback, and goes back
  when you let go.
- **Fewer accidents on stage** (BETA 16). A solo key you hold ends when you let go. PRESETS on LIVE says where it will go before
  it goes. A scene you kept is only replaced if you hold its key for half a second. Effects you left on blink. MUTES always
  opens in MUTE.
- **Hold LFO to mute while you write drums** (BETA 16). The screen now shows which black keys are MUTE, FILL, SOLO and TAP.
- **Fixed** (BETA 16): a held step's value stayed on the screen for a moment after you let go, and was wrong there (1 %, 1 or -24). It goes
  with the step now.
- **Fixed** (BETA 16): the picture of the filter shows the filter you hear, also when a scene or an effect sets it. After a fade back to
  SCENE A it used to show the knob.
- **Fixed** (BETA 16): PUMP ducks to the kick when it is muted, or when another part is soloed, as the manual says.
  A project with PUMP up and the kick muted will sound different.
- **Fixed** (BETA 16): a part muted while a beat repeats is silent at once. The repeat used to play it on.
- **Steadier on an outside MIDI clock** (BETA 15). The steps stay even when the clock comes in unevenly; they play a few
  milliseconds behind it, always by about the same amount.
- **CLIP no longer hisses** on quiet, low notes that fade out (BETA 15).
- **Step recording.** Stop, press REC on STEPS, and enter a melody one note at a time on the keys, laid out as a piano. Then
  press PLAY. SEL leaves a rest, KNOB 1 goes to another step, KNOB 2 sets how long the notes are, and with SAVE held a note
  lasts as long as you hold its key. On the 909 and the 808 the black keys enter the drums, several at once if you like.
- **Live recording on every machine, in three modes.** Hold REC and press PLAY, and play drums or a 303 along with the pattern.
  Hold REC to choose the mode: NORMAL is a new take, OVERDUB keeps what was there, ADD only fills empty steps. What you play
  goes to the nearest step. Turn QUANTIZE off and it stays exactly where you played it. Before, a note played a little early
  landed one step too soon.
- **Erase while it plays.** Hold REC and a drum's black key, and its hits go as the pattern passes. REC and SEL erase the
  whole part.
- **More ways to record,** under REC's knobs: white keys that play a drum at sixteen velocities, or as rolls of up to eight
  hits a step, a count-in, and knob moves on steps with a note only.
- **The step keys work as on the classic drum machines.** Tap a step and it plays, its key lit dimly. Tap it again and it is
  accented, its key fully lit. Tap it once more and it's off. The accent is that drum's alone, on the 909 and the 808, and the
  303s work the same way. ENV held and a step still accents every drum on it. The control page's steps do the same.
- **An arpeggiator for each 303.** Choose a 303, press ARP and hold a key. It plays the notes of a chord one by one, in 22 orders,
  up to four octaves, from whole notes to 1/32 triplets, in time with the pattern. It can accent, slide, leave notes out and
  play uneven rhythms. SEL keeps it going when you let go. It plays from the keys, from MIDI, or by itself from the notes of
  the pattern (ARP at STEPS), and REC writes it into the pattern.
- **47 scales, and 8 of your own.** Press ARP again for SCALE. Every key you press there goes into the scale or comes out of it.
  LINE has the same scales now. LINE is the third press of ARP.
- **Let go of every effect with one press.** On PUNCH-INS, SEL ends all the effects you left on at the same moment and opens the
  filter. From any other screen, hold FX and press SEL. The light of FX blinks while something is left on. DROP and BUILD come
  back at once then, not at the next bar.
- **SELECT is the filter, on every screen.** It stops at OFF for a moment as you pass it. Turn it with FX held and it springs back
  to OFF when you let go of FX. The swing is on EDIT, and on HOME with ALGORITHM since BETA 16.
- **Fixed:** an effect started on the control page, and then on the FM-1 for other parts while it was still on, could leave the
  first parts changed (KILL MID left the 303s without their middle).
- **Fixed:** HOME let go while another button was down could leave its pattern card on the screen.
- **Fixed: a mute stays until you take it off, also while a song plays.** Each bar of the song used to undo the mutes you had
  made by hand, on the FM-1 and on the control page. The song's own silent bars are still silent.
- **A new zero in WALNUT & WIRE.** On the LED displays it is now cut from bars like the other digits, and still has no bar
  across the middle, so you can't take it for an 8. In the lettering a slanting gap cuts it, so you can't take it for an O.
- **Four skins.** WALNUT & WIRE has company: **LEVEL ONE**, a platform game in sixteen colours, dark or light; **SECOND
  SUMMER**, one big smiley; and **SIXTEEN TEETH**, grins, teeth and eyes. Each has its own start-up screen, and they all
  work with the same keys. Hold GLO: black keys 1 to 4 choose the skin, the white keys its colour, black key 5 turns LEVEL
  ONE light or dark. SETUP's SKIN and COLOUR do the same.
- **Fixed: the skin you chose is still there after switching off.** It is kept the moment you choose it, with each skin's own
  colour, also while a pattern plays and with AUTOSAVE off.
- **Fixed: the start-up screens of all four skins move smoothly.** They are drawn several times faster.
- **The MIDI port is called ReBorn-1 for everyone.** Computers remember a device's old name, so an FM-1 that ran X0X before
  could still show up as X0X FM-1. It now introduces itself as a new device. If your DAW had it chosen, choose it once more.
- **Fixed:** a knob turned while recording could, very rarely, be recorded as something else when its lane had just been cleared.
- **A completely new look: WALNUT & WIRE.** Four machines in a wooden rack, each with its own front, big pictures and big
  letters, and LED digits you can read from a distance. It replaces the interface you know and the five others.
  - **HOME shows the whole rack** and plays it: the white keys are the patterns, the black keys mute and solo.
  - **Each button opens one thing**, and a second press the next: SEQ the steps, ENV the sound, EDIT length and copying, ARP
    the bass writer, LFO the mixer, FX the effects, SEL mutes and scenes, GLO the settings. Hold a button to look, let go
    and you're back.
  - **Drums are chosen with the black keys, 303 notes are set by holding a step** and turning KNOB 1. The first four knobs of
    a held step are what you need most, the rest is one press of SEL away.
  - **Every key is an effect** on FX: a picture of each on the screen, time on the black keys, tone on the white ones.
  - **Sends are cables.** WIRES shows the back of the rack, and a cable grows from a part to an effect as you turn it up.
  - **The parts are in the order of the rack**: 303A, 303B, 808, 909, on ALGORITHM, the mutes, the solos and the mixer.
  - **Any button held for a moment explains itself** on a card with pictures.
  - DIGITS in the settings chooses the colour of the lights: red, green, blue, amber or white.
  - Your project loads as it was. Everything that was there is still there, but nearly every key has moved: see the
    [manual](../manual/).
- **The 909's ACCENT has its knob back**, beside VELOCITY, on the last set of a drum's SOUND.
- **The break player is gone.** The 909, the 808 and the two 303s stay, each with more room on the screen. Your project loads as it was, without the break. The knobs the break had recorded give
  their room back to the other parts. Over USB there are ten channels now: channel 11 was the break, and the others
  stay where they were. If your DAW still shows eleven, unplug the FM-1, plug it in again and restart the DAW.
- **The number 0 is easy to read.** It's an open ring, and no longer looks like an 8.
- **ATTACK is easy to hear** on the kicks, the 909's toms and the 808's clap. Down, the hit swells in. Up, it stands out from
  the rest of the drum. The middle sounds as before.
- **The mixer's DRIVE really distorts**, on every channel and every effect's return. At 0 nothing changes. Projects that
  already have some will sound more driven.
- **EQ and PUMP stop at their lowest value**, -15.0 dB and 0 dB.
- **Much more at once without a break in the sound.** The FM-1's two processor cores now share the effects, the inserts
  and the recording's channels evenly. The sound itself is the same.
- **A Bluetooth clock's first beat is on time.** It could come up to 33 ms behind the rest.
- **A bad moment on Bluetooth doesn't stop the beat.** When clock ticks come late, all at once or not at all for a
  moment, the FM-1 keeps playing at the clock's tempo and stays in its place in the pattern. If the clock goes away
  without a Stop, it plays on for about a second.
- **Press PLAY whenever you like, also during a save.** The start could lose its first few milliseconds. Now the sound
  comes first, and what is left of the save waits until you stop.
- **A recording over USB stays in time after a save.** It slipped by about 4 ms, and a start right after a save could
  have short holes.
- The [control page](https://reborn.greencross.art/control/) can edit the song, shows the levels and has PERFORM's pads.
- REVERB TONE and DECAY glide when they are set in one jump, from a computer or a step's lock.
- **Knobs turn without clicks.** The mixer, the master, the reverb, the delay, the effects and the drums used to click
  when you turned them while something played. Each one now glides.
- **Mutes are at once.** They act as you press the key, not when you let go, and what is sounding stops with them.
- **0.1 dB steps** wherever a value is in dB: the levels, every EQ, and the master's THRESH, MAKEUP and PUMP. A slow turn
  moves by 0.1, a quick one still crosses the range. A step's own lock keeps the coarser steps.
- **A stray click of PRESETS can't take your pattern away.** It sits next to the four knobs. On the mixer and the effects it now
  does nothing unless you hold HOME, and on a part's screen the first click only says what the next one will do. When
  parts were on different patterns, it says which. An empty pattern can't be pasted over one with notes.
- **No low end in the reverb.** Every reverb now has a steep high-pass before it, at 120 Hz. On the main reverb it's
  LOW CUT on the REVERB screen. Projects that had the old 150 Hz setting move to 120.
- **An EQ for the delay.** DELAY has LOW, MID and HIGH for the echoes, on its third set of knobs.
- **Velocity for every step**, on the 909, the 808 and both 303s. Press SEQ, hold a step and turn KNOB 1 (on a 303, press SEL
  first): 1 to 127, and 88 is a step as it was. Patterns you already have sound the same.
- **DECAY goes down to a tick.** All the way down, the 909's closed hat lasts 1 ms (it was 85), and every other drum
  gets short too. The upper part of the knob is as it was.
- The 303's SLIDE and ACCENT DECAY also work on the RB-1 model, where they did nothing.
- The master's DRIVE works as soon as you turn it up. It did nothing until you chose a type in the list.
- The EQ shows its gain in dB.
- **Bluetooth MIDI.** Notes, clock and CCs without a cable, and the rack page over Bluetooth. GLO > BLUETOOTH turns it
  off. It has worked with a Mac, an iPhone and an iPad.
- **The controls answer sooner** when a lot is playing, above all while the computer records.
- **A clock that begins a moment after Start** no longer puts X0X a step ahead of the sender.
- A step 1 that plays early (micro-timing) follows its condition: with 1:2 it could play on the wrong passes.
- FACTORY RESET clears old echoes, mutes and solos.
- With a step held, the large readout shows that step's own value.
- **A length for each drum.** On the 909's or the 808's SEQ, choose a drum and turn KNOB 3: 1 to 64 steps of its
  own, such as a hat of 15 over a kick of 16. AS 909 or AS 808 means it follows the machine's LENGTH, as before.
- **Solo.** Hold SEL and press white key 1 to 5 to solo a part on any screen, or a drum's black key on the 909 or
  808 to solo that drum. SEL + HOME ends every solo. HOME and PARTS show an M and an S for each part. HOME + black
  keys 1 to 4 now also mute the parts on the 303s' and the FX screens.
- **The 808 and the 909 are ReBirth's now**: its samples and the way it plays them, ported from
  OpenRB-338 as the 303 was. Every knob ReBirth has does what it does there.
- **Saving with a USB recording open no longer restarts the FM-1.** It could hang for some seconds and lose the
  save when the computer had the audio open.
- **Recording over USB costs far less**: 5 to 15 % of the processor where it took 18 to 25 %. A moment that is too
  busy no longer costs 11 ms of sound, and heavy patterns record without tiny repeats.
- Under a very heavy load the drums' tails get shorter before anything breaks up.
- **A new project starts clean**: the master compressor, the pump, the 303s' drive and every effect are off. A
  project you have saved keeps its own settings.
- **A harder hit is never quieter.** With the compressor on, the limiter held a hard kick's body down for its
  attack alone. It lets go sooner now, rounds off the attack, and an accent no longer pumps the mix deeper.
- GLO > ABOUT shows the version.
- **The kicks and the toms are mono**, on both sides alike, and have no PAN.
- The snare's DECAY shortens its noise with the drum, on both machines. It cuts the sound's length and leaves its
  hit as loud, as DECAY does on the claps, the cymbals, and the 808's toms, rimshot, cowbell and closed hat.
- The 808's cymbal has a TONE.
- The master compressor turns a sound in the middle down no more than one panned hard to a side, so a kick is
  as loud and punchy in the middle.
- The separate USB channels (basses, 808, 909, effects) leave 15 dB of room, so accented drums don't clip there.
  They no longer change with GLO > OUTPUT.
- When you stop, the delay's echoes fade out in a third of a second. The compressor used to let go and lift them
  to near full level. GLO > STOP ECHOES: RING lets them ring on, without the lift.
- Everything was played at random for hours in the simulator, and what that found is fixed: notes, effects and
  mutes that stayed on when their key was let go on another screen; notes that droned after a stop during a
  repeat; p-locks and filters left at the wrong place; a song recorded but not saved; MIDI's lowest note.
- PERFORM: FREEZE and REVERSE follow KNOB 1 while held, KNOB 2 is the resonance of LPF, HPF and BAND, and
  effects held together let go one by one.
- An accented drum is louder again: the limiter used to hold it down after its attack.
- The EP3 echo no longer crackles at its longest time, and the BBD no longer breaks up when it is driven hard.
- A drum machine's PAN in MIX leaves its kick and toms in the middle.
- An effect's list shows only the knobs its model has, and FX's names its REVERB and DELAY.
- An autosave no longer interrupts the USB audio: the recording runs on without a gap, in time and in tune.
- The two 303s now go to whichever processor core has less to do, so busy patterns leave more headroom. The
  sound is the same.
- A knob no longer stays at a p-lock's value when you clear its last p-lock while playing, or stop right after
  a hit that plays early.
- GLO > OUT PHASE: FLIP R turns the right side of the headphones and line out upside down.
- Projects and scenes from before load with the drum knobs at the new factory mix, because the knobs mean
  something else now. Your drum levels stay as far over or under it as they were, and the sends, Drive, Dist, the
  other pans, the patterns and the rest stay as they are.

## 1.2.0 · 1 November 2026

- Tap tempo. Hold HOME and tap SEQ in time, from any screen, playing or stopped. From the third tap
  in a row it sets the tempo and follows the last four taps; playing, each tap also puts the beat on
  your tap. One or two stray taps change nothing. Thanks @TomPeak.
- MIDI CC in and out. A controller turns X0X's knobs: each part on its own channel, the mixer, the
  effects and the master on MIX MIDI CH (1). The map is fixed and matches CTL-1's, so CTL-1 plays
  X0X as it comes. GLO > CC OUT sends the knobs you turn (KNOBS), or also what knob motion and p-locks
  play (ALL), never at the cost of a note. Section 16 of the manual has the map.
- A new reverb, ROOM: smoother and wider, with less fizz on low tails such as a tom's. It replaces the
  old one; your DECAY and TONE settings carry over. Thanks @luchak.
- PING WIDTH (FX, in SEL's list) sets how far apart ping-pong's echoes sit: 0 is off, 127 hard left
  and right, and between, closer together. A new project starts at 20. It replaces the PING-PONG
  switch. Thanks @luchak.
- Turning SWING while playing no longer pushes parts off the beat, and a random or reverse 303 with
  swing stays on its grid. Thanks @luchak.
- A BD's pan motion in a project from before 9 October now stays on the pan when it loads, instead of
  moving to the reverb send. Thanks @luchak.
- The 303, 909 and 808 use less of the processor for exactly the same sound, after Optimist's
  speed-ups (henri): the busiest test pattern's peak went from 102% to 99%.
- The installer takes M-VAVE's stock firmware V16 as well as V15.
- The emulator and the site's pages work with a screen reader and the keyboard.
- Releases are now built and signed on GitHub, so the Firmware Hub can check where a package came
  from. Thanks @keremimo.

## 1.1.0 · 15 October 2026

- X0X works with a screen reader. Plug the FM-1 into a computer and open the
  [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) in Chrome or Edge. It reads out
  what the screen shows: each page and its knobs, a knob's value as you turn it, list rows with their
  place, help cards, questions, steps you put on or off, play and stop, and every message, in words
  ("bass drum tune 37"). It can speak with its own voice or pass the words to your own screen reader
  (VoiceOver, NVDA, JAWS). The FM-1 stays silent until the page connects, so a DAW never sees it.

## 1.0.9 · 15 October 2026

- A new [backup page](../backup/) saves your project to a file and puts it back, so you can keep several
  projects or try another firmware and come back. The FM-1 asks before a restore replaces anything.
  Break loops aren't included; load them again from their WAVs.
- The break has a filter. Press EDIT on the break and turn SELECT to SOUND. Turn FILTER left for a
  low-pass and right for a high-pass; the middle is off. A high-pass leaves a loop's hats under your own
  kick and snare.
- X0X runs the processor at 1.38 / 1.60V, the voltages M-VAVE's own firmware uses. Some FM-1s crashed
  with both cores at the lower voltages custom firmware inherited. GLO > PERFORMANCE shows them.
- After a crash, GLO > PERFORMANCE keeps its numbers in red until you switch off, so you can photograph
  them.
- A save cut off by switching off loads the save before it, instead of an empty project.

## 1.0.8 · 14 October 2026

- Hold ENV and turn a knob to put it back to its default.
- In safe mode, hold OCT- and OCT+ for 5 seconds to reach the update mode.
- GLO > 2ND CORE says AT THE NEXT POWER-ON when you change it.

## 1.0.7 · 14 October 2026

- GLO > 2ND CORE turns the second core on or off from the next start. It's on by default. If X0X
  crashes with both cores running, it turns the second core off by itself and carries on with one. After
  a crash while starting, it starts on one core, once.
- X0X raises one of the processor's supplies from 1.40V to 1.50V when it starts. At 1.40V, some FM-1s
  misread their memory when both cores are busy, and crash.
- Thanks to the testers who measured their FM-1s, and to Jangada and Melodee for theirs.

## 1.0.6 · 11 October 2026

- The 303s have free play. Press SEQ, turn SELECT to the KEYS page and set FREE PLAY to ON. The keys
  play the 303 on every 303 screen without writing anything, so you can try lines and shape the sound
  first; REC still records.
- The song plays from the SONG screen. Press PLAY there and the song plays from the selected bar, and
  keeps playing wherever you go. PLAY anywhere else plays the patterns. The MODE setting is gone.
- Set GLO > USB AUDIO to FULL to keep USB audio at full level whatever the MASTER knob says, so you can
  record over the cable with the speaker turned down. FOLLOWS KNOB is the default and works as before.
- GLO is in sections: MIDI, AUDIO, KEYS AND SCREEN, PROJECT, SYSTEM.

## 1.0.5 · 10 October 2026

- X0X checks the second processor core more sharply. On an FM-1 whose second core misreads, it now also
  catches the one misread 1.0.4 could miss, and carries on with one core. Nothing changes on an FM-1
  whose cores both work.

## 1.0.4 · 10 October 2026

- On FM-1s whose second processor core doesn't work reliably, X0X notices and carries on with one core,
  instead of clicking or stopping in the middle of an update. GLO > PERFORMANCE says 2 CORES, or
  1 CORE: BAD READS on such a unit. Thanks to Jangada's maintainer for the measurements and the fixes.
- A crash on the second core no longer freezes the FM-1.

## 1.0.3 · 10 October 2026

- GLO > BATTERY shows the battery's charge: FULL, 2/3, 1/3 or EMPTY, or USB POWER while a computer powers
  the FM-1.

## 1.0.2 · 10 October 2026

- Probability cycles count from the first pass again when the 909 changes pattern, as the other parts
  already did. Switch patterns and a 1:4 step plays on the new pattern's first bar.

## 1.0.1 · 10 October 2026

- A step's probability can be a cycle. Hold a step and turn SELECT down past 5% for 1:2, 2:2, 1:3 … 8:8.
  A step at 1:4 plays on the first of every four passes of its pattern, 2:4 on the second.

![The 909 grid with OH selected; the top line says STEP 15: 1:4. The OH P-LOCK STEP 15 knobs: DECAY 97, TUNE 64.](img/new/1.0.1-cycle.png "STEP 15: 1:4, the open hat on the first of every four passes")

## 1.0 · 10 October 2026

### Highlights
- X0X uses both of the FM-1's processor cores, so there are no dropouts, even on the most complex patterns. The busiest test pattern went from about 115% to 68% load. Thanks @keremimo (Melodee)
- Navigation is simpler. HOME is for the pattern and song, SEQ for the selected part's steps, EDIT for its sound. Press a button again, or turn SELECT, for the next page.
- Screens are clearer. Each knob row says whose knobs they are, a hint line shows what the keys do, holding any button explains it, and labels are clearer throughout.
- Each part has up to 64 steps, and there are 32 patterns.
- A step can have p-locks and a probability. On EDIT, hold a step and turn a knob for a p-lock. Hold a step and turn SELECT for its probability.
- The drums have a mixer with per-track mutes, sends and hit meters.
- A new break tool loads and manages your own loops from the browser (BR1, BR2…).

![HOME: a line of steps for each part, 909, 808, 303A, 303B and BRK, and a row of pattern slots. PERFORM: TEMPO 125 bpm, SWING 50%, FILTER OFF, PUMP 4.0 dB.](img/new/1.0-home.png "HOME: a line per part in every pattern with notes")
![303A on SEQ: the notes on the piano roll, one long note where two are tied. The P1 SEQUENCE knobs: LENGTH 16 st, RATE 1/16, DIRECTION FWD, TRANSP 0 st.](img/new/1.0-303-steps.png "The 303's steps on SEQ, two ties as one long note")
![The 909 with BD's step 5 held: BD P-LOCK STEP 5 (1/2), TUNE 54 marked as locked, ATTACK 13, DECAY 80, P.DPTH 0.](img/new/1.0-plock.png "A p-lock: the kick's own TUNE on step 5")
![The 909 grid with OH selected; the top line says STEP 3: 50%. The OH P-LOCK STEP 3 knobs: DECAY 97, TUNE 64.](img/new/1.0-probability.png "Probability: STEP 3 at 50%")
![MIX: 909: a meter and a fader for each track, BD to RD, OH selected. The 909 MIX: OH knobs: LEVEL 60, PAN C, REV 0, DLY 0.](img/new/1.0-drum-mixer.png "The 909 mixer, its meters lit by a hit")
![The MIX screen: the output's waveform pumping, COMP -12dB, PUMP 4.0dB, AUDIO LOAD 3%. The MASTER knobs: DRIVE 41, COMP 75%, PUMP 4.0 dB, FILTER OFF.](img/new/1.0-master.png "MASTER: the output level, the pump at work")
![The SONG screen: bar 1 plays P1 on every part, with x4 beside it; bar 2 P2, bar 3 P5, bar 4 END. The REPEAT knob reads x4.](img/new/1.0-song-repeat.png "The song, bar 1 played four times")

### Sequencing
- 303 note entry is new. REC turns the keys into a keyboard, and ties show as one long note. Hold a step and press OCT to move it an octave.
- Hold SAVE and press a white key to copy and paste a whole pattern.
- Song bars can repeat, ×1 to ×8.
- A break step can have its own slice. Hold the step and press black keys 1–8.
- The break's COMPLEXITY now eases ROLL and FILL in gently.

### Sound and mix
- Both kicks have reverb and delay sends.
- The 909 snare has DECAY.
- The master has one-knob COMP and FILTER, and the MASTER page shows the output level.
- The factory reverb is calmer.
- OUTPUT LOUD is for quiet headphones.
- The 808's hats always choke like the 909's. The CHOKE setting is gone.

### MIDI
- Each part has a MIDI channel, in and out, or OFF.
- The tempo readout is steady when following an external clock.

### Feel and fixes
- Knobs no longer miss or double clicks, and small turns are exact.
- Key lights have two brightness levels. A chosen key is bright, an available one dim.
- Saving waits until you stop, so the audio never cuts out.
- B CHANCE works without PHRASE.
- CLEAR PATTERN no longer leaves a bar showing on HOME.
- The keys no longer trigger steps or slices on the MASTER and FX screens.

Projects saved with 0.10 load as they were.

## Earlier versions

<details><summary>0.10.3-beta · 8 October 2026</summary>

- PLAY is green. It uses its green light, and turns red only while recording (REC on). Its glow is green too.

</details>

<details><summary>0.10.2-beta · 8 October 2026</summary>

- The buttons can be read in the dark. The buttons that aren't lit now glow dimly, so their labels can be read on the black FM-1. The KEY LIGHTS setting is now LIGHTS. ON shows the key lights and the glow, KEYS shows the key lights only, and OFF neither. ON is the default, and a saved "on" becomes ON.
- The performance page also reports how deep the interrupts' stack has gone.

</details>

<details><summary>0.10.1-beta · 6 October 2026</summary>

- Turning volume, pan or the sends quickly no longer zippers. Part volume, pan and sends, the master volume and every drum voice's pan now glide over about 10 ms instead of jumping.

</details>

<details><summary>0.10-beta · 6 October 2026</summary>

- This fixes the brightness freeze. Setting BRIGHTNESS low could freeze the FM-1, and it then stayed stuck at the boot screen (dim, no input) even after reinstalling. The setting is gone, a saved value is ignored, and the screen is always at full brightness. If your FM-1 is stuck, install 0.10-beta from the web installer.
- X0X is stereo. Every part has a PAN on its SENDS page or on MIX > PANS, and so does every 909 voice and 808 track (the last setting on its page). With everything centred it sounds exactly as before.
- The reverb is stereo, and the delay can ping-pong. The ping-pong delay is PING on the FX TAPE page; delay times over one second stay centred.
- TRS MIDI IN takes notes, clock and transport from the TRS jack, the same as over USB.

</details>

<details><summary>0.9-beta · 5 October 2026</summary>

- Over USB, the FM-1 shows up on a computer as a 44.1 kHz audio input ("X0X FM-1"), with no driver. It is resampled to the computer's USB clock, so live monitoring (an AU host, a DAW) doesn't drift or drop out.
- USB MIDI clock and transport are fixed. Clock, Start, Stop and Continue sent over USB were ignored; X0X now follows a DAW's clock and transport.
- Busy patterns drop out less. Audio renders in 11.6 ms blocks, so a heavy step no longer overruns. This adds 5.8 ms of latency.
- 808 voices stop once their tail is 60 dB under the hit, saving CPU without changing what you hear.
- On the 303, holding a step no longer toggles it; only a tap does. Holding or editing a step follows KEY SOUND like the drum keys, so it's silent while the pattern plays.
- On TB-3PO, the GENERATE and SCALE knobs no longer rewrite the line. They set up the next OCT+ (new line) or OCT- (mutate). The screen marks changed settings with a star.

</details>

<details><summary>0.8-beta · 5 October 2026</summary>

- Fast knob turns count. A quick flick no longer gets lost, because the encoder decoder keeps up with skipped states.
- X0X has an overload guard. When the FM-1 nears its CPU limit, the 303s drop oversampling and the 808's tails end sooner instead of dropping out. GUARD shows next to the audio load, and the performance page counts how often it engaged.
- The screen tears less. The display runs at 60 MHz, the main area sends only what changed, and both halves change together. Some tearing remains, because the FM-1 has no tearing-sync line.

</details>

<details><summary>0.7-beta · 5 October 2026</summary>

- Knobs accelerate by speed. Turn slowly for single steps, quickly to sweep; a fast half turn covers the whole range.
- GLO > BRIGHTNESS sets the screen's brightness, 1 to 8.
- tools/upload_breaks.py no longer crashes when given more loops than fit, and retries a write the USB link lost.

</details>

<details><summary>0.6-beta · 5 October 2026</summary>

- Knobs and LEDs keep up under load. The key/knob/LED matrix scan now keeps its rhythm while the audio renders. Fast knob turns no longer lose their steps, and the LEDs no longer flicker with the audio load. (Found on the first hardware run.)

</details>

<details><summary>0.5-beta · 5 October 2026</summary>

- Hold HOME and press REC to undo, or PLAY to redo, up to 32 steps. Undo covers sounds, patterns, the song and knob motion, CLEAR PATTERN and FACTORY RESET included. The screen says what was undone.
- GLO > AUTOSAVE is on by default. While stopped, changes save themselves after 4 s of quiet. Saves now write only what changed.
- Hold any button for a second and a help card shows what it does on the current screen, with its combinations.
- After two failed starts, X0X starts in safe mode with no sound and USB on, so the web installer can always reach it. It used to drop into the chip's update mode, which no installer can see. PLAY tries again.
- After a crash, the next start says so and shows where.
- The web installer can put M-VAVE's stock firmware (FM-1 V15) back.
- The browser version can load your own breaks.

</details>

<details><summary>0.4-beta · 4 October 2026</summary>

- Black drum keys select silently while the pattern plays. They still sound when stopped and with REC on. This is the new GLO > KEY SOUND, STOPPED by default; ALWAYS keeps the old behaviour.
- The 303 lines start empty, like the drums. A fresh FM-1 (or FACTORY RESET) no longer plays two generated lines. OCT+ on TB-3PO writes one. Saved projects are unchanged.
- A delay division longer than the 2 s line (1/2. below 90 BPM, 1/2 below 60) now halves and stays on the beat instead of being cut off the grid.
- GLO > ABOUT shows the real version (every release said 0.1).
- X0X runs in the browser, at https://charlesvestal.github.io/fm1-x0x/emu/
- The manual's Troubleshooting section is new. It explains how to recover an FM-1 that won't start, from a Mac.

</details>

<details><summary>0.3-beta · 4 October 2026</summary>

- X0X no longer crashes on hardware with the "X0X CRASH" screen soon after start. A divide-by-zero trap fired in the master limiter. The trap is off and the divide is clamped.
- It includes the PERFORMANCE screen and PERF TEST in the GLO menu from 0.2-beta.

</details>

<details><summary>0.2-beta · 4 October 2026</summary>

It still has not run on a real FM-1. This build measures itself, so the first install tells us what the FM-1 can do. Installing is at your own risk; M-VAVE's updater (M-UPGRADE) puts the official firmware back.

Please run the performance test. Open GLO > PERFORMANCE, then SEL > RUN PERF TEST. It plays three built-in patterns for about 15 seconds, puts your project back as it was, and shows a table. A photo of that screen is the most useful thing you can send.

- Install: https://charlesvestal.github.io/fm1-x0x/install/
- Manual: https://charlesvestal.github.io/fm1-x0x/manual/

Changes since 0.1-beta:
- The PERFORMANCE page shows the clock, audio load and peak, dropouts, and each part's share of the CPU. It has RUN PERF TEST.
- A new big-beat factory mix has the break up front, the 909 kick under it, RAT 303s into tape delay, and a pumping master.
- The kick no longer clicks. The 909 kick's attack is back to 9W9's, the pump eases in, and there's a look-ahead limiter.
- The engines are cheaper. Silent parts are skipped, the master is lighter, tanh is faster, and the RAT clipper has no square roots or divides.
- The manual is rewritten in plain sentences, with a Getting started tour.

</details>

<details><summary>0.1-beta · 4 October 2026</summary>

First public build. It has not yet run on a real FM-1, so the first people to install it are the first test. Installing is at your own risk; M-VAVE's updater (M-UPGRADE) puts the official firmware back.

- Install: https://charlesvestal.github.io/fm1-x0x/install/ (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py x0x-0.1-beta.fwsc` with the file below.
- Manual: https://charlesvestal.github.io/fm1-x0x/manual/

What's in it:
- A 909 (from 9W9 / ER-99) and an 808 (from 8W8), eleven tracks each
- Two 303s (from schwung-303 / Open303), each with a TB-3PO line generator
- A breakbeat generator (from BB Gen); load your own breaks with `tools/upload_breaks.py`
- 16 patterns, each part on its own pattern; a song mode; recorded knob moves
- Reverb and tape delay sends on every part; a master compressor with kick-keyed pump, a filter and a limiter
- A big-beat factory mix

</details>

