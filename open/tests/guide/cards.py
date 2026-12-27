# These cards are the guided test of 2026-12-26: they were made for BETA 6 and press its RACK and STAGE interfaces.
# WALNUT & WIRE (BETA 8) has other keys: its walk is tests/scenarios and tests/stress.c.
# SPDX-License-Identifier: GPL-3.0-only
SECTIONS = []


def S(name, colour):
    SECTIONS.append({"name": name, "colour": colour, "cards": []})


def C(id, title, steps, expect, warn="", pre=""):
    SECTIONS[-1]["cards"].append({"id": id, "title": title, "steps": steps, "expect": expect, "warn": warn, "pre": pre})


def NOTE(text, lit):          # a thing to do that the simulator can't; lit: the controls to light, by comma ("power": the switch)
    return {"note": text, "lit": lit}
