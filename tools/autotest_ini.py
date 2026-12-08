#!/usr/bin/env python3
# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""The ra2.ini every scripted run starts from, generated from the install's.

    tools/autotest_ini.py OUT [--src INI] [--scen-index N] [--game-mode N]

The game saves the skirmish set-up in ra2.ini when a game starts
([Skirmish] GameMode, ScenIndex: the index into the multiplayer map list,
Session.cpp), so a run that chose another map changes what the next one
starts with: the map dialog scrolls its list to the saved map and the
scripts' click on its second row ("Karte wählen", 320 155) lands on another
map. The test runners (tools/host_run.sh, tools/os9-emu.sh deploy,
tools/machw.py autotest) and ra2ref (tools/ra2ref.sh start) therefore
start every run from this file: the install's ra2.ini (RA2_INSTALL_DIR,
never modified) with [Skirmish] GameMode=1 and ScenIndex=0. With the
install's 177 maps (MISSIONS.PKT, then the *.mmx packs) that is MP02T2
("Insel des Krieges") as the default map and MP06T2 in the dialog's second
row. Line endings and every other entry stay as they are.
"""

import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def install_dir():
    """RA2_INSTALL_DIR from the environment, else from local.env."""
    value = os.environ.get("RA2_INSTALL_DIR")
    if value:
        return value
    try:
        with open(os.path.join(ROOT, "local.env"), encoding="utf-8") as file:
            for line in file:
                match = re.match(r'\s*RA2_INSTALL_DIR=(.*)$', line.rstrip("\n"))
                if match:
                    return match.group(1).strip().strip('"').strip("'")
    except OSError:
        pass
    return None


def set_entries(data, section, values):
    """data with `values` ({key: value}) set in [section]; missing keys
    (and the section) are added. Keeps the file's line ending."""
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    lines = data.split(newline)
    header = b"[" + section.encode() + b"]"
    start = next((i for i, line in enumerate(lines) if line.strip().lower() == header.lower()), None)
    if start is None:
        if lines and lines[-1] == b"":
            lines.pop()
        lines += [b"", header] + [k.encode() + b"=" + str(v).encode() for k, v in values.items()] + [b""]
        return newline.join(lines)
    end = next((i for i in range(start + 1, len(lines)) if lines[i].lstrip().startswith(b"[")), len(lines))
    missing = dict(values)
    for i in range(start + 1, end):
        key = lines[i].split(b"=", 1)[0].strip().decode("latin-1")
        for name in list(missing):
            if b"=" in lines[i] and key.lower() == name.lower():
                lines[i] = name.encode() + b"=" + str(missing.pop(name)).encode()
    # New keys after the section's last entry (before its blank lines).
    at = end
    while at > start + 1 and lines[at - 1].strip() == b"":
        at -= 1
    lines[at:at] = [k.encode() + b"=" + str(v).encode() for k, v in missing.items()]
    return newline.join(lines)


BASELINE = (
    ("Intro", {"Play": "no"}),
    ("Options", {"GameSpeed": 1, "Difficulty": 0, "ScrollMethod": 0, "ScrollRate": 3,
                 "AutoScroll": "yes", "DetailLevel": 2, "SidebarCameoText": "yes",
                 "UnitActionLines": "yes", "ShowHidden": "no", "ToolTips": "yes"}),
    ("Video", {"ScreenWidth": 640, "ScreenHeight": 480, "StretchMovies": "no"}),
    ("Audio", {"SoundVolume": "0.700000", "VoiceVolume": "0.700000",
               "ScoreVolume": "0.300000", "IsScoreRepeat": "no", "IsScoreShuffle": "no",
               "SoundLatency": 9, "InGameMusic": "yes"}),
    ("MultiPlayer", {"PreferredGameTypeID": 1, "PreferredScenarioIndex": 0, "Color": 2,
                     "ColorEx": -1, "Side": "Americans", "SideEx": -1, "GameMode": 1}),
    ("Skirmish", {"GameSpeed": 1, "Credits": 10000, "UnitCount": 10, "ShortGame": "yes",
                  "SuperWeaponsAllowed": "yes", "BuildOffAlly": "yes", "MCVRepacks": "yes",
                  "CratesAppear": "yes", "Slot01": "6,-2,-2", "Slot02": "1,-2,-2",
                  "Slot03": "1,-2,-2", "Slot04": "1,-2,-2", "Slot05": "1,-2,-2",
                  "Slot06": "1,-2,-2", "Slot07": "1,-2,-2"}),
)


def make(out, src=None, scen_index=0, game_mode=1):
    if src is None:
        base = install_dir()
        if not base:
            raise SystemExit("autotest_ini: set RA2_INSTALL_DIR in local.env")
        src = os.path.join(base, "ra2.ini")
        # The Steam install spells it RA2.INI (case-sensitive file systems).
        for name in os.listdir(base):
            if name.lower() == "ra2.ini":
                src = os.path.join(base, name)
    with open(src, "rb") as file:
        data = file.read()
    # The entries the scripts depend on, as the German install's ra2.ini
    # (the reference) has them, so another install starts the same: the
    # Steam install's RA2.INI is the factory one (the intro still to play,
    # no skirmish set-up, other speeds and volumes; Phase 9).
    for section, values in BASELINE:
        data = set_entries(data, section, values)
    data = set_entries(data, "Skirmish", {"GameMode": game_mode, "ScenIndex": scen_index})
    # Replace, never write through a symlink into the install.
    if os.path.islink(out):
        os.unlink(out)
    with open(out, "wb") as file:
        file.write(data)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out")
    parser.add_argument("--src", help="ra2.ini to start from (default: the install's)")
    parser.add_argument("--scen-index", type=int, default=0)
    parser.add_argument("--game-mode", type=int, default=1)
    args = parser.parse_args()
    make(args.out, args.src, args.scen_index, args.game_mode)
    return 0


if __name__ == "__main__":
    sys.exit(main())
