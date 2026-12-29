# SPDX-License-Identifier: GPL-3.0-only
# The guided bug test's cards, first half. A step is one action, written as run.py's header explains; NOTE is an action
# the simulator can't do. The guide is one walk: every card starts where the one before it ended.
from cards import S, C, NOTE

S("Start clean", "#e9e9ea")
C("power", "Switching on", [NOTE("Switch the FM-1 off, wait three seconds, and switch it on again.", "power")],
  "The start-up animation runs smoothly to its end. Then a normal screen appears, with no red screen and no noise.")
C("rack", "The normal interface (RACK)", ["GLO+w6"],
  "You see the 909's faceplate. If another interface was on, the top line says INTERFACE: RACK. This guide uses RACK until the Interfaces section near the end.", pre="GLO+w5")
C("reset", "FACTORY RESET", ["GLO", "SELECT:FACTORY RESET", "SEL", "SEL", "HOME"],
  "It asks first. After the second SEL it says FACTORY SOUND + PATTERNS. Every pattern is empty and every effect is off, so the pictures from here on match your screen.",
  warn="This clears the project that's on your FM-1. The newest backup is from 25 December, 13:46. If you've changed anything since then, ask Claude for a new backup first.")
C("save1", "SAVE button", ["SAVE"], "The top line says SAVED, and the small dot at the top right goes away.")

S("Buttons and knobs", "#e9e9ea")
C("beat", "Write a first beat and play it", ["b1", "w1,w5,w9,w13", "PLAY"],
  "You hear the bass drum when you choose it. The four keys light up. PLAY starts a steady kick, and the light runs along the 16 white keys in time.")
C("master", "MASTER volume", ["MASTER<>"], "The volume goes smoothly from silent to loud, with no crackle or jumps.")
C("stepoff", "Take a hit off and put it back", ["w5", "w5"], "The first press takes the second kick away and its light goes out. The second press brings both back.")
C("playstop", "PLAY and STOP", ["PLAY", "PLAY"], "The beat stops at once without a click. Then it starts again from step 1.")
C("tempo", "Tempo", ["HOME+SELECT<>"], "The tempo shows large on the screen and the beat follows it right away.")
C("taptempo", "Tap tempo", ["HOME+SEQ*5"], "From the third tap the tempo follows your tapping, and the beat lands on your taps.", )
C("tempoback", "Set the tempo back", ["HOME+SELECT=125"], "The tempo reads 125 again.")
C("algo", "ALGORITHM chooses the part", ["ALGO=808", "ALGO=303A", "ALGO=303B", "ALGO=909"],
  "One click for each part. Each has its own faceplate and colour, and the kick plays on without a gap.")
C("readout", "Turning a knob slowly and fast", ["K1>1", "K1<>"],
  "One slow click moves the value by 1. A fast turn moves it in big steps. The value shows in large type, and the kick's tuning follows with no clicks.")
C("default", "Put a knob back to its default", ["K1>10", "ENV+K1>1"], "The second step puts TUNE back to exactly 64.")
C("pages", "Pages of a screen", ["EDIT", "SELECT<1"], "Pressing EDIT again shows the next page. SELECT goes back to the first one.")
C("peek", "Look at another screen without leaving", ["SEQ~1.5", "LISTEN 1"], "While you hold SEQ you see the steps grid. When you let go you're back on the 909's sound.")
C("help", "What does this button do?", ["GLO+SAVE", "GLO+FX"], "A card explains each button while you hold it. Nothing gets saved and no screen opens.")
C("help2", "Help card by holding one button", ["OCT+~1.5", "LISTEN 1"], "After about a second a card explains OCT+. When you let go it closes, and the steps don't move.")
C("list", "Everything on the screen as a list", ["SEL", "SELECT>2", "ALGO<>", "HOME"], "SEL opens the list. SELECT moves down it, ALGORITHM changes the value on the lit row, and HOME closes it.")
C("ask", "A question, answered with no", ["SAVE+REC", "HOME"], "It asks CLEAR 909 IN THIS PATTERN? HOME says CANCELLED, and the kick is still there.")
C("undo", "Undo", ["LISTEN 3", "w3", "LISTEN 3", "HOME+REC"], "Step 3 gets a kick, and undo takes it off again. The top line says what it undid.")
C("redo", "Redo", ["HOME+PLAY", "HOME+REC"], "Redo brings the kick on step 3 back. The last undo takes it off again. The music never stops.")

