# SPDX-License-Identifier: GPL-3.0-only
# The guided bug test's cards, second half (see cards_a.py).
from cards import S, C, NOTE

S("Patterns, mute and solo", "#ff9322")
C("home", "HOME: all four parts", ["HOME"], "One strip for each part with its steps and level, and pattern 1 lit in the bank at the top.")
C("copy", "Copy a pattern", ["SAVE+w2"], "The top line says P1 COPIED, then P1 PASTED TO P2. Pattern 2 now has coloured lines in the bank.")
C("switch", "Switch patterns", ["w2", "LISTEN 3", "w1", "LISTEN 3"], "Key 2 blinks until the end of the bar, and then pattern 2 plays without a gap. It sounds the same, because it's a copy.")
C("switchany", "Switch patterns from any screen", ["LFO", "HOME+w2", "LISTEN 3", "HOME+w1", "LISTEN 3", "HOME"], "The mixer stays on the screen while the pattern changes. The last press shows HOME again.")
C("presets", "PRESETS moves all four parts", ["PRESETS>1", "LISTEN 3", "PRESETS<1", "LISTEN 3"], "The top line says ALL P2, then ALL P1, and the pattern changes at the bar.")
C("presetsafe", "PRESETS can't take your pattern by accident", ["LFO", "PRESETS>1", "HOME"], "On the mixer nothing changes. It only says HOLD HOME + PRESETS: PATTERN.")
C("partpat", "One part on its own pattern", ["ALGO=909", "SEQ", "PRESETS>1", "PRESETS>1", "LISTEN 3", "HOME", "w1", "LISTEN 3"], "The first click only says what the next will do. After the second, only the 909 plays pattern 2. The white key on HOME brings all four back together.")
C("chain", "Chain patterns", ["w1+w2", "LISTEN 5", "w1"], "It says CHAIN P1-2, and patterns 1 and 2 take turns, a bar each. Pressing one key ends the chain.")
C("bank", "Patterns 17 to 32", ["OCT+", "OCT-"], "The bank shows patterns 17 to 32, then 1 to 16 again.")
C("copyfar", "Copy into the second bank", ["SAVE+(OCT+)+w1", "OCT-"], "With SAVE held, OCT+ says COPY TO P17-32. The copy lands in pattern 17.")
C("paste", "Pasting over notes asks first", ["SAVE+w2", "HOME"], "It asks PASTE OVER P2? and says it has notes. HOME cancels.")
C("homeknobs", "TEMPO, SWING, FILTER, PUMP", ["K1<>", "K2<>", "K3<>", "K4<>"], "Tempo and swing change the whole beat. FILTER takes the highs away to the left and the lows to the right. PUMP ducks everything on each kick.")
C("mute", "Mute the parts", ["b1", "b1", "b3", "b4", "b3", "b4"], "Each part goes silent at once and its M turns red. The second press brings it back.")
C("solo", "Solo the parts", ["SEL+w1", "SEL+w3", "SEL+b4", "SEL+HOME"], "Solos add up: 909, then 303A with it, then 303B too. The others are silent and a yellow S shows. SEL and HOME end them all.")
C("solomuted", "Solo a muted part", ["b3", "SEL+w3", "SEL+w3", "b3"], "The muted 303A plays while it's soloed, and is silent again after. The last press unmutes it.")
C("clearpart", "Clear one part", ["w2", "LISTEN 3", "ALGO=808", "SAVE+REC", "SEL"], "In pattern 2, only the 808's cowbell disappears. The others play on.")
C("clearpat", "Clear a whole pattern, and undo it", ["GLO", "SELECT:CLEAR PATTERN", "SEL", "SEL", "HOME", "LISTEN 3", "HOME+REC", "LISTEN 3", "w1"], "After the question everything in pattern 2 is gone and it's silent. Undo brings it all back. The last press goes back to pattern 1.")

