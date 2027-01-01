# ReBorn-1

A groovebox firmware for the M-VAVE FM-1: two 303s, an 808 and a 909 that play together, with every part on its own
USB audio channel, a mixer with effects, and four skins to choose from, each with its own start-up screen.

- **Download it:** [releases](https://github.com/0xgreencross/reborn-1/releases)
- **Check your download:** [is it really built from this code?](docs/CHECK_YOUR_DOWNLOAD.md)
- **Play it in your browser, or join the beta:** https://reborn.greencross.art
- **Manual:** https://reborn.greencross.art/manual/, or [open/docs/MANUAL.md](open/docs/MANUAL.md)
- **Firmware:** [open/](open/), how to build it: [open/BUILDING.md](open/BUILDING.md)
- **Website and browser player:** [site/](site/)
- **Back to the factory firmware:** [docs/BACK_TO_FACTORY.md](docs/BACK_TO_FACTORY.md)

> **Is there an M-VAVE logo under your FM-1's screen?** Then you have the newer version. One tester has ReBorn-1 running on it. We haven't confirmed the sound, saving or updating there yet, and another person told us there was no sound after installing. We don't know why yet. You can put M-VAVE's firmware back if you need to.

## Install it

ReBorn-1 is in beta, and you install it at your own risk. You need a computer with Chrome or Edge, and a USB cable that carries
data. The first time, installing erases the patterns and sounds saved on the FM-1. An update keeps your ReBorn-1 project, but back it
up first. There are two ways, and both install the same firmware:

- **Download it here.** Get the `.zip` from the [releases page](https://github.com/0xgreencross/reborn-1/releases), unzip it and
  open START HERE.html.
- **Use the website.** [Join the beta](https://reborn.greencross.art/#beta) with your email and you get your own install link.

GitHub builds every release from the code in this repository and signs a record of it, so you can
[check that your download is the real thing](docs/CHECK_YOUR_DOWNLOAD.md). You can also
[build it yourself](open/BUILDING.md).

## What it's made of

The 808 and the 909 play ReBirth RB-338's own drum recordings
([where they come from](open/assets/rebirth/README.txt)).

ReBorn-1 is built on [X0X](https://github.com/charlesvestal/fm1-x0x), a fork of Felucca, and is GPL-3.0-only like
both. This repository also holds M-VAVE's own [FM1 Open V14](docs/FM1_OPEN_V14.md), which it grew out of. Everything
that comes from others is listed in [THIRD_PARTY.md](THIRD_PARTY.md) and
[docs/LICENSES_TO_CLEAR.md](docs/LICENSES_TO_CLEAR.md).

ReBorn-1 is not made or supported by M-VAVE, Roland or Reason Studios.
