# Putting your FM-1 back to factory firmware

ReBorn-1 is built on X0X, an open firmware for the FM-1. Its installer and
recovery tools come from X0X, and many FM-1 owners have used them. The installer replaces only the app area of
the memory. The FM-1's bootloader is never touched, so there is always a way back.

Saved patterns and sounds: any firmware change erases the other firmware's saved data. Your
stock patterns are lost when ReBorn-1 goes on, and ReBorn-1's are lost when stock goes back.
To keep a ReBorn-1 project, back it up first with the package's "Back up.html".

## The normal way (the FM-1 starts)

1. In Chrome or Edge, open https://reborn.greencross.art/install/#stock, which needs no install link for this, or "Install ReBorn-1.html"
   in the package from the releases page.
2. Plug in the FM-1 and go to the part about M-VAVE's firmware, at the bottom of the page.
3. Download the FM-1 file from the link there, choose it, and press the button. If the FM-1
   doesn't take it, use the V15 file from the second link.

We haven't tried M-VAVE's own updater, M-UPGRADE, with ReBorn-1.

The SHA-256 sums of both stock files, as the rescue script uses them:

- V16: `d017fb65e70aca97ee29d944470c3515a74581df5c0576bf70de917c7b2b61d5`
- V15: `db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a`

## If ReBorn-1 misbehaves but the screen works

- After two crashes in a row while starting, the firmware starts in SAFE MODE. There is no
  sound, but USB works, so the web installer can put stock back.
- To force the FM-1 into its update mode, hold OCT- and OCT+ together until the countdown ends.

## If the FM-1 won't start at all (blank screen, red light only)

This is the chip's own update mode. It can happen if an install is cut off, for example by a
pulled cable or a sleeping Mac. On the Mac, open Terminal, paste this line and press Return:

    bash -c "$(curl -fsSL https://raw.githubusercontent.com/0xgreencross/reborn-1/main/open/tools/fm1_rescue.sh)"

The script backs up the FM-1's memory to the `fm1-rescue` folder in your home folder first. It
asks before it writes anything (type yes), writes only the firmware area, and checks what it
wrote. Afterwards the FM-1 starts with M-VAVE's firmware.

## Last resort

If the FM-1 never appears on USB at all, Felucca's FM-1-transporter can still reach it:
https://github.com/kurogedelic/FM-1-transporter. It is a small RP2040 board wired to the USB
lines.