DR9 = [("Snare", "SD"), ("Low tom", "LT"), ("Mid tom", "MT"), ("High tom", "HT"), ("Rim shot", "RS"), ("Clap", "CP"), ("Closed hat", "CH"), ("Open hat", "OH"), ("Crash", "CR"), ("Ride", "RD")]
S("909 drums", "#ff9322")
C("909-bd", "909 bass drum: its knobs", ["K*<>", "SELECT>1", "K*<>", "SELECT<1"], "Every knob changes the kick the way its name says. DECAY far left leaves a very short thump. No clicks while you turn.")
for i, (n, s) in enumerate(DR9, 2):
    C("909-" + s.lower(), f"909 {n.lower()}: play it and turn its knobs", [f"b{i}", "w3,w11", "K*<>", "w3,w11"],
      f"The {n.lower()} plays on steps 3 and 11. Every knob changes only this drum. The last step takes the two hits off again.")
C("909-choke", "The closed hat cuts off the open hat", ["b9", "w3,w11", "b8", "w4,w12", "LISTEN 3", "w4,w12", "b9", "w3,w11"],
  "While both play, the closed hat cuts the open hat short. The last steps take the hats off again.")
C("909-sends", "One drum's level, pan, reverb and delay", ["b2", "w5,w13", "SELECT@SENDS", "K*<>"],
  "LEVEL, PAN, REV and DLY change only the snare. PAN moves it left and right. REV and DLY add reverb and echoes to it. The snare stays on steps 5 and 13.")
C("909-accent", "Accent on a step", ["ENV+w1", "SELECT@KIT", "K1<>", "ENV+w1", "SELECT<4"],
  "Step 1 plays louder. ACCENT on the KIT page sets how much louder. Pressing ENV and the step again takes the accent off.")
C("909-drive", "One drum's DRIVE and DIST", ["b1", "SEL", "SELECT:Drive", "ALGO>12", "SELECT:Dist", "ALGO<>", "SELECT:Drive", "ALGO<<", "HOME"],
  "DRIVE dirties only the kick, and each DIST type sounds different. DRIVE back at 0 makes it clean again.")
C("909-mute", "Mute one drum", ["HOME+b2", "HOME+b2"], "The snare goes silent at once, then comes back. The kick isn't touched.")
C("909-solo", "Solo single drums", ["SEL+b2", "SEL+b1", "SEL+HOME"], "First you hear only the snare, then snare and kick together. A yellow S shows at the top while a solo is on. SEL and HOME end every solo.")
C("keysilent", "Choosing a drum while playing is silent", ["b7", "b2"], "Neither drum sounds when you press its key, because the pattern is playing. That's the normal setting.")

