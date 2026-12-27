// SPDX-License-Identifier: GPL-3.0-only
// Effects of PUNCH-INS, on the FM-1's keys: [name, key, colour]. The black keys change the time, the white keys the tone.
import { BLACK, WHITE } from "./fm1.js";
const TIME = "#fff3d6", FILTER = "#ff5a4e", ECHO = "#f3e34a", DIRT = "#f1f1f4", RISE = "#b4cbdc";
export const PADS = [["Beat repeat", BLACK[0], TIME], ["Page loop", BLACK[1], TIME], ["Jump back", BLACK[2], TIME], ["Reverse", BLACK[3], TIME],
  ["Steps reversed", BLACK[4], TIME], ["Tape stop", BLACK[5], TIME], ["Freeze", BLACK[6], TIME], ["Gate", BLACK[7], TIME],
  ["Half-time", BLACK[8], TIME], ["Double-time", BLACK[9], TIME], ["Scratch", BLACK[10], TIME], ["Low-pass", WHITE[0], FILTER],
  ["Acid", WHITE[3], FILTER], ["Echo throw", WHITE[7], ECHO], ["Crush", WHITE[10], DIRT], ["Build", WHITE[14], RISE]];