S("Song", "#e8bd3e")
C("s-write", "Write a song", ["PLAY", "HOME", "w1,w1,w1,w2"], "PLAY stops the pattern and HOME shows SONG. Each key writes a bar and moves on, so you get three bars of pattern 1 and one of pattern 2.")
C("s-play", "Play the song", ["K1<<", "PLAY", "LISTEN 9"], "It plays the four bars in order and starts again. The top line shows S and the bar number.")
C("s-visit", "Look at other screens while the song plays", ["EDIT", "LISTEN 2", "HOME", "HOME"], "The song plays on without a break while you visit the 808 and come back.")
C("s-bar", "One part's pattern in one bar", ["PLAY", "K1<<", "K2>1", "K2<1", "K3<>", "K4<>"], "Only the 909's number in bar 1 changes to 2 and back. KNOB 3 does the same for the 808, and KNOB 4 for the 303A.")
C("s-page2", "The other parts, and REPEAT", ["SELECT>1", "K2<>", "K4>1", "PLAY", "LISTEN 5", "PLAY", "K4<1", "SELECT<1"], "KNOB 2 sets the 303B. With REPEAT at 2, bar 1 plays twice before the song goes on.")
C("s-mute", "Mute a part in one bar", ["K1<<", "b3", "PLAY", "LISTEN 5", "PLAY", "K1<<", "b3"], "The 303A is silent in the first bar only. The last press brings it back.")
C("s-edit", "Insert, delete, length", ["SEL", "SELECT:INSERT BAR", "SEL", "SELECT:DELETE BAR", "SEL", "SELECT:LENGTH", "ALGO>1", "ALGO<1", "HOME"], "INSERT BAR makes the song five bars long and DELETE BAR four again. LENGTH adds a bar at the end and takes it off.")
C("s-rec", "Record a song as you play", ["K1<<", "REC", "PLAY", "LISTEN 1", "HOME", "b3", "LISTEN 3", "b3", "w2", "LISTEN 4", "PLAY", "REC", "HOME"], "Your mute and the change to pattern 2 are written into the bars as they go by. Play the song again and you hear them.")
C("s-clear", "Clear the song", ["SEL", "SELECT:CLEAR SONG", "SEL", "SEL", "HOME"], "It asks first. Then the song is empty. HOME brings the parts back, and the patterns are still there.")

S("Recording and knob moves", "#ff4a40")
C("r-drums", "Record drums live", ["w1", "ALGO=909", "EDIT", "REC", "PLAY", "b7", "LISTEN 0.7", "b7", "LISTEN 3", "HOME+REC"], "The claps you play are written on the nearest steps and repeat. Undo takes them away.")
C("r-accent", "Record drums with accents", ["ENV+b7", "LISTEN 3", "HOME+REC", "REC"], "A clap played with ENV held is louder and gets an accent. The last press turns recording off.")
C("r-303", "Record the 303 live", ["ALGO=303B", "SAVE+REC", "SEL", "REC", "w1~0.5", "LISTEN 0.3", "w5~0.5", "LISTEN 0.3", "w8~0.5", "LISTEN 3"], "The 303B's old line is cleared. Then the top line says KEYS, and the notes you play are written where you play them, as long as you hold them.")
C("r-oct", "The keyboard's octave", ["OCT+", "w1~0.3", "OCT-", "REC", "LISTEN 2"], "OCT+ plays an octave higher and says OCTAVE 1. The last press turns recording off, and the white keys are steps again.")
C("r-step", "Record the 303 step by step", ["PLAY", "SAVE+REC", "SEL", "REC", "w1", "w5", "ENV+w8", "LFO+w5", "ENV+OCT+", "LFO+OCT+", "REC", "PLAY", "LISTEN 4"], "While stopped, each key fills the next step. ENV adds an accent and LFO a slide. ENV with OCT+ writes a rest, LFO with OCT+ a tie. PLAY plays the line you wrote.")
C("r-motion", "Record a knob", ["ALGO=303A", "REC", "K1>>", "K1<<", "REC", "LISTEN 5"], "Your CUTOFF move plays back every time the pattern repeats, gliding from step to step.")
C("r-takeover", "Take a recorded knob over, and clear it", ["K1>10", "LISTEN 4", "SAVE+K1>1", "LISTEN 3"], "When you turn CUTOFF you're in control until the pattern has gone round once. SAVE with the knob clears the movement for good.")
C("r-plock", "P-lock: one step with its own sound", ["ALGO=909", "b1", "w5+K1>20", "LISTEN 3", "w5+SAVE+K1>1", "LISTEN 2"], "Only the kick on step 5 has a higher tuning. The last step takes the lock off again.")
C("r-trigless", "A lock on an empty step", ["ALGO=303A", "w13+K1>30", "LISTEN 3", "w13+SAVE+K1>1"], "If step 13 is empty it says TRIGLESS LOCK, and the filter jumps there without a new note. If your line has a note there, only that note changes.")
C("r-plockcond", "A lock with a condition, and velocity on EDIT", ["ALGO=909", "w9+K1>20+PRESETS>2", "LISTEN 5", "w9+SAVE+K1>1", "w9+PRESETS<2", "w9+(SEL)+K3<25", "LISTEN 2", "w9+(SEL)+SAVE+K3>1"], "The higher kick on step 9 plays only every second bar. After pressing SEL while you hold the step, KNOB 3 sets how hard it hits.")

