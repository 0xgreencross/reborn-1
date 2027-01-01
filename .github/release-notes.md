ReBorn-1 turns the M-VAVE FM-1 into a groovebox: two 303s, an 808 and a 909 that play together, each on its own USB audio channel.

> **Is there an M-VAVE logo under your FM-1's screen?** Then you have the newer version. One tester has ReBorn-1 running on it. We haven't confirmed the sound, saving or updating there yet, and another person told us there was no sound after installing. We don't know why yet. You can put M-VAVE's firmware back if you need to.

## New in this beta

- The black keys light up as their drums play: on STEPS, SOUND and EDIT of the 909 or the 808, each drum's key lights up at every hit you hear.
- You see whether you're on the 909 or the 808. In LEVEL ONE, SECOND SUMMER and SIXTEEN TEETH, the title says 909 KICK or 808 KICK, and each machine has its own bar at the top.

It sounds the same as BETA 17.1.

## Fixed since BETA 17

In BETA 17, the sound could drop out while a send effect was on in SLOT C, most of all in busy projects. It didn't happen on every FM-1, or after every start, and it never harmed a project. If you have BETA 17, please update.

## New since BETA 16

- A much faster sound engine, so you can have far more playing at once.
- Heavy patterns can sound fuller, with more low end. When BETA 16 ran short of power, it cut the drums' tails short; now it rarely has to. In one heavy pattern of ours, the 909 came out 6 dB louder. Lighter patterns sound the same. If you balanced a full mix on BETA 16, check your levels.
- TUBE EQ, MUFF, RAT, SCREAM and VCA are closer to what they are modelled on. Projects that use them sound different at the same knob settings.
- ATTACK on the drums turns the usual way round: 0 starts at once, 127 is a slow swell. ATTACK in your projects is turned round for you, so it sounds as before. If you ever go back to BETA 16, restore a backup you made with it.
- Effects keep their settings when you switch them off, and the battery's charge is on every screen.
- Many fixes: [the full list](https://github.com/0xgreencross/reborn-1/blob/@TAG@/open/docs/NEW.md).

## Which file do I need?

- **`ReBorn-1-@TAG@.zip`** is the one for most people. Unzip it and open **START HERE.html**. It has the installer, the manual and a backup page. You need a computer with Chrome or Edge, and a USB cable that carries data.
- **`ReBorn-1-@TAG@.fwsc`** is the firmware on its own, for people who have their own way to install it. It's the same firmware as in the zip.

You can also [join the beta on the website](https://reborn.greencross.art/#beta) and install from there with your own link. It's the same firmware.

This is a beta, and you install it at your own risk. The installer can also [put M-VAVE's firmware back](https://github.com/0xgreencross/reborn-1/blob/main/docs/BACK_TO_FACTORY.md). The first time, installing erases the patterns and sounds saved on the FM-1. An update keeps your ReBorn-1 project, but back it up first.

[Version history](https://reborn.greencross.art/versions/) · [Manual](https://reborn.greencross.art/manual/) · [Report a problem](https://github.com/0xgreencross/reborn-1/issues)

## Is it really built from this code?

Yes, and you can check. GitHub built both files from [this exact version of the code](https://github.com/0xgreencross/reborn-1/tree/@COMMIT@) and signed a record of it: see the [signed builds](https://github.com/0xgreencross/reborn-1/attestations). The firmware's fingerprint (SHA-256) is:

```
@SHA256@
```

[How to check your download](https://github.com/0xgreencross/reborn-1/blob/main/docs/CHECK_YOUR_DOWNLOAD.md), step by step.