S("Steps and lengths", "#ff9322")
C("grid", "The steps grid", ["SEQ", "b1", "b2"], "You see eleven drums by sixteen steps. The row of the drum you choose is lit, and the grid matches what you hear.")
C("len", "Length of the 909's pattern", ["K1=12", "LISTEN 2", "K1=16"], "At 12 the pattern starts over sooner, and steps 13 to 16 go grey. At 16 it's back to normal.")
C("rate", "Rate of the 909's pattern", ["K2>1", "K2>1", "K2>1", "K2<3"], "1/16T, 1/32 and 1/8T each play at their own speed. The last step brings back 1/16.")
C("druml", "A length for one drum", ["b1", "K3=15", "LISTEN 3", "K3=AS 909"], "The kick drifts against the snare, because its row is one step shorter. AS 909 puts it back. The snare never moves.")
C("oct", "Long patterns: the next 16 steps", ["K1=32", "OCT+", "w1", "LISTEN 3", "w1", "OCT-", "K1=16"], "OCT+ shows steps 17 to 32. The extra kick plays once every two bars. OCT- goes back to steps 1 to 16.")
C("vel", "Velocity of one step", ["b2", "w5+K3<20", "LISTEN 2", "w5+K3>30", "LISTEN 2", "w5+SAVE+K3>1"],
  "The snare on step 5 gets softer and its box is only part full. Then it gets louder, with a white top. The last step puts it back to normal.")
C("ratchet", "Ratchets: several hits in one step", ["w5+K1>1", "w5+K1>2", "w5+K1>2", "LISTEN 2"], "Step 5 plays 2, then 4, then 8 hits. They fit inside the step.")
C("flam", "Flam, and hits over two steps", ["w5+K1>1", "LISTEN 2", "w5+K1>3", "LISTEN 2"], "FLAM plays a soft hit just before the main one. Turned further, the hits spread over two steps.")
C("ramp", "Ratchet ramp and pitch", ["w5+K1<<", "w5+K1>4", "w5+K2>6", "LISTEN 2", "w5+K4>6", "LISTEN 2", "w5+K1<<"], "KNOB 2 makes the hits grow louder or softer. KNOB 4 makes them rise or fall in pitch. The last step brings back one single hit.")
C("micro", "Play a step early or late", ["w5+ALGO<10", "LISTEN 2", "w5+ALGO>20", "LISTEN 2", "w5+ALGO<10"], "The snare comes before the beat, then after it, then right on it. The top line says EARLY or LATE and how far.")