FXA = [("repeat", "REPEAT", 1, "The beat you're in loops. KNOB 1 to the right makes the loop shorter, and KNOB 2 makes each repeat fall in pitch. When you let go, the song is where it would have been.", 2),
       ("tape", "TAPE STOP", 2, "The music slows to a halt, and spins back up when you let go.", 1), ("reverse", "REVERSE", 3, "The sound plays backwards.", 1), ("freeze", "FREEZE", 4, "A moment of the sound loops.", 1),
       ("half", "HALF-TIME", 5, "The parts play at half speed, and are back in place when you let go.", 0), ("double", "DOUBLE-TIME", 6, "The parts play twice as fast, and are back in place when you let go.", 0),
       ("seqrev", "SEQ REVERSE", 7, "The steps play backwards, but the sounds themselves don't.", 0), ("shuffle", "SHUFFLE", 8, "Heavy swing.", 0), ("scratch", "SCRATCH", 9, "KNOB 1 drags the sound back.", 1),
       ("gate", "GATE", 10, "The parts are chopped in 16ths.", 1), ("swingkill", "SWING KILL", 11, "The beat goes dead straight. You only hear it when SWING on HOME is up.", 0), ("jump", "JUMP BACK", 12, "The half bar before plays again.", 0), ("pageloop", "PAGE LOOP", 13, "The 8 steps that are playing loop.", 0)]
FXB = [("lpf", "LOW-PASS", 1, "The highs go away. KNOB 1 moves the filter and KNOB 2 its resonance.", 2), ("hpf", "HIGH-PASS", 2, "The lows go away. KNOB 1 and 2 work as on LOW-PASS.", 2), ("band", "BAND", 3, "Only a band in the middle is left.", 2),
       ("klow", "KILL LOW", 4, "The bass is gone.", 0), ("kmid", "KILL MID", 5, "The middle is gone.", 0), ("khigh", "KILL HIGH", 6, "The hats and highs are gone.", 0),
       ("throw", "DELAY THROW", 7, "Everything goes into the delay, and the echoes ring on after you let go.", 0), ("echofrz", "ECHO FREEZE", 8, "The echoes hold on for as long as you press. Use DELAY THROW just before it to have some.", 0), ("wash", "REVERB WASH", 9, "Everything drowns in reverb.", 0),
       ("crush", "CRUSH", 10, "Rough, with fewer bits. KNOB 1 sets how much.", 1), ("drive", "DRIVE", 11, "Distortion. KNOB 1 sets how much.", 1), ("pump", "PUMP", 12, "The mix ducks on each kick.", 1), ("acid", "303 ACID", 13, "Both 303s' filters open up.", 1),
       ("octup", "OCTAVE UP", 14, "The notes jump up an octave.", 0), ("build", "BUILD", 15, "A snare roll and a rising filter.", 0), ("drop", "DROP", 16, "Only the kick is left. The rest comes back at the start of the next bar.", 0)]
S("PERFORM", "#ff4a40")
C("pf-open", "Open PERFORM", ["ARP"], "The page shows 16 effect names for the white keys, and the mutes, FILL and QUANT for the black ones.")
for i, (k, n, w, e, kn) in enumerate(FXA):
    h = f"w{w}~2.5" + ("+K1>4" if kn else "") + ("+K2>4" if kn == 2 else "")
    C("pf-" + k, f"Bank A: {n}", [h, "LISTEN 1.5"], e + " It lasts while you hold the key." + ("" if kn != 0 or k in ("half",) else ""))
