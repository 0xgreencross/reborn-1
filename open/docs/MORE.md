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

**When ReBorn-1 gets close to the limit**, it makes the sound a little simpler so it doesn't drop out.
Bright 303 notes get slightly grittier, and 808 sounds end a little sooner. GUARD lights up in
amber next to the audio load, and goes off after three quiet seconds. The page counts how often
this has happened, for example GUARD 3x.

**ReBorn-1 uses both of the FM-1's processor cores**, and shares the parts, the effects and the inserts between them. A 303
that runs on the second core shows 0% in its row. The top right of the page says 2 CORES. In the 808's row, you see how long
the first core waits for the second.

On some FM-1s, the second core misreads its data. ReBorn-1 notices the first time and carries on with
one core, and the page says 1 CORE: BAD READS in red. Everything still works, but the busiest
patterns may drop out.

If ReBorn-1 crashes while it uses both cores, it restarts with one and sets 2ND CORE in SETUP to OFF. The
page then says 1 CORE (GLO). To try two cores again, set 2ND CORE to ON, switch the FM-1 off and
switch it on. If ReBorn-1 crashes while starting, it also uses one core for the next start.

**The voltages** under the cores are the ones ReBorn-1 runs the processor at: 1.38 / 1.60V, the same as
M-VAVE's own firmware. The FM-1 starts up lower, at 1.26 / 1.40V. At those voltages, some FM-1s
misread their memory when both cores are busy.

**After a crash**, ReBorn-1 shows a red screen for a few seconds and starts again. The performance page
keeps the crash's numbers in red at the bottom (CRASH PC … RA …, EMU … DBG …) until you switch
off.

If you report a crash, send a photo of those numbers. If you report a dropout, send a photo of the
test results and one of the pattern.

KNOB 1 turns on some extra counters (STALLS). They're experimental. If the FM-1 misbehaves with
them on, switch it off and on again.

</details>

<details><summary>More about backups</summary>

You can restore a backup from an earlier version in a later one. While the FM-1 plays, a backup doesn't have the changes you haven't saved yet.

**From the command line.**

With the FM-1 connected, run:

```
python3 tools/fm1_backup.py backup my-song.x0b
python3 tools/fm1_backup.py restore my-song.x0b
```

`python3 tools/fm1_backup.py info my-song.x0b` shows what a backup holds. The files are the same
as the ones the backup page makes.

</details>