S("Trig conditions", "#cf7bff")
C("c-pct", "Chance", ["w5+PRESETS>1", "LISTEN 4", "w5+SELECT<5", "LISTEN 4"], "At 50% the snare on step 5 plays about half the time. At a lower number it plays less often. The snare on step 13 always plays.")
C("c-ab", "Condition A:B, every so many passes", ["w5+PRESETS>1", "LISTEN 4", "w5+SELECT>5", "LISTEN 4"], "At 1:2 step 5 plays every second bar. After SELECT it follows the numbers on the top line: 1:4 is the first of every four bars.")
C("c-nab", "Condition NOT A:B", ["w5+PRESETS>1", "LISTEN 4"], "NOT 1:2 plays on the second bar of every two, the opposite of 1:2.")
C("c-fill", "Condition FILL", ["w5+PRESETS>1", "ARP", "b6~4", "SEQ"], "Step 5 is silent. It plays only while you hold black key 6, FILL, on PERFORM.")
C("c-nfill", "Condition NOT FILL", ["w5+PRESETS>1", "ARP", "b6~4", "SEQ"], "The opposite: step 5 plays, and is silent only while you hold FILL.")
C("c-pre", "Condition PRE", ["w1+PRESETS>1", "w5+PRESETS>1", "LISTEN 6"], "Step 1 plays by chance, about half the time. Step 5 plays only in the bars where step 1 did.")
C("c-npre", "Condition NOT PRE", ["w5+PRESETS>1", "LISTEN 6", "w1"], "Now step 5 plays only when step 1 didn't. The last step takes the snare on step 1 off.")
C("c-nei", "Condition NEI, the neighbour", ["b1", "w1+PRESETS>1", "b2", "w5+PRESETS>1", "LISTEN 6"], "The kick on step 1 now plays by chance. The snare on step 5 plays only in the bars where that kick did.")
C("c-nnei", "Condition NOT NEI", ["w5+PRESETS>1", "LISTEN 6", "b1", "w1+PRESETS<1", "b2"], "The snare on step 5 plays only when the kick on step 1 didn't. The last steps bring that kick back to every bar.")
C("c-1st", "Condition 1ST", ["w5+PRESETS>1", "PLAY", "PLAY", "LISTEN 4"], "After PLAY, step 5 plays in the first bar and then never again.")
C("c-n1st", "Condition NOT 1ST", ["w5+PRESETS>1", "PLAY", "PLAY", "LISTEN 4"], "After PLAY, step 5 is silent in the first bar and plays in every bar after it.")
C("c-last", "Condition LAST", ["w5+PRESETS>1", "LISTEN 2", "HOME+w2", "LISTEN 3", "HOME+w1", "LISTEN 3"], "Step 5 is silent, except in the last bar before the pattern changes. Press the next pattern early in a bar to hear it. Pattern 2 is empty, so it's silent.")
C("c-nlast", "Condition NOT LAST", ["w5+PRESETS>1", "LISTEN 2", "HOME+w2", "LISTEN 3", "HOME+w1", "LISTEN 3"], "The opposite: step 5 plays, except in the last bar before the change.")
C("c-muted", "Condition IF a part is MUTED", ["w5+PRESETS>1", "LISTEN 3", "HOME", "b2", "LISTEN 3", "b2", "SEQ"], "The condition says IF 808 MUTED. Step 5 plays only while the 808's M is red on HOME.")
C("c-plays", "Condition IF a part PLAYS", ["w5+PRESETS>1", "LISTEN 3", "HOME", "b2", "LISTEN 3", "b2", "SEQ"], "IF 808 PLAYS is the opposite: step 5 goes silent while the 808 is muted.")
C("c-scna", "Condition SCENE A", ["w5+PRESETS>1", "ARP", "K4>>", "LISTEN 3", "K4<<", "LISTEN 3", "SEQ"], "Step 5 is silent while the crossfader is on the B side, and plays while it's on the A side.")
C("c-scnb", "Condition SCENE B", ["w5+PRESETS>1", "ARP", "K4>>", "LISTEN 3", "K4<<", "LISTEN 3", "SEQ"], "The opposite: step 5 plays only while the crossfader is on the B side.")
C("c-once", "Condition ONE-SHOT", ["w5+PRESETS>1", "LISTEN 5", "ARP", "b10", "LISTEN 3", "SEQ"], "Step 5 plays once and then stays silent. Black key 10, RELOAD, makes it play once more.")
C("c-off", "Back to every time", ["w5+PRESETS<<", "LISTEN 3"], "The top line says 100%, and the snare plays in every bar again.")

DR8 = [("Bass drum", "BD"), ("Snare", "SD"), ("Low tom and conga", "LT"), ("Mid tom and conga", "MT"), ("High tom and conga", "HT"), ("Rim shot and claves", "RS"), ("Clap and maracas", "CP"), ("Cowbell", "CB"), ("Cymbal", "CY"), ("Open hat", "OH"), ("Closed hat", "CH")]
S("808 drums", "#ff4a40")
C("808-open", "Go to the 808", ["ALGO=808", "EDIT"], "The faceplate turns red and says 808. The 909's beat plays on.")
for i, (n, s) in enumerate(DR8, 1):
    two = i in (3, 4, 5, 6, 7)
    C("808-" + s.lower(), f"808 {n.lower()}: play it and turn its knobs", [f"b{i}", "w3,w11", "K*<>"] + ["w3,w11"],
      f"It plays on steps 3 and 11, and every knob changes only this drum." + (" The knob called SOUND switches between the two drums on this key." if two else "") + " The last step takes the hits off.")