C("pf-repeatback", "REPEAT's knobs back", ["w1~1.5+K1<4+K2<4"], "The loop is long again and doesn't fall in pitch.")
C("pf-bank", "Second bank", ["OCT+"], "The page changes to bank B: TONE AND SPACE.")
for i, (k, n, w, e, kn) in enumerate(FXB):
    h = f"w{w}~2.5" + ("+K1<8" if k == "lpf" else "+K1>8" if kn else "") + ("+K2>8" if kn == 2 else "")
    C("pf-" + k, f"Bank B: {n}", [h, "LISTEN 1.5"], e + " It lasts while you hold the key.")
C("pf-latch", "Leave an effect on", ["w1*2", "LISTEN 2", "w1"], "Tapped twice quickly, LOW-PASS stays on and it says LATCHED. One more press ends it.")
C("pf-two", "Two effects at once", ["w2+w10", "LISTEN 1"], "Both play together, and each one ends as you let go of its key.")
C("pf-aim", "Aim the effects at some parts", ["ALGO>1", "w1~2", "ALGO>1", "w1~2", "ALGO<2"], "EFFECTS HIT DRUMS filters only the drums, and BASSES only the two 303s. At the end it says ALL again.")
C("pf-aimkey", "Aim one effect with a mute key", ["b1+w1~2", "LISTEN 1"], "Only the 909 is filtered while you hold both. The 909 isn't muted.")
C("pf-mute", "Mutes on PERFORM", ["b1", "b1", "b2~2", "LISTEN 1"], "A tap mutes the 909 and another brings it back. When you hold the key for the 808, it's silent only until you let go.")
C("pf-quant", "QUANTISE", ["b7", "b1", "LISTEN 3", "b1", "LISTEN 3", "b7"], "With QUANTISE on, the mute waits for the end of the bar. The last press turns it off.")
C("pf-fill", "FILL: tap and double tap", ["b6", "LISTEN 3", "b6*2", "LISTEN 2", "b6"], "A tap says FILL: THE NEXT BAR. A double tap says FILL LATCHED, and one more press turns it off.")
C("pf-scenes", "Scenes A and B", ["SAVE+b8", "EDIT", "ALGO=303A", "K1>>", "ARP", "SAVE+b9", "b8", "LISTEN 2", "b9", "LISTEN 2"], "It says SCENE A STORED, then SCENE B STORED. Black keys 8 and 9 then switch the 303A between its closed and open filter.")
C("pf-fade", "The crossfader between scenes", ["K4<<", "K4>>", "K4<<"], "The filter opens gradually as you turn, and closes again.")
C("pf-solo", "Solo on PERFORM", ["HOME+b3", "HOME+b3", "SEL+b1", "SEL+HOME"], "Only the 303A plays, then everything, then only the 909, then everything again.")
C("pf-filter", "Master filter and tempo", ["K3<>", "SELECT>4", "SELECT<4"], "KNOB 3 filters the whole mix. SELECT nudges the tempo up a little and back.")
C("pf-reload", "RELOAD", ["b2", "b10", "LISTEN 2"], "It says RELOADED. The 808 is unmuted, and the sounds go back to the last save.")
C("pf-rec", "Record mutes into the song", ["b11", "b3", "LISTEN 3", "b3", "b11"], "It says MUTES + CUES TO THE SONG, and later SONG RECORDING OFF. The music never stops.")
C("pf-anywhere", "The effects from any screen", ["EDIT", "FX+w1~2", "FX+w2~2", "LISTEN 1"], "With FX held, the effects work without leaving this screen, and the FX screen doesn't open when you let go.")

