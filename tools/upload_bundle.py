#!/usr/bin/env python3
"""Uploads the game data of a built bundle to the PowerBook's RA2 FTP root.

    python3 tools/upload_bundle.py [--bundle "retro68/build-german-debug/RA2PPC Bundle"]
                                   [--machine powerbook-g3-ra2] [--only DIR ...]

The FTP account comes from ~/.config/classic-mac-hardware/machines.json
(never from the repo). Files whose remote size already matches are
skipped, so an interrupted upload resumes. The app itself is not uploaded
(LaunchAPPL brings it). Names longer than 31 characters get their HFS
short name (tools/hfs_name.py), which the platform layer looks for.
"""

import argparse
import ftplib
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hfs_name import hfs_name  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP = {"RA2PPC.bin"}


def connect(machine):
    config = json.load(open(os.path.expanduser("~/.config/classic-mac-hardware/machines.json")))
    ftp_config = config[machine]["ftp"]
    ftp = ftplib.FTP()
    ftp.connect(ftp_config["host"], ftp_config.get("port", 21), timeout=120)
    ftp.login(ftp_config["username"], ftp_config["password"])
    return ftp


def remote_sizes(ftp, directory):
    """name -> size (None for folders) of a remote directory, or None if missing."""
    try:
        ftp.cwd("/" + directory if directory else "/")
    except ftplib.error_perm:
        return None
    sizes = {}
    lines = []
    ftp.retrlines("LIST", lines.append)
    # RumpusFTP: "-r--r--r-- RSRC DATA TOTAL Mon DD HH:MM name" for files,
    # "dr--r--r-- folder N Mon DD HH:MM name" for folders.
    for line in lines:
        if line.startswith("d"):
            parts = line.split(None, 6)
            if len(parts) == 7:
                sizes[parts[6]] = None
            continue
        parts = line.split(None, 7)
        if len(parts) == 8:
            sizes[parts[7]] = int(parts[2]) if parts[2].isdigit() else -1
    return sizes


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bundle", default=os.path.join(ROOT, "retro68/build-german-debug/RA2PPC Bundle"))
    parser.add_argument("--machine", default="powerbook-g3-ra2")
    parser.add_argument("--only", nargs="*", help="top-level entries to upload (default: all)")
    args = parser.parse_args()
    ftp = connect(args.machine)
    sent = skipped = long_names = 0
    total = 0
    start = time.time()
    for directory, folders, files in os.walk(args.bundle):
        folders.sort()
        relative = os.path.relpath(directory, args.bundle)
        relative = "" if relative == "." else relative.replace(os.sep, "/")
        top = relative.split("/")[0] if relative else None
        if args.only and top is not None and top not in args.only:
            folders[:] = []
            continue
        remote = "/".join(hfs_name(part) for part in relative.split("/")) if relative else ""
        sizes = remote_sizes(ftp, remote)
        if sizes is None:
            parent, _, name = remote.rpartition("/")
            ftp.cwd("/" + parent)
            ftp.mkd(name)
            ftp.cwd("/" + remote)
            sizes = {}
        for name in sorted(files):
            if not relative and (name in SKIP or (args.only and name not in args.only)):
                continue
            path = os.path.join(directory, name)
            size = os.path.getsize(path)
            target = hfs_name(name)
            long_names += target != name
            if sizes.get(target) == size:
                skipped += 1
                continue
            with open(path, "rb") as handle:
                ftp.storbinary("STOR " + target, handle, blocksize=65536)
            sent += 1
            total += size
            elapsed = time.time() - start
            print("%6d sent  %7.1f MB  %5.2f MB/s  %s/%s" % (sent, total / 1e6, total / 1e6 / max(elapsed, 0.1),
                                                            relative, name), flush=True)
    ftp.quit()
    print("done: %d sent (%.1f MB), %d already there, %d under HFS short names" % (sent, total / 1e6, skipped,
                                                                                long_names))


if __name__ == "__main__":
    main()