C("808-choke", "The 808's closed hat cuts off the open hat", ["b10", "w3,w11", "b11", "w4,w12", "LISTEN 3", "w4,w12", "b10", "w3,w11"], "While both play, the closed hat cuts the open hat short. The last steps take the hats off.")
C("808-mix", "The 808's sends, accent, DRIVE and DIST", ["b8", "w3,w11", "SELECT@SENDS", "K*<>", "SELECT@KIT", "ENV+w3", "K1<>", "ENV+w3", "SELECT<4", "SEL", "SELECT:Drive", "ALGO>12", "SELECT:Dist", "ALGO<>", "SELECT:Drive", "ALGO<<", "HOME"],
  "All of it changes only the 808: the cowbell's level, pan, reverb and delay, the accent on step 3, and its distortion. The cowbell stays on steps 3 and 11.")
C("808-seq", "The 808's length, rate and drum length", ["SEQ", "K1<>", "K2<>", "K3<>"], "The 808 changes against the 909, which never moves. At the end it says 16, 1/16 and AS 808 again.")
C("808-mutesolo", "Mute and solo one 808 drum", ["HOME+b8", "HOME+b8", "SEL+b8", "SEL+HOME"], "The cowbell goes silent and comes back. Then it plays alone, and SEL with HOME ends that.")

S("303A bass line", "#7ff04e")
C("303-steps", "Write steps on the 303", ["ALGO=303A", "SEQ", "w1,w4,w7,w11"], "Four notes play under the beat. Each one shows as a box with its note.")
C("303-note", "Change a step's note and octave", ["w1+K1>5", "w1+OCT+", "w1+OCT-"], "KNOB 1 moves only this note, by one semitone a click. OCT+ and OCT- move it an octave up and down.")
C("303-empty", "Write a step and its note in one go", ["w14+K1>7", "LISTEN 2"], "The empty step 14 turns on as you press it, and gets its note right away.")
C("303-len", "A longer note with two keys", ["w1+w3", "LISTEN 2", "w1+w3"], "The note on step 1 now lasts through step 3. The second press makes it one step long again.")
C("303-gate", "Rest, note, length and tie with KNOB 2", ["w1+K2>1", "w1+K2>1", "LISTEN 2", "w1+K2<2"], "Each click changes the note's length: NOTE, LEN 2 and so on, up to SLIDE. The last step brings back NOTE.")
C("303-vel", "Velocity of a 303 step", ["w4+K3<20", "LISTEN 2", "w4+SAVE+K3>1"], "Step 4 gets quieter but keeps its tone. The last step puts it back to normal.")
C("303-acc", "Accent and slide with KNOB 4", ["w4+K4>1", "w4+K4>1", "w4+K4>1", "LISTEN 2", "w4+K4<3"], "The three clicks give an accent, a slide, and both. An accent is louder and sharper, and a slide glides into the next note.")
C("303-env", "Accent and slide with ENV and LFO", ["ENV+w7", "LFO+w11", "LISTEN 2", "ENV+w7", "LFO+w11"], "ENV gives step 7 an accent and LFO gives step 11 a slide. Doing it again takes them off.")
C("303-ratchet", "Ratchet on a 303 step", ["w7+(SEL)+K1>2", "LISTEN 2", "w7+(SEL)+K1<2"], "SEL gives the knobs their second job. Step 7 plays three quick notes, then one again.")
C("303-cond", "Condition and timing on a 303 step", ["w7+PRESETS>2", "LISTEN 4", "w7+PRESETS<2", "w7+ALGO<10", "LISTEN 2", "w7+ALGO>10"], "At 1:2, step 7 plays every second bar. Then it comes early, and at the end it's back on the beat.")
C("303-seq", "The 303's length, rate, direction and transpose", ["K1<>", "K2<>", "K3>1", "K3>1", "K3>1", "K3<3", "K4<>"], "LENGTH and RATE change only the 303. DIRECTION plays it in reverse, ping-pong and random. TRANSP moves the whole line up and down.")
C("303-tone", "CUTOFF, RESO, ENV MOD, DECAY", ["EDIT", "K*<>"], "The classic acid sweep: smooth, with no clicks or steps, at any resonance.")
C("303-voice", "ACCENT, WAVE, DRIVE, SLIDE", ["SELECT>1", "K*<>"], "WAVE switches between saw and square. DRIVE gets dirtier rather than much louder. ACCENT needs an accented step and SLIDE a sliding one to be heard.")
C("303-sends", "The 303's level, pan, reverb and delay", ["SELECT>1", "K*<>"], "All four change only this 303. DLY all the way left means no echoes at all.")
C("303-more", "Tune, volume, drive type, accent decay, model", ["SELECT<1", "K3>10", "SEL", "ROWS:Tune..Model", "HOME", "K3<<", "SELECT<1"], "Each row changes the 303's sound. The drive types OFF, SOFT and RAT differ, and so do the models RB-1 and RB-2. At the end the drive is off again.")
C("303-free", "FREE PLAY: the keys as a keyboard", ["SEQ", "SELECT>1", "K1=ON", "w1,w3,w5,b2,b4", "OCT+", "w1,w3,w5", "OCT-"], "All 27 keys play notes, and OCT+ moves them up an octave. Nothing is written into the pattern.")
C("303-free2", "FREE PLAY on the sound screen, then off", ["EDIT", "w1,w3", "K1<>", "SEQ", "K1=OFF", "SELECT<1"], "The keys also play on EDIT, so you can shape the sound as you play. With FREE PLAY off, the white keys are steps again.")
C("303-mute", "Mute and solo a part from here", ["HOME+b3", "HOME+b3", "SEL+w3", "SEL+HOME"], "The 303A goes silent and comes back. Then it plays alone, until SEL and HOME bring the drums back.")