S("Mixer", "#7fb0ff")
C("mx-parts", "PARTS: level, pan, reverb, delay", ["LFO", "b3", "K*<>"], "Four channels and the master, with moving levels. The knobs change only the 303A.")
C("mx-pick", "Choose a channel", ["b1", "b2", "b4", "ALGO=909"], "The black keys and ALGORITHM move to another channel and stay on the same page.")
C("mx-db", "Fine steps in dB", ["K1<1", "K1>1"], "A slow click changes the level by 0.1 dB.")
C("mx-mute", "Mute from the mixer", ["HOME+b3", "HOME+b3"], "The 303A is silent and its channel blinks, then it's back.")
C("mx-eq", "The channel's EQ", ["SELECT@EQ", "K1<>", "K2<>", "K3<>", "K4<>"], "LF, MF and HF each change their own range of the 909, and HPF takes the lows away. No clicks.")
C("mx-comp", "Compressor, drive, EQ shape", ["SELECT@COMP", "K1>>", "LISTEN 2", "K1<<", "K2>>", "LISTEN 2", "K2<<", "K3<>", "K4<>"], "COMP squeezes the 909 and DRIVE dirties it. KNOB 3 and 4 switch the EQ bands between SHELF and BELL.")
C("mx-route", "ROUTING: sends C and D, Bus B, mute", ["SELECT@ROUTING", "K1<>", "K2<>", "K3<>", "K4<>"], "MUTE silences the 909. Sends C and D do nothing yet, because no effect is loaded there. BUS B makes the 909 louder.")
C("mx-drums", "909 MIX: each drum's level", ["SELECT@909 MIX", "b1", "K1<>", "b2", "K*<>"], "A level bar for each of the 11 drums. The black keys choose the drum, and the knobs change only that one.")
C("mx-drums8", "808 MIX", ["ALGO=808", "b8", "K*<>", "ALGO=909"], "ALGORITHM goes to the same page of the 808. The knobs change only its cowbell.")
C("mx-master", "MASTER: DRIVE, COMP, PUMP, FILTER", ["SELECT@MASTER", "K1<>", "K2<>", "K3<>", "K4<>"], "DRIVE dirties the mix and COMP squeezes it, with the needle moving. PUMP ducks on each kick. FILTER is off in the middle.")
C("mx-masterlist", "The master's details", ["K2>>", "SEL", "ROWS:THRESH..Volume", "HOME", "K2<<"], "Each row changes the sound of the whole mix a little or a lot. LIMIT ends up ON. There are no bangs or drop-outs.")
C("mx-buscomp", "BUS COMP", ["SELECT@BUS COMP", "K1=ON", "K2<<", "K3<>", "K4<>", "SELECT>1", "K*<>", "SELECT<1", "K1=OFF"], "Switched on with THRESH down, it squeezes the whole mix. Every knob changes how. OFF brings the mix back as it was.")
C("mx-busmode", "BUS COMP's mode", ["SEL", "SELECT:MODE", "ALGO<>", "HOME"], "The row MODE steps through its choices.")
C("mx-busb", "Bus B's channel", ["SELECT@ROUTING", "K3>>", "SEL", "ROWS:BUS B FADER..BUS B DRIVE", "HOME", "K3<<"], "With the 909 sent to Bus B, each row changes that second, parallel copy of the 909.")
C("mx-businserts", "Inserts on the mix and on Bus B", ["SEL", "SELECT:BUS I1 MODEL", "ALGO=RAT", "LISTEN 2", "ALGO=OFF", "SELECT:BUS I2 MODEL", "ALGO=RAT", "ALGO=OFF", "SELECT:BUSB I1 MODEL", "ALGO=RAT", "ALGO=OFF", "SELECT:BUSB I2 MODEL", "ALGO=RAT", "ALGO=OFF", "HOME"], "On BUS I1 and I2, RAT distorts the whole mix. On the BUSB slots you hear nothing, because nothing is sent to Bus B now. OFF brings the clean sound back.")

INS = [("CLIP", "Clips the peaks, louder and harder"), ("FAT", "Thicker with one knob"), ("CH COMP", "A console channel's compressor with a gate"), ("FET", "A fast, aggressive limiter"), ("OPTO", "A smooth, slow leveller"), ("VARI-MU", "A soft tube compressor"), ("VCA", "A punchy compressor"),
       ("TRANS", "Hits get sharper or softer, tails longer or shorter"), ("LISTEN", "A wild, crushed room sound"), ("CH EQ", "An EQ: the middle of each knob is flat"), ("TUBE EQ", "A tube EQ with big lows"), ("TAPE", "Tape saturation"), ("CONSOLE", "A mixing desk's colour"),
       ("RAT", "A hard distortion pedal"), ("SCREAM", "An overdrive pedal that keeps the bass clean"), ("MUFF", "A thick fuzz"), ("CRUSH", "Distortion and squash in one"), ("OTT", "Squashes three bands, very bright and dense"), ("DEVIL", "A brutal, fast squash"), ("DECAP", "Saturation in five styles"),
       ("TRASH", "Wrecked in several types"), ("PUMP", "Ducks in time with the tempo"), ("PUNCH", "A tube compressor for punch"), ("SATURN", "Three-band saturation"), ("ONEKNOB", "One knob that does a lot"), ("CHORUS", "Wide 80s chorus"), ("FLANGE", "A jet-like flanger"),
       ("PHASER", "A slow, sweeping phaser"), ("AUTOFILT", "A filter that follows the level"), ("SP12", "The grit of an old 12-bit sampler"), ("BITS", "A bitcrusher"), ("TREMOLO", "The level or the pan wobbles")]
S("Insert effects", "#7fb0ff")
for i, (n, e) in enumerate(INS):
    C("in-" + n.lower().replace(" ", ""), f"Insert: {n}", (["ALGO=303A", "SELECT@INSERT 1"] if i == 0 else []) + ["K1=" + n, "INSERT"], f"{e}. It's only on the 303A. Every knob does something, MIX blends in the clean sound, and nothing bangs or drops out.")
C("in-off", "Insert off", ["K1=OFF", "LISTEN 2"], "The 303A is clean again.")
C("in-two", "Both inserts in a row", ["K1=RAT", "SELECT@INSERT 2", "K1=CHORUS", "LISTEN 3", "K1=OFF", "SELECT<2", "K1=OFF"], "Distortion with chorus on top of it. Then each one goes, and the 303A is clean.")

S("Reverb and delay", "#7fb0ff")
C("fx-sends", "Send a part to the effects", ["FX", "b3", "K1>30", "K2>30"], "The SENDS page opens on the 303A. KNOB 1 adds reverb to it and KNOB 2 adds echoes. They stay on for the next tests.")
C("fx-rev", "REVERB: decay, tone, low cut, level", ["SELECT@REVERB", "K1<>", "K2<>", "K3<>", "K4<>"], "Longer or shorter, darker or brighter, with less or more low end, quieter or louder. No clicks.")
C("fx-dly", "DELAY: time, feedback, tone, tape", ["SELECT>1", "K1<>", "K2<>", "K3<>", "K4<>"], "The echoes stay in time with the beat. More feedback gives more echoes. TAPE all the way left is clean, and to the right it wobbles.")
C("fx-dlyeq", "DELAY EQ", ["SELECT>1", "K1<>", "K2<>", "K3<>", "K4<>"], "Only the echoes change, not the 303A itself.")
C("fx-ping", "The delay's return and PING WIDTH", ["SEL", "ROWS:DLY RETURN..PING WIDTH", "HOME"], "DLY RETURN is how loud the echoes are. PING WIDTH bounces them left and right, and 0 keeps them in the middle.")
SND = [("PLATE", "A plate reverb"), ("BBD", "A warm analogue delay"), ("ECHO", "A drum echo with four heads"), ("TAPE", "A tape echo with three heads"), ("SPRNG", "A spring reverb that twangs"), ("HALL", "A big hall"), ("GATED", "A reverb that stops abruptly"), ("EP3", "A tape echo that wobbles")]
C("fx-csend", "Send the 303A to effect C and D", ["b3", "K1<<", "K2<<", "K3>>", "K4>>"], "The reverb and delay go away. You hear nothing new yet, because C and D are still empty.")
for i, (n, e) in enumerate(SND):
    C("fc-" + n.lower(), f"Effect C: {n}", (["SEL", "SELECT:C MODEL"] if i == 0 else ["SELECT:C MODEL"]) + ["ALGO=" + n, "LISTEN 2", "MODELROWS:C"], f"{e} on the 303A. Each of its four rows changes the sound.")
C("fc-return", "Effect C's return channel", ["ROWS:C FADER..C TO BUS B"], "Each row changes only the effect's sound: its level, pan, mute, EQ, compressor, and how much goes on into the other effects.")
C("fc-off", "Effect C off", ["SELECT:C MODEL", "ALGO=OFF"], "The effect is gone and the 303A is dry.")
C("fd-model", "Effect D, model by model", ["SELECT:D MODEL"] + [x for n, _ in SND for x in ("ALGO=" + n, "LISTEN 1.5")] , "The same eight effects as in slot C. Each model sounds the same as it did there.")
C("fd-return", "Effect D's knobs and return channel", ["MODELROWS:D", "ROWS:D FADER..D TO BUS B", "SELECT:D MODEL", "ALGO=OFF"], "Each row changes only effect D. Then it's off again.")
C("fx-dlyret", "The delay's return channel", ["HOME", "K3<<", "K4<<", "K2>40", "SEL", "ROWS:DLY FADER..DLY TO BUS B"], "Each row changes only the echoes. DLY TO REV puts them into the reverb.")
C("fx-revret", "The reverb's return channel", ["HOME", "K2<<", "K1>40", "SEL", "ROWS:REV FADER..REV TO BUS B", "HOME", "K1<<"], "Each row changes only the reverb. At the end the 303A is dry again.")