S("TB-3PO writes a line", "#7ff04e")
C("tb-new", "A new line", ["ARP*2", "OCT+", "LISTEN 3", "OCT+", "LISTEN 3"], "The first press opens PERFORM, the second TB-3PO. Each OCT+ writes a different bass line and says NEW LINE. It fits the beat.")
C("tb-mutate", "Change part of the line", ["OCT-", "LISTEN 3"], "It says MUTATED. Most of the line stays, and a few notes are different.")
C("tb-knobs", "Density, accents, slides, octaves", ["K*<>", "K1>>", "OCT+", "LISTEN 3"], "Turning doesn't change the line you hear, and NEW LINE gets a star. With DENS all the way right, the next line has many more notes.")
C("tb-scale", "Root, scale and octave", ["ARP", "K1<>", "K2>1", "K3>1", "OCT+", "LISTEN 3"], "This is the second page. The next line uses the new scale and octave.")
C("tb-auto", "MUTATE by itself", ["K4>1", "LISTEN 6", "K4<1"], "At 1, the line changes a little by itself at every bar. At 0 it stays the same.")
C("tb-edit", "Edit the line by hand", ["SEQ", "w1+K1>3", "LISTEN 2"], "TB-3PO's line shows as steps, and you can change its notes like any others.")

S("303B, the second bass", "#3fc8ff")
C("303b-line", "A line for the 303B", ["ALGO=303B", "ARP*2", "OCT+", "LISTEN 3"], "The 303B is blue and plays its own line together with the 303A.")
C("303b-sound", "The 303B's sound", ["EDIT", "K*<>", "SELECT>1", "K*<>", "SELECT>1", "K*<>", "SELECT<2"], "All knobs change only the 303B. The 303A keeps its sound.")
C("303b-more", "The 303B's list", ["SEL", "ROWS:Tune..Model", "HOME"], "Each row changes only the 303B, and everything is back to where it was at the end.")
C("303b-seq", "The 303B's length, rate, direction, transpose", ["SEQ", "K*<>"], "Only the 303B changes. The 303A and the drums play on in time.")
C("303b-free", "FREE PLAY on the 303B", ["SELECT>1", "K1=ON", "w1,w5,w8", "K1=OFF", "SELECT<1"], "The keys play the 303B while its pattern runs. The 303A's FREE PLAY stays off.")