S("Settings", "#e9e9ea")
C("g-open", "Open the settings", ["GLO"], "A list called GLOBAL, starting with CLOCK OUT.")
C("g-midi", "The MIDI settings", ["ROWS:CLOCK OUT..MIX MIDI CH"], "Each row steps through its values, and each ends up where it was. The Computer section tests what they do.")
C("g-output", "OUTPUT: LOUD", ["SELECT:OUTPUT", "ALGO=LOUD", "LISTEN 2", "ALGO=NORMAL"], "LOUD is clearly louder, by 6 dB, without nasty distortion.")
C("g-phase", "OUT PHASE", ["SELECT:OUT PHASE", "ALGO=FLIP R", "LISTEN 2", "ALGO=NORMAL"], "On headphones, FLIP R sounds odd and wide, with less bass in the middle. NORMAL is solid again.")
C("g-usb", "USB AUDIO", ["SELECT:USB AUDIO", "ALGO=FULL", "ALGO=FOLLOWS"], "The setting changes. You hear no difference on the headphones. The Computer section tests it.")
C("g-echo", "STOP ECHOES", ["HOME", "FX", "b3", "K2>40", "GLO", "SELECT:STOP ECHOES", "ALGO=RING", "PLAY", "LISTEN 4", "PLAY", "LISTEN 1", "ALGO=FADE", "PLAY", "LISTEN 2", "PLAY", "HOME", "K2<<", "GLO"], "With RING, the echoes ring on after you stop. With FADE, they're gone in a third of a second.")
C("g-iface", "INTERFACE in the list", ["SELECT:INTERFACE", "ALGO>1", "ALGO<1"], "It says 1 SIGNPOSTS, then RACK. The settings stay open.")
C("g-lights", "LIGHTS", ["SELECT:LIGHTS", "ALGO=KEYS", "ALGO=OFF", "ALGO=ON"], "KEYS lights only the keys, OFF nothing, ON the keys and, dimly, the buttons.")
C("g-keysound", "KEY SOUND", ["SELECT:KEY SOUND", "ALGO=ALWAYS", "HOME", "ALGO=909", "EDIT", "b7", "b3", "GLO", "SELECT:KEY SOUND", "ALGO=STOPPED"], "With ALWAYS, you hear a drum when you choose it, even while the pattern plays.")
C("g-theme", "THEME", ["SELECT:THEME", "ALGO<1", "ALGO>2", "ALGO>1", "ALGO>1", "ALGO=AMBER"], "The list's colour changes: green, cyan, red, mono, and back to amber.")
C("g-saveproj", "SAVE PROJECT, while playing", ["SELECT:SAVE PROJECT", "SEL", "PLAY", "LISTEN 3", "PLAY"], "While it plays it says SAVES WHEN STOPPED. After you stop, it saves.")
C("g-autosave", "AUTOSAVE", ["SELECT:AUTOSAVE", "ALGO=OFF", "ALGO=ON"], "It switches off and on. The Saving section tests what it does.")
C("g-perf", "PERFORMANCE", ["SELECT:PERFORMANCE", "SEL", "LISTEN 3"], "A page shows how hard the FM-1 is working. The numbers move, and stay below 100%.")
C("g-perftest", "The performance test", ["PLAY", "SEL", "SELECT:RUN PERF TEST", "SEL", "LISTEN 17"], "It runs for about 15 seconds, plays by itself and then shows its results.")
C("g-stalls", "STALLS, and leaving the page", ["K1>1", "K1<1", "HOME"], "STALLS goes on and off. HOME leaves the page. Your pattern is still there.")
C("g-about", "ABOUT and BATTERY", ["GLO", "SELECT:ABOUT", "SEL", "SELECT:BATTERY"], "ABOUT says REBORN-1 BETA 7, with memory and CPU. BATTERY shows how full it is, or USB POWER.")
C("g-close", "Close the settings", ["GLO"], "GLO closes the list and you're back on the screen you came from.")
